# Presto C64 SRAM checkpoint · 16 December 2026

The tester reported **14 successful physical resets in 14 attempts** on C64 image `8d26b3b9f834e779` with the diagnostic launcher. The test targets intermittent failures to boot after pressing physical RESET during C64 emulation.

| Test | Clean boots |
| --- | --- |
| Built-in Elite C64 PAL | 5 of 5 |
| Bubble Bobble D64 | 3 of 3 |
| Cauldron II T64 | 3 of 3 |
| Monkey Island D81 | 3 of 3 |

The [selected readings](hardware.csv) include multiple samples per run. The bb, t64 and mi prefixes indicate the D64, T64 and D81 test sequences. The counts above come from the hardware tester. In the first Monkey Island run, sound was enabled and saved before RESET. After resume, the game ran at 50 frames per second for the 103.82-second sample with the 1581 active and nine additional audio underruns. The memory controller settings matched startup after the write. The final two samples after RESET showed built-in Elite running at 50 frames per second with recovery off.

## Changes and limits

The C64 converts each completed VIC line from a reusable 384-byte SRAM buffer. Small startup objects used 3,800 bytes of SRAM within a 4 KiB allocation budget. Media and other services can still access PSRAM. Memory controller timings were unchanged. The launcher adds boot stage LEDs and a watchdog guard during C64 handoff.

The desktop comparisons matched across 20,432 frames. A separate ARM simulation matched 7,000 Elite frames and completed the last 6,000 with access to simulated PSRAM blocked during the frame routine. These results support reducing PSRAM traffic as a workaround. The electrical cause of the failed flash reads is still unknown.

## Source and verification

The [manifest](manifest.json) identifies the component commits for this mixed build. The [C64 snapshot](https://github.com/andriodious/rp2350-8-bit-retro/tree/86853e9cf9453f5b32f7861d59626d0cc7ad3b7e) and [launcher snapshot](https://github.com/andriodious/rp2350-8-bit-retro/tree/c33c07b20eb2b4c22e979c5521151fc6a195e627) preserve the exact tracked sources in this branch’s history. The other three binaries were carried over from the [Model B checkpoint](../beeb-bank-map-20261216/README.md). The branch tip also includes the subsequent BBC CI fixes.

The diagnostic options are opt-in. Source [preset.sh](preset.sh) in a clean shell and use C64_CHECKPOINT_ARGS for the C64 configuration and LAUNCHER_CHECKPOINT_ARGS for the launcher configuration. The C64 build also received the SHA-256 of the standalone launcher UF2 as RETRO_LAUNCHER_SHA256. Standard CI uses its own feature settings and generates new identities.

The original hardware-tested UF2 and symbols are retained locally. [SHA-256 checksums](firmware.sha256) identify the combined file, symbols archive and all five UF2, ELF and map sets. Each ELF flash segment matched its component UF2 and four symbol addresses matched each linker map. Reassembling all 15,256 blocks reproduced the tested UF2 byte for byte.

Combined UF2 SHA-256 `408352d133d3c0e8c3f62393548d62bf9c12e670bc9dd97a48b6b7a0e2ffc2c6`
