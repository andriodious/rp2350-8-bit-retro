# Verified touch keyboard and Spectrum silence checkpoint — 4 December 2026

The user confirmed **all passed** on Presto and approved release v0.9.8.
This records the exact combined UF2 tested, without rebuilding or relabelling it.

UF2 SHA-256: `406349f57511c8ed48a4c77b381ed5bd9cdb1045d143c72faef0690c83d6a71a`.

| Machine | Accepted image |
|---|---|
| BBC Model B | `171954b9826448e9` |
| BBC Master | `9393f8b85baac74f` |
| C64 | `29073e85857cbef4` |
| Spectrum | `16c7ee385f0bc8ff` |

BBC touch release observes keyboard matrix scanning, with a two-frame minimum
and ten-frame timeout, without identifying applications. Master/C64/Spectrum
retain their tested touch durations. Spectrum gains the C64-style fade to zero
PWM output during silence, with its original gain and timer retained.

The Master/C64 payloads and launcher match the preceding hardware-passed
candidate byte-for-byte. No app, settings or flash-save region is written.
Earlier releases, checkpoints and tags are unchanged. LOCAL-TESTS.md preserves
the pre-hardware test report; hardware-validation.json records later acceptance.
Source-build symbols and the complete local evidence archive accompany v0.9.8.
