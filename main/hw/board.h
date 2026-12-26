// SPDX-License-Identifier: Apache-2.0
// Waveshare ESP32-S3-Touch-AMOLED-2.41, Platine V2 (Rev2.0)
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "lvgl.h"

void board_hold_power(void);              // ganz am Anfang aufrufen
bool board_init(void);                    // I2C, Portexpander, Display, Touch
lv_display_t *board_lvgl_init(void);
void board_brightness(int percent);
void board_flip(bool on);
bool board_button(void);                  // PWR-Taste gedrueckt?
int board_battery_mv(void);               // <0: Messung fehlgeschlagen
bool board_rtc_read(int64_t *utc);
void board_rtc_write(int64_t utc);
uint32_t board_last_touch_ms(void);
void board_power_off(void) __attribute__((noreturn));
