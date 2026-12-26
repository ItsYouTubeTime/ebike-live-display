// SPDX-License-Identifier: Apache-2.0
// Verbindung zum Bosch Live Data Interface.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "fields.h"

typedef void (*ble_data_cb)(const uint8_t *data, size_t len);
bool ble_start(ble_data_cb cb);
void ble_pairing(void);          // Koppelmodus fuer 5 Minuten
void ble_forget(void);           // alle Kopplungen loeschen
link_t ble_link(void);
bool ble_bonded(void);
uint32_t ble_connection_id(void); // aendert sich mit jeder neuen Verbindung
void ble_poll(void);             // regelmaessig aufrufen
