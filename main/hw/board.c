// SPDX-License-Identifier: Apache-2.0
// Startfolge des Displays und Pinbelegung nach den Beispielen von Waveshare (Apache-2.0).
#include "board.h"
#include <string.h>
#include <time.h>
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/rtc_io.h"
#include "driver/spi_master.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_io.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// Pinbelegung laut Hersteller-Schaltplan V2.0
#define PIN_CS 9
#define PIN_CLK 10
#define PIN_D0 11
#define PIN_D1 12
#define PIN_D2 13
#define PIN_D3 14
#define PIN_SDA 47
#define PIN_SCL 48
#define PIN_KEY GPIO_NUM_15       // PWR-Taste, gedrueckt = 0
#define PIN_BAT_HOLD GPIO_NUM_16  // haelt die Akkuversorgung
#define ADC_BAT ADC_CHANNEL_6     // GPIO17 = ADC2, Teiler 200k/100k
#define EXIO_LCD_RST 0x01
#define EXIO_TP_RST 0x02

#define LCD_W 450
#define LCD_H 600
#define X_OFFSET 16               // der Treiberchip hat 480 Spalten
#define BUF_LINES 50

static const char *TAG = "board";
static i2c_master_dev_handle_t exio, touch, rtc;
static esp_lcd_panel_io_handle_t lcd;
static adc_oneshot_unit_handle_t adc;
static adc_cali_handle_t cali;
static volatile bool flipped;
static volatile uint32_t last_touch;

void board_hold_power(void)
{
    gpio_reset_pin(PIN_BAT_HOLD);
    gpio_set_level(PIN_BAT_HOLD, 1);
    gpio_set_direction(PIN_BAT_HOLD, GPIO_MODE_OUTPUT);
    rtc_gpio_deinit(PIN_KEY);      // nach Tiefschlaf wieder normaler Eingang
    gpio_config_t k = {.pin_bit_mask = 1ULL << PIN_KEY, .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE};
    gpio_config(&k);
}

bool board_button(void) { return gpio_get_level(PIN_KEY) == 0; }
uint32_t board_last_touch_ms(void) { return last_touch; }

static esp_err_t reg_write(i2c_master_dev_handle_t d, uint8_t reg, uint8_t v)
{
    uint8_t b[2] = {reg, v};
    return i2c_master_transmit(d, b, 2, 100);
}

// ---------- Display ----------
static esp_err_t cmd(uint8_t c, const void *p, size_t n)
{
    return esp_lcd_panel_io_tx_param(lcd, (0x02 << 24) | (c << 8), p, n);
}

static bool IRAM_ATTR flush_done(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *e, void *ctx)
{
    (void)io; (void)e; (void)ctx;
    lv_display_t *d = lv_display_get_default();
    if (d) lv_display_flush_ready(d);
    return false;
}

static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *px)
{
    int x1 = a->x1, x2 = a->x2, y1 = a->y1, y2 = a->y2;
    uint32_t n = lv_area_get_size(a);
    uint16_t *p = (uint16_t *)px;
    if (flipped) {
        for (uint32_t i = 0, j = n - 1; i < j; i++, j--) { uint16_t t = p[i]; p[i] = p[j]; p[j] = t; }
        x1 = LCD_W - 1 - a->x2; x2 = LCD_W - 1 - a->x1;
        y1 = LCD_H - 1 - a->y2; y2 = LCD_H - 1 - a->y1;
    }
    lv_draw_sw_rgb565_swap(px, n);
    x1 += X_OFFSET; x2 += X_OFFSET;
    cmd(0x2A, (uint8_t[]){x1 >> 8, x1, x2 >> 8, x2}, 4);
    cmd(0x2B, (uint8_t[]){y1 >> 8, y1, y2 >> 8, y2}, 4);
    if (esp_lcd_panel_io_tx_color(lcd, (0x32 << 24) | (0x2C << 8), px, n * 2) != ESP_OK) lv_display_flush_ready(d);
}

// Der Displaychip verlangt gerade Start- und ungerade Endkoordinaten.
static void round_area(lv_event_t *e)
{
    lv_area_t *a = lv_event_get_param(e);
    a->x1 &= ~1; a->y1 &= ~1; a->x2 |= 1; a->y2 |= 1;
}

void board_flip(bool on) { flipped = on; }

void board_brightness(int pct)
{
    static int last = -1;
    if (pct < 1) pct = 1;
    if (pct > 100) pct = 100;
    if (pct == last) return;
    last = pct;
    uint8_t v = pct * 255 / 100;
    if (v < 3) v = 3;
    cmd(0x51, &v, 1);
}

static esp_err_t lcd_init(void)
{
    spi_bus_config_t bus = {
        .sclk_io_num = PIN_CLK, .data0_io_num = PIN_D0, .data1_io_num = PIN_D1,
        .data2_io_num = PIN_D2, .data3_io_num = PIN_D3,
        .max_transfer_sz = LCD_W * BUF_LINES * 2 + 16,
    };
    ESP_RETURN_ON_ERROR(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO), TAG, "SPI");
    esp_lcd_panel_io_spi_config_t io = {
        .cs_gpio_num = PIN_CS, .dc_gpio_num = -1, .spi_mode = 0, .pclk_hz = 40 * 1000 * 1000,
        .trans_queue_depth = 4, .lcd_cmd_bits = 32, .lcd_param_bits = 8,
        .on_color_trans_done = flush_done, .flags.quad_mode = true,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &io, &lcd), TAG, "LCD IO");

    // Startfolge des Herstellers fuer den RM690B0
    static const struct { uint8_t c, d[4], n, wait; } seq[] = {
        {0x01, {0}, 0, 120}, {0x36, {0x00}, 1, 0}, {0x3A, {0x55}, 1, 0},
        {0xFE, {0x20}, 1, 0}, {0x26, {0x0A}, 1, 0}, {0x24, {0x80}, 1, 0},
        {0xFE, {0x00}, 1, 0}, {0x3A, {0x55}, 1, 0}, {0xC2, {0x00}, 1, 10}, {0x35, {0}, 0, 0},
        {0x51, {0x00}, 1, 10}, {0x11, {0}, 0, 120},
    };
    for (size_t i = 0; i < sizeof seq / sizeof seq[0]; i++) {
        ESP_RETURN_ON_ERROR(cmd(seq[i].c, seq[i].n ? seq[i].d : NULL, seq[i].n), TAG, "LCD Start");
        if (seq[i].wait) vTaskDelay(pdMS_TO_TICKS(seq[i].wait));
    }
    return ESP_OK;
}

// ---------- Touch ----------
static void touch_read(lv_indev_t *i, lv_indev_data_t *d)
{
    (void)i;
    static lv_point_t p;
    uint8_t reg = 0x02, b[5];
    d->state = LV_INDEV_STATE_RELEASED;
    if (touch && i2c_master_transmit_receive(touch, &reg, 1, b, 5, 20) == ESP_OK) {
        int n = b[0] & 0x0F, x = (b[1] & 0x0F) << 8 | b[2], y = (b[3] & 0x0F) << 8 | b[4];
        if (n >= 1 && n <= 5 && x < LCD_W && y < LCD_H) {
            p.x = flipped ? LCD_W - 1 - x : x;
            p.y = flipped ? LCD_H - 1 - y : y;
            d->state = LV_INDEV_STATE_PRESSED;
            last_touch = (uint32_t)(esp_timer_get_time() / 1000);
        }
    }
    d->point = p;
}

static uint32_t tick(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

lv_display_t *board_lvgl_init(void)
{
    lv_init();
    lv_tick_set_cb(tick);
    size_t sz = LCD_W * BUF_LINES * 2;
    void *a = heap_caps_aligned_alloc(64, sz, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    void *b = heap_caps_aligned_alloc(64, sz, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!a) return NULL;
    lv_display_t *d = lv_display_create(LCD_W, LCD_H);
    lv_display_set_flush_cb(d, flush);
    lv_display_set_buffers(d, a, b, sz, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_add_event_cb(d, round_area, LV_EVENT_INVALIDATE_AREA, NULL);
    lv_indev_t *in = lv_indev_create();
    lv_indev_set_type(in, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(in, touch_read);
    // Erst ein schwarzes Bild schreiben, dann einschalten
    lv_obj_set_style_bg_color(lv_screen_active(), lv_color_black(), 0);
    lv_refr_now(d);
    cmd(0x29, NULL, 0);
    return d;
}

// ---------- Akku ----------
static void adc_init(void)
{
    adc_oneshot_unit_init_cfg_t u = {.unit_id = ADC_UNIT_2};
    adc_oneshot_chan_cfg_t c = {.atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_12};
    adc_cali_curve_fitting_config_t k = {.unit_id = ADC_UNIT_2, .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_12};
    if (adc_oneshot_new_unit(&u, &adc) != ESP_OK) { adc = NULL; return; }
    adc_oneshot_config_channel(adc, ADC_BAT, &c);
    if (adc_cali_create_scheme_curve_fitting(&k, &cali) != ESP_OK) cali = NULL;
}

int board_battery_mv(void)
{
    if (!adc || !cali) return -1;
    int sum = 0;
    for (int i = 0; i < 16; i++) {
        int raw, mv;
        if (adc_oneshot_read(adc, ADC_BAT, &raw) != ESP_OK || adc_cali_raw_to_voltage(cali, raw, &mv) != ESP_OK) return -1;
        sum += mv;
    }
    return sum * 3 / 16;
}

// ---------- Uhr (PCF85063, laeuft in UTC) ----------
static int bcd(uint8_t v) { return (v >> 4) * 10 + (v & 15); }
static uint8_t to_bcd(int v) { return v / 10 << 4 | v % 10; }

static int64_t days_from_civil(int y, int m, int d)
{
    y -= m <= 2;
    int era = y / 400, yoe = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    return (int64_t)era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}

bool board_rtc_read(int64_t *utc)
{
    uint8_t reg = 0x04, b[7];
    if (!rtc || i2c_master_transmit_receive(rtc, &reg, 1, b, 7, 50) != ESP_OK) return false;
    if (b[0] & 0x80) return false;          // Uhr war stromlos
    int s = bcd(b[0] & 0x7F), mi = bcd(b[1] & 0x7F), h = bcd(b[2] & 0x3F), d = bcd(b[3] & 0x3F), mo = bcd(b[5] & 0x1F), y = 2000 + bcd(b[6]);
    if (y < 2026 || y > 2090 || mo < 1 || mo > 12 || d < 1 || d > 31 || h > 23 || mi > 59 || s > 59) return false;
    *utc = days_from_civil(y, mo, d) * 86400 + h * 3600 + mi * 60 + s;
    return true;
}

void board_rtc_write(int64_t utc)
{
    time_t t = utc;
    struct tm m;
    gmtime_r(&t, &m);
    uint8_t b[8] = {0x04, to_bcd(m.tm_sec), to_bcd(m.tm_min), to_bcd(m.tm_hour), to_bcd(m.tm_mday), m.tm_wday,
                    to_bcd(m.tm_mon + 1), to_bcd(m.tm_year - 100)};
    if (rtc) i2c_master_transmit(rtc, b, 8, 50);
}

// ---------- Start und Ende ----------
bool board_init(void)
{
    i2c_master_bus_handle_t bus;
    i2c_master_bus_config_t bc = {
        .i2c_port = I2C_NUM_0, .sda_io_num = PIN_SDA, .scl_io_num = PIN_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7, .flags.enable_internal_pullup = true,
    };
    if (i2c_new_master_bus(&bc, &bus) != ESP_OK) return false;
    i2c_device_config_t dc = {.dev_addr_length = I2C_ADDR_BIT_LEN_7, .scl_speed_hz = 300000};
    dc.device_address = 0x20; i2c_master_bus_add_device(bus, &dc, &exio);
    dc.device_address = 0x38; i2c_master_bus_add_device(bus, &dc, &touch);
    dc.device_address = 0x51; i2c_master_bus_add_device(bus, &dc, &rtc);

    // Display und Touch ueber den Portexpander zuruecksetzen
    esp_err_t e = reg_write(exio, 0x01, 0x00);
    e |= reg_write(exio, 0x03, (uint8_t)~(EXIO_LCD_RST | EXIO_TP_RST));
    if (e != ESP_OK) ESP_LOGE(TAG, "Portexpander antwortet nicht");
    vTaskDelay(pdMS_TO_TICKS(20));
    reg_write(exio, 0x01, EXIO_LCD_RST | EXIO_TP_RST);
    vTaskDelay(pdMS_TO_TICKS(200));
    adc_init();
    if (lcd_init() != ESP_OK) { ESP_LOGE(TAG, "Display-Start fehlgeschlagen"); return false; }
    return true;
}

void board_power_off(void)
{
    if (lcd) {
        cmd(0x28, NULL, 0);
        cmd(0x10, NULL, 0);
    }
    while (board_button()) vTaskDelay(pdMS_TO_TICKS(20));
    vTaskDelay(pdMS_TO_TICKS(150));
    // Im Akkubetrieb faellt hier der Strom weg. Am USB-Kabel bleibt das Board
    // versorgt und schlaeft, bis die PWR-Taste gedrueckt wird.
    gpio_set_level(PIN_BAT_HOLD, 0);
    vTaskDelay(pdMS_TO_TICKS(300));
    rtc_gpio_pullup_en(PIN_KEY);
    rtc_gpio_pulldown_dis(PIN_KEY);
    esp_sleep_enable_ext1_wakeup(1ULL << PIN_KEY, ESP_EXT1_WAKEUP_ANY_LOW);
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);
    esp_deep_sleep_start();
}
