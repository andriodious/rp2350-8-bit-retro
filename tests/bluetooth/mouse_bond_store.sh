#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir "$tmp/hardware"
printf '#define PICO_FLASH_SIZE_BYTES (16u << 20)\n' >"$tmp/pico.h"
printf '#define FLASH_SECTOR_SIZE 4096u\n#define FLASH_PAGE_SIZE 256u\n' >"$tmp/hardware/flash.h"
compile() {
    "${CC:-cc}" -std=c11 -Wall -Wextra -Werror -DNIMBUS_TEST=1 \
        -I "$tmp" -I src/common -I src/boards/presto "$@"
}
compile -DMACHINE_A3000=1 -DBT_MOUSE_BLE=1 -fsanitize=address,undefined \
    -fno-sanitize-recover=all tests/bluetooth/mouse_bond_store_test.c \
    src/boards/presto/mouse_bond_store.c src/common/controller_store.c -o "$tmp/store"
"$tmp/store"
# Legacy slots keep the same physical settings and never expose the LE sectors.
cat >"$tmp/legacy.c" <<'END'
#include <assert.h>
#include "mem.h"
#include "board_config.h"
static const struct {unsigned offset, size;} regions[MEM_FLASH_REGIONS] = BOARD_FLASH_LAYOUT;
int main(void){
    assert(regions[MEM_FLASH_CONTROLLER_B].offset==0xf01000u);
    assert(!regions[MEM_FLASH_BLE_A].size && !regions[MEM_FLASH_BLE_B].size);
}
END
compile -DMACHINE_C64=1 "$tmp/legacy.c" -o "$tmp/legacy"
"$tmp/legacy"
# Shifting a test save into the new sectors must fail at compile time.
if compile -DBOARD_FLASH_SAVE_SHIFT=0x88000 "$tmp/legacy.c" -o "$tmp/bad" 2>"$tmp/error"; then exit 1; fi
grep -q "overlaps Model B save" "$tmp/error"
