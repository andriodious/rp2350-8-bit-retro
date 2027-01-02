#!/bin/sh
# Run from any directory. Firmware sources and generated headers stay separate.
set -eu
cd "$(dirname "$0")/../../.."
m=src/machines/a3000
b=src/boards/presto
t=tests/pilotlog/screen
o=out-screen
mkdir -p "$o/hardware"
printf '%s\n' '#define PICO_FLASH_SIZE_BYTES (16u << 20)' > "$o/pico.h"
printf '%s\n' '#define FLASH_SECTOR_SIZE 4096u' > "$o/hardware/flash.h"
# Use the actual firmware font, status overlay, menu scan and LCD row mapping.
# Host memory is RGB565 already, so omit the panel's reversed GPIO pin ordering.
{
    sed -n '/^static void panel_text(/,/^}/p' "$m/startup.inc"
    sed -n '/^void arc_present(/,/^}/p' "$m/ui.inc"
    # The release scan_row starts in the #else arm of PRESTO_USB_LAB.
    # Recreate that condition to balance the extracted function's #endif.
    sed -n '/^static uint16_t pin_rgb(/,/^}/p; /^static void .* prepare_palette(/,/^}/p; /^static inline int scan_row(/,/^}/p' "$m/display.inc" |
        sed '/^static inline int scan_row(/i\
#if !PRESTO_USB_LAB
        /__asm("rbit/c\
    return w>>16;
        s/static void .* prepare_palette(/static void prepare_palette(/'
    sed -n '/^static inline unsigned nula_source_row(/,/^}/p' "$b/presto_lcd.c"
} > "$o/status_source.inc"
for test in capture dialog; do
    ${CC:-cc} -std=c11 -Wall -Wextra -Werror -O2 -DBOOT_STATUS_TRIAL=1 -DMACHINE_A3000=1 \
        -I"$o" -I"$m" -I"$b" -Isrc/common "$t/$test.c" -o "$o/$test"
done
(cd "$o" && ./capture && ./dialog && python3 "../$t/png.py")
