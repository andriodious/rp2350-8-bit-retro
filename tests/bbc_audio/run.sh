#!/bin/sh
# Compile the BBC driver against a local model of the two RP2350 DMA channels.
# Optional argument: an older sound.c for the before/after comparison.
set -eu
cd "$(dirname "$0")/../.."
D=$(mktemp -d)
trap 'rm -rf "$D"' EXIT
mkdir -p "$D/hardware" "$D/pico"
for header in pico/stdlib hardware/clocks hardware/dma hardware/irq hardware/pwm hardware/sync hardware/watchdog board_config; do
    touch "$D/$header.h"
done
run_test() {
    cp "$1" "$D/driver.c"
    ${CC:-cc} -std=c11 -Wall -Wextra -Werror -O2 -fsanitize=address,undefined \
        -fno-sanitize-recover=all -I"$D" -Isrc/common tests/bbc_audio/test.c -lm -o "$D/test"
    "$D/test" "$2" "$D/$2.raw" > "$D/$2"
    cat "$D/$2"
}
if [ "$#" -gt 0 ]; then run_test "$1" baseline; fi
run_test src/common/sound.c fixed
if [ -f "$D/baseline" ]; then
    cmp "$D/baseline.raw" "$D/fixed.raw"
    echo 'Normal playback matches baseline.'
fi
