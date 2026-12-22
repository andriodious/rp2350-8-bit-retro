#!/bin/bash
set -eo pipefail
cd "$(dirname "$0")/../../.."
. tests/a3000/card.sh
for test in faults reset; do
    cc -DCOMMANDER_LAB -DMACHINE_A3000=1 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all \
        -DDISKS -DPICO_ON_DEVICE=1 -Iout -I"$m" -Iout/fatfs -Itests/a3000 -Isrc/common \
        "tests/a3000/sparse/$test/$test.c" "$m"/{arm2,bus,drive,images}.c out/fatfs/{ff,ffunicode}.c -o "out/$test"
done
out/faults
for i in 1 2 3 4; do CUT=$i out/reset; done
