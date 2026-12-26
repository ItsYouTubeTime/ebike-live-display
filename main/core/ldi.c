// SPDX-License-Identifier: Apache-2.0
#include "ldi.h"

static bool varint(const uint8_t **p, const uint8_t *end, uint64_t *out)
{
    uint64_t v = 0;
    for (int shift = 0; shift < 70; shift += 7) {
        if (*p >= end) return false;
        uint8_t b = *(*p)++;
        if (shift < 64) v |= (uint64_t)(b & 0x7f) << shift;
        if (!(b & 0x80)) { *out = v; return true; }
    }
    return false;
}

bool ldi_merge(ldi_data_t *dst, const uint8_t *p, size_t len)
{
    const uint8_t *end = p + len;
    ldi_data_t d = *dst;
    while (p < end) {
        uint64_t tag, v = 0;
        if (!varint(&p, end, &tag) || (tag >> 3) == 0) return false;
        switch (tag & 7) {
        case 0: if (!varint(&p, end, &v)) return false; break;
        case 1: if (end - p < 8) return false; p += 8; continue;
        case 2: if (!varint(&p, end, &v) || v > (uint64_t)(end - p)) return false; p += v; continue;
        case 5: if (end - p < 4) return false; p += 4; continue;
        default: return false;
        }
        switch (tag >> 3) {
        case 1: d.speed = (uint32_t)v; d.have |= LDI_SPEED; break;
        case 2: d.cadence = (int32_t)v; d.have |= LDI_CADENCE; break;
        case 5: d.power = (uint32_t)v; d.have |= LDI_POWER; break;
        case 9: d.ambient = (uint32_t)v; d.have |= LDI_AMBIENT; break;
        case 10: d.soc = (uint32_t)(v > 100 ? 100 : v); d.have |= LDI_SOC; break;
        case 11: d.time = (int64_t)v; d.have |= LDI_TIME; break;
        case 12: d.odo = (uint32_t)v; d.have |= LDI_ODO; break;
        case 17: d.light = (uint32_t)v; d.have |= LDI_LIGHT; break;
        case 21: d.locked = v != 0; d.have |= LDI_LOCKED; break;
        case 22: d.charger = v != 0; d.have |= LDI_CHARGER; break;
        case 23: d.reserve = v != 0; d.have |= LDI_RESERVE; break;
        case 24: d.diag = v != 0; d.have |= LDI_DIAG; break;
        case 25: d.standing = v != 0; d.have |= LDI_STANDING; break;
        default: break;
        }
    }
    *dst = d;
    return true;
}
