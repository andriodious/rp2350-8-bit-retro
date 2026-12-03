# Verified Master SD saves — 3 December 2026

Base: v0.9.5 (39f1e70df2c89f43b69f315d3a1abfc2b8db09f7).
Master image: `c000d21e7fde4085`.
Combined UF2 SHA-256: `306d141c649eacf99bba91c8993f88b21b444a4db210bf1a23554052465dce68`.

User verified a Solid Elite commander saved to SD, then loaded correctly after a
power cycle with the correct credits, equipment and location. Status before
restart showed enabled=true, pending=false, error=null, commits=1; after restart
commits=0 as expected. The existing Solid Elite agent was retained.

Host I/O failure, retry, image expansion and pacing tests passed. The actual
Master disk codec round-tripped the supplied short Solid Elite image. Previous
menu and framebuffer tests passed. Beeb, C64, Spectrum and launcher bytes are
identical to v0.9.5; app/settings/save flash regions are not written.

Release uses the exact tested UF2, not a rebuilt or relabelled payload. Its source
identity remains v0.9.5-dirty. See docs/master-sd-saving.md for scope and recovery.
