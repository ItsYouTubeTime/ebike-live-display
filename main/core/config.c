// SPDX-License-Identifier: Apache-2.0
#include "config.h"
#include <string.h>

#define CONFIG_VERSION 1

int layout_slots(uint8_t l)
{
    static const uint8_t n[L_COUNT] = {1, 2, 3, 5, 4, 6, 3};
    return l < L_COUNT ? n[l] : 0;
}

void config_default(config_t *c)
{
    memset(c, 0, sizeof *c);
    c->version = CONFIG_VERSION;
    c->page_count = 4;
    c->page[0] = (page_t){L_1_2, {F_SPEED, F_SOC, F_CLOCK}};
    c->page[1] = (page_t){L_2, {F_POWER, F_CADENCE}};
    c->page[2] = (page_t){L_1_4, {F_TRIP_DIST, F_TRIP_TIME, F_AVG_SPEED, F_MAX_SPEED, F_AVG_POWER}};
    c->page[3] = (page_t){L_6, {F_ODO, F_LIGHT, F_STATE, F_AMBIENT, F_DATE, F_DISP_BATT}};
    c->auto_brightness = 1;
    c->brightness = 80;
    c->auto_off_min = 10;
}

bool config_valid(const config_t *c)
{
    if (c->version != CONFIG_VERSION || c->page_count < 1 || c->page_count > MAX_PAGES) return false;
    if (c->brightness < 5 || c->brightness > 100 || c->auto_off_min > 120) return false;
    for (int i = 0; i < c->page_count; i++) {
        if (c->page[i].layout >= L_COUNT) return false;
        for (int s = 0; s < MAX_SLOTS; s++) if (c->page[i].field[s] >= F_COUNT) return false;
    }
    return true;
}

bool config_add_page(config_t *c, int after)
{
    if (c->page_count >= MAX_PAGES || after < -1 || after >= c->page_count) return false;
    memmove(&c->page[after + 2], &c->page[after + 1], (c->page_count - after - 1) * sizeof(page_t));
    c->page[after + 1] = (page_t){L_2, {F_SPEED, F_SOC}};
    c->page_count++;
    return true;
}

bool config_delete_page(config_t *c, int p)
{
    if (c->page_count <= 1 || p < 0 || p >= c->page_count) return false;
    memmove(&c->page[p], &c->page[p + 1], (c->page_count - p - 1) * sizeof(page_t));
    c->page_count--;
    return true;
}

bool config_move_page(config_t *c, int p, int dir)
{
    int q = p + dir;
    if (p < 0 || q < 0 || p >= c->page_count || q >= c->page_count) return false;
    page_t t = c->page[p]; c->page[p] = c->page[q]; c->page[q] = t;
    return true;
}
