#!/bin/sh
set -eu
tmp=$(mktemp -d)
trap 'rm -f "$tmp/test"; rmdir "$tmp"' EXIT
for kind in 0 1;do
 for casefile in tests/lab/input.c tests/bluetooth/mapping_test.c tests/bluetooth/router_test.c;do
    if [ "$casefile" != tests/lab/input.c ]; then
        [ "$kind" = 0 ] || continue
        defs="-DPRESTO_USB_LAB=0"
    else
        defs="-DPRESTO_USB_LAB=1"
    fi
    obj=src/common/controller.c
    if [ "$casefile" = tests/bluetooth/router_test.c ];then obj="";fi
    clang -O2 -fsanitize=address,undefined -Itests/lab -Isrc/common -Isrc/boards/presto \
      -DPRESTO_MOUSE_ROUTER=1 -DNIMBUS_TEST=1 -DMACHINE_A3000=$kind $defs "$casefile" $obj -o "$tmp/test"
    "$tmp/test"
 done
done
for machine in MASTER BEEB A3000 C64 SPECTRUM;do
 clang -O2 -fsanitize=address,undefined -I src/common -I src/boards/presto -I src/machines/a3000 -DNIMBUS_TEST=1 -DPRESTO_MOUSE_ROUTER=1 -DPRESTO_USB_LAB=1 -DMACHINE_$machine=1 tests/lab/power.c -o "$tmp/test"
 "$tmp/test"
done
for test in cdc stream transport; do python3 -B "tests/lab/$test.py";done
