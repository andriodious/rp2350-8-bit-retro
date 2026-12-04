#!/bin/sh
# Release feature recipe. Build into a fresh directory; accepted release assets
# remain the exact hardware-tested UF2, not a replacement produced by this script.
set -eu
export BEEB_CMAKE_ARGS="-DBEEBJIT_ADAPTIVE_BANKS=ON -DPRESTO_NULA_DISPLAY_EXPERIMENT=ON ${BEEB_CMAKE_ARGS:-}"
export EXTRA_OS_CMAKE_ARGS="-DC64_ABORT_DIAG=ON -DC64_RUNTIME_DIAG=ON ${EXTRA_OS_CMAKE_ARGS:-}"
exec sh "$(dirname "$0")/build-classic-keyboard-four.sh" "${1:-build-release}"
