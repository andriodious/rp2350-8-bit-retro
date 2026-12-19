#!/bin/bash
# Pass the unpacked Elite Agent R40.5 source root and its web-installable binary.
set -eu
agent=$(cd "${1:?Elite Agent source root}" && pwd)
plugin=$(cd "$(dirname "${2:?plugin binary}")" && pwd)/$(basename "$2")
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
u="$agent/presto/app"
b="$tmp/monitor"
arm-none-eabi-gcc -mcpu=cortex-m33 -mthumb -Os -ffreestanding -nostdlib -DAPP_LOADED=1 -Isrc/common "$u/trio/elite.c" -Wl,--defsym=APP_SLOT_XIP=0x10e00000,--defsym=APP_RAM_BASE=0x11740000,--defsym=APP_RAM_SIZE=0x40000 -T "$u/app.ld" -o "$b.elf"
arm-none-eabi-objcopy -O binary "$b.elf" "$b.raw"
python3 "$u/pack.py" "$b.raw" - "$b.bin"
# On a 64-bit host represent each of the five ARM entry pointers as a wire word.
sed -E '/^struct app_header \{/,/^};/s/^    .*\(\*([a-z_]+)\)\(.*$/    uint32_t \1;/' src/common/app_api.h >"$tmp"/wire.h
sed -n '/^static uint32_t crc32_add(/,/^}/p; /^static bool in_image(/,/^}/p; /^static uint32_t image_crc(/,/^}/p' src/common/app.c >"$tmp"/helpers.inc
sed -n '/^#include "arc_slot.inc"/,/^static uint32_t image_crc(/{ /^static uint32_t image_crc(/!p; }' src/common/app.c >"$tmp"/selector.inc
cc -O2 -I"$tmp" -Isrc/common tests/a3000/slot_test.c -o "$tmp/test"
"$tmp/test" "$b.bin" "$plugin"
