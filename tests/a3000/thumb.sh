#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cat >"$tmp/test.ld" <<'LD'
ENTRY(start)
SECTIONS {
 . = 0x10000000;
 .text : { KEEP(*(.vectors)) *(.text*) *(.rodata*) }
 .data : { *(.data*) }
 .bss : { *(.bss*) *(COMMON) }
}
LD
for test in thumb alu; do
decoder=""
if [ "$test" = thumb ]; then decoder=src/machines/a3000/arm2.c; fi
arm-none-eabi-gcc -mcpu=cortex-m33 -mthumb -mfloat-abi=soft -O3 -ffunction-sections \
    -fdata-sections -nostartfiles -Wl,--gc-sections -T"$tmp/test.ld" -Isrc/machines/a3000 \
    "tests/a3000/$test.c" $decoder -o "$tmp/test.elf" -lc -lgcc
qemu-system-arm -M mps2-an505 -nographic -monitor none -serial none \
    -semihosting-config enable=on,target=native -kernel "$tmp/test.elf"
done
