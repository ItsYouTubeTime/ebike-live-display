// SPDX-License-Identifier: Apache-2.0
// Tourwerte, aus den Live-Daten berechnet.
#pragma once
#include "ldi.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
    uint32_t dist_m;       // Strecke
    uint32_t moving_ms;    // reine Fahrzeit
    uint32_t max_speed;    // 1/100 km/h
    uint64_t power_ms;     // Summe W * ms waehrend der Fahrt
    uint64_t cadence_ms;   // Summe U/min * ms, nur wenn getreten wird
    uint32_t pedal_ms;     // Zeit mit Trittfrequenz > 0
} trip_t;

typedef struct {
    bool odo_ok;
    uint32_t odo;          // letzter Kilometerstand in m
} trip_ctx_t;              // gilt nur fuer eine Verbindung

void trip_link_reset(trip_ctx_t *c);
bool trip_is_moving(const ldi_data_t *d);
void trip_update(trip_t *t, trip_ctx_t *c, const ldi_data_t *d, uint32_t dt_ms);
bool trip_avg_speed(const trip_t *t, uint32_t *centi_kmh);
#ifdef __cplusplus
}
#endif
