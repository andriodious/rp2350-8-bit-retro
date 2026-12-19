# R40 desktop and Keystrip, 266 MHz

This historical R39Z to R40 comparison predates the R40.8 integration. The A3000 slot UF2 leaves the plugin and user data partitions alone. LCD phase 1 and game display timing remain unchanged.

## Findings

R39Z USB reported 31.69% emulated speed in the 19.5 seconds of the Keystrip sample with no idle steps. Guest execution used 94.83% of wall time, desktop rendering 0.65%. USB samples are 1.5 seconds apart and cannot identify the exact action within an interval. The full sample includes idle time.

A Mac replay used the same RISC OS 3.11 ROM and Elite ADF on both versions. Medians are host CPU milliseconds over seven pairs, excluding boot and checkpoint hashing. Timing uses fixed guest intervals, including any idle steps within each phase. These numbers do not measure physical input latency or RP2350 execution time.

| Operation | R39Z ms | R40 ms | Reduction |
|---|---:|---:|---:|
| Window drag | 24.871 | 11.651 | 53.2% |
| Full window sequence | 58.779 | 40.917 | 30.4% |
| Keystrip opening | 264.918 | 228.145 | 13.9% |
| Horizontal thumb drag | 19.230 | 13.560 | 29.5% |
| Draw repaint on release | 79.748 | 71.588 | 10.2% |

All 287 paired samples matched on RAM and LCD hashes, PC, PSR, drive reads, executed slots and row counts. The opening phase covers samples 0–11, drag 18–22, repaint 23–25. The horizontal thumb was dragged from left to right, with Launch and Trade visible initially and Hold and Desktop visible at the end. The 24 cache tests favoured folding at bit 9 for Draw with the old insertion policy. The indexed game threshold still selects bit 8.

F12, HELP, Return advanced VideoInit to 0x5a00. VideoEnd is the inclusive start of the last 16-byte burst at 0x17ff0. The first 75,264 bytes contain 235 full lines and 64 bytes. The remaining 6,656 bytes come from VideoStart. The R39Z renderer differed from a linearised reference on 21 rows, R40 on zero. Wrapped rows are refreshed each frame to catch writes below VideoInit. This can cost more during long CLI scrolls.

## Local checks

Run from the repo root with the paths of the local ROM and ADF in A3000_ROM and A3000_ADF. Use the R40 harness with each source tree to compare results.

```sh
sh tests/a3000/run.sh
bash tests/a3000/lcd_guard.sh
m=src/machines/a3000
tmp=$(mktemp -d)
python3 "$m/keyboard.py" "$tmp" src/common/api/web/index.html
cc -O3 -DDISKS -DPICO_ON_DEVICE=1 -I"$m" -I"$tmp" -Isrc/common tests/a3000/desktop_bench.c "$m/arm2.c" "$m/bus.c" "$m/drive.c" -o "$tmp/a3000-desktop"
for test in window keystrip help
do
    "$tmp/a3000-desktop" "$A3000_ROM" "$A3000_ADF" "$test"
done
```

The columns are workload, phase, RAM hash, packed LCD hash, PC, PSR, drive reads, executed slots, converted rows, slow calls and CPU milliseconds. HELP must differ in the wrapped portion, then match after returning to the desktop. No ROM or ADF is included.
