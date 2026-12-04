# BBC Micro bank-switch test

Image: `877bced4b1c42da7`. Hardware performance and gameplay correctness are not yet verified.

Master uses kc-beeb, whose remap_sideways updates page pointers. BBC Micro uses beebjit with a flat memory window, 16 KB outgoing/incoming copies, and JIT invalidation. This candidate changes only JIT metadata invalidation: move the per-byte work into jit_metadata.c, use direct array access, and keep conservative per-page markers so already-empty pages can be skipped. The marker storage adds 256 bytes to the metadata object. All pointer/block setter paths mark their page; only full-page clearing resets it. Partial ranges remain marked. Thumb-2's generated write path reads the pointer table to patch code, and does not populate that table behind these setters.

Bank contents, copying, compiler flag clearing, code-update brackets and invalidation ordering are unchanged. This deliberately does not retain translations across banks, which requires a more extensive bank-identity and self-modifying-code design.

Validation: 1,000 randomized differential sequences compare the old loop with the new production metadata routine, checking the entire pointer/block state and exact ordered code-patch addresses. Includes full-address-space, bank, partial, empty and upper-boundary ranges, dynamic/no-code pointers and repeated population/clearing. AddressSanitizer and UndefinedBehaviorSanitizer passed. These tests stub executable-code patching; they do not execute the Thumb-2 JIT. The RP2350 Release build succeeds. Shared and BBC-specific SD-saving host tests pass.

Native unsanitized microbenchmark (10,000 invalidations including population):

| JIT population | Old | New | Ratio |
|---|---:|---:|---:|
| Empty | 0.336850 s | 0.000874 s | 385x |
| 32-byte | 0.342730 s | 0.003290 s | 104x |
| Full bank | 0.817572 s | 0.697588 s | 1.17x |

These measure only the metadata workload on the host. They do not predict Solid Elite frame rate, RP2350 PSRAM cost or remaining recompilation overhead. Compiler flags and bank copies still incur their existing costs.

The combined UF2 preserves the launcher, Master, C64 and Spectrum payloads from the SD-saving candidate byte-for-byte, and includes that candidate's BBC SD-saving support. No application-slot or settings blocks are written. Published v0.9.6, verified checkpoints and the earlier SD-saving UF2 remain unchanged.

Hardware test: flash, power cycle, select BBC Micro and confirm the image ID. Load the same Solid Elite BBC Micro SSD; compare the commander screen and flight with turbo off. Send /api/status at each settled scene. Check graphics, sound, input and menu resume. Then check original Elite and save/reload from an SD SSD (wait for a completed sd_save commit before reboot). Treat any speed increase as provisional until these correctness checks pass.
