# A3000 bench notes

[Back to the story](README.md) · [Star Fighter 3000](#star-fighter-3000) · [Classic pilot](#classic-pilot) · [Repair and exploration trials](#equipment-recovery-and-exploration) · [PilotLog](#two-jamesons-on-one-floppy) · [Docking and diversions](#docking-and-diversions) · [Drive 4](#drive-4-and-the-ripples) · [Elite on Presto](#elite-at-relaes) · [Explorer on the Mac](#a-postcard-from-ribiso) · [Neural nets](#two-neural-nets-in-a-cobra) · [B97 flights](#seven-and-a-half-rolls) · [Elite Link](#elite-link)

These are the figures behind my graphs, from 16 December 2026 to 2 January 2027. Codex was my main programmer and tester. I used the Presto's USB reports for timings and its web panel to check the final flight and card writes. Codex also ran the emulator on the Mac from known starting states. I've labelled those replays separately. The early `v` numbers identify stand-alone experiments, `R` identifies integrated firmware and `B` identifies an Elite Agent build. They aren't GitHub release numbers. See the [v0.9.16 release notes](../releases/v0.9.16.md) for the published firmware. I label later experimental versions separately.

**What the clocks measure**

| Test | Clock | Useful comparison |
|---|---|---|
| CPU loops and boot | Elapsed time on Presto | Same program or same guest checkpoint |
| Flight demo | Guest steps divided by elapsed time on Presto | Same portion of the same disc demo |
| R27 individual changes | Virtual timer with instruction counting on a Cortex-M33 model | Which code saved work in which scene |
| Draw | Mac process CPU time | Paired replays of the same desktop operation |
| Classic | Time inside the emulated machine, including unsuccessful attempts | How much of the score reached the disc per hour of play |

## ARM2 and first boot

The 250 MHz Presto ran each CPU workload three times per reported row with the LCD on. `+V` means a second core reading 80 KiB of external memory per simulated frame at about 50 Hz. The board printed throughput to two decimal places, truncating the last digit. Units are **millions of fetched instruction slots per second**. A failed ARM condition still consumes a slot.

| Test | Slots | v3 | v4 | v5 | v6 |
|---|---:|---:|---:|---:|---:|
| Mixed instructions | 5,898,240 | 1.79 | 3.78 | 3.91 | 4.07 |
| 16 blocks that fit | 4,325,376 | — | — | 5.55 | 5.37 |
| 32 conflicting blocks | 4,325,376 | — | — | 1.33 | 5.39 |

Both layouts scored 4,321,152 hits on the fitting test. On the conflicting one v5 evicted 49,104 lines and scored zero hits. With v6 there were no evictions and 4,316,928 hits. Both produced the same accumulator and checksum. The conflict case deliberately stresses the index.

The boot timer ran to **140 million guest steps** with the same RISC OS 3.11 desktop checksum, `DC56F9BC`. It excludes loading the ROM, board and radio initialisation, and the subsequent mouse test. Elapsed seconds below come from `boot_us`.

| Prototype | Seconds | Seconds saved over previous run | Main change |
|---|---:|---:|---|
| v9 | 122.882093 | — | Desktop baseline |
| v10 | 31.092843 | 91.789 | Bounded countdown, timer polling and task-list loops |
| v10.1 | 30.785293 | 0.308 | Supervisor stack write-back fix |
| v11 | 21.315408 | 9.470 | Larger decode cache, transfers and bookkeeping |

The separate 12-million-step Apps sequence took 10.328864 s on v10.1 and 4.830990 s on v11. For the later desktop work see the [R39Z and R40 paired Draw results](../a3000-r40-desktop.md).

## Star Fighter 3000

### Fifteen builds on the Presto

For my flight comparison I used the same rule for each USB log. Start with the first continuous Mode 13 run with disc CRC `b894e371` and 268 reads. Sound was on, with volume setting 3 through R31 and 4 from R32. The pilot was inactive. The first qualifying report is the starting point. Reports are roughly 1.5 seconds apart.

1. Accumulate successive differences of `steps` and `host_us` modulo 2³² to handle counter wrap.
2. Interpolate elapsed time linearly at 2,691,000,000 and 2,987,872,000 guest steps. The last 296,872,000 steps are the final section.
3. Divide the target time by measured seconds and multiply by 100. At the emulator's eight-million-step target, that's 373.484 s for the full window and 37.109 s for the final section.
4. Subtract each elapsed time from its predecessor for the savings chart. A negative saving means the new run took longer.

| Build | MHz | Elapsed s | Saved s | Full window | Final section | Change under test |
|---|---:|---:|---:|---:|---:|---|
| R25 | 250 | 546.7383 | — | 68.31% | 52.61% | Texture and geometry baseline |
| R26 | 250 | 537.2484 | 9.49 | 69.52% | 53.82% | Vertex division and geometry |
| R27 | 250 | 514.5915 | 22.66 | 72.58% | 56.81% | Physical page checks, dispatch and tile reuse |
| R28 | 250 | 494.2184 | 20.37 | 75.57% | 61.11% | Condition codes, rotation and clipping |
| R29 | 266 | 426.2813 | 67.94 | 87.61% | 74.70% | Clock, decode lookup, translations and projection |
| R30 | 266 | 406.5868 | 19.69 | 91.86% | 78.70% | Span setup and stores |
| R31 | 266 | 388.8117 | 17.78 | 96.06% | 87.31% | Vertex batches, masked columns and short plots |
| R32 | 266 | 386.6479 | 2.16 | 96.60% | 88.91% | Map scans and sprite clipping |
| R33 | 266 | 385.7430 | 0.90 | 96.82% | 89.42% | Indexed reads |
| R34 | 266 | 385.4012 | 0.34 | 96.91% | 90.10% | Colour and display changes |
| R35 | 266 | 385.5449 | −0.14 | 96.87% | 89.97% | Text clarity and greyscale |
| R36 | 266 | 382.4356 | 3.11 | 97.66% | 92.51% | Arithmetic and dispatch |
| R37 | 266 | 381.8423 | 0.59 | 97.81% | 93.00% | Geometry and early exits |
| R38 | 266 | 381.1731 | 0.67 | 97.98% | 93.38% | Boot display fix and further tuning |
| R39 | 266 | 379.7750 | 1.40 | 98.34% | 94.74% | Reused translations on byte transfers |

These are single runs. Sampling phase, work mix and timing noise matter, especially near the end of the series. A change of a few tenths of a second is a poor basis for ranking two ideas. The early 16.3% busy scene and the first 90 seconds of profiling cover different intervals and are excluded.

**Clock control.** With R26 alone at 266 MHz the same window took 513.4116 s, giving 72.75% overall and 57.20% at the end. The 250 MHz row above gives 69.52% and 53.82%. This comparison measures the clock effect on R26. Subtracting it from a different build's gain would assume that both versions respond identically to the clock.

### Where R27 saved instructions

Each local QEMU `mps2-an505` replay ran 12 million guest steps with Cortex-M33 Thumb code, `-O3`, audio enabled and instruction counting. Entries are throughput changes relative to R26, calculated as (baseline ticks ÷ trial ticks − 1) × 100. The first two changes were tried separately. Each subsequent row includes the preceding combination.

| R27 change | Scene 4 | Scene 10 |
|---|---:|---:|
| Filter by physical code page only | +2.38% | +4.66% |
| Batch ROM fetch counts only | +4.04% | +2.33% |
| Both | +6.63% | +7.22% |
| Add end markers | +8.15% | +8.11% |
| Also reuse tile bases | +8.15% | +9.21% |

The model omits contention for external RAM, flash and display access on the board. For the complete change the timer counts fell from 9,677,747 to 8,948,502 in scene 4 and from 4,881,421 to 4,469,607 in scene 10. Registers, RAM hash, video register, RAM read and audio counts agreed at checkpoints.

### After playing Elite

The [warm start experiment](README.md#why-playing-elite-cost-star-fighter-48-seconds) used a different disc history. It timed the same number of steps after leaving Elite without resetting RISC OS. R46d took 430.034 s and R47a took 381.590 s. The first demo began with 297 reads on R46d and 293 on R47a, in each case 26 reads after the intro. These are separate from the R25–R39 series. The first nine sections are 299 million steps apiece. The last is 296,872,000. Savings use the underlying times before rounding.

| Section | R46d | R47a | Seconds saved |
|---:|---:|---:|---:|
| 1 | 99.24% | 99.25% | 0.007 |
| 2 | 93.00% | 99.23% | 2.520 |
| 3 | 91.31% | 96.76% | 2.308 |
| 4 | 97.33% | 97.48% | 0.060 |
| 5 | 92.67% | 97.04% | 1.813 |
| 6 | 99.18% | 99.15% | −0.013 |
| 7 | 89.40% | 96.77% | 3.183 |
| 8 | 85.49% | 100.00% | 6.341 |
| 9 | 56.28% | 99.94% | 29.014 |
| 10 | 86.50% | 93.49% | 3.210 |

R47c at 266 MHz, volume 8 and Classic B68.2 in Manual measured **98.359%** in the first 293-read window and **98.374%** on the 458-read repeat. The first result includes about 0.635 s of plugin callbacks. The silent queue emptied once at the disc change. During the subsequent 38 min 14 s there were no new audio drops, stalls, late DMA events, faults or disc errors. This entire interval is excluded from pilot results.

## Classic pilot

### Same starting grid, six builds

I compared the six-leg patrols Codex ran on my Mac by matching the saved commander and launch delay. Where an identical control occurred in two comparisons, I counted it once. The intersection of the six sets has **24 starts**. Each version completed all six saves on each of those starts, for 144 saves per version. B62 and its B62.1 control use the same pursuit logic. B62.1 added turbo during loading and recovery after death.

| Starting system | Banked points | Launch delays in guest frames |
|---|---:|---|
| Lave | 36 | 75, 110, 160, 311, 544 |
| Lave | 68 | 118, 163, 332, 377, 505, 519, 595 |
| Riedquat | 29 | 99, 134, 168, 488, 556, 581 |
| Riedquat | 60 | 66, 190, 204, 329, 420, 599 |

Rates pool the totals. Divide the **increase in banked score** by total emulated hours, including deaths and reloads. Divide deaths by the same hours. For the trigger measure divide bursts associated with damage by all bursts. One burst can contain several laser pulses.

| Classic | Banked gain | Guest hours | Points/h | Deaths | Deaths/h | Bursts | With damage | Share |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| B60 | 212 | 18.058139 | 11.74 | 91 | 5.04 | 10,635 | 1,040 | 9.78% |
| B61.2 | 270 | 16.849478 | 16.02 | 78 | 4.63 | 5,735 | 1,259 | 21.95% |
| B62 | 285 | 15.510044 | 18.38 | 74 | 4.77 | 3,616 | 1,264 | 34.96% |
| B63 | 377 | 13.782333 | 27.35 | 30 | 2.18 | 3,525 | 1,300 | 36.88% |
| B64 | 483 | 13.124789 | 36.80 | 23 | 1.75 | 4,420 | 1,519 | 34.37% |
| B65 | 471 | 13.301317 | 35.41 | 30 | 2.26 | 3,941 | 1,588 | 40.29% |

These are development cases. The pilots can meet different opponents once their inputs diverge. On the larger 47-start B64/B65 comparison, the paired 95% bootstrap interval for the change in points per hour ran from −14.0% to +8.5%. There's no clear points winner between those two. The share of bursts associated with damage increased by 5.97 percentage points, with a paired interval of +4.11 to +7.83.

The later B68.1 **hardware** example is a single session. 92 banked points in 8,587 emulated seconds gives 92 × 3,600 ÷ 8,587 = **38.57 points/h**. The separate 9,800-point local campaign used several controllers and selected launch timings. Neither belongs in the matched comparison.

### Docking replay

The line in [Please wait for the ship in front](README.md#please-wait-for-the-ship-in-front) follows the same hull in the local B62.1 replay from frame 48,657 to 48,747. The gap is the difference in forward positions in game units. The graph uses every frame. Here are samples, including the frame when the new pilot first braked.

| Guest frame | Frames relative to old impact | B62.1 gap |
|---:|---:|---:|
| 48,657 | −90 | 953 |
| 48,667 | −80 | 898 |
| 48,677 | −70 | 827 |
| 48,680 | −67 | 793 |
| 48,687 | −60 | 738 |
| 48,697 | −50 | 635 |
| 48,707 | −40 | 530 |
| 48,717 | −30 | 425 |
| 48,727 | −20 | 320 |
| 48,737 | −10 | 215 |
| 48,747 | 0 | 110 |

B65 first braked at frame 48,680 with 793 units left. B62.1 first applied its normal brake at 48,796. The graph does not extrapolate the B65 trajectory after it changed the controls.

The separate B67/B68 comparison used 48 matching four-leg starts and included cases used during development. Both completed 192 saves and 48 cold reloads. The final-approach counter recorded 10 destructive collisions on B67 and 2 on B68. It misses lesser contacts and doesn't identify the direction of travel. The two pilots died 26 and 27 times overall.

## Equipment recovery and exploration

[Back to the flight tests](README.md#the-long-way-to-the-shops)

The following comparisons use different starting conditions from the six Classic versions in the earlier graph. In all these tables, points are the increase in the score saved on disc. Rates use total points × 3,600 divided by total emulated seconds. A cold reload means starting again and reading the saved commander from the disc image.

### B68.5 and the information page

I wanted to know what would happen if *Elite* missed the first request for planet information. Codex ran six two-leg replays on my Mac, then repeated each one with the first F7 keypress deliberately dropped. Each group had 12 opportunities. The pilot saw the heading after 5 frames normally and after 55 with the missed key. It then held the page for a further 500 frames. At 50 frames per emulated second that gives ten seconds on screen. Checks of the active screen memory at about 2 and 9.8 seconds passed on all 48 samples.

Dropping every F7 caused two retries, one reported miss and a return to the normal course check. A persistent wrong destination prevented launch. [Independent checks on the two Presto displays](../releases/v0.9.13.md) confirmed the right page with B68.5. Neither board needed a retry in that test, so recovery from a lost key is a Mac result.

### A Cobra without missile defence

For my repair trials Codex prepared two disposable commander discs with electronic countermeasures (ECM) missing and varied the delay before launch. Each of ten matched starts covered three saved legs. The control used eight fully equipped starts with two saved legs apiece. Every run finished with a successful cold reload. Runs where only the contents of memory had been changed were excluded.

| Starting equipment | Classic | Starts | Saves | ECM replaced | Banked gain | Guest seconds | Points/h | Deaths |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| Missing ECM | B68.5 | 10 | 30 | 0 of 10 | 24 | 19,820 | 4.36 | 45 |
| Missing ECM | B69 | 10 | 30 | 10 of 10 | 67 | 10,396 | 23.20 | 6 |
| Full | B68.5 | 8 | 16 | Already fitted | 41 | 4,662 | 31.66 | 1 |
| Full | B69 | 8 | 16 | Already fitted | 41 | 4,662 | 31.66 | 1 |

B69 changed both steering and the choice of route when damaged. The ten starts compare the whole recovery policy. They don't isolate either change or establish a general combat multiplier.

**The extra turn.** None of the ordinary trials above triggered it. To provoke a stalled chase, the test program prevented firing for a fixed interval. Both variants retained the same equipment and repair changes.

| Trigger disabled | Paired starts | Banked gain without / with turn | Deaths without / with turn |
|---|---:|---:|---:|
| 460 frames | 6 | 7 / 7 | 1 / 1 |
| 740 frames | 10 | 22 / 21 | 0 / 0 |

**The physical repair trip.** One Presto started B69 with 1,541 banked and no ECM. It reached 1,550 at Lave, died twice on attempts to reach Leesti, eventually replaced the ECM, saved and resumed patrol. At the end of this session it had 1,566 banked after eight saves, four deaths and four reloads. Its 25 points in 2,845 emulated seconds give 31.63 points/h. This single outing is independent of the Mac comparison. The other Presto had different starting equipment and encounters. Its time running Star Fighter was excluded.

### Leaving the station

Only damaged ships on a repair trip try B70's departure turn. It lasts at most 90 frames, or 1.8 emulated seconds, after clearing the departure lane. Three selected B69 countdown deaths were all avoided in replay. Codex then ran 32 fresh paired starts from two separate test discs at 1,550 and 1,551 points without ECM. These are synthetic commanders, independent of the physical board.

| Mac replay | ECM restored | Cold reloads | Banked gain | Guest seconds | Deaths |
|---|---:|---:|---:|---:|---:|
| B69 | 32 | 32 | 23 | 9,164 | 2 |
| B70 | 32 | 32 | 23 | 9,271 | 1 |

One fewer death alongside 107 extra seconds is too little evidence to call this a general improvement. The unchanged ten three-leg repairs and eight equipped pairs reproduced the B69 totals in the first table.

### Where Explorer actually went

[See the map](README.md#is-there-anywhere-else-in-this-galaxy). Both versions used Explorer for three paired ten-save runs on the Mac. The starting commanders were at Lave with 36 or 68 points and Riedquat with 60. Their launch delays were 189, 414 and 494 frames respectively. B70 here denotes the experimental first-chart planner. The board tests started in Classic.

| Planner | Start | Different destinations reached | Different systems saved in | Banked gain | Guest seconds | Deaths |
|---|---|---:|---:|---:|---:|---:|
| B69 | Lave, 36 | 5 | 5 | 16 | 2,837 | 1 |
| B69 | Lave, 68 | 5 | 4 | 16 | 3,658 | 4 |
| B69 | Riedquat, 60 | 5 | 5 | 25 | 2,994 | 1 |
| B70 trial | Lave, 36 | 11 | 10 | 16 | 3,019 | 1 |
| B70 trial | Lave, 68 | 10 | 10 | 15 | 3,124 | 0 |
| B70 trial | Riedquat, 60 | 13 | 10 | 8 | 2,755 | 3 |

My map uses the planner's first-chart coordinates and counts a system once across all three runs, even if several commanders went there. Each square or circle is a completed hyperspace arrival. Each time the save counter went up, the test also recorded the most recent destination. B69 reached five different systems and saved at five. The new planner reached 18 and saved at 17. All six commanders passed cold reload. A flight that ended in a death could still add an arrival. Drawing a straight line between successive arrivals could imply a jump that never took place after a reload.

B69 banked 57 points in 9,489 seconds (21.63/h) and the B70 planner banked 39 in 8,898 (15.78/h). Separately, two 26-leg B70 trials reached 24 and 26 different systems and both reloaded successfully. None of these comparisons establishes exploration or galactic travel on a physical Presto.

**On the two Prestos** the B70 pilot was Classic. One commander reloaded at 1,683 and saved at 1,684. The other reloaded at 1,566, died, recovered the saved score and went on to bank 1,568. Both boards reported writes to the card. These short runs check continuity across the plugin change. They tell me very little about combat rates.

## Two Jamesons on one floppy

[Back to the PilotLog story](README.md#two-jamesons-on-one-floppy)

I kept three tests separate. The image of `!PilotLog` is a Mac replay with two visits and seven points. The timing runs used a spare microSD card on a Presto with R49-M6 and Classic B70.1-log at 266 MHz. The [five-machine release check](../releases/v0.9.14.md) used the RC1 image published as v0.9.14 and the separate [B70.1 Guard package](https://github.com/andriodious/elite-agent/releases/tag/acorn-b70.1-guard). The latter reached PilotLog #52 at Lave. The BBC Master commander loaded afterwards was a separate save.

### Two mounts of the same writable disc

Each row is a successful save recorded over USB. The total covers the four storage stages, excluding the game's own Save As dialogue and the flight. Write and sync is one of those stages. The remaining time includes checking the source, comparing all 800 KiB of the new image with memory and putting the verified file in place.

| PilotLog | System | Banked points | Written | Write and sync | Total |
|---|---|---:|---:|---:|---:|
| #11 | Leesti | 11 | 800 KiB | 1.547197 s | 2.852740 s |
| #12 | Lave | 11 | 800 KiB | 1.542497 s | 2.889909 s |
| #13 | Leesti | 13 | 8 KiB | 0.055459 s | 1.379433 s |
| #14 | Lave | 13 | 800 KiB | 1.547040 s | 2.850172 s |
| #15 | Leesti | 13 | 800 KiB | 1.554244 s | 2.927095 s |
| #16 | Lave | 13 | 8 KiB | 0.055667 s | 1.414187 s |

Four full writes averaged 2.879979 s. Two partial writes averaged 1.396810 s. I make that **51.5% less elapsed storage time**. The 99% reduction is in image data written, from 800 to 8 KiB. The earlier R45c test reported 5 KiB for a different group of changed blocks. The firmware does not assume that a save is always the same size.

I waited for completed writes before switching off after #13 and #16. On each cold start the pilot loaded the right record before making another save. These are clean power cycles. They don't establish what happens if power fails during a write. [Matching the final commander](../../src/machines/a3000/pl_live.c) · [Preparing the reader on disc](../../src/machines/a3000/pilotlog_sd.inc)

Between those two sets of saves I ran the same 2,987,872,000-step *Star Fighter 3000* demo after *Elite*. R49-M6 with B70.1-log in Manual took 379.748 s (98.350%). The earlier R47c with B68.2 in Manual took 379.714 s (98.359%). The plugin and volume differed, and the stable demo read counts were 293 and 268 respectively. I used the same guest work, interpolating the last sample. The 0.034 s difference tells me very little. Neither interval counts towards the pilot's combat score.

### A lost key on the BBC

The original Master replay lost the J and logged a successful load at zero tally. Codex checked 20 local cases across the Master and Model B. In all 13 failed loads the entire disc image was unchanged. Both retry tests went on to save and reload JAMESON at Elite rank. The test binary matched the published [Guard plugin](https://github.com/andriodious/elite-agent/releases/tag/acorn-b70.1-guard) byte for byte. The [release test on the Master](../releases/v0.9.14.md) loaded an existing Deadly commander. That test didn't deliberately lose a key.

## Docking and diversions

[Back to the station](README.md#why-did-the-acorn-slow-down-at-the-station) · [The Classic route test](README.md#a-season-ticket-to-riedquat)

### Where did the time go?

On the earlier R49-M6 spare-card run I used sustained music before each save to find three approaches. I dropped the first and last samples of each music interval. The middle sections averaged 94.46%, 85.62% and 88.86% in order of saves #14–16. In the lowest Leesti sample (58.54%), guest execution took 91.76% of wall time and pilot callbacks 0.93%. The mixer runs on the other core. I can't attribute every remaining cycle to it.

For the R50a code comparison Codex ran the Cortex-M33 processor and bus code in QEMU on my Mac. The three flights with B70.1-log covered 119 windows and 471,360,000 ARM2 steps. The estimated M33 instruction count fell from 6,719,558,800 to 6,234,724,800 (**7.22% less work**). R50a included the edge loops, line setup and a keyboard load, so I can't assign that saving to the edges alone. QEMU doesn't reproduce the Presto's memory stalls or competition with the display. The [edge handler](../../src/machines/a3000/edge.inc) checks the instruction signatures again after writes to their 4 KiB page.

### What I measured on the Presto

These are development builds of the A3000 with **Classic B71b-log** on one Presto at 266 MHz. The public v0.9.14 and B70.1 Guard pairing was tested separately. I kept the same board, overall volume of 8%, docking tune at 50% and pilot settings. For each successful approach I used the nine complete intervals of roughly 1½ seconds before the recorded change from the game's Mode 13 display to the desktop. I excluded the crossing interval, saving, deaths and earlier go-arounds.

| A3000 test build | Destinations in order | ARM2 steps | Wall seconds | Overall | Lowest single interval | Time lost |
|---|---|---:|---:|---:|---:|---:|
| R50a | Orerve, Riedquat, Lave | 291,652,800 | 40.509169 | 90.00% | 67.56% | 4.053 s |
| R50b | Riedquat, Orerve, Riedquat | 307,290,400 | 40.510183 | 94.82% | 80.90% | 2.099 s |
| R50c | Riedquat, Orerve, Riedquat | 310,420,000 | 40.511645 | 95.78% | 84.01% | 1.709 s |

I divided total guest steps by eight million and then by elapsed seconds. Time lost is elapsed seconds minus the time those steps would have taken at the target speed. Each point below pools the three intervals at the same position. That smooths out the lowest individual sample. The position is relative to the desktop change, so the ship needn't be in exactly the same place on each flight.

| Build | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| R50a (%) | 99.27 | 99.34 | 98.04 | 93.80 | 70.17 | 73.98 | 88.00 | 94.86 | 92.51 |
| R50b (%) | 100.01 | 99.80 | 99.46 | 99.01 | 87.93 | 86.71 | 92.83 | 95.28 | 92.33 |
| R50c (%) | 99.23 | 100.68 | 99.12 | 99.86 | 94.42 | 86.02 | 93.70 | 96.59 | 92.41 |

Giving Orerve and Riedquat equal weight and omitting Lave gives 90.00%, 94.77% and 95.86%. One R50c approach included waiting for traffic. The timing record doesn't identify turbo in every sample. The 97.01% figure in the story was a prediction based on earlier processor counts. It overshot the measured R50c result by 1.23 percentage points.

### Would Classic take a detour?

This was a route experiment on my Mac with two equipped commanders and the normal game saves. The control used the B70.1 development pilot. The alternative kept the combat controls and changed where Classic flew. With a full equipment set and at least 200 credits outside trading, it could try a less recently visited patrol endpoint. The test counted visits to the same endpoint between trips to Riedquat.

I used eight matching ten-leg runs per policy to choose a threshold. The usual route banked 35.348 points per emulated hour, a diversion after three repeats 33.989 and a diversion after four 36.408. The chart uses only the **three new pairs of 20-leg runs** at fresh launch timings. All six completed a cold reload.

| Pair | Usual points | Game seconds | Points/h | Detour points | Game seconds | Points/h |
|---|---:|---:|---:|---:|---:|---:|
| 1 | 55 | 7,022.10 | 28.20 | 74 | 6,548.52 | 40.68 |
| 2 | 79 | 6,039.18 | 47.09 | 75 | 7,018.62 | 38.47 |
| 3 | 58 | 6,745.26 | 30.96 | 64 | 6,524.68 | 35.31 |
| **Combined** | **192** | **19,806.54** | **34.90** | **213** | **20,091.82** | **38.16** |

The usual route recorded 16 deaths and the detour 11. I divided total banked points by total game hours, including losses and reloads. The second pair went the other way. These results are exploratory. The subsequent B71b-log integration had its own 40 paired save checks across nine local runs with nine cold restarts. Its first confirmed hardware save on a replacement card went from 2,172 to 2,177 banked points. I kept that new card out of the earlier comparisons.

## Who had the controls?

*23 December 2026 · [Back to the flight](README.md#whos-got-the-throttle)*

### Endurance on the Mac

I used the end-of-run figures for three development pilots. Each flew 24 fresh careers to 66 saves apiece. That's **1,584 saves per pilot**, or **4,752** in about 420 emulated hours of *Elite*. I kept this separate from the earlier six-leg patrols. The pilots had time to buy equipment, lose it and take quite different routes.

| A3000 pilot | Banked combat points per game hour | Deaths | Deaths per game hour |
|---|---:|---:|---:|
| B79F · Classic with the extra docking check | 35.75 | 285 | 2.04 |
| B81H · Interceptor takes over steering and speed when a shield fails | 37.58 | 261 | 1.86 |
| B81P · Classic keeps control with four or more points at risk | 36.60 | 264 | 1.89 |

For B81H I get **5.1%** more points per hour from (37.58 ÷ 35.75 − 1) × 100. I counted **24 fewer deaths**. The pilots took slightly different times to finish, so I've given both the counts and the hourly rates.

**Follow-up on 27 December.** The copy of Classic flying towards Elite on the Presto didn't have that extra closing-speed check. On six of the 24 starts the check would have changed at least one burst of acceleration. Codex ran those six again with the original B79F and repeated two unaffected starts, matching the complete flight records and final disc images for both. I reused the other 16 unaffected results.

| Same 24 starts on the Mac, 66 saves each | Banked points | Game hours | Points per hour | Deaths per hour |
|---|---:|---:|---:|---:|
| Original B79F | 5,088 | 140.383 | 36.24 | 2.101 |
| B81H | 5,285 | 140.617 | 37.58 | 1.856 |

That makes the observed advantage **3.7%** against the version that flew to Relaes. Resampling the paired starts gave a 95% interval of −0.24 to +3.07 banked points per hour for B81H minus B79F. For deaths per hour it was −0.61 to +0.14. Both intervals include zero. The original comparison and this one share most of their flights.

The 13 docking approaches are the ones where the closing-speed check intervened. They all ended in saves. I can't say how many of those 13 would have missed without it.

### Trying to get away

I counted backwards from the deaths. Of B81H's 261 deaths, 105 came within three seconds of an escape manoeuvre. In 96 of those 105 he'd tried to escape more than once. That tells me how often he'd been trying to get away just before he died. It doesn't tell me how often he got away.

With an earlier evasive turn (B83C), fatal repeat escapes per hour fell by 8.0% and banked points per hour fell by 2.45%. A separate 16-career check lost the survival gain.

Next we tried hanging on to speed for longer. Codex tested the change on eight previously unused starts. Each pilot made 528 saves on those starts. I used B81H's figures from those same eight starts as the comparison.

| Mac test | Banked points per game hour | Deaths per game hour | Fatal repeat escapes per game hour |
|---|---:|---:|---:|
| B81H | 36.28 | 2.20 | 1.42 |
| B84 · held speed for longer | 35.22 | 2.44 | 1.61 |
| B84A · rear turns only | 35.71 | 2.14 | 1.31 |

B84A did a little better on both measures of survival but gave up 0.57 points per hour. I kept B81H on the Presto.

### Changing pilots on the Presto

On one board B81H loaded B79F's save #564 at Quator. Save #565 at Reorte completed with no outstanding writes or card errors. After switching off, I recovered #566 at Lave with the equipment intact. The two points earned since that save were gone. I left the other board on B79F and used neither board in the Mac figures.

## Drive 4 and the ripples

[Back to the chapter](README.md#a-hard-disc-for-six-characters) · [Set up a working copy](../acorn-a3000.md#using-a-hard-disc-image)

### What survived a restart

| Stage | What I tested | What I saw |
|---|---|---|
| R52a on the Mac | A raw 512,483,328-byte image, 512-byte sectors, with a separate ADF | 11 entries in `ADFS::4.$` and seven in `Demos`. Drive 0 still listed its own files. Writes returned **Protected disc**. |
| First writable build on Presto | Save `Hello` in `PrestoTest`, reopen, shorten, reboot and reopen | Only `HD1 OK` remained. Zero hard disc errors. |
| Second debug run on Presto | Save `P2TRIAL.HELLO` with `PRESTO DISK TEST`, reopen, shorten, reboot and reopen | Only `HD2 OK` remained. The test file and directory were removed. The screenshots in the chapter come from this run. |
| R52a-HD2 startup on the Mac | [Run the title test](../../tests/a3000/elite_boot.c) with drive 4 and four distinct floppy checksums, repeating one with writes enabled | Each run reached the title with 125 hard disc reads, no errors, no writes and no commander load. |
| [RC2 on Presto](../releases/v0.9.15.md) | Start with drive 4 and Elite Agent | The release check covered startup with the pilot. The file replacement and reboot tests above used development firmware. |

The text **HD2 OK** was my second test message. Both the earlier hardware test series and its repeat identified the emulator as R52a-HD1. The HD2 firmware change fixed startup with the extra drive. A successful restart after saving doesn't establish what happens if the card loses power during a write.

The [image checks](../../src/machines/a3000/harddisc.inc) read the boot block at byte 3,072. The test file occupied 488.7421875 MiB. FileCore declared 512,482,816 bytes, one sector less than the file. The [transfer code](../../src/machines/a3000/adf_transfer.inc) limits access to the declared size. The [journal](../../src/machines/a3000/hd_journal.inc) takes 36 bytes for the header, 520 per sector and 4 for the final checksum. That gives 560 bytes for one sector or 1,080 for two, before filesystem allocation. A whole save can use several logs in succession.

### One minute of !2DWaves

I ran Auto on a Presto at 266 MHz with sound muted. I used the difference between the first and last counters in 31 USB readings, about two seconds apart. The graph groups five intervals per point. The full-run speed is 100 × ARM2 steps ÷ (8 × elapsed microseconds). This differs slightly from averaging the rounded speed readings. Each run counted 3,579 display frames and zero additional drive 4 reads, writes or errors.

| Development build | Elapsed seconds | ARM2 steps | Speed | Frames per second |
|---|---:|---:|---:|---:|
| Debug 1 | 60.002657 | 294,150,400 | 61.28% | 59.65 |
| Debug 2 | 60.004621 | 279,450,400 | 58.21% | 59.65 |
| Debug 2 repeat | 60.004908 | 277,552,800 | 57.82% | 59.65 |

| Speed by interval | 0–10 s | 10–20 s | 20–30 s | 30–40 s | 40–50 s | 50–60 s |
|---|---:|---:|---:|---:|---:|---:|
| Debug 1 | 61.61% | 61.43% | 61.28% | 61.11% | 61.01% | 61.23% |
| Debug 2 | 59.25% | 58.45% | 58.15% | 57.84% | 57.66% | 57.93% |
| Debug 2 repeat | 57.83% | 57.82% | 57.91% | 57.91% | 57.93% | 57.51% |

Neither the cause of the slowdown nor the speed of this demo on the final UF2 follows from these three runs.

### What the idle input check saved

Codex replayed the same work in QEMU on the Mac, comparing R51b with R51c. The latter skipped input handling when there was no pending response, key, poll or movement. The simulated counts measure work on the model of the Cortex-M33. I computed each combined reduction from the sums of the counts.

| Replay | R51b | R51c | Reduction |
|---|---:|---:|---:|
| *Star Fighter 3000*, ten sections | 743,524,838 | 736,371,693 | 0.962% |
| *Elite*, 120 windows | 5,407,781,000 | 5,359,295,900 | 0.897% |
| Subset in the last half-second before the docking chord | 464,802,950 | 462,460,200 | 0.504% |

All ten *Star Fighter* sections and all 120 *Elite* windows took less work. The independent *Star Fighter* replay matched the earlier R49-M6 reference at 34 checkpoints over 4.16 billion guest steps. I haven't converted these savings into a forecast of the docking speed on a Presto.

## Elite at Relaes

*27 December 2026 · [Back to the flight](README.md#did-he-ever-make-elite)*

One physical Presto ran the A3000 at 266 MHz with the development pilot Classic B79F, Efficient routing and Fast approach. These times are approximate GMT observations of the pilot panel and card status. Each row is a reading. A dash means I didn't record a live score.

| GMT | PilotLog | On disc | Live | What I saw |
|---|---:|---:|---:|---|
| 11:27 | 2251 | 9,750 | 9,757 | 1,446 completed card writes |
| 11:39 | 2254 | 9,771 | — | Docked at Riedquat |
| 11:55 | 2259 | 9,791 | — | 4,900 points gained this session |
| 12:01 | 2261 | 9,794 | — | Left Zasoer |
| 12:03 | 2261 | 9,794 | 9,799 | Approaching Relaes |
| 12:04 | 2261 | 9,794 | 9,800 | First live Elite reading |
| 12:05 | 2262 | 9,800 | 9,800 | Docked at Relaes, automatic stop |

**This session only.** I subtracted the starting score of 4,891 from 9,800 and divided the gain of 4,909 by 126 h 40 min 54 s of emulated time. That gives **38.75 banked points per game hour**, including 296 deaths and 296 reloads. The pilot lost 1,148 unbanked points, yielded to traffic 806 times and broke off 210 docking attempts. The 1,457 successful saves and 1,457 completed card writes belong to this session. PilotLog's sequence number continued from previous sessions.

**Checking the card.** At the stop, no write was pending and the Presto reported no card error. I checked the 1,024-byte log's own CRC32 and the CRC32 it held for the 284-byte commander. Both files on the spare card's floppy image matched the originals byte for byte. Codex booted the image read back from that card in the emulator on my Mac. It loaded Jameson at Relaes in galaxy one with 9,800 points, 21,218.2 credits and PilotLog #2262, with no disc errors.

### A postcard from Ribiso

*27 December · [Explorer's map](README.md#a-postcard-from-ribiso) · B87E development tests on the Mac*

I used three separate tests to check what happens after Elite.

- **Promotion.** On a disposable test disc, Codex set two controlled scores in the running game's memory and let *Elite* do its own saving. Classic stayed in charge at 9,799. After a confirmed save at 9,800 the pilot switched to Explorer and saved again at Ra. Separate checks covered pending and interrupted saves.
- **Flying from the real save.** The starting copy of #2262 had the original 9,800 points and nine systems marked. All 18 subsequent saves matched their flight logs, including a successful reload after one death and a cold restart after save #2276. At #2280 the score was 9,818 and the log marked 26 systems. Lave was already on the list.
- **Route planning alone.** Starting with a blank history at each of 256 origins, the planner covered the first chart in 328–350 jumps per tour. All 87,079 jumps were in range. This test left out the game, fuel purchases and combat.

| PilotLog entries | Successive saves in the flight test |
|---|---|
| 2263–2268 | Azaqu, Orrere, Diso, Lave, Zaonce, Isinor |
| 2269–2274 | Ensoreus, Bemaera, Tionisla, Xeesle, Esesla, Biramabi |
| 2275–2276 | Mariar, Ontimaxe |
| 2277–2280, after restart | Ribiso, Anxebiza, Inonri, Xeeranre |

## Two pixels between stars

I checked two quite different things here. Explorer chooses new destinations. Classic flies patrols, which let me compare two pilots on the same set of starts.

### Explorer on the local chart

In the [matched simulator replay](https://github.com/andriodious/elite-agent/blob/acorn-b96-explorer/docs/B96.md) B94 and B96 agreed through 95 saves. B94 stopped at Larais. B96 went on to 100 saves and made two more after a restart. The click at (100, 128) picked Laeden, as did (100, 127). At (100, 126) the game picked Legees. Separate approaches from Larais, Laeden and Teaatis each took one retry and ended in a verified save.

The pilot waits 78 game frames before allowing a correction. The wrong star must be within four chart pixels of the right one. Jameson must be docked on the first chart with full fuel, a confirmed matching log, a writable disc and no save under way. The [chart tests](https://github.com/andriodious/elite-agent/blob/acorn-b96-explorer/tests/a3000_chart.c) also check that an old distance reading can't authorise departure. Blocking the second click in the simulator left no key held, no launch and no write.

On my **physical Presto**, B94 resumed the Elite commander at Relaes and saved at Azaqu. Later, B96 took over at Larais. After one correction it reached Legees and saved both commander and PilotLog. The card reported one completed commit, no outstanding write and no error. The earlier [B87E trip to Ribiso](#a-postcard-from-ribiso) used a separate copy on my Mac.

### Classic on the Mac

For the [B94 comparison](https://github.com/andriodious/elite-agent/blob/acorn-b94-explorer/docs/B94.md) I used a fresh set of 16 paired starts with an equipped commander, Efficient route selection and Fast station approach. Each run ended after 66 game saves with matching logs. That gives 1,056 saves per pilot. The [earlier 24 starts](#endurance-on-the-mac) used new commanders, so I kept those results separate.

| Across the 16 starts | B81H | B94 |
|---|---:|---:|
| Game frames | 17,005,742 | 16,037,079 |
| Simulated hours including deaths and reloads | 94.48 | 89.09 |
| Combat points saved | 3,434 | 3,839 |
| Deaths | 171 | 101 |
| Of those, deaths after at least two withdrawals in one attempt | 104 | 57 |
| Aborted approaches to the station | 142 | 155 |

I added up the counts in the [paired flight records](https://github.com/andriodious/elite-agent/blob/acorn-b94-explorer/docs/B94.csv) and divided by the total time for each pilot. At 50 frames a second there are 180,000 frames in an hour. Only *Elite* flying and recovery time enters the calculation.

| Per simulated hour | B81H | B94 | Change | 95% interval for the difference in hourly rates, B94 minus B81H |
|---|---:|---:|---:|---:|
| Combat points saved | 36.348 | 43.089 | +18.5% | +3.833 to +9.541 |
| Deaths | 1.810 | 1.134 | −37.4% | −1.078 to −0.238 |
| Deaths after repeated withdrawals | 1.101 | 0.640 | −41.9% | −0.720 to −0.200 |

To see how much the choice of starts mattered, I drew 16 pairs at a time with replacement, keeping the two pilots together for each start. I repeated that 10,000 times and took the middle 95% of the differences. B94 could also carry cargo on patrol to pay for repairs. This comparison measures the whole change to Classic. It can't tell me how much credit to give the steering alone.

## Two neural nets in a Cobra

[Back to the B97 story](README.md#neural-nets-and-half-a-victory-roll) · [A3000 flight loop](https://github.com/andriodious/elite-agent/blob/acorn-b97-calm/presto/app/trio/pilot.c) · [Pilot styles](https://github.com/andriodious/elite-agent/blob/acorn-b97-calm/presto/app/trio/personality.inc)

I used the A3000 code from [B97 Calm](https://github.com/andriodious/elite-agent/releases/tag/acorn-b97-calm). These two nets were already aboard before B97. The [flourishes](https://github.com/andriodious/elite-agent/blob/acorn-b97-calm/presto/app/trio/flourish.inc) and [emergency camera check](https://github.com/andriodious/elite-agent/blob/acorn-b97-calm/presto/app/trio/withdraw.inc) use ordinary rules. The diagram follows two possible decisions in an equipped Cobra. It leaves out other ways of interrupting a pursuit, including missile defence, collision avoidance and a full withdrawal.

### How I got minus 230

In the Mac trial from Relaes, launch offset 68, frame 113,328, the [risk sampler](https://github.com/andriodious/elite-agent/blob/acorn-b97-calm/presto/app/trio/risk.inc) recorded `36 26 20 6 36 32 0`. Codex replayed that sample through the [released calculation](https://github.com/andriodious/elite-agent/blob/acorn-b97-calm/presto/app/trio/predict79.inc) with each pilot style. Only the sample came from the flight. I didn't fly four parallel universes to see what would have happened next.

| Input | Value | How I got it |
|---|---:|---|
| Energy used | 36 | 104 − 68 |
| Front shield missing | 26 | 26 − 0 |
| Rear shield missing | 20 | 26 − 6 |
| Recent damage pressure | 6 | A running total that discounts older hits |
| Recency of damage | 36 | 36 minus the ticks since the last hit |
| Contact | 32 | 32 for a contact, 0 for none |
| Spare | 0 | Unused in this model |

Codex trained the risk net on recorded flights. A sample counted as a warning case if withdrawal or death followed within 120 game ticks, stopping at a banked save. At 50 ticks per second that's 2.4 seconds. The Presto runs the resulting calculation with fixed [weights and biases](https://github.com/andriodious/elite-agent/blob/acorn-b97-calm/presto/app/trio/model79.inc). Five rows of eight numbers and a final row of six make 46 signed 16-bit numbers, or 92 bytes of parameters.

For each hidden unit I multiply the seven inputs by its seven weights, add 32 times its bias, divide by 128 using integer arithmetic and limit the answer to 0–64. The first row gives 6,952 before division and 54 afterwards. All five results are `54, 0, 0, 64, 60`.

The output is `54×243 + 0×11 − 0×209 − 64×245 + 60×170 − 32×246 = −230`. It's a score on the net's own scale. Higher means more danger. It clears the Explorer and Trader threshold of −512 but falls short of Classic's +1,024 and Mercenary's +4,096. A warning still needs permission to move. For instance, a confirmed laser lock vetoes the early dodge.

### Two targets, one mirror

For this bench example Codex compiled the [Interceptor calculation](https://github.com/andriodious/elite-agent/blob/acorn-b97-calm/cplayer/wsp_pilot.c) on the Mac with the [released weights](https://github.com/andriodious/elite-agent/blob/acorn-b97-calm/cplayer/interceptor_weights.h), the [handover test](https://github.com/andriodious/elite-agent/blob/acorn-b97-calm/presto/app/trio/burst.inc) and the [A3000 mouse conversion](https://github.com/andriodious/elite-agent/blob/acorn-b97-calm/presto/app/trio/wing.inc). I used two constructed inputs. Neither was a measurement from a Presto.

The Cobra had 74 energy, shields of 0 and 17, a hit ten ticks earlier and no lock. I assumed a clear handover, no previous withdrawal and no residual turn. Target positions in ship coordinates were `(−600, 200, 1600)` and `(+600, 200, 1600)`. For both, target velocity was `(0, 0, −40)`, own forward speed 40 and the target radius estimate 42. Both passed the handover test.

I used 8bitkick's [Interceptor design](https://github.com/andriodious/elite-agent/blob/acorn-b97-calm/wsp/elite_wsp/author_modes.py). Each of its five hidden layers takes weighted sums of the previous layer's outputs, adds a bias and sets negative answers to zero. The layer sizes are **23 → 35 → 32 → 33 → 18 → 14 → 4**, including input and output. The four requests cover roll, pitch, fire and speed. The A3000 pilot can accept steering alone for a target behind, and has its own checks on fire and throttle. A handover lasts at most 60 ticks. A firing opportunity can end it early.

Both examples gave zero pitch and no fire request. For roll, +31 and −31 become −28 and +28 internal steps after the sign change and conversion to the Acorn's angular units. The adapter adds **+4** to eight times either non-zero step count. With no residual motion, it divides by four and reverses the sign for the horizontal mouse command. Hence `−(−28×8 + 4)/4 = +55` and `−(28×8 + 4)/4 = −57`. These are requested mouse movements. They don't measure how far the Cobra subsequently turned.

## Seven and a half rolls

[Back to the flight](README.md#permission-to-show-off) · [Published test results](https://github.com/andriodious/elite-agent/blob/acorn-b97-calm/docs/B97.md)

I took copies of the same Elite commander saved at Relaes with 9,800 points. Codex flew 24 matched starts on the Mac, each to 14 new docked saves. Each column therefore covers 336 saved legs. All 1,008 saves had matching PilotLog records. I included time lost to deaths and reloads in the rates.

| Main comparison | B96 off | B96 on | B97 on |
|---|---:|---:|---:|
| Optional looks astern | 0 | 8 | 25 |
| Full rolls / attempts | 0 / 0 | 1 / 1 | 7 / 8 |
| Deaths | 35 | 39 | 26 |
| Deaths after two or more withdrawals in the same attempt | 22 | 24 | 14 |
| Unbanked points lost | 98 | 129 | 75 |
| Combat points saved | 448 | 474 | 480 |
| Points saved per game hour | 15.46 | 16.18 | 16.58 |

All 73 B97 camera requests returned to the front. Those included tactical checks. Only the 25 optional rear views count in the first row. With flourishes off, separate B97 replays matched B96 on events, timing and final disc contents.

I measured rotation from successive readings of the Cobra's axes. The graph shows launch offsets 174 and 286. The last angle samples were 360.947° at tick 100 and 183.224° at tick 47. The controller recorded completion of the first at tick 101. The seven complete turns ended between 360.947° and 361.008°.

Some B96 flights repeated earlier histories despite different launch timings. For a second check I used 24 pairs with previously unseen B96 histories. Nineteen came from the main comparison, two from its reserves and three from additional starts. I kept the results separate. With flourishes enabled, B97 lost 21 ships against B96's 37, but saved **15.81 points per game hour against 16.18**. On eight deliberately chosen past trouble spots B97 lost 21 ships against B96's 15. I can't claim a general scoring or survival advantage.

### Back on the two Prestos

Both ran the A3000 at 266 MHz. After installing B97 I checked the original commander and log, enabled flourishes and checked the next save on the card.

| Pilot | Restored at | Points restored | PilotLog before → after | Points at next save |
|---|---|---:|---:|---:|
| Classic | Orerve | 7,422 | 2,250 → 2,251 | 7,422 |
| Explorer | Anisor | 10,326 | 2,587 → 2,588 | 10,326 |

Explorer subsequently reached Oresle with 10,330 points banked at PilotLog 2,591. Both initial writes completed without an SD error. Neither had a write pending. This checked continuity across the upgrade. The manoeuvre counts above come from the Mac.

## Elite Link

[Back to the two-player story](README.md#two-players-one-elite) · [Pilot's manual](../elite-link/README.md) · [Release checks](../releases/v0.9.18.md)

I used three quite different arrangements between 28 December and 2 January. The Mac let me repeat an overtake exactly. Development firmware let me count what went through two real radios with automatic inputs. The five-machine release let me check what a player actually saw. The timing figures below belong to the first two arrangements.

### Drawing yesterday's spaceship

**Local sockets, Mac.** Two disposable A3000 processes, one synchronisation per guest vertical refresh, separate scripted inputs. The first cached view precedes injection. I excluded it from the crossing check. The range is the Euclidean distance between the translated world positions. In the [401-frame trace](assets/link-pass.csv) the signed forward distance is the Acorn's cached value, so it can lag the world calculation. The minimum was 292.01 at frame 2317. Over frames 2470–2580 inclusive the range stayed between 784.40 and 785.24. Both final headings were 180° from their starting directions, rounded to the nearest degree.

**Local UDP, Mac.** Each driver sent a frame number, send time and twelve signed pose values. The 60-byte messages went over loopback. Both processes used the same host clock, starting 4 ms apart. I dropped packets in software, delayed the survivors and sampled at 20 ms intervals. Reports were sent every 40 ms. The three calculations for each row group below reuse exactly the same arrivals. I excluded the first 20 of 401 ticks on each side, leaving 762 estimates per method and condition.

| Trace | Added one-way delay | Loss setting | Dropped / received before filtering | Reordered | Buffer |
|---|---:|---:|---:|---:|---:|
| Clean | 0 ms | 0% | 0 / 401 | 0 | 60 ms |
| Moderate | 35 ± 20 ms | 10% | 46 / 401 | 0 | 120 ms |
| Stress | 75 ± 45 ms | 25% | 109 / 401 | 32 | 180 ms |

| Trace | Method | Mean source age | Held still | 95th percentile step | Largest step | Mean error now |
|---|---|---:|---:|---:|---:|---:|
| Clean | Latest | 20.3 ms | 50.0% | 54.2 | 55.0 | 32.6 |
| Clean | Interpolate | 60.0 ms | 0.0% | 27.5 | 27.7 | 78.1 |
| Clean | Project | 60.0 ms | 0.0% | 28.1 | 29.4 | 13.2 |
| Moderate | Latest | 60.3 ms | 57.6% | 79.7 | 217.2 | 78.0 |
| Moderate | Interpolate | 120.2 ms | 0.8% | 27.5 | 81.5 | 145.2 |
| Moderate | Project | 120.2 ms | 0.0% | 30.4 | 163.3 | 17.3 |
| Stress | Latest | 108.2 ms | 70.2% | 108.1 | 271.4 | 131.2 |
| Stress | Interpolate | 181.1 ms | 3.1% | 27.6 | 120.7 | 213.0 |
| Stress | Project | 181.1 ms | 0.1% | 59.2 | 392.4 | 27.7 |

I used the runs which displayed interpolation. The [full results](assets/link-estimates.csv) include two more moderate runs displaying the other methods. Interpolation blends the position and squares up the axes again. Projection uses the previous four frames of smoothed motion with a per-axis limit, leaving rotation delayed. Age is measured before projection. A held tick has zero movement. The last three columns are distances in game units. The stress setting changed the buffer as well as loss and delay, so I can't put the whole difference down to dropped packets.

### Two real radios

**Recovery trials, 29 December.** Two physical Prestos, no physical gamepad input. I had the firmware ignore five seconds of updates at one receiver at a time. In the early build both went solo after 1.24–1.25 seconds. From the start of the countdown they paired in 3.35–3.41 seconds. Restoring the two RAM images took 265 and 267 ms. The [two outgoing searches](README.md#the-joystick-that-wasnt-there) happened after the automated controls stopped.

In the repeat with outgoing searches suppressed, I timed from the **start of the interruption**. With B ignoring packets, both were solo at 1.24 s and paired at 13.14 s. With A ignoring packets the figures were 1.25 s and 10.52 s. Both took one countdown. During the 45 seconds after the simulated controls expired, the maximum acknowledgement ages were 294 and 280 ms. Neither reached 1,200 ms. These tests establish recovery in both directions. They don't measure a physical joystick waking up.

**Instrumented RC2 development pair, 31 December.** Muted, scripted combat on two boards. The figures are from the last available records of the second fused display trial. Neither completion flag was set. The two records are roughly 12.5 seconds apart. These are partial observations, not a completed endurance run.

| Counter at last sample | A | B |
|---|---:|---:|
| Elapsed time | 1,908.025 s | 1,920.896 s |
| Missiles launched | 117 | 118 |
| Removed in the remote ECM window | 59 | 59 |
| Inferred impacts | 58 | 59 |
| Score shown for A / B | 58 / 59 | 58 / 59 |
| Reported write count / writable flag | 0 / 0 | 0 / 0 |
| Received diagnostic samples with elapsed time | 3,404 | 3,787 |
| Missing diagnostic sequence numbers | 363 | 6 |
| Peak receive age | 200 ms | 12,415 ms |

The weapon counts reconcile separately on each machine. A's 59 + 58 = 117. B's 59 + 59 = 118. A missing monitoring sample is different from a missing game packet. B's last record shows solo flight. A's last record predates it. I can't infer the cause of that gap from these logs.

| Paired flight only | A | B |
|---|---:|---:|
| Consecutive intervals | 1,640 | 1,982 |
| Time in those intervals | 827.336 s | 1,000.383 s |
| Guest frame counter per second | 39.75 | 40.04 |
| Cockpit counter per second | 38.79 | 38.86 |
| Panel scans per second | 53.25 | 53.26 |

I took adjacent diagnostic sequence numbers on each board, discarded changes of regroup stage, required both samples in paired mode 7 with isolation clear and divided each sum of counter differences by its own elapsed time. These are different windows on the two boards. Panel scans can repeat a picture. None of these figures measures control latency or the released RC4 frame rate.

### Where the bytes went

The [five-machine build](../../scripts/build-five-test.sh) sets `A3000_ELITE_LINK=ON` and selects 266 MHz. The [A3000 CMake project](../../src/machines/a3000/CMakeLists.txt) alone defaults Link to off. All offsets below are from the start of the Presto's 8 MiB external RAM.

| Offset | Use during Link |
|---|---|
| `0x000000` | 2 MiB guest RAM |
| `0x200000` | 2 MiB RISC OS ROM |
| `0x400000` | 819,200-byte floppy copy |
| `0x500000` | CPU and bus state followed by 2 MiB of saved guest RAM, bounded below the Link workspace |
| `0x708000` | 32 KiB linker region for Link state |
| `0x710000` | Two display banks within 192 KiB. Each can hold a 320 × 256 indexed image and palette or a packed menu. |

Inside the RP2350, the [ordinary screen store](../../src/machines/a3000/main.c) allows 256 × 61 × 4 = **62,464 bytes** for the guest rows. The queue and two top strips take (32 + 2 × 14) × 241 × 4 = 57,840 bytes. Add 256 four-byte menu pairs and three 256-entry 16-bit palettes. That's **60,400 bytes** in the same space, with 2,064 bytes to spare in this particular allocation. It isn't a measure of free system RAM.

| Follow one flight through the release source | What to look for |
|---|---|
| [Role picker](../../src/machines/a3000/elink/role_menu.inc) → [one-shot boot](../../src/machines/a3000/elink/role_boot.h) → [Link entry](../../src/machines/a3000/elink/link_mode.c) | Save-gated restart, role consumption, saved Wi-Fi and the timed local return. [SD code](../../src/machines/a3000/sd.c) refuses writes in Link mode. |
| [Guest](../../src/machines/a3000/elink/native/core.c) → [world transform](../../src/machines/a3000/elink/shared/world.h) | Validate addresses and instructions, copy the title ship, save the launch state. Each Q15 direction component scales by 32,768. Rotate vector v about up axis u by 180° using 2u(u·v)/(u·u) − v. Subtract the origin first for positions, then add the displaced origin back. |
| [Packet loop](../../src/machines/a3000/elink/native/runtime.inc) → [scanner](../../src/machines/a3000/elink/sync/project.h) | Broadcast every 300 ms before discovery, then target 33 ms between reports. A 396-byte payload every 33 ms is a nominal 12,000 bytes/s each way before headers. Check size, subnet, port, opposite role, boot identity, sequence and pose bounds. Before play a stale peer can be forgotten after 1.5 s. Once flying, the address is pinned. |
| [Contact](../../src/machines/a3000/elink/hyper/flight.h) → [paced restore](../../src/machines/a3000/elink/paced/copy.inc) | Match the recovery generation. An acknowledgement must echo our boot identity and advance within the last eight transmitted sequence positions. Restore in 64 pieces, then require a new acknowledgement. A failed staging wait returns to solo. |
| [Shoulder controls](../../src/machines/a3000/elink/shoulder/controls.h) → [missiles](../../src/machines/a3000/elink/ordnance/weapons.h) → [scoring](../../src/machines/a3000/elink/duel/combat.h) | Six guest frames of targeting, launch request at age 20 for six frames if still eligible. ECM uses an eight-frame key pulse. Its two-second guard uses elapsed milliseconds. The shooter can spend native ECM energy clearing a missile. |
| [Session votes](../../src/machines/a3000/elink/score/session.h) → [result](../../src/machines/a3000/elink/victory/link.inc) | A pause has its own generation. Both pilots must agree to resume. An acknowledged End gets two seconds of echoes, otherwise the local board returns after five. A cumulative lethal event drives the separate four-second result display. |
| [Indexed pictures](../../src/machines/a3000/elink/rgb/display.inc) → [LCD row queue](../../src/boards/presto/presto_lcd.c) | Publish the prepared bank atomically. Latch it for scanout. Convert palette indices to RGB565, map 256 source lines to 480 LCD lines and limit refill work to two iterations per interrupt. |

### What passed on v0.9.18

- **Host rerun, 2 January.** Two processes built against the release sources with simulated controllers and local sockets. Each reached guest frame 2180 read-only. Each join order ran for 850 exchanges. Matching roles, the wrong source port and a four-byte diagnostic command were rejected. We withheld updates at steps 200–247 inclusive, 48 × 20 ms = 960 ms on the test clock. The retained contact was isolated. Pause, mutual resume, confirmed End and acknowledgement passed in both orders. All four process results reported zero disc writes and zero lost contacts. This harness excludes the LCD and audio.
- **Display tests on the host.** The separate row tests covered both display modes and heights with gaps through ten source rows. A pixel comparison matched 24,800 rows across 100 frames. That still leaves the question of what appeared on the glass.
- **Physical RC4.** Configuration, selecting A and cancelling, both cockpits stable in paired flight, End from A returning both boards, then independent returns from the waiting screen for A and B. Both normal A3000s ran at 266 MHz with the Agent back, and later reported one and seven automatic save commits respectively, with no pending write, disc error or fault at the final checks. Those writes belong to ordinary A3000 operation. [Release record](../releases/v0.9.18.md).

## Try a check yourself

From the repository root, the [host tests](../../tests/a3000) include checks you can run without providing a ROM or game disc. With Python 3 and a C compiler available, run the following.

```sh
sh tests/a3000/run.sh
bash tests/a3000/lcd_guard.sh
```

For a test on the Presto, [set up the A3000](../acorn-a3000.md), open Apps, try Configure, then press F12, type `HELP` and press Return. Look at the text as the screen scrolls. Try the same thing after a reset. If you report a difference, include the build, clock, disc, actions and whether you started from a cold boot. The order of operations can be rather important.

[Back to the developer blog](README.md) · [Project README](../../README.md)
