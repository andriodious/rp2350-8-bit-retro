// SPDX-License-Identifier: GPL-3.0-only
// The two banks belong exclusively to the BLE mouse. The existing controller
// store and every earlier firmware slot retain their original flash layout.
#include "mouse_bond_store.h"
#include "mem.h"
#include <stddef.h>
#include <string.h>

enum { SECTOR = 4096, FORMAT = 0x31454c42u /* BLE1 */,
       BODY = offsetof(mouse_bond_t, secure) + 1 };
struct record {
    uint32_t format, sequence;
    uint8_t active, reserved;
    mouse_bond_t bond;
    uint32_t crc, seal;
};
_Static_assert(BODY == 85 && offsetof(struct record, crc) == 96 &&
               sizeof(struct record) == 104, "Keep BLE1 layout within one flash page");

static struct record staged;
static uint32_t offsets[2], sequence;
static int current;
static unsigned occupied;
static bool usable, active, pending, failed;

static bool nonzero(const uint8_t *p, unsigned n) {
    while (n--) if (*p++) return true;
    return false;
}
static bool valid(const mouse_bond_t *b) {
    return b->address_type <= 1 && b->key_size == 16 && b->authenticated <= 1 &&
        b->authorized <= 1 && b->secure <= 1 && nonzero(b->address, 6) &&
        nonzero(b->ltk, 16) && nonzero(b->er, 16) && nonzero(b->ir, 16);
}
static uint32_t checksum(const struct record *r) {
    const uint8_t *p = (const uint8_t *)r;
    uint32_t crc = ~0u;
    for (unsigned i = 0; i < offsetof(struct record, crc); ++i) {
        crc ^= p[i];
        for (unsigned j = 0; j < 8; ++j)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0);
    }
    return ~crc;
}
static bool erased(const uint8_t *p, unsigned n) {
    while (n--) if (*p++ != 0xff) return false;
    return true;
}
static bool read_bank(unsigned bank) {
    uint32_t size;
    if (!mem_flash_region(MEM_FLASH_BLE_A + bank, &offsets[bank], &size) ||
        size != SECTOR || offsets[bank] % SECTOR ||
        (bank && offsets[1] == offsets[0])) return false;
    const uint8_t *p = mem_flash_ptr(offsets[bank]);
    // Do not claim a sector containing an unknown layout or a future extension.
    if (!erased(p + sizeof staged, size - sizeof staged)) return false;
    if (erased(p, sizeof staged)) return true;
    occupied |= 1u << bank;
    memcpy(&staged, p, sizeof staged);
    if (staged.format != FORMAT) {
        // An interrupted first word can leave just the prefix of the signature.
        unsigned i = 0;
        while (i < 3 && p[i] == (uint8_t)(FORMAT >> (i * 8))) ++i;
        return i && erased(p + i, sizeof staged - i);
    }
    // A zero seal excludes torn tail writes, even when the CRC ends in 0xff.
    if (staged.seal || staged.crc != checksum(&staged) || staged.reserved ||
        staged.active > 1 || (staged.active ? !valid(&staged.bond)
            : nonzero((const uint8_t *)&staged.bond, sizeof staged.bond))) return true;
    if (!staged.active) occupied &= ~(1u << bank);
    if (current < 0 || (int32_t)(staged.sequence - sequence) > 0) {
        current = (int)bank;
        sequence = staged.sequence;
        active = staged.active;
    }
    return true;
}
bool mouse_bond_init(mouse_bond_t *out) {
    current = -1;
    sequence = occupied = 0;
    active = pending = failed = false;
    usable = read_bank(0) && read_bank(1);
    memset(&staged, 0, sizeof staged);
    if (out) {
        memset(out, 0, sizeof *out);
        if (usable && active)
            memcpy(out, mem_flash_ptr(offsets[current]) + offsetof(struct record, bond), BODY);
    }
    return usable && active;
}
void mouse_bond_stage(const mouse_bond_t *bond) {
    bool retry = failed;
    pending = failed = false;
    memset(&staged, 0, sizeof staged);
    if (!bond && !occupied && !active) return;
    if (!usable || (bond && !valid(bond))) { failed = true; return; }
    if (bond) {
        if (!retry && active && !memcmp(bond, mem_flash_ptr(offsets[current]) +
                                       offsetof(struct record, bond), BODY)) return;
        staged.active = 1;
        // Never persist the caller's trailing struct padding.
        memcpy(&staged.bond, bond, BODY);
    }
    staged.format = FORMAT;
    pending = true;
}
void mouse_bond_flush(void) {
    if (!pending) return;
    pending = false;
    // Commit an empty record first on Forget, then remove the previous keys.
    // No previous active record can resurface after a successful Forget.
    do {
        int next = current < 0 ? 0 : current ^ 1;
        staged.sequence = sequence + 1;
        staged.crc = checksum(&staged);
        occupied |= 1u << next;
        if (!mem_flash_write_sector(offsets[next], &staged, sizeof staged) ||
            memcmp(mem_flash_ptr(offsets[next]), &staged, sizeof staged)) {
            failed = true;
            break;
        }
        current = next;
        sequence = staged.sequence;
        active = staged.active;
        if (!active) occupied &= ~(1u << next);
    } while (!active && occupied);
    memset(&staged, 0, sizeof staged);
}
bool mouse_bond_pending(void) { return pending; }
bool mouse_bond_error(void) { return failed; }
bool mouse_bond_saved(void) { return usable && active && !pending && !failed; }
