// SPDX-License-Identifier: GPL-3.0-only
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "board_config.h"
#include "mem.h"
#include "controller_store.h"
#include "mouse_bond_store.h"

enum { BASE = 0xf00000, SECTOR = FLASH_SECTOR_SIZE, SIZE = 104 };
static const struct { unsigned off, size; } regions[MEM_FLASH_REGIONS] = BOARD_FLASH_LAYOUT;
static _Alignas(4) uint8_t flash[4][SECTOR], image[4][SECTOR];
static unsigned mode, writes, cut_at, cut_len;
static bool corrupt;
bool mem_flash_region(int r, uint32_t *off, uint32_t *size) {
    assert(r >= MEM_FLASH_CONTROLLER_A && r <= MEM_FLASH_BLE_B);
    *off = regions[r].off;
    *size = regions[r].size;
    if (r == MEM_FLASH_BLE_B) {
        if (mode == 1) return false;
        if (mode == 2) *off -= SECTOR;
        if (mode == 3) ++*off;
        if (mode == 4) --*size;
    }
    return true;
}
const uint8_t *mem_flash_ptr(uint32_t off) {
    assert(off >= BASE && off < BASE + sizeof flash && !(off % SECTOR));
    return flash[(off-BASE)/SECTOR];
}
bool mem_flash_write_sector(uint32_t off, const void *data, uint32_t len) {
    uint8_t *p = (uint8_t *)mem_flash_ptr(off);
    if (off >= BASE + 2 * SECTOR) assert(len == SIZE && len <= FLASH_PAGE_SIZE);
    else assert(len == 820);
    assert(!((uintptr_t)data % 4));
    memset(p, 0xff, SECTOR);
    if (++writes == cut_at) {
        assert(cut_len <= len);
        memcpy(p, data, cut_len);
        return false;
    }
    memcpy(p, data, len);
    if (corrupt) p[17] ^= 1;
    return true;
}
static void reboot(const mouse_bond_t *expected) {
    mouse_bond_t out, empty = {0};
    memset(&out, 0x55, sizeof out);
    assert(mouse_bond_init(&out) == !!expected);
    assert(mouse_bond_saved() == !!expected && !mouse_bond_pending());
    assert(!memcmp(&out, expected ? expected : &empty, sizeof out));
}
static void save(const mouse_bond_t *p) {
    unsigned old = writes;
    mouse_bond_stage(p);
    assert(!mouse_bond_saved() && mouse_bond_pending() && old == writes);
    mouse_bond_flush();
    assert(!mouse_bond_pending() && !mouse_bond_error() && mouse_bond_saved() == !!p);
}
static void fail(const mouse_bond_t *p, unsigned nth, unsigned bytes) {
    cut_at = writes + nth;
    cut_len = bytes;
    mouse_bond_stage(p);
    mouse_bond_flush();
    assert(writes == cut_at && !mouse_bond_saved() && !mouse_bond_pending() && mouse_bond_error());
    mouse_bond_flush();
    assert(writes == cut_at);
    cut_at = 0;
}
static void seq_max(uint8_t *bank) {
    memset(bank + 4, 0xff, 4);
    uint32_t crc = ~0u;
    for (unsigned i=0; i<SIZE-8; ++i) {
        crc ^= bank[i];
        for (unsigned b=0; b<8; ++b) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1)));
    }
    crc = ~crc;
    memcpy(bank + SIZE-8, &crc, 4);
}
int main(void) {
    mouse_bond_t a = {.address={1,2,3,4,5,6}, .address_type=1, .key_size=16,
                      .ltk={2}, .er={3}, .ir={4}, .ediv=0xaabb, .rand={7}};
    mouse_bond_t b = a;
    b.address[1] = 4; b.address_type = 0; b.secure = 1; b.irk[4] = 8;
    assert(regions[MEM_FLASH_BLE_A].off == 0xf02000 && regions[MEM_FLASH_BLE_B].off == 0xf03000);
    assert(regions[MEM_FLASH_SAVE_HEAD].off == 0xfcb000 && regions[MEM_FLASH_WIFI].off == 0xfff000);
    memset(flash, 0xff, sizeof flash);
    for (mode=1; mode<=4; ++mode) {
        reboot(NULL); mouse_bond_stage(&a); mouse_bond_flush();
        assert(mouse_bond_error() && !writes);
        mouse_bond_stage(NULL); assert(!mouse_bond_error() && !mouse_bond_pending());
    }
    mode = 0; reboot(NULL);
    for (unsigned i=0; i<2; ++i) {
        uint8_t *foreign = flash[2+i];
        memcpy(foreign, "BLE2", 4);
        memcpy(image, flash, sizeof image);
        reboot(NULL); mouse_bond_stage(&b); mouse_bond_flush(); mouse_bond_stage(NULL); mouse_bond_flush();
        assert(!writes && !memcmp(image, flash, sizeof image));
        memset(foreign, 0xff, SECTOR);
    }
    reboot(NULL);
    mouse_bond_stage(&a); mouse_bond_stage(NULL); mouse_bond_flush();
    assert(!writes && !mouse_bond_saved() && !mouse_bond_error());
    for (int i=0; i<9; ++i) {
        mouse_bond_t bad = a;
        switch(i) {
            case 0: bad.address_type = 2; break;
            case 1: bad.key_size = 15; break;
            case 2: bad.authenticated = 2; break;
            case 3: bad.authorized = 2; break;
            case 4: bad.secure = 2; break;
            case 5: memset(bad.address, 0, 6); break;
            case 6: bad.er[0] = 0; break;
            case 7: bad.ir[0] = 0; break;
            case 8: bad.ltk[0] = 0; break;
        }
        mouse_bond_stage(&bad); mouse_bond_flush();
        assert(mouse_bond_error() && !writes);
    }
    // Even a false-negative write acknowledgement cannot revive a forgotten session.
    fail(&a, 1, SIZE);
    save(NULL); reboot(NULL);
    memset(flash, 0xff, sizeof flash);
    reboot(NULL); save(&a); reboot(&a);
    unsigned old = writes;
    mouse_bond_t padded = a;
    ((uint8_t *)&padded)[sizeof padded - 1] = 0xcd;
    mouse_bond_stage(&padded); mouse_bond_flush();
    assert(writes == old && mouse_bond_saved());
    controller_store_init();
    for (unsigned i=0; i<4; ++i) {
        uint8_t prefs[5] = {1, i+1, 1, 44, 0};
        controller_store_set_preferences(i, prefs);
        keyboard_store_set_bond(a.address, a.irk, 5);
        controller_store_set_bond(b.address, b.irk, 4);
        assert(controller_store_flush()); reboot(&a);
    }
    memcpy(image, flash, sizeof image);
    for (unsigned i=0; i<SIZE; ++i) {
        memcpy(flash, image, sizeof image); reboot(&a);
        fail(&b, 1, i); reboot(&a);
        assert(!memcmp(image, flash, SECTOR*2));
        memcpy(flash, image, sizeof image); reboot(&a);
        fail(NULL, 1, i); reboot(&a);
        memcpy(flash, image, sizeof image); reboot(&a);
        fail(NULL, 2, i); reboot(NULL);
    }
    memcpy(flash, image, sizeof image); reboot(&a);
    corrupt = true;
    mouse_bond_stage(&b); mouse_bond_flush();
    assert(mouse_bond_error() && !mouse_bond_saved());
    corrupt = false; reboot(&a);
    seq_max(flash[2]); reboot(&a);
    save(&b); reboot(&b);
    flash[3][40] ^= 1; reboot(&a);
    flash[3][40] ^= 1; reboot(&b);
    save(NULL); reboot(NULL);
    old = writes; mouse_bond_stage(NULL); mouse_bond_flush();
    assert(!mouse_bond_error() && old == writes);
    for (unsigned i=2; i<4; ++i) {
        flash[i][36] ^= 1; reboot(NULL); flash[i][36] ^= 1;
    }
    assert(!memcmp(image, flash, 2*SECTOR));
    printf("BLE storage passed %u cut writes, layout, validation, old settings, dedup, readback, wrap and Forget.\n", SIZE*3);
}
