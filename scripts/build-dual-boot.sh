#!/bin/sh
# All five machines and the launcher in one .uf2 (docs/dual-boot.md):
#
#   scripts/build-dual-boot.sh [build root]      (default: build-dual-boot) -> <root>/presto_dual_boot.uf2
#
# SAVE=<disc.ssd> starts the Master's save disc from that copy of its built-in Elite, with games saved on it
# (tools/dual_boot_uf2.py --save: it overwrites the Master's saves on the board).
# APP=<app.bin> puts an app (src/common/app_api.h: elite-agent's presto/app/build.sh makes one) in
# the app slot too.
# builds <root>/launcher, <root>/master, <root>/beeb and <root>/c64, each machine a plain build of its own
# (OS_CMAKE_ARGS, default "-DSOUND=ON -DAMBIENT=ON", is passed to all machines), then joins them with
# tools/dual_boot_uf2.py. Needs the toolchain and the SDK set up (. deps/env.sh, or PICO_SDK_PATH and the
# compiler on the PATH; SDK_CMAKE_ARGS, for all targets: the SDK's own, Windows' prebuilt pioasm and
# picotool, say). NINJA_JOBS limits the parallel jobs (a Raspberry Pi: 2).
# Re-running rebuilds only what changed. Flash it like any .uf2. To go back to one machine, flash
# a plain build made 'absolute' (tools/dual_boot_uf2.py --plain <machine.uf2> <out.uf2>): the boot ROM
# ignores a plain .uf2 over the partition table. The WiFi network, the machine choice and the
# save discs are kept either way.
set -e

ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$ROOT/build-dual-boot}
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
ARGS=${OS_CMAKE_ARGS:--DSOUND=ON -DAMBIENT=ON}
J=${NINJA_JOBS:+-j$NINJA_JOBS}

[ -f "$OUT/launcher/build.ninja" ] || cmake -S "$ROOT/src/launcher" -B "$OUT/launcher" -G Ninja -DCMAKE_BUILD_TYPE=Release ${LAUNCHER_CMAKE_ARGS:-} $SDK_CMAKE_ARGS
ninja -C "$OUT/launcher" $J
LAUNCHER_SHA=$(python3 -c 'import hashlib,sys; print(hashlib.sha256(open(sys.argv[1],"rb").read()).hexdigest())' "$OUT/launcher/presto_launcher.uf2")
for m in master beeb c64 spectrum; do
    MACHINE_ARGS=""
    [ "$m" != c64 ] || MACHINE_ARGS=${C64_CMAKE_ARGS:-}
    [ "$m" != beeb ] || MACHINE_ARGS=${BEEB_CMAKE_ARGS:-}
    # shellcheck disable=SC2086
    [ -f "$OUT/$m/build.ninja" ] || cmake -S "$ROOT" -B "$OUT/$m" -G Ninja -DCMAKE_BUILD_TYPE=Release -DMACHINE=$m $ARGS $MACHINE_ARGS $SDK_CMAKE_ARGS
    cmake -S "$ROOT" -B "$OUT/$m" -DRETRO_LAUNCHER_SHA256="$LAUNCHER_SHA"
    ninja -C "$OUT/$m" $J
done
if [ -n "${A3000_SOURCE_DATE_EPOCH:-}" ]; then export SOURCE_DATE_EPOCH="$A3000_SOURCE_DATE_EPOCH"; fi
cmake -S "$ROOT/src/machines/a3000" -B "$OUT/a3000" -G Ninja -DCMAKE_BUILD_TYPE=Release ${A3000_CMAKE_ARGS:-} $SDK_CMAKE_ARGS
ninja -C "$OUT/a3000" $J
python3 "$ROOT/tools/dual_boot_uf2.py" --a3000 "$OUT/a3000/a3000.uf2" "$ROOT/src/launcher/partitions.json" "$OUT/launcher/presto_launcher.uf2" \
    "$OUT/master/presto_master.uf2" "$OUT/beeb/presto_beebjit.uf2" --c64 "$OUT/c64/presto_c64.uf2" --spectrum "$OUT/spectrum/presto_spectrum.uf2" ${APP:+--app "$APP"} \
    ${SAVE:+--save "$ROOT/discs/elite-master-flicker-free-sng47.ssd" "$SAVE"} "$OUT/presto_dual_boot.uf2"
