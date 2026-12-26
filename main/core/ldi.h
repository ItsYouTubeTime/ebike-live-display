// SPDX-License-Identifier: Apache-2.0
// Bosch Live Data Interface V1.0: Protobuf-Dekoder und gemerkter Zustand.
// Ohne ESP-Abhaengigkeiten, damit er am PC testbar ist.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

enum {
    LDI_SPEED = 1 << 0, LDI_CADENCE = 1 << 1, LDI_POWER = 1 << 2, LDI_AMBIENT = 1 << 3,
    LDI_SOC = 1 << 4, LDI_TIME = 1 << 5, LDI_ODO = 1 << 6, LDI_LIGHT = 1 << 7,
    LDI_LOCKED = 1 << 8, LDI_CHARGER = 1 << 9, LDI_RESERVE = 1 << 10, LDI_DIAG = 1 << 11,
    LDI_STANDING = 1 << 12,
};

typedef struct {
    uint32_t have;       // Bitmaske LDI_*: welche Werte bekannt sind
    uint32_t speed;      // 1/100 km/h
    int32_t cadence;     // U/min
    uint32_t power;      // W (Fahrer)
    uint32_t ambient;    // 1/1000 lx
    uint32_t soc;        // %
    int64_t time;        // UTC, Sekunden seit 1970
    uint32_t odo;        // m
    uint32_t light;      // 0 ungueltig, 1 aus, 2 an
    bool locked, charger, reserve, diag, standing;
} ldi_data_t;

// Uebernimmt nur Felder, die in der Nachricht stehen. Unbekannte Felder werden
// uebersprungen. Bei einer beschaedigten Nachricht bleibt *d unveraendert.
bool ldi_merge(ldi_data_t *d, const uint8_t *buf, size_t len);
#ifdef __cplusplus
}
#endif
