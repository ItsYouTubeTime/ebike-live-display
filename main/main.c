// SPDX-License-Identifier: Apache-2.0
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "board.h"
#include "ble.h"
#include "ui.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char *TAG = "app";
static SemaphoreHandle_t mux;       // schuetzt live und live_fresh
static ldi_data_t live;
static bool time_fresh;

// Ab hier nur im LVGL-Task benutzt
static config_t cfg;
static bool cfg_dirty;
static uint32_t cfg_changed;
static trip_t trip, trip_saved, demo_trip;
static trip_ctx_t trip_ctx, demo_ctx;
static model_t model;
static bool demo;
static uint8_t zone;
static int64_t utc_base;            // UTC minus Laufzeit in s, 0 = unbekannt
static nvs_handle_t nvs;
static bool nvs_ok;

static uint32_t ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }
static int64_t uptime(void) { return esp_timer_get_time() / 1000000; }

// Laeuft im Bluetooth-Task
static void on_data(const uint8_t *d, size_t n)
{
    xSemaphoreTake(mux, portMAX_DELAY);
    uint32_t had = live.have;
    live.have &= ~LDI_TIME;
    if (ldi_merge(&live, d, n)) { if (live.have & LDI_TIME) time_fresh = true; }
    else ESP_LOGW(TAG, "Nachricht nicht lesbar (%u Byte)", (unsigned)n);
    live.have |= had & LDI_TIME;
    xSemaphoreGive(mux);
}

static void store_config(void)
{
    if (!cfg_dirty || !nvs_ok) return;
    cfg_dirty = false;
    if (nvs_set_blob(nvs, "config", &cfg, sizeof cfg) == ESP_OK) nvs_commit(nvs);
}
static void store_trip(void)
{
    if (!nvs_ok || !memcmp(&trip, &trip_saved, sizeof trip)) return;
    if (nvs_set_blob(nvs, "trip", &trip, sizeof trip) == ESP_OK) nvs_commit(nvs);
    trip_saved = trip;
}

static void op_locale(uint8_t lang, uint8_t z)
{
    app_lang = lang;
    zone = z;
    zone_apply(zone);
    if (nvs_ok && nvs_set_u8(nvs, "lang", lang) == ESP_OK && nvs_set_u8(nvs, "zone", z) == ESP_OK) nvs_commit(nvs);
}
static void op_save(const config_t *c)
{
    cfg = *c;
    cfg_dirty = true;
    cfg_changed = ms();
    board_flip(cfg.flip);
}
static void op_reset(void)
{
    if (demo) { memset(&demo_trip, 0, sizeof demo_trip); return; }
    memset(&trip, 0, sizeof trip);
    store_trip();
}
static void op_demo(bool on) { demo = on; memset(&demo_trip, 0, sizeof demo_trip); trip_link_reset(&demo_ctx); }
static void op_off(void) { store_config(); store_trip(); board_power_off(); }

static void demo_data(ldi_data_t *d)
{
    uint32_t t = ms() / 100 % 1200;                    // zwei Minuten im Kreis
    static uint32_t odo_mm, last;
    uint32_t now = ms(), dt = last ? now - last : 0;
    last = now;
    if (dt > 1000) dt = 0;
    uint32_t tri = t < 600 ? t : 1200 - t;             // 0..600..0
    memset(d, 0, sizeof *d);
    d->have = (LDI_STANDING << 1) - 1;
    d->have &= ~LDI_TIME;
    d->speed = tri < 40 ? 0 : 800 + tri * 4 + (t * 7 % 30);
    d->cadence = tri < 40 ? 0 : 60 + tri / 20;
    d->power = tri < 40 ? 0 : 70 + tri / 3 + t * 13 % 20;
    odo_mm += d->speed * dt / 360;
    d->odo = 1234000 + odo_mm / 100;                   // zehnfach schneller, damit man etwas sieht
    d->soc = 76;
    d->ambient = 3000000;
    d->light = 2;
    d->standing = d->speed == 0;
}

static void tick(void)
{
    static uint32_t last, last_conn, last_ok, last_store, batt_at, low;
    uint32_t now = ms(), dt = last ? now - last : 0;
    last = now;
    if (dt > 1000) dt = 1000;

    ble_poll();
    model.link = ble_link();
    model.bonded = ble_bonded();
    model.demo = demo;

    ldi_data_t d;
    bool tf;
    xSemaphoreTake(mux, portMAX_DELAY);
    if (model.link != LINK_OK && model.link != LINK_CONNECTING) memset(&live, 0, sizeof live);  // keine alten Werte
    d = live;
    tf = time_fresh;
    time_fresh = false;
    xSemaphoreGive(mux);

    if (tf && time_plausible(d.time)) {
        int64_t base = d.time - uptime();
        if (!utc_base || llabs(base - utc_base) > 2) { utc_base = base; board_rtc_write(d.time); }
    }
    if (ble_connection_id() != last_conn) { last_conn = ble_connection_id(); trip_link_reset(&trip_ctx); }
    if (model.link == LINK_OK) trip_update(&trip, &trip_ctx, &d, dt);
    else trip_link_reset(&trip_ctx);

    if (demo) { demo_data(&d); trip_update(&demo_trip, &demo_ctx, &d, dt); }
    model.live = d;
    model.trip = demo ? demo_trip : trip;
    model.utc = utc_base ? utc_base + uptime() : 0;

    if (!batt_at || now - batt_at > 5000) {
        batt_at = now;
        int mv = board_battery_mv();
        static int avg;
        static bool had_battery;                        // ohne Akku misst der Eingang Zufallswerte
        if (mv >= 0) {
            avg = !avg || abs(mv - avg) > 300 ? mv : (avg * 7 + mv) / 8;
            model.disp_batt = battery_percent(avg);
            low = mv > 2900 && mv < 3250 ? low + 1 : 0;
            if (avg > 3400 && avg < 4100) had_battery = true;
            if (had_battery && low >= 12) { ESP_LOGW(TAG, "Display-Akku leer"); op_off(); }
        }
    }
    ui_update(&model);

    // Helligkeit: automatisch nach dem Lichtsensor des Rads
    int b = cfg.brightness;
    if (cfg.auto_brightness) b = (d.have & LDI_AMBIENT) ? brightness_for_lux(d.ambient) : 70;
    if (model.link == LINK_OK || model.link == LINK_CONNECTING || demo) last_ok = now;
    uint32_t t = board_last_touch_ms(), idle = now - ((int32_t)(t - last_ok) > 0 ? t : last_ok);
    if (idle > 60000 && model.link != LINK_PAIRING) b = b > 15 ? 15 : b;
    static int shown;
    shown = !shown || !cfg.auto_brightness ? b : shown + (b > shown) * (1 + (b - shown) / 8) - (b < shown) * (1 + (shown - b) / 8);
    board_brightness(shown);

    if (cfg_dirty && now - cfg_changed > 1500) store_config();
    if (now - last_store > 60000) { last_store = now; store_trip(); }
    if (cfg.auto_off_min && idle > cfg.auto_off_min * 60000u) op_off();
}

static void button_poll(void)
{
    static uint32_t since;
    static bool armed;                                  // Einschalt-Druck ignorieren
    bool b = board_button();
    if (!armed) { armed = !b; return; }
    uint32_t now = ms();
    if (b && !since) since = now ? now : 1;
    if (b && now - since > 1500) op_off();
    if (!b && since) { if (now - since > 40) ui_next_page(); since = 0; }
}

static void ui_task(void *arg)
{
    (void)arg;
    static const ui_ops_t ops = {op_save, ble_pairing, ble_forget, op_reset, op_demo, op_off, op_locale};
    if (!board_lvgl_init()) { ESP_LOGE(TAG, "Kein Speicher fuer die Anzeige"); vTaskDelete(NULL); return; }
    board_flip(cfg.flip);
    ui_init(&cfg, &ops, zone);
    uint32_t next = 0;
    for (;;) {
        uint32_t now = ms();
        button_poll();
        if ((int32_t)(now - next) >= 0) { next = now + 200; tick(); }
        uint32_t w = lv_timer_handler();
        vTaskDelay(pdMS_TO_TICKS(w < 5 ? 5 : w > 20 ? 20 : w));
    }
}

void app_main(void)
{
    board_hold_power();
    mux = xSemaphoreCreateMutex();
    model.disp_batt = -1;

    esp_err_t e = nvs_flash_init();
    if (e != ESP_OK) { nvs_flash_erase(); e = nvs_flash_init(); }
    nvs_ok = e == ESP_OK && nvs_open("display", NVS_READWRITE, &nvs) == ESP_OK;
    config_default(&cfg);
#ifdef DEFAULT_ENGLISH
    app_lang = LANG_EN;
    zone = 1;
#endif
    if (nvs_ok) {
        uint8_t v;
        if (nvs_get_u8(nvs, "lang", &v) == ESP_OK && v < LANG_COUNT) app_lang = v;
        if (nvs_get_u8(nvs, "zone", &v) == ESP_OK && v < zone_count) zone = v;
        config_t c;
        size_t n = sizeof c;
        if (nvs_get_blob(nvs, "config", &c, &n) == ESP_OK && n == sizeof c && config_valid(&c)) cfg = c;
        n = sizeof trip;
        if (nvs_get_blob(nvs, "trip", &trip, &n) != ESP_OK || n != sizeof trip) memset(&trip, 0, sizeof trip);
        trip_saved = trip;
    }

    zone_apply(zone);
    if (!board_init()) ESP_LOGE(TAG, "Board nicht erkannt. Ist es die Version V2 (Rev2.0)?");
    int64_t t;
    if (board_rtc_read(&t)) utc_base = t - uptime();
    if (!ble_start(on_data)) ESP_LOGE(TAG, "Bluetooth startet nicht");
    xTaskCreatePinnedToCore(ui_task, "ui", 12 * 1024, NULL, 4, NULL, 1);
}
