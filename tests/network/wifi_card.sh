set -eu
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
b=src/boards/presto
cp "$b"/fatfs/*.h "$tmp/"
sed -E 's/^(#define FF_USE_MKFS)[[:space:]]+0/\1 1/' "$b/fatfs/ffconf.h" > "$tmp/ffconf.h"
cp "$b/fatfs/ff.c" "$b/fatfs/ffunicode.c" "$tmp/"
clang -O2 -fsanitize=address,undefined -fno-sanitize-recover=all -I"$tmp" -I"$b" tests/network/wifi_card.c "$tmp/ff.c" "$tmp/ffunicode.c" -o "$tmp/test"
"$tmp/test"
