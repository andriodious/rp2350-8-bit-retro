#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../../.."
mkdir -p out-spi
awk '/^#ifdef A3000_SD_PROMPT/{emit=1;next} /^static bool sd_remount\(/{exit} emit' src/machines/a3000/sd.c >out-spi/identity.inc
cc -std=c11 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all \
   -Iout-spi tests/pilotlog/spi/identity.c -o out-spi/test
out-spi/test
