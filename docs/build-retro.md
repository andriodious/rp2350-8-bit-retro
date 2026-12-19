# Building RP2350 8-bit Retro

Use a fresh checkout/extracted source directory. Existing test builds remain
useful rollback firmware, but their CMake caches refer to their original paths.

```sh
scripts/setup.sh --no-build --roms
. deps/env.sh
scripts/build-five-test.sh build-release
```

The five-machine wrapper enables `A3000_TEST_266` and `A3000_HANG_TRAP` and omits plugin and save payloads. Run `python3 tests/a3000/verify.py build-release` to compare all six component files to the combined image. The A3000 loads RISC OS from SD at runtime. See the [A3000 guide](acorn-a3000.md).

On Debian/Raspberry Pi OS, `scripts/setup.sh --apt --no-build --roms` can install
host packages. Setup fetches the pinned Arm toolchain and Pico SDK 2.2.0, and BBC
assets. C64 configuration runs `scripts/fetch-c64.py`, which fetches the pinned
FRANK fork, applies the recorded adaptation and verifies hashes, then downloads
and verifies the configured C64 Elite disk. See `third_party/c64-sources.json`.

The output is `build-release/rp2350-8-bit-retro-presto.uf2`, a combined launcher,
Master, Model B, C64, Spectrum 48K and Acorn A3000 image. The intermediate `presto_dual_boot.uf2` is identical;
the old internal filename and partition identifiers remain for compatibility.
No separate C64 fork edit or moving-branch dependency is needed for this release.

Default release features: BT_KEYBOARD_CLASSIC=ON, BT_KEYBOARD_DISCOVERY=ON, BOOT_STATUS_TRIAL=ON, SOUND=ON, AMBIENT=ON, NIMBUS_TEST=ON, WEBDIAG=OFF and
C64_PROFILE=OFF. C64 per-sample audio extrema are off by default. Use
`-DC64_AUDIO_EXTREMA=ON` in `EXTRA_OS_CMAKE_ARGS` when investigating SID or PWM
levels. The C64 status still reports audio underruns and idle-gate state.
Use a fresh output directory for this recipe. The Model B uses adaptive bank
mapping, grouped copies for aligned banks, faster DFS reads and palette-only
VideoNuLA. The timing counters and bank copy comparison are off. The C64
converts each completed video line in SRAM, allocates small startup objects
there and runs with overlapping rendering off. The launcher guards the C64
handoff with the watchdog. Startup LED tracing, terminal-caller capture and
the `/api/c64-runtime` observer are off. Normal status and recovery remain
available. NIMBUS_TEST enables Nimbus controller support.
For an independent build with web diagnostics, set `EXTRA_OS_CMAKE_ARGS="-DC64_ABORT_DIAG=ON -DC64_RUNTIME_DIAG=ON -DWEBDIAG=ON"` when calling the keyboard build script. For a custom build without Bluetooth, use the lower-level CMake options with NIMBUS_TEST=OFF, BT_KEYBOARD_CLASSIC=OFF and BT_KEYBOARD_DISCOVERY=OFF; the release wrapper deliberately enables Bluetooth.

Pass NINJA_JOBS=2 on a memory-constrained host. `SDK_CMAKE_ARGS` remains available
for platform-specific SDK tools. Existing `scripts/build-dual-boot.sh` and
single-machine CMake targets remain valid. The inherited setup command without
`--no-build` still uses the legacy combined-build output path; the commands above
are the recommended branded entry point.

The release firmware has sound controls and hides general web test traces and raw
controller readouts. Controller pairing, maps and reconnect remain visible. Existing saved
pairing, Wi-Fi and disk-save locations are unchanged. Clock frequency is 250 MHz.

## GitHub build artifacts and symbols

Each uploaded firmware artifact includes its UF2, matching `.elf` and `.elf.map`
files, `SOURCE_COMMIT` and `SHA256SUMS`. The combined artifact keeps the branded
UF2 at its root and the original component UF2/ELF/map files in `launcher/`,
`master/`, `beeb/`, `c64/` and `spectrum/`. Missing symbol files fail the job
before upload.

When checkpointing a hardware-tested build, download the entire artifact from
that same workflow run before its normal Actions retention period expires.
Extract it and run `sha256sum -c SHA256SUMS` from the artifact root, then preserve
the source at `SOURCE_COMMIT` alongside it. Use these original ELF/map files for
fault addresses; symbols from a later rebuild may not match the tested UF2.
This applies to future workflow runs and does not add symbols to older artifacts.

## v0.9.7 four-machine release

The release asset is the exact accepted combined UF2, BBC image
`ef10b18517385671`. The other machines and launcher match v0.9.6 byte for byte.
See [release notes](releases/v0.9.7.md) and [checkpoint](../checkpoints/beeb-videonula-20261204/README.md).

The release wrapper passes `BEEBJIT_ADAPTIVE_BANKS=ON` and
`PRESTO_NULA_DISPLAY_EXPERIMENT=ON` to **Beeb only**, through `BEEB_CMAKE_ARGS`.
The legacy option name is retained for compatibility; the tested palette output
is enabled in this release. The NuLA option must not be passed to other machines.
Frame skipping and the tested SRAM object placement use the BBC target defaults.
The Model B now embeds DFS 1.20, fetched from the pinned ROM source by setup.
NuLA diagnostics remain enabled in the accepted firmware. Rebuilding gives a
new source/image identity; do not replace a verified binary with a rebuild.

## v0.9.6 four-machine release

Uses the exact combined SD-save test UF2 accepted on hardware, Master image `c000d21e7fde4085`. The other three machines and launcher are byte-identical to v0.9.5. The plugin asset is unchanged. See [release notes](releases/v0.9.6.md) and [verified checkpoint](../checkpoints/master-sd-save-20261203/README.md). Source rebuilds produce a distinct image identity.

## v0.9.5 four-machine release

This release combines the accepted Master touchscreen payload with the unchanged v0.9.4 launcher and other three machine payloads. It preserves installed apps/settings/saves. The separate Elite Agent asset updates Solid Elite compatibility. See [release notes](releases/v0.9.5.md) and [checkpoint provenance](../checkpoints/master-touch-solid-elite-20261203/README.md). Source rebuilds are distinct from these hardware-accepted payloads.

## v0.9.4 four-machine release

The combined release UF2 is the exact image tested on Presto hardware. The C64
payload adds T64 automatic start in the BOOT menu. The launcher, Master, Beeb
and Spectrum payloads match v0.9.3 byte for byte. Source rebuilds can generate
different image IDs.

Keep APP and SAVE unset and use a fresh output directory for the recipe above.
Spectrum's fork is pinned in `src/cores/chips/UPSTREAM`. The asset fetch scripts
obtain the required ROMs and game images separately.

See the [release notes](releases/v0.9.4.md) for the firmware checksum.

## A3000 regression checks

Use the optional Elite Agent R40.5 source archive and its separately downloaded binary for the mock installer test. It exercises interrupted transfers, invalid headers, verification failures and selection of all three machine images. It makes no device writes.

```sh
bash tests/a3000/run.sh
bash tests/a3000/lcd_guard.sh
bash tests/a3000/slot.sh /path/to/elite-agent-R40.5 /path/to/elite-agent.bin
```

Set `A3000_ROM` and `A3000_ADF` to local media to extend the first command. The historical `tools/r39*_package.py` experiments are outside the release recipe and can include a slot overwrite. Use only the combined release wrapper for updates.
