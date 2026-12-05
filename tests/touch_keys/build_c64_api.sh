set -eu
ROOT=$PWD
HOST=$ROOT/tests/c64/native
CORE=$(cd ../clean-github-20261116/deps/frank-c64/src && pwd)
MACHINE=$ROOT/src/machines/c64
OUT=$ROOT/results/key-timing
cc -O2 -c "$MACHINE/disk_file.c" -o "$OUT/disk.o"
cc -O2 -I"$MACHINE" -c "$MACHINE/t64.c" -o "$OUT/t64.o"
c++ -std=c++20 -O2 -DMACHINE_C64=1 -I"$ROOT/src/common/api" -DFRODO_RP2350 -DPSRAM_MAX_FREQ_MHZ=125 -I"$HOST" -I"$MACHINE" -I"$CORE" -I"$CORE/rp2350" tests/touch_keys/c64_api_probe.cpp "$HOST/arch.cpp" "$OUT/disk.o" "$OUT/t64.o" "$MACHINE/display.cpp" "$MACHINE/crt.cpp" "$CORE"/rp2350/{C64_rp2350,Prefs_rp2350,ROM_data,SID_rp2350,Tape_stub}.cpp "$CORE"/{CPUC64,VIC,CIA,IEC,Cartridge,REU,1541d64,1541gcr,CPU1541,VIA}.cpp -o "$OUT/c64-api-probe"
