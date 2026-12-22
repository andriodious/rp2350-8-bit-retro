// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t address[6], address_type, key_size, irk[16], ltk[16], rand[8], er[16], ir[16];
    uint16_t ediv;
    uint8_t authenticated, authorized, secure;
} mouse_bond_t;

// Core 0. Staging only copies into SRAM. Call flush outside Bluetooth handlers
// when the display core can be parked. A failed write requires explicit restaging.
bool mouse_bond_init(mouse_bond_t *out);
void mouse_bond_stage(const mouse_bond_t *bond);  // NULL forgets the mouse
void mouse_bond_flush(void);
bool mouse_bond_pending(void);
bool mouse_bond_error(void);
bool mouse_bond_saved(void);
