# Verified BBC VideoNuLA and performance checkpoint — 4 December 2026

Accepted BBC image: `ef10b18517385671`. The combined UF2 is published unchanged
as the v0.9.7 release asset. SHA-256:
`efef19ebcf7fbe3cffd379be6044038c55d65ba68e334e08c89cba859e2acec3`.
Its embedded source string remains `source archive`; the accepted firmware is
not rebuilt or relabelled. Launcher identity is recorded in manifest.json.

Lander VideoNuLA options 3 and 4 both ran at 99% speed with clean colours,
display and sound confirmed by the user. Free SRAM stayed at 17,968 bytes.
No refill misses occurred. Option 3 reached three cumulative resyncs and one
missed frame; the final 43-second sample added neither. The occasional resync
remains unexplained. See hardware-validation.json for the measured counters.

The BBC payload includes the previously tested Solid Elite bank/JIT performance
and clean-graphics fixes, clean disc-cache reclamation, and SD SSD persistence.
The launcher and Master, C64 and Spectrum slots match v0.9.6 byte for byte.
App, settings and save flash regions are excluded. Earlier releases and tags
are preserved. See LOCAL-TESTS.md and the retained local regression results.
