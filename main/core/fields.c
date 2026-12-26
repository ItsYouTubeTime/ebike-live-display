// SPDX-License-Identifier: Apache-2.0
#include "fields.h"
#include <stdio.h>
#include <time.h>

static const struct { const char *name[LANG_COUNT], *label[LANG_COUNT], *unit[LANG_COUNT]; } info[F_COUNT] = {
    [F_NONE] = {{"Leer", "Empty"}, {"+", "+"}, {"", ""}},
    [F_SPEED] = {{"Geschwindigkeit", "Speed"}, {"Tempo", "Speed"}, {"km/h", "km/h"}},
    [F_SOC] = {{"Rad-Akku", "Bike battery"}, {"Akku", "Battery"}, {"%", "%"}},
    [F_CLOCK] = {{"Uhrzeit", "Time of day"}, {"Uhrzeit", "Time"}, {"", ""}},
    [F_POWER] = {{"Fahrerleistung", "Rider power"}, {"Leistung", "Power"}, {"W", "W"}},
    [F_CADENCE] = {{"Trittfrequenz", "Cadence"}, {"Trittfrequenz", "Cadence"}, {"U/min", "rpm"}},
    [F_TRIP_DIST] = {{"Tour: Strecke", "Trip: distance"}, {"Strecke", "Distance"}, {"km", "km"}},
    [F_TRIP_TIME] = {{"Tour: Fahrzeit", "Trip: riding time"}, {"Fahrzeit", "Ride time"}, {"", ""}},
    [F_AVG_SPEED] = {{"Tour: Ø Tempo", "Trip: avg speed"}, {"Ø Tempo", "Avg speed"}, {"km/h", "km/h"}},
    [F_MAX_SPEED] = {{"Tour: max. Tempo", "Trip: max speed"}, {"Max. Tempo", "Max speed"}, {"km/h", "km/h"}},
    [F_AVG_POWER] = {{"Tour: Ø Leistung", "Trip: avg power"}, {"Ø Leistung", "Avg power"}, {"W", "W"}},
    [F_AVG_CADENCE] = {{"Tour: Ø Trittfrequenz", "Trip: avg cadence"}, {"Ø Tritt", "Avg cad."}, {"U/min", "rpm"}},
    [F_ODO] = {{"Kilometerstand", "Odometer"}, {"Gesamt", "Total"}, {"km", "km"}},
    [F_LIGHT] = {{"Licht", "Lights"}, {"Licht", "Lights"}, {"", ""}},
    [F_AMBIENT] = {{"Umgebungshelligkeit", "Ambient light"}, {"Helligkeit", "Ambient"}, {"lx", "lx"}},
    [F_DATE] = {{"Datum", "Date"}, {"Datum", "Date"}, {"", ""}},
    [F_DISP_BATT] = {{"Display-Akku", "Display battery"}, {"Display-Akku", "Display"}, {"%", "%"}},
    [F_STATE] = {{"Radstatus", "Bike status"}, {"Status", "Status"}, {"", ""}},
};

const char *field_name(field_t f) { return info[f].name[app_lang]; }
const char *field_label(field_t f) { return info[f].label[app_lang]; }

const char *field_unit(field_t f, const model_t *m)
{
    if (f == F_TRIP_TIME) return m->trip.moving_ms < 3600000 ? "min" : "h";
    return info[f].unit[app_lang];
}

static void tenth(char *o, size_t n, uint32_t centi)
{
    uint32_t t = centi / 10 + (centi % 10 >= 5);
    snprintf(o, n, "%u%s%u", (unsigned)(t / 10), T(",", "."), (unsigned)(t % 10));
}

void field_text(field_t f, const model_t *m, char *o, size_t n)
{
    const ldi_data_t *d = &m->live;
    const trip_t *t = &m->trip;
    uint32_t v;
    struct tm tm;
    time_t now = (time_t)m->utc;
    snprintf(o, n, f == F_NONE ? "" : "–");
    switch (f) {
    case F_SPEED: if (d->have & LDI_SPEED) tenth(o, n, d->speed); break;
    case F_SOC: if (d->have & LDI_SOC) snprintf(o, n, "%u", (unsigned)d->soc); break;
    case F_CLOCK: if (time_plausible(m->utc)) { localtime_r(&now, &tm); strftime(o, n, "%H:%M", &tm); } break;
    case F_DATE: if (time_plausible(m->utc)) { localtime_r(&now, &tm); strftime(o, n, T("%d.%m.", "%d %b"), &tm); } break;
    case F_POWER: if (d->have & LDI_POWER) snprintf(o, n, "%u", (unsigned)d->power); break;
    case F_CADENCE: if (d->have & LDI_CADENCE) snprintf(o, n, "%d", (int)d->cadence); break;
    case F_TRIP_DIST:
        if (t->dist_m < 100000) tenth(o, n, t->dist_m / 10);
        else snprintf(o, n, "%u", (unsigned)(t->dist_m / 1000));
        break;
    case F_TRIP_TIME: {
        unsigned s = t->moving_ms / 1000;
        if (s < 3600) snprintf(o, n, "%u:%02u", s / 60, s % 60);
        else snprintf(o, n, "%u:%02u", s / 3600, s / 60 % 60);
        break;
    }
    case F_AVG_SPEED: if (trip_avg_speed(t, &v)) tenth(o, n, v); break;
    case F_MAX_SPEED: if (t->moving_ms) tenth(o, n, t->max_speed); break;
    case F_AVG_POWER: if (t->moving_ms >= 10000) snprintf(o, n, "%u", (unsigned)(t->power_ms / t->moving_ms)); break;
    case F_AVG_CADENCE: if (t->pedal_ms >= 10000) snprintf(o, n, "%u", (unsigned)(t->cadence_ms / t->pedal_ms)); break;
    case F_ODO: if (d->have & LDI_ODO) snprintf(o, n, "%u", (unsigned)(d->odo / 1000)); break;
    case F_LIGHT: if ((d->have & LDI_LIGHT) && d->light) snprintf(o, n, "%s", d->light == 2 ? T("An", "On") : T("Aus", "Off")); break;
    case F_AMBIENT: if (d->have & LDI_AMBIENT) snprintf(o, n, "%u", (unsigned)(d->ambient / 1000)); break;
    case F_DISP_BATT: if (m->disp_batt >= 0) snprintf(o, n, "%d", m->disp_batt); break;
    case F_STATE:
        if (m->link != LINK_OK && !m->demo) break;
        snprintf(o, n, "%s", d->locked ? T("Gesperrt", "Locked") : d->charger ? T("Lädt", "Charging") : d->diag ? T("Diagnose", "Service")
                 : d->reserve ? "Reserve" : trip_is_moving(d) ? T("Fährt", "Riding") : T("Steht", "Stopped"));
        break;
    default: break;
    }
}

bool time_plausible(int64_t t) { return t > 1767225600 && t < 3786912000; }   // 2026 bis 2089

int brightness_for_lux(uint32_t mlx)
{
    // Stuetzstellen in lx -> %, dazwischen linear
    static const struct { uint32_t lx; int pct; } k[] = {{0, 12}, {10, 20}, {100, 40}, {1000, 70}, {5000, 100}};
    uint32_t lx = mlx / 1000;
    for (int i = 1; i < 5; i++)
        if (lx < k[i].lx)
            return k[i-1].pct + (int)((lx - k[i-1].lx) * (uint32_t)(k[i].pct - k[i-1].pct) / (k[i].lx - k[i-1].lx));
    return 100;
}

int battery_percent(int mv)
{
    static const struct { int mv, pct; } k[] = {{3300, 0}, {3600, 10}, {3700, 25}, {3800, 50}, {3950, 75}, {4150, 100}};
    if (mv < 2500) return -1;   // kein Akku angeschlossen
    if (mv <= k[0].mv) return 0;
    for (int i = 1; i < 6; i++)
        if (mv < k[i].mv) return k[i-1].pct + (mv - k[i-1].mv) * (k[i].pct - k[i-1].pct) / (k[i].mv - k[i-1].mv);
    return 100;
}
