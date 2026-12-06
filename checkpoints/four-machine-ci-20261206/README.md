# Four-machine CI build — hardware verified 6 December 2026

Source commit: `643d90a375ceef18ef54ac193d7ed2eb241799e6`.
[CI run 47705084807](https://github.com/andriodious/rp2350-8-bit-retro/actions/runs/47705084807): all 13 jobs passed.

Andy reported all four machines passed after the planned flash/power cycle,
image-ID confirmation, touch input, sound, menu resume and save/load checks.
This is user-reported hardware validation; no new status samples were supplied.

The exact original combined UF2 and matching source/ELF/map files are preserved
in [v0.9.9](https://github.com/andriodious/rp2350-8-bit-retro/releases/tag/v0.9.9).
See [release notes](../../docs/releases/v0.9.9.md) for image IDs and asset details.
UF2 SHA-256: `2c19d98af5d014a185757aaf46bb5677c0f22a0bf02317dfbb528377058e9be2`.

Downloaded CI archives and internal checksums were verified. Each ELF flash
load segment matches its component UF2. Key map addresses agree with the ELF,
and the launcher plus four component UF2s reproduce the combined file exactly.
The source bundle restores to the tested commit and all 803 source archive
files match its Git blobs.

This checkpoint is distinct from the earlier hardware-tested PR #8 build at
`20e95699471039541412be10a8128fa5a375967b`. That checkpoint, published v0.9.8,
and all earlier checkpoints remain unchanged.
