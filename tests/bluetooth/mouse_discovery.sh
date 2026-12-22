#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
BT="${PICO_SDK_PATH:?Set PICO_SDK_PATH}/lib/btstack/src"
mkdir -p out
for variant in discovery mouse_discovery; do
    flag=0
    if [ "$variant" = mouse_discovery ]; then flag=1; fi
    "${CC:-cc}" -fsanitize=address,undefined -Wall -Wextra -DBT_MOUSE_BLE="$flag" \
        -I tests/bluetooth/discovery_stubs -I src/boards/presto -I "$BT" \
        "tests/bluetooth/${variant}_test.c" src/boards/presto/keyboard_discovery.c \
        "$BT/btstack_util.c" -o "out/$variant"
    "./out/$variant"
done
