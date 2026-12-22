#!/bin/bash
set -eu
cd "$(dirname "$0")/../.."
mkdir -p out
BT="${PICO_SDK_PATH:?}/lib/btstack/src"
A=src/machines/a3000
flags=(-DBOARD_CONFIG_H -I"$A" -DBT_MOUSE_BLE=1 -DBT_MOUSE_CLASSIC=1 -DBT_KEYBOARD_CLASSIC=1 -DMACHINE_A3000=1 -Itests/bluetooth/host_stubs -Itests/bluetooth/discovery_stubs -Isrc/common -Isrc/boards/presto -I"$BT" -Iout)
src=(tests/bluetooth/mouse_m2_input.c "$BT/btstack_hid_parser.c" "$BT/btstack_util.c")
cc -g -fsanitize=address,undefined "${flags[@]}" "${src[@]}" -o out/input-m2
out/input-m2
if [ -n "${A3000_ROM:-}" ] && [ -n "${BLANK_ADF:-}" ]; then
    bash tests/bluetooth/mouse.sh
    cp out/mouse-frame out/classic-frame
    cp out/mouse-drag out/classic-drag
    cc -O2 -DDESKTOP_MOUSE -DDISKS -DPICO_ON_DEVICE=1 "${flags[@]}" "${src[@]}" tests/bluetooth/mouse_desktop.c "$A"/{arm2,bus,drive}.c -o out/desktop-m2
    out/desktop-m2 "$A3000_ROM" "$BLANK_ADF"
    cmp out/classic-frame out/mouse-frame
    cmp out/classic-drag out/mouse-drag
    echo "BLE and Classic emulated framebuffers match before and after drag."
fi
