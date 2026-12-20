#!/bin/bash
set -eo pipefail
cd "$(dirname "$0")/../.."
mkdir -p out/flash-display
sed -n '/^bool mem_flash_write_sector(/,/^}/p' src/common/mem.c >out/flash-display/sector.inc
# Compile the actual row conversion, source addressing and refill paths.
# Host stubs replace ARM pin reversal, hardware registers and physical flash.
sed '/^#include "install_display.inc"/,$d; /#include "presto_nula_display.h"/d; /screen_store.run/d; s/__asm("rbit.*return w;/return w;/;s/__attribute__((noinline,section(".flashdata.prepare_palette")))//' src/machines/a3000/display.inc >out/flash-display/reader.inc
sed -n '/^static inline unsigned nula_source_row(/,/^}/p; /^static inline unsigned nula_active_source(/,/^}/ { /^#endif/d; p; }' src/boards/presto/presto_lcd.c >out/flash-display/address.inc
sed -n '/^static void __not_in_flash_func(nula_refill_body)/,/^}/p' src/boards/presto/presto_lcd.c >out/flash-display/refill.inc
cc -pthread -O2 -fsanitize=address,undefined -fno-sanitize-recover=all -Iout/flash-display -Isrc/common -Isrc/machines/a3000 -Isrc/boards/presto tests/a3000/flash_display.c src/common/controller_store.c -o out/flash-display/test
out/flash-display/test
