// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "fields.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
    void (*save)(const config_t *c);   // speichern und anwenden
    void (*start_pairing)(void);
    void (*forget_bikes)(void);
    void (*reset_trip)(void);
    void (*set_demo)(bool on);
    void (*power_off)(void);
    void (*set_locale)(uint8_t lang, uint8_t zone);
} ui_ops_t;

// Alle Funktionen nur aus dem LVGL-Task aufrufen.
void ui_init(const config_t *cfg, const ui_ops_t *ops, uint8_t zone_index);
void ui_update(const model_t *m);
void ui_next_page(void);
void ui_message(const char *text);
#ifdef __cplusplus
}
#endif
