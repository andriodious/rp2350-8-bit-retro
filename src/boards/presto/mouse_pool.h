// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "board.h"
// 8-bit targets only. No DMA, audio buffers or per-frame queues here.
// The BBC display leaves a gap here. RGB565 targets extend their reservation.
enum { MOUSE_HID_SIZE=3072, MOUSE_SCAN_SIZE=2048, MOUSE_MAP_SIZE=4096, MOUSE_REPLY_SIZE=8192 };
_Static_assert(MOUSE_HID_SIZE+MOUSE_SCAN_SIZE+MOUSE_MAP_SIZE+MOUSE_REPLY_SIZE<=BOARD_MOUSE_BYTES,
               "mouse pool overflow");
static inline uint8_t *mouse_pool(void) {
    return board_psram()+board_psram_size()-60u*1024u-BOARD_MOUSE_BYTES;
}
