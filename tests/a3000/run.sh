#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
m=src/machines/a3000
python3 "$m/keyboard.py" "$tmp" src/common/api/web/index.html
cc -O3 -DDISKS -DPICO_ON_DEVICE=1 -I"$m" -I"$tmp" tests/a3000/platform.c "$m/arm2.c" "$m/bus.c" "$m/drive.c" -o "$tmp/test"
"$tmp/test"
if [ -n "${A3000_ROM:-}" ];then
 "$tmp/test" "$A3000_ROM"
 if [ -n "${A3000_ADF:-}" ];then "$tmp/test" "$A3000_ROM" "$A3000_ADF";fi
fi
cc -O2 -I"$m" tests/a3000/desktop_edges.c -o "$tmp/desktop_edges"
"$tmp/desktop_edges"
cc -O2 -I"$m" tests/a3000/audio.c -o "$tmp/audio"
"$tmp/audio"
cc -O2 -DMACHINE_A3000=1 -DNIMBUS_TEST=1 -I"$m" -I"$tmp" -Isrc/common tests/a3000/controller.c src/common/controller.c -o "$tmp/controller"
"$tmp/controller"
cc -O2 -I"$m" tests/a3000/boot_media.c -o "$tmp/boot_media"
"$tmp/boot_media"
if [ -n "${A3000_ROM:-}" ] && [ -n "${A3000_ELITE_ADF:-}" ];then
    cc -O3 -DDISKS -DPICO_ON_DEVICE=1 -I"$m" -I"$tmp" -Isrc/common tests/a3000/elite_boot.c "$m/arm2.c" "$m/bus.c" "$m/drive.c" -o "$tmp/elite_boot"
    A3000_HD4= "$tmp/elite_boot" "$A3000_ROM" "$A3000_ELITE_ADF"
    if [ -n "${A3000_HD4:-}" ]; then
        A3000_HD4="$A3000_HD4" "$tmp/elite_boot" "$A3000_ROM" "$A3000_ELITE_ADF"
    fi
    if [ -n "${A3000_JAMESON_OVERLAY:-}" ];then
        "$tmp/elite_boot" "$A3000_ROM" "$A3000_ELITE_ADF" "$A3000_JAMESON_OVERLAY"
    fi
fi
