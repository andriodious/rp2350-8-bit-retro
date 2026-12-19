set -eu
m=src/machines/a3000
mkdir -p out/fatfs
cp src/boards/presto/fatfs/*.{c,h} out/fatfs/
sed -E 's/^(#define FF_USE_(MKFS|CHMOD))[[:space:]]+0/\1 1/' src/boards/presto/fatfs/ffconf.h >out/fatfs/ffconf.h
sed -n '/^static bool adf_name/,$p' "$m/sd.c" >out/card_source.inc
card_build(){
 cc -DCOMMANDER_LAB -DMACHINE_A3000=1 -O3 -DDISKS -DPICO_ON_DEVICE=1 -I$m -Iout -Iout/fatfs -Itests/a3000 -Isrc/common "$1" $m/{arm2,bus,drive,images}.c out/fatfs/{ff,ffunicode}.c -o "$2"
}
