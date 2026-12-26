// SPDX-License-Identifier: Apache-2.0
#include "trip.h"

void trip_link_reset(trip_ctx_t *c) { c->odo_ok = false; }

bool trip_is_moving(const ldi_data_t *d)
{
    if (d->have & LDI_SPEED) return d->speed > 0;
    return (d->have & LDI_STANDING) && !d->standing;
}

void trip_update(trip_t *t, trip_ctx_t *c, const ldi_data_t *d, uint32_t dt_ms)
{
    if (d->have & LDI_ODO) {
        // Nur plausible Schritte zaehlen; ein Sprung bedeutet anderes Rad.
        if (c->odo_ok && d->odo > c->odo && d->odo - c->odo <= 1000) t->dist_m += d->odo - c->odo;
        c->odo = d->odo;
        c->odo_ok = true;
    }
    if (!trip_is_moving(d)) return;
    t->moving_ms += dt_ms;
    if ((d->have & LDI_SPEED) && d->speed > t->max_speed) t->max_speed = d->speed;
    if (d->have & LDI_POWER) t->power_ms += (uint64_t)d->power * dt_ms;
    if ((d->have & LDI_CADENCE) && d->cadence > 0) {
        t->cadence_ms += (uint64_t)d->cadence * dt_ms;
        t->pedal_ms += dt_ms;
    }
}

bool trip_avg_speed(const trip_t *t, uint32_t *centi)
{
    if (t->moving_ms < 10000) return false;
    *centi = (uint32_t)((uint64_t)t->dist_m * 360000ULL / t->moving_ms);
    return true;
}
