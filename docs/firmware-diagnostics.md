# Firmware diagnostics

These CMake options default to OFF. Use a separate build directory when
testing with any of them enabled. All machines still report speed and core
load. The watchdog, LCD recovery, audio mute and flash save checks remain
active in regular builds.

| Option | What it enables |
| --- | --- |
| PRESTO_MASTER_BENCHMARKS | Master core and renderer counters and benchmark switches. Build every translation unit with the same setting because it affects structure sizes. |
| PRESTO_BEEBJIT_DEBUGGER | Model B interactive debugger code and its working memory. The host harness retains the debugger by default. Pass `-DBEEBJIT_NO_DEBUGGER=1` in `EXTRA_CFLAGS` to test the firmware backend. |
| SPECTRUM_PROFILE | Frame stage timings in `spectrum_profile` and queue stall totals in `spectrum_pipeline`. |
| SPECTRUM_TICK_PROFILE | Spectrum tick sampling and frame profiling. |
| SPECTRUM_AUDIO_PROFILE | Independent Spectrum audio work sampling. |
| C64_1581_DRIVE_PROFILE | 1581 timing totals and sampled drive stages. See [drive counters](c64-1581-experiment.md#timing-availability). |
| PRESTO_FLASH_STRESS_TEST | Developer USB command `!flashtest` which repeatedly rewrites the settings sector and wears flash. |

Treat the profiling fields in `/api/status` as optional. With profiling off,
Spectrum still reports submitted and completed lines, queue capacity and
tape state. It omits the frame profile and queue stall times. A USB `!shot`
uses one temporary scanline. On allocation failure the device replies with
an error before sending any image bytes.

BBC import and save operations share one SRAM sector. The firmware checks
each imported sector and the final header against flash before restarting
the game. Import replaces the slot in place. Keep an external copy, as an
interrupted import can leave a partially updated slot.
