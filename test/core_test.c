// SPDX-License-Identifier: Apache-2.0
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "fields.h"
#define EQ(f, s) do { field_text(f, &m, b, sizeof b); if (strcmp(b, s)) { printf("%s: '%s' != '%s'\n", #f, b, s); return 1; } } while (0)
int main(void)
{
    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1); tzset();
    char b[24];
    model_t m = {.disp_batt = -1};
    EQ(F_SPEED, "–"); EQ(F_SOC, "–"); EQ(F_CLOCK, "–"); EQ(F_NONE, ""); EQ(F_STATE, "–");
    // speed=2543, cadence=82, power=145, soc=76, time, odo=1234567, light=2, standing=0
    uint8_t p[] = {0x08,0xEF,0x13, 0x10,82, 0x28,0x91,0x01, 0x50,76, 0x58,0xC0,0xB2,0xB7,0xD2,0x06,
                   0x60,0x87,0xAD,0x4B, 0x88,0x01,0x02, 0xC8,0x01,0x00, 0xFA,0x01,0x02,0xAA,0xBB /* unbekanntes Feld 31 */};
    assert(ldi_merge(&m.live, p, sizeof p));
    m.link = LINK_OK;
    EQ(F_SPEED, "25,4"); EQ(F_CADENCE, "82"); EQ(F_POWER, "145"); EQ(F_SOC, "76"); EQ(F_ODO, "1234"); EQ(F_LIGHT, "An"); EQ(F_STATE, "Fährt");
    // Teilnachricht: nur Tempo 0 geaendert, Rest bleibt
    uint8_t q[] = {0x08, 0x00};
    assert(ldi_merge(&m.live, q, 2)); EQ(F_SPEED, "0,0"); EQ(F_SOC, "76"); EQ(F_STATE, "Steht");
    // negative Trittfrequenz (int32 als 10-Byte-Varint)
    uint8_t neg[] = {0x10,0xFB,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0x01};
    assert(ldi_merge(&m.live, neg, sizeof neg)); EQ(F_CADENCE, "-5");
    // beschaedigt: nichts uebernehmen
    ldi_data_t before = m.live;
    for (size_t n = 1; n < sizeof p; n++) { ldi_data_t d = before; if (!ldi_merge(&d, p, n)) assert(!memcmp(&d, &before, sizeof d)); }
    for (int i = 0; i < 300000; i++) { uint8_t r[64]; int n = rand() % 64; for (int k = 0; k < n; k++) r[k] = rand(); ldi_data_t d = before; ldi_merge(&d, r, n); }
    // Beliebige Funkdaten duerfen die Anzeige nie aus dem Tritt bringen
    for (int i = 0; i < 300000; i++) {
        model_t x = {.link = rand() % 5, .disp_batt = rand() % 102 - 1};
        uint32_t w[10]; for (int k = 0; k < 10; k++) w[k] = (uint32_t)rand() << 16 ^ (uint32_t)rand();
        x.live = (ldi_data_t){.have = w[0], .speed = w[1], .cadence = (int32_t)w[2], .power = w[3], .ambient = w[4], .soc = w[5] % 101, .odo = w[6], .light = w[7],
                              .locked = w[8] & 1, .charger = w[8] & 2, .reserve = w[8] & 4, .diag = w[8] & 8, .standing = w[8] & 16};
        x.utc = (int64_t)((uint64_t)w[9] << 32 | w[0]);
        trip_ctx_t c = {0}; for (int k = 0; k < 3; k++) trip_update(&x.trip, &c, &x.live, rand() % 1000);
        for (int f = 0; f < F_COUNT; f++) { char o[24]; field_text(f, &x, o, sizeof o); assert(strlen(o) < sizeof o); }
        int lx = brightness_for_lux(x.live.ambient); assert(lx >= 12 && lx <= 100);
    }
    m.utc = INT64_MAX; EQ(F_CLOCK, "–"); m.utc = -1; EQ(F_DATE, "–");
    // Uhrzeit Sommer/Winter
    m.utc = 1782000000; EQ(F_CLOCK, "02:00"); EQ(F_DATE, "21.06.");
    m.utc = 1798207200; EQ(F_CLOCK, "15:00"); EQ(F_DATE, "25.12.");
    // Tour: 20 min mit 25 km/h
    trip_ctx_t c = {0}; ldi_data_t d = {.have = LDI_SPEED | LDI_ODO | LDI_POWER | LDI_CADENCE, .speed = 2500, .odo = 500000, .power = 120, .cadence = 80};
    double odo = 500000;
    for (int i = 0; i < 20 * 60 * 5; i++) { trip_update(&m.trip, &c, &d, 200); odo += 25000.0 / 3600 / 5; d.odo = odo; }
    d.speed = 0; trip_update(&m.trip, &c, &d, 600000);           // Pause zaehlt nicht
    EQ(F_TRIP_DIST, "8,3"); EQ(F_TRIP_TIME, "20:00"); EQ(F_AVG_SPEED, "25,0"); EQ(F_MAX_SPEED, "25,0"); EQ(F_AVG_POWER, "120"); EQ(F_AVG_CADENCE, "80");
    uint32_t dist = m.trip.dist_m;
    d.odo = 9000000; trip_update(&m.trip, &c, &d, 200); assert(m.trip.dist_m == dist);   // anderes Rad
    trip_link_reset(&c); d.odo += 500; trip_update(&m.trip, &c, &d, 200); assert(m.trip.dist_m == dist);
    m.trip.moving_ms = 3900000; EQ(F_TRIP_TIME, "1:05");
    // Konfiguration
    config_t k; config_default(&k); assert(config_valid(&k));
    for (int i = 0; i < 4; i++) assert(config_add_page(&k, k.page_count - 1));
    assert(!config_add_page(&k, 0) && config_valid(&k));
    assert(config_move_page(&k, 0, 1) && !config_move_page(&k, 0, -1));
    for (int i = 0; i < 7; i++) assert(config_delete_page(&k, 0));
    assert(!config_delete_page(&k, 0) && config_valid(&k));
    k.page[0].field[0] = 99; assert(!config_valid(&k));
    assert(brightness_for_lux(0) == 12 && brightness_for_lux(99999999) == 100 && brightness_for_lux(550000) == 55);
    assert(battery_percent(100) == -1 && battery_percent(3200) == 0 && battery_percent(3800) == 50 && battery_percent(4200) == 100);
    // Englisch und Zeitzonen
    app_lang = LANG_EN; model_t g = {.link = LINK_OK, .disp_batt = 50, .utc = 1798207200};
    g.live = (ldi_data_t){.have = 0x1FFF, .speed = 2543, .light = 1};
    #define EN(f, s) do { field_text(f, &g, b, sizeof b); if (strcmp(b, s)) { printf("%s: '%s' != '%s'\n", #f, b, s); return 1; } } while (0)
    zone_apply(0); EN(F_SPEED, "25.4"); EN(F_LIGHT, "Off"); EN(F_DATE, "25 Dec"); EN(F_CLOCK, "15:00");
    zone_apply(1); EN(F_CLOCK, "14:00"); zone_apply(3); EN(F_CLOCK, "09:00"); zone_apply(6); EN(F_CLOCK, "06:00");
    zone_apply(8); EN(F_CLOCK, "03:00"); zone_apply(200); EN(F_CLOCK, "15:00");
    g.utc = 1782000000; zone_apply(1); EN(F_CLOCK, "01:00"); zone_apply(2); EN(F_CLOCK, "03:00"); zone_apply(7); EN(F_CLOCK, "10:00");
    for (int f = 0; f < F_COUNT; f++) for (app_lang = 0; app_lang < LANG_COUNT; app_lang++) assert(field_name(f) && field_label(f) && field_unit(f, &g));
    puts("Kern: alle Tests bestanden");
    return 0;
}
