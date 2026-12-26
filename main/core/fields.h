// SPDX-License-Identifier: Apache-2.0
// Alles, was die Oberflaeche anzeigt, und die Umwandlung in Text.
#pragma once
#include <stddef.h>
#include "config.h"
#include "lang.h"
#include "ldi.h"
#include "trip.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef enum { LINK_OFF, LINK_PAIRING, LINK_WAITING, LINK_CONNECTING, LINK_OK } link_t;

typedef struct {
    link_t link;
    bool bonded;
    bool demo;
    ldi_data_t live;
    trip_t trip;
    int64_t utc;         // 0 = Uhrzeit unbekannt
    int disp_batt;       // Prozent, -1 = unbekannt
} model_t;

const char *field_name(field_t f);
const char *field_label(field_t f);
const char *field_unit(field_t f, const model_t *m);
void field_text(field_t f, const model_t *m, char *out, size_t n);
bool time_plausible(int64_t utc);
int brightness_for_lux(uint32_t milli_lux);
int battery_percent(int millivolt);
#ifdef __cplusplus
}
#endif
