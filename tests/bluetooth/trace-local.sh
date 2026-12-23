#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
BT="${PICO_SDK_PATH:?Set PICO_SDK_PATH}/lib/btstack"
mkdir -p out
# Keep the SDK include path ahead of the clock stub to exercise the real
# BTstack event decoders and RAM peer database. Fake the radio, clock and flash.
"${CC:-cc}" -fsanitize=address,undefined -g -Wall -Wextra \
    -DPRESTO_USB_LAB=1 -DBOARD_CONFIG_H -DENABLE_BLE=1 -DBT_MOUSE_BLE=1 -DBT_MOUSE_CLASSIC=1 -DMACHINE_A3000=1 \
    -I src/boards/presto -I src/common -I "$BT/src" -I tests/bluetooth/discovery_stubs \
    -I "$BT/3rd-party/bluedroid/encoder/include" -I "$BT/3rd-party/bluedroid/decoder/include" \
    -I "$BT/3rd-party/yxml" -I "$BT/3rd-party/md5" \
    tests/bluetooth/mouse_ble_test.c src/boards/presto/mouse_ble.c "$BT/src/btstack_util.c" \
    src/boards/presto/mouse_bond_store.c "$BT/src/btstack_tlv.c" "$BT/src/ble/le_device_db_memory.c" \
    -o out/mouse_ble
# Start each boot with fresh BSS, exactly as on a reset.
for scenario in fresh legacy secure rejected session warm retry; do
    ./out/mouse_ble "$scenario"
done
tmp=$(mktemp -d)
trap 'rm -f "$tmp/flash.bin"; rmdir "$tmp"' EXIT
for scenario in save resume forgotten; do
    ./out/mouse_ble "$scenario" "$tmp/flash.bin"
done
