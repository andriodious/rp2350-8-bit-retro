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
 -Wno-unused-parameter tests/bluetooth/peer_att.c "$BT/src/ble/att_dispatch.c" "$BT/src/ble/att_db.c" "$BT/src/btstack_util.c" -o out/peer_att
out/peer_att
