#!/bin/bash
set -e
cd "$(dirname "$0")/../.."
mkdir -p out
: "${PICO_SDK_PATH:?Set PICO_SDK_PATH}"
BT=$PICO_SDK_PATH/lib/btstack/src
cc -fsanitize=address,undefined -g -I tests/bluetooth/host_stubs -I tests/bluetooth/discovery_stubs -I src/common -I src/boards/presto -I "$BT" tests/bluetooth/mouse_test.c "$BT/btstack_hid_parser.c" "$BT/btstack_util.c" -o out/mouse
out/mouse
if [ -z "${A3000_ROM:-}" ] || [ -z "${BLANK_ADF:-}" ]; then exit 0; fi
A=src/machines/a3000
python3 "$A/keyboard.py" out src/common/api/web/index.html
cc -O2 -DDESKTOP_MOUSE -DDISKS -DPICO_ON_DEVICE=1 -DBT_KEYBOARD_CLASSIC=1 -DMACHINE_A3000=1 -I tests/bluetooth/host_stubs -I tests/bluetooth/discovery_stubs -I "$A" -I src/common -I src/boards/presto -I "$BT" -I out tests/bluetooth/{mouse_test,mouse_desktop}.c "$BT/btstack_hid_parser.c" "$BT/btstack_util.c" $A/{arm2,bus,drive}.c -o out/desktop
out/desktop "$A3000_ROM" "$BLANK_ADF"
