#!/bin/sh
# Use the same SDK, toolchain, release preset and local inputs for each clean test.
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
out=${1:-build-five-test}
mkdir -p "$out"
out=$(cd "$out" && pwd)
export A3000_CMAKE_ARGS="-DA3000_ELITE_LINK=ON -DA3000_TEST_266=ON -DA3000_PRECISE_PWM=ON -DA3000_HANG_TRAP=ON -DA3000_PILOTLOG=ON -DA3000_LIVE_LOG=ON"
export SOURCE_DATE_EPOCH=1797648600
# R50a carries the SDK binary-info date of 21 December 2026.
export A3000_SOURCE_DATE_EPOCH=1797854400
unset APP SAVE
export RETRO_FIVE_OUT="$out" RUSTC_WRAPPER="$root/scripts/five-rustc.sh"
export RETRO_FIVE_SEED=$(python3 - "$root" <<'PY'
from pathlib import Path
import hashlib,sys
root=Path(sys.argv[1])
d=hashlib.sha256()
for top in ['CMakeLists.txt','pico_sdk_import.cmake','scripts','src','tools','experiments/c64-1581/firmware','experiments/c64-1581/portable','roms','discs','test-assets/elite48']:
    p=root/top
    for f in sorted(p.rglob('*')) if p.is_dir() else [p]:
        if not f.is_file() or f.name.startswith('.') or '__pycache__' in f.parts:continue
        d.update(f.relative_to(root).as_posix().encode()+b'\0')
        d.update(hashlib.sha256(f.read_bytes()).digest())
print(d.hexdigest())
PY
)
exec sh "$root/scripts/build-release-four.sh" "$out"
