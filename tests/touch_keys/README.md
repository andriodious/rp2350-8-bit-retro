# BBC scan-aware touch and Spectrum idle audio — 4 December 2026

Based on v0.9.7 and the preceding four-machine touchscreen candidate. Master
image 9393f8b85baac74f and C64 image 29073e85857cbef4 passed hardware testing and
are preserved byte-for-byte. Spectrum's keyboard also passed; its new payload
changes audio only. BBC's earlier fixed 200 ms tap passed Solid Elite but skipped
a title screen in built-in Elite. The final combined candidate was subsequently confirmed by the user: **all passed**.
See the [verified checkpoint](../../checkpoints/touch-keyboard-spectrum-silence-20261204/README.md).

## General BBC touch rule

There are no application identities, disc-name checks or game addresses in the
implementation. Observe when the emulated keyboard's selected matrix position
reports the touch key pressed. Release at the following API frame, subject to a
two-frame minimum hold (40 ms). An unscanned tap times out at ten frames (200 ms).
The observation is a matrix selection, not proof that application code has acted
on the key. It does not change the matrix or synthesize extra presses.

SHIFT and CTRL remain held with their associated key; the shortened key-up also
releases its modifiers in the same frame. Physical key ownership and web/USB
three-frame timing remain intact. Master/C64/Spectrum touch timing is unchanged.

A fixed-duration comparison demonstrated why the same long press is unsuitable:
100 tested phases per case, in emulated time:

| Hold | Built-in Elite | Solid Elite |
|---|---|---|
| 100 ms | 100 accepted, no skips | 38 missed |
| 120 ms | 15 skipped the second title | 26 missed |
| 140 ms | 40 skipped the second title | 14 missed |
| 160 ms | 64 skipped the second title | 3 missed |

## Local verification

- Actual BBC API queue and native emulator: 300 N phases each for built-in and
  Solid Elite (1000–1049, 1500–1699, 2000–2049). All 600 reached the Krait and
  left that screen waiting. The same generic rule was used in both cases.
- 50 real MOS/BASIC phases: queued A, A, shifted 1, plain 1 produced exactly
  `AA!1`, proving repeated keys and modifier release. CAPS LOCK keeps shifted
  letters uppercase on this BBC ROM, so punctuation tests SHIFT explicitly.
- Solid Elite N/SPACE/F0 reached flight. Commander E.AA saved and loaded from a
  private SSD copy on a fresh emulator boot, returning to the waiting Krait.
- ASan/UBSan queue tests: all four machines, mixed touch/web, modifiers, repeated
  taps, BREAK, Spectrum joystick, BBC early scan, late scan and unread timeout.
- Four-machine menu tests and existing Bluetooth ownership, persistence,
  reconnect, keyboard, mappings and Wi-Fi startup tests passed.
- BBC firmware configuration matches the preceding candidate. Linked BSS is
  unchanged; text grew by 248 bytes. No graphics/JIT/pacing changes were made.

`beeb_scene.py --reuse-phase-results` validated the 200 Solid phase dumps from
that 600-case sweep; its flight/save/load cases ran again. It does not claim to
rerun those 200 phases. Sweep scripts and results are in the evidence archive.
Native checks cannot establish board-specific JIT or physical touch behaviour;
the subsequent user hardware pass covers the reported scenarios, not every game.

## Spectrum idle audio

Uses the C64 steady-sample detection and smooth PWM-carrier ramp. After 4096
unchanged samples, a 1024-sample ramp takes the output to zero. Changing samples
wake it with the same ramp. Explicit mute fades out; starvation alone does not
count as sustained silence. Spectrum gain, sample timer and keyboard timings
are unchanged. The short attack attenuates very short beeps, as in the C64 rule.

`python3 tests/spectrum/audio_test.py` exercises the complete Spectrum driver
with mocked peripherals under ASan/UBSan, both diagnostic configurations. It
checks all signed 16-bit samples at volumes 0–200 against the original gain,
stereo averaging, DMA buffers, wrap/overflow, mute, silence and DC levels,
resumed audio, starvation, and a short beep. Both configurations pass.
Linked Spectrum text grew by 320 bytes and BSS by 24 bytes; no allocation was
added. The user subsequently confirmed the Spectrum listening test passed on Presto.

## Build and packaging

Only BBC and Spectrum are rebuilt. The combined UF2 retains the hardware-tested
Master/C64 partitions and launcher exactly. It writes no app/settings/save region.
The package contains the source, patch, symbols, build configuration, identities,
checksums and local evidence. The exact accepted UF2 is promoted to v0.9.8; old assets and tags are preserved.
