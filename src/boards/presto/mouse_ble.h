// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "btstack.h"

// Restore one validated mouse, independent of the three Classic link keys.
// Error 253 means the saved peer rejected its keys and must be paired again.
#define MOUSE_BOND_LOST 253u
bool mouse_host_restore_ble(const bd_addr_t address, uint8_t type);
void mouse_ble_init(void);
bool mouse_ble_busy(void);
bool mouse_ble_active(void);
int mouse_ble_connect(const bd_addr_t address, uint8_t type, bool probe);
void mouse_ble_disconnect(void);
void mouse_ble_forget(void);
void mouse_ble_frame(void);

// Implemented by mouse_host.c. Input starts with the Report Reference ID
// (zero for an unnumbered report), followed by the characteristic value.
void mouse_ble_link(bool connected, unsigned error);
bool mouse_ble_layout(const uint8_t *descriptor, unsigned len);
void mouse_ble_input(const uint8_t *data, unsigned len);
