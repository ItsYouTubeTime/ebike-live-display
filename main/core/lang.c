// SPDX-License-Identifier: Apache-2.0
#include "lang.h"
#include <stdlib.h>
#include <time.h>

uint8_t app_lang;

// Reihenfolge nie aendern, nur anhaengen: die Nummern werden gespeichert.
const zone_t zones[] = {
    {{"Mitteleuropa", "Central Europe"}, "CET-1CEST,M3.5.0,M10.5.0/3"},
    {{"London, Dublin", "London, Dublin"}, "GMT0BST,M3.5.0/1,M10.5.0"},
    {{"Osteuropa", "Eastern Europe"}, "EET-2EEST,M3.5.0/3,M10.5.0/4"},
    {{"USA Ost", "US Eastern"}, "EST5EDT,M3.2.0,M11.1.0"},
    {{"USA Mitte", "US Central"}, "CST6CDT,M3.2.0,M11.1.0"},
    {{"USA Gebirge", "US Mountain"}, "MST7MDT,M3.2.0,M11.1.0"},
    {{"USA Pazifik", "US Pacific"}, "PST8PDT,M3.2.0,M11.1.0"},
    {{"Sydney", "Sydney"}, "AEST-10AEDT,M10.1.0,M4.1.0/3"},
    {{"Neuseeland", "New Zealand"}, "NZST-12NZDT,M9.5.0,M4.1.0/3"},
    {{"UTC", "UTC"}, "UTC0"},
};
const uint8_t zone_count = sizeof zones / sizeof zones[0];

void zone_apply(uint8_t i)
{
    setenv("TZ", zones[i < zone_count ? i : 0].posix, 1);
    tzset();
}
