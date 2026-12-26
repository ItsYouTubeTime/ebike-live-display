// SPDX-License-Identifier: Apache-2.0
// Seitenaufbau und Einstellungen.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define MAX_PAGES 8
#define MAX_SLOTS 6

// Reihenfolge nie aendern, nur anhaengen: die Nummern werden gespeichert.
typedef enum {
    F_NONE, F_SPEED, F_SOC, F_CLOCK, F_POWER, F_CADENCE, F_TRIP_DIST, F_TRIP_TIME,
    F_AVG_SPEED, F_MAX_SPEED, F_AVG_POWER, F_AVG_CADENCE, F_ODO, F_LIGHT, F_AMBIENT,
    F_DATE, F_DISP_BATT, F_STATE, F_COUNT
} field_t;

typedef enum { L_1, L_2, L_1_2, L_1_4, L_4, L_6, L_3, L_COUNT } layout_t;

typedef struct { uint8_t layout; uint8_t field[MAX_SLOTS]; } page_t;

typedef struct {
    uint8_t version;
    uint8_t page_count;
    page_t page[MAX_PAGES];
    uint8_t auto_brightness;
    uint8_t brightness;    // 5..100 %
    uint8_t flip;          // Bild um 180 Grad drehen
    uint8_t auto_off_min;  // 0 = nie
} config_t;

void config_default(config_t *c);
bool config_valid(const config_t *c);
int layout_slots(uint8_t layout);
bool config_add_page(config_t *c, int after);
bool config_delete_page(config_t *c, int page);
bool config_move_page(config_t *c, int page, int dir);
#ifdef __cplusplus
}
#endif
