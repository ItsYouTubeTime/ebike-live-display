// SPDX-License-Identifier: Apache-2.0
// Zeichnet die echte Oberflaeche am PC und bedient sie mit simulierten Fingern.
#include "lvgl.h"
#include "ui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define W 450
#define H 600
static uint16_t fb[W * H], buf[W * 60];
static uint32_t now;
static int tx, ty; static bool td;
static config_t saved; static int saves, pairs, forgets, resets, offs, demo = -1;
static uint32_t tick(void) { return now; }
static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *px)
{
    uint16_t *s = (uint16_t *)px; int w = lv_area_get_width(a);
    for (int y = a->y1; y <= a->y2; y++, s += w) memcpy(&fb[y * W + a->x1], s, w * 2);
    lv_display_flush_ready(d);
}
static void rd(lv_indev_t *i, lv_indev_data_t *d) { (void)i; d->point.x = tx; d->point.y = ty; d->state = td ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED; }
static void run(int ms) { for (int i = 0; i < ms; i += 5) { now += 5; lv_timer_handler(); } }
static void shot(const char *n)
{
    char p[128]; snprintf(p, sizeof p, "out/%s.ppm", n);
    run(60); FILE *f = fopen(p, "wb"); fprintf(f, "P6 %d %d 255\n", W, H);
    for (int i = 0; i < W * H; i++) { uint16_t c = fb[i]; uint8_t r[3] = {(c >> 11) * 255 / 31, ((c >> 5) & 63) * 255 / 63, (c & 31) * 255 / 31}; fwrite(r, 1, 3, f); }
    fclose(f);
}
static void press(int x, int y, int ms) { tx = x; ty = y; td = true; run(ms); td = false; run(100); }
static void swipe(int x0, int y0, int x1, int y1) { td = true; for (int i = 0; i <= 12; i++) { tx = x0 + (x1 - x0) * i / 12; ty = y0 + (y1 - y0) * i / 12; run(12); } td = false; run(700); }
static void o_save(const config_t *c) { if (!config_valid(c)) { puts("UNGUELTIG"); exit(1); } saved = *c; saves++; }
static void o_pair(void) { pairs++; } static void o_forget(void) { forgets++; } static void o_reset(void) { resets++; } static void o_demo(bool d) { demo = d; } static void o_off(void) { offs++; }
#define CHECK(x) do { if (!(x)) { printf("FEHLER Zeile %d: %s\n", __LINE__, #x); shot("fehler"); return 1; } } while (0)
static int locales; static void o_loc(uint8_t l, uint8_t z) { (void)l; zone_apply(z); locales++; }
int main(int argc, char **argv)
{
    (void)argv; app_lang = argc > 1 ? LANG_EN : LANG_DE;
    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1); tzset();
    lv_init(); lv_tick_set_cb(tick);
    lv_display_t *d = lv_display_create(W, H);
    lv_display_set_flush_cb(d, flush);
    lv_display_set_buffers(d, buf, NULL, sizeof buf, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_indev_t *in = lv_indev_create(); lv_indev_set_type(in, LV_INDEV_TYPE_POINTER); lv_indev_set_read_cb(in, rd);
    config_t c; config_default(&c);
    ui_ops_t ops = {o_save, o_pair, o_forget, o_reset, o_demo, o_off, o_loc};
    ui_init(&c, &ops, 0); shot("00_start");
    model_t m = {.link = LINK_OK, .bonded = true, .utc = 1798207200, .disp_batt = 83};
    m.live = (ldi_data_t){.have = 0x1FFF, .speed = 2543, .cadence = 82, .power = 145, .ambient = 5400000, .soc = 76, .odo = 1234567, .light = 2};
    m.trip = (trip_t){.dist_m = 34800, .moving_ms = 5025000, .max_speed = 4712, .power_ms = 5025000ULL * 128, .cadence_ms = 4000000ULL * 78, .pedal_ms = 4000000};
    ui_update(&m); shot("01_seite1");
    swipe(400, 300, 60, 300); shot("02_seite2"); swipe(400, 300, 60, 300); shot("03_seite3"); swipe(400, 300, 60, 300); shot("04_seite4");
    swipe(400, 300, 60, 300); shot("05_einstellungen"); swipe(200, 500, 200, 130); shot("06_einstellungen2"); swipe(200, 500, 200, 100); swipe(200, 500, 200, 100); shot("07_einstellungen3");
    CHECK(saves == 0);
    for (int i = 0; i < 4; i++) swipe(60, 300, 400, 300);
    shot("08_zurueck");
    press(330, 450, 700); shot("09_feldwahl");           // Feld 3 auf Seite 1
    press(320, 100, 80); shot("10_seite_bearbeiten");
    press(68, 340, 80); shot("11_aufteilung");           // 5. Symbol: 2x2
    CHECK(saves == 1); CHECK(saved.page[0].layout == L_4);
    press(110, 100, 80); swipe(200, 560, 200, 200); run(2000); shot("12_feldliste");
    press(200, 270, 80); run(300); shot("13_neues_feld"); CHECK(saves == 2); CHECK(saved.page[0].field[2] != F_CLOCK);
    press(100, 200, 700); press(320, 100, 80); press(330, 470 - 0, 80); shot("14_verschoben");
    printf("Speichern %d, Layout Seite1 %d Seite2 %d\n", saves, saved.page[0].layout, saved.page[1].layout);
    press(380, 35, 80); run(200);
    // Extremwerte
    m.live.speed = 10250; m.live.power = 1250; m.live.soc = 100; m.live.odo = 123456789; m.live.reserve = true; m.trip.dist_m = 234500; m.live.cadence = -12; m.trip.moving_ms = 36000000;
    ui_update(&m); shot("15_extrem1"); ui_next_page(); run(600); shot("16_extrem2"); ui_next_page(); run(600); shot("17_extrem3"); ui_next_page(); run(600); shot("18_extrem4");
    press(200, 125, 80); shot("19_reset_frage"); CHECK(resets == 0); press(200, 125, 80); CHECK(resets == 1); shot("20_reset");
    // Zufallsbedienung
    srand(4); for (int i = 0; i < 1500; i++) { int x = rand() % W, y = rand() % H; if (rand() % 3 == 0) swipe(x, y, rand() % W, rand() % H); else press(x, y, rand() % 4 ? 60 : 600); if (i % 50 == 0) ui_update(&m); }
    printf("Kopplungen geloescht %d. Zufall ok: gespeichert %d, gekoppelt %d, Tour %d, aus %d, Demo %d, Seiten %d\n", forgets, saves, pairs, resets, offs, demo, saved.page_count);
    return 0;
}
