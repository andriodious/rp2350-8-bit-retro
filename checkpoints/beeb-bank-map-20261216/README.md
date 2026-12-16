# Presto Model B bank mapping · 16 December 2026

Hardware-tested reference for Solid Elite on the BBC Micro Model B. The combined UF2 uses Model B image `e2648dc69265869f`. The release remains v0.9.9.

## Hardware observations

Elite Agent `bbc-auto-20261215` loaded JAMESON from the Solid Elite disc. The tester confirmed the display looked good. This run covered the Model B only.

Across 137.9 seconds including load transitions and turbo, direct mapping handled 107,040 bank selections and 180 selections copied 16 KiB. During the last 33 seconds of normal flight, the samples showed 99–100% speed, 19,538 mapped selections and no full copies. None of the 423,424 rows in that interval registered as late. The BBC split position changed eight times. Turbo suspends frame locking, so its row counts need separate interpretation.

The [hardware samples](hardware-e2648dc69265869f.csv) contain cumulative counters. The [interrupt trace summary](irq.log) records four late splits in 2,323 local mode changes. The game masked interrupts during its keyboard scan. The interpreter and JIT agreed on the timing.

## Source and verification

All five component ELF load images matched their UF2 data. Linker map addresses agreed with the corresponding ELF symbols. Recombining all 15,240 blocks reproduced the hardware-tested file byte for byte. Its SHA-256 is `60db2f6c080d4eaed081549980b85184ab2e9b806cadde99f123694a1507d845`.

The [manifest](manifest.json) identifies the source commit and image for each component. The [checksums](firmware.sha256) cover the original firmware and symbols retained in the local checkpoint. The launcher, C64 and Spectrum came from the [v0.9.9 CI build](../four-machine-ci-20261206/README.md). The BBC source commits preserve the release documentation and use an example address in the flash inspection guide. Their build sources match the local snapshots.

The Model B build used the [feature preset](preset.sh) with PRESTO_BEEB_FAST_READS, BEEBJIT_BANK_COPY_TRIAL and BEEBJIT_HOT_MAP enabled. These are opt-in settings. A standard CI build can produce different firmware.

The [Cortex-M33 comparisons](compact-compare.log) matched traces, final memory and pixels across five scenarios. Separate desktop checks matched 75,500 frames, 776 disc commands and seven SSD outputs, including commander reloads in both Elite variants.
