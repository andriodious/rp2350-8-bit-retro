#!/bin/sh
# Release feature recipe. Build into a fresh directory; accepted release assets
# remain the exact hardware-tested UF2, not a replacement produced by this script.
set -eu
export BEEB_CMAKE_ARGS="-DBEEBJIT_ADAPTIVE_BANKS=ON -DPRESTO_NULA_DISPLAY_EXPERIMENT=ON -DPRESTO_BEEB_FAST_READS=ON -DBEEBJIT_HOT_MAP=ON -DBEEBJIT_BANK_COPY_WORDS=ON ${BEEB_CMAKE_ARGS:-}"
export C64_CMAKE_ARGS="-DC64_SRAM_VIDEO=ON -DC64_SRAM_CHIPS=ON -DC64_RENDER_OVERLAP=OFF ${C64_CMAKE_ARGS:-}"
export LAUNCHER_CMAKE_ARGS="-DLAUNCHER_C64_GUARD=ON ${LAUNCHER_CMAKE_ARGS:-}"
exec sh "$(dirname "$0")/build-classic-keyboard-four.sh" "${1:-build-release}"
