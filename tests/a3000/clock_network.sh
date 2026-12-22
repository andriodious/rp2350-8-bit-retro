#!/bin/sh
# Host test. Real lwIP SNTP client, no sockets. Optional private ROM and blank ADF.
set -eu
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
m=src/machines/a3000
board=src/boards/presto
lw="${PICO_SDK_PATH:?Source the Pico SDK environment first}/lib/lwip/src"
mkdir -p "$tmp/arch" "$tmp/pico"
touch "$tmp/net_if.h" "$tmp/pico/stdlib.h"
cat >"$tmp/arch/cc.h" <<'H'
#define LWIP_DONT_PROVIDE_BYTEORDER_FUNCTIONS 1
unsigned test_random(void);
#define LWIP_RAND() test_random()
H
for machine in BEEB MASTER C64 SPECTRUM; do
    cc -DMACHINE_"$machine"=1 -I"$board" -fsyntax-only -x c - <<'C'
#include "lwipopts.h"
#if defined(SNTP_SET_SYSTEM_TIME) || defined(SNTP_SERVER_DNS) || defined(SNTP_CHECK_RESPONSE) || \
    defined(SNTP_MAX_SERVERS) || defined(SNTP_STARTUP_DELAY) || defined(SNTP_STARTUP_DELAY_FUNC) || \
    defined(SNTP_RECV_TIMEOUT) || \
    defined(SNTP_RETRY_TIMEOUT) || defined(SNTP_RETRY_TIMEOUT_MAX) || defined(SNTP_RETRY_TIMEOUT_EXP)
#error A3000 SNTP options leaked into another machine
#endif
C
done
python3 "$m/keyboard.py" "$tmp" src/common/api/web/index.html
cc -O2 -DDISKS -DPICO_ON_DEVICE=1 -DMACHINE_A3000=1 \
    -I"$tmp" -I"$m" -I"$board" -I"$lw/include" \
    tests/a3000/clock_network.c "$lw/apps/sntp/sntp.c" "$lw/core/def.c" \
    "$m/arm2.c" "$m/bus.c" "$m/drive.c" -o "$tmp/test"
for mode in online pending loss dns offline; do
    "$tmp/test" "$mode"
done
if [ -n "${A3000_ROM:-}" ]; then
    "$tmp/test" desktop "$A3000_ROM" "${BLANK_ADF:-}"
fi
