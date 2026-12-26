// SPDX-License-Identifier: Apache-2.0
// Sprache und Zeitzone / language and time zone
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { LANG_DE, LANG_EN, LANG_COUNT };
extern uint8_t app_lang;
#define T(de, en) (app_lang == LANG_EN ? (en) : (de))

typedef struct { const char *name[LANG_COUNT]; const char *posix; } zone_t;
extern const zone_t zones[];
extern const uint8_t zone_count;
void zone_apply(uint8_t index);
#ifdef __cplusplus
}
#endif
