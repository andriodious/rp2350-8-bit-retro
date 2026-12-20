# How I got an Acorn A3000 running on a Pimoroni Presto

*Andy Nightingale · 16–20 December 2026*

How do you make *Star Fighter 3000* run slower?

**Play *Elite* first.**

You can even quit *Elite*. That was the bit that bothered me.

| Take-off | Flypast |
|:---:|:---:|
| ![Star Fighter 3000 taking off in demonstration mode](../images/a3000-takeoff.png) | ![Star Fighter 3000 flying under a bridge in demonstration mode](../images/a3000-flypast.png) |

*The flying demo on the A3000. By Sunday I could make the same flight take an extra [48 seconds](#why-playing-elite-cost-star-fighter-48-seconds).*

Both games are running under RISC OS 3.11 on a [Pimoroni Presto](https://shop.pimoroni.com/products/presto). It's a square, four-inch touchscreen with a Raspberry Pi RP2350 microcontroller behind it. The little chip runs the whole emulator. The Mac can be switched off. It seldom was.

At 11.49 pm on 16 December I asked what I thought was a fairly straightforward question. What were the chances of emulating an Acorn Archimedes A3000 at full speed on the Presto?

The estimate came back at 40–60%.

I took that as a yes.

By the following evening I could fly a spaceship. By the weekend I was trying to work out why I could fly it at full speed but had to wait for the instructions for flying it to scroll sideways.

Here's what happened in between.

[First boot](#no-keyboard-present) · [Star Fighter](#enter-star-fighter-3000) · [Biggest gains](#which-changes-actually-paid-for-themselves) · [The desktop](#the-most-demanding-part-of-elite) · [Elite Agent](#teaching-jameson-to-fly) · [Pilot results](#how-much-better-did-classic-get) · [Docking](#please-wait-for-the-ship-in-front)

> **Fancy a go?** [Set up the A3000](../acorn-a3000.md) with your own ROM and disc images. [Version 0.9.12](../releases/v0.9.12.md) includes A3000 build R40.8. The later firmware and Classic pilot trials here are development builds. [Measurements and test conditions](measurements.md)

## An Arm emulating an ARM. How hard can it be?

8bitkick's [original BBC Micro project](https://github.com/8bitkick/rp2350-bbc-micro) had already given us a very good starting point. By now I'd got the Model B, Master 128, Commodore 64 and Spectrum running on the same board. Adding a 32-bit machine to a project called *8-bit Retro* seemed the obvious next step.

Only one machine runs at a time. A small launcher picks one of five programs in flash, so each can make use of the same RAM, screen, microSD card and controls.

I worked with Codex on the emulator, the test harnesses and the pilot. I had the Prestos on the desk. We could replay a few seconds of awkward code thousands of times on the Mac, then put the promising version on the board. Every so often the Presto would express a completely different opinion.

The A3000 has an 8 MHz ARM2. We were running the RP2350 at 250 MHz. On a rather generous assumption of four million ARM2 instructions a second, that gives one Cortex-M33 core **62.5 clocks per instruction**. Out of that we have to fetch the instruction, work out what it means, decide whether it should execute, do the work and keep the rest of the machine ticking.

Once we started budgeting for eight million fetched instruction slots per second, including instructions whose condition failed, we had just **31¼ host clocks per slot**. Neither calculation allows for a slow trip out to the Presto's external memory, or PSRAM.

The M33 executes Thumb instructions. The ARM2 has a 26-bit address space with the processor status tucked into the program counter. Try returning from an interrupt and the family resemblance soon wears off.

My first test didn't even have a ROM. It ran from RAM so a power cycle got me back to the other machines. One core ran little ARM2 programs. The other read 80 KiB of external PSRAM per simulated video frame. Testing the processor with the memory bus all to itself would have been a lovely way of getting the wrong answer.

![Mixed ARM2 test on Presto at 250 MHz. Throughput rose from 1.79 to 3.78, 3.91 and 4.07 million fetched slots per second from v3 to v6.](assets/cache.svg)

The jump at v4 came from remembering how to execute an instruction the second time round. The small loop fitted beautifully. So we wrote one that didn't.

In v5 each block of code had exactly one place it could go in the cache. The test deliberately jumped between blocks which wanted the same place. **4,325,376 fetches. Zero hits.** Quite an achievement for a cache.

We kept the same 4,096 entries, shortened the lines, mixed some higher address bits into the index and gave each block four possible homes. On that particular test v6 managed 4,316,928 hits. Same answer, same clock, same amount of decoded storage.

![Cache layout on Presto. Mixed work improved from 3.91 to 4.07, the fitting loop slipped from 5.55 to 5.37 and the conflicting loop jumped from 1.33 to 5.39.](assets/conflicts.svg)

*Millions of fetched slots per second at 250 MHz. When everything already fitted, the cleverer cache was slightly slower.*

<details>
<summary>Inside the four-way decoder cache, including the replacement policy</summary>

Here's the set selection calculation from v6, with the shift and mask spelt out.

```c
unsigned line = address >> 7;           // 128 bytes of guest code
unsigned set = (line ^ (line >> 3)) & 31;
unsigned first_way = set * 4;
```

That's 32 sets × 4 ways × 32 instructions. The full tag still had to match. Folding the index simply stopped regularly spaced addresses queuing for the same set.

We went from 16 lines of 1 KiB of guest code to 128 lines of 128 bytes. The extra 112 tags, 112 source pointers and 128 age bytes cost 1 KiB. Each new line arrived at age 2. A hit reset it to 0. If a full set had no line at 3, we aged all four until the oldest reached 3. A line seen only once was soon somebody else's problem.

</details>

On `EVICT32+V` that took us from 1.33 to 5.39 million slots per second. On the mixed loop in the graph, the very same change took us from 3.91 to 4.07. If you're ever offered a fourfold improvement in an emulator, do ask what was running at the time.

## No keyboard present

We divided the Presto's 8 MiB of PSRAM into 2 MiB of A3000 RAM, 2 MiB of RISC OS 3.11 ROM and a temporary 4 MiB USB drive called `ARCROM`. I could drop my ROM onto the drive and watch the boot over USB.

For this first attempt we used the slow reference interpreter. At reset the memory controller, MEMC, makes the ROM visible at address zero. Once the processor jumps up into high ROM, the operating system can start mapping RAM. The input/output controller (IOC) supplies interrupts and timers. Writes to the video controller (VIDC) tell us how to turn the contents of memory into a picture.

After 140 million steps, 710 writes to the MEMC page map and 1,235 VIDC writes, I got this.

| v7 · Supervisor | v9 · The Apps directory |
|:---:|:---:|
| ![RISC OS 2048K, No keyboard present – autobooting, Supervisor and a star prompt](assets/supervisor.png) | ![The first desktop with the Apps directory open](../images/a3000-desktop.png) |

*Early framebuffer captures. The v7 diagnostic showed only part of that first image on the LCD.*

“No keyboard present” was an entirely reasonable assessment of the situation.

In v8 we implemented the keyboard handshake. RISC OS accepted `HELP` and Return, and acknowledged a mouse packet. Typing `DESKTOP` produced “File not found”.

The crucial part of getting to the desktop turned out to be two bits on the I/O controller. Acorn used them for the clock and data lines of an I²C bus. We [emulated both wires](../../src/machines/a3000/rtc.inc) and put some CMOS configuration RAM at address `0x50`. With the desktop language selected and WimpMode set to 12, the unmodified ROM did the rest.

The first mouse test moved the pointer to Apps, pressed Select and released it. Ten movement packets, two button changes and twelve acknowledgements later, up came the directory.

Naturally, I opened `!Configure`. It crashed.

## The stack pointer that belonged to somebody else

This was the instruction that caught us out.

```armasm
LDMIA sp!, {pc}^
```

In this case the ARM2 loads the return address off the supervisor stack, advances the stack pointer and returns to user mode. The two modes have separate stack pointers. We'd switched modes too early, so the write-back went to the wrong one.

Our [ARM2 state](../../src/machines/a3000/arm2.h) keeps the next instruction address separately from the flags, interrupt masks and mode bits. An ordinary read of the PC as an operand sees the pipeline eight bytes ahead. On this return we have to split the loaded word back into an address (`0x03fffffc` mask) and status, and do it in the right order.

The [regression test](../../src/machines/a3000/testcases.h) is rather smaller than RISC OS. Give the user a stack pointer of 42 and the supervisor one of 256. Put `0x80` on the supervisor stack. Execute that one instruction. The PC should now be `0x80`, the user should still have 42 and the supervisor should have 260.

I'd have been quite happy with a working Configure at this stage. Preferably before the kettle boiled.

![The same RISC OS desktop checkpoint took 122.88 seconds in v9, 31.09 in v10, 30.79 in v10.1 and 21.32 in v11.](assets/boot.svg)

RISC OS spent a surprising amount of time waiting for things. In v10, once we'd recognised a countdown or a loop polling the IOC, we could work out how many iterations would fit before the next hardware event. We charged the guest for those iterations and stopped in time to service the event. That one build saved **91.79 seconds**. We still booted the ROM from scratch.

<details>
<summary>Three loops worth accelerating and how to catch a bad shortcut</summary>

- **`SUBS` followed by a `BNE` back to the `SUBS`.** For a non-zero counter, execute `min(counter, slots_left / 2)` complete pairs. Derive NZCV from the *last* subtraction. If the slice ends after a lone `SUBS`, leave the PC at the branch. A starting value of zero wraps, so treating that as zero iterations is a bug.
- **IOC polling.** Recognise the seven instructions in ROM, check the base register and processor mode, and latch the timer. While the value is unchanged, subsequent trips round the inner loop take four slots. Keep the read and write counts and the final flags. Stop at the next IOC tick.
- **The Wimp task list.** The window manager was walking inactive slots. Check the memory mapping and permissions, advance ten guest slots per empty entry and give control back at the first live task, the table end or the event boundary.

The test I like here is to run a loop with a budget of one instruction, then two, then three, and so on. Compare the intermediate registers, flags, memory and device state against the slow interpreter. A test that only checks the answer at loop exit can be spectacularly reassuring.

</details>

The stack fix went into v10.1. In v11 we borrowed the SRAM occupied by the compressed radio firmware **after** we'd unpacked it. That gave us room for 8,192 decoded instructions. We also sped up block transfers and grouped some of the bookkeeping. The same desktop checksum, `DC56F9BC`, came up in just over 21 seconds. The timer excluded reading the ROM from SD.

## A floppy disc, a mouse and a loudspeaker

| v10.1 · Configure, still running | v12.1 · A rather better test program |
|:---:|:---:|
| ![The RISC OS Configuration window open over Apps](assets/configure.png) | ![Archimedes Elite title screen from the v12.1 local replay](../images/a3000-elite.png) |

Warren Burch and Clive Gringras had very kindly provided an entire galaxy with which to test the floppy drive.

An 800 KiB E-format ADF disc image gave us 80 tracks, two sides and five 1 KiB sectors per track. The first [virtual drive](../../src/machines/a3000/drive.c) serviced FileCore requests from an image in PSRAM. It was read-only. Opening `!Elite` got me as far as Jameson. Clicking on him exposed two more faults.

We'd transposed two address bits in the MEMC mapping for 32 KiB pages. Also, the ROM expected a fast interrupt for a transfer our virtual drive had already completed synchronously. Correcting the mapping and clearing that requirement when FileCore read the drive descriptor got us into Mode 13. Four pixels across on the 320-pixel game screen became six on the 480-pixel panel.

For sound, the first test was good old BBC BASIC.

```basic
SOUND 1,-15,100,100
```

We decoded the eight channels of logarithmic VIDC audio, mixed them to mono and used pulse-width modulation on GPIO43 to drive the amplifier. There was a slight snag. Whenever the emulator slowed down, so did the music. A queue bought us time. Chained DMA transfers let the hardware feed the output while the CPU got on with the next job. Later, [overlapping similar bits of the waveform](../../src/machines/a3000/audio.c) let us vary how much audio we consumed whilst keeping the pitch much steadier.

<img src="../presto/sound-mod-build.jpg" alt="Inside the Presto case showing the loudspeaker, stripboard filter and amplifier" width="480">

*My [Presto sound modification](../presto/sound-mod.md). Eight channels in, one little loudspeaker out.*

The standalone prototypes had `v` numbers. When we put the A3000 into the five-machine launcher, the integrated builds started again at **R01**. I wanted the whole touchscreen for the mouse. One, two and three fingers gave me Select, Menu and Adjust. BOOT brought up the keyboard and settings. The Nimbus could move the pointer too.

![The web keyboard with the A3000's red function keys](../images/a3000-web-keyboard.png)

*Keyboard now present. I couldn't very well leave off the red function keys.*

We now had a fifth machine. I could play Elite. I should probably have left it there.

## Enter Star Fighter 3000

The demo at the top of the page is useful because the aeroplane obligingly flies the same route every time. There are textured hills, buildings, bridges and an awful lot of ground coming towards you.

An early busy scene managed **16.3%**. No disc errors. No memory faults. Just a very long time to contemplate the scenery.

A great deal of the time was going into emulating the ARM2 instructions which *drew* the picture. By the time the Presto came to display it, most of the damage had been done.

We taught the emulator to recognise short sequences of ARM2 instructions, check the actual opcodes and emit [native Thumb-2 code](../../src/machines/a3000/thumb.inc) for the M33. One such sequence fetches texture colours by index and packs the pixels together. The addresses still come from the current memory map. If the guest changes the code, the cached version has to go. If an interrupt is due halfway across a polygon, the polygon can wait.

There's no test for the name of the game in that recogniser. Change a single unexpected opcode and the fast path declines the job.

<details>
<summary>How eleven ARM2 instructions turn into a texture lookup</summary>

The [indexed reader](../../src/machines/a3000/indexed.inc) is worth a look. The recogniser checks groups of eleven instructions. The first lookup finds a tile address, the second reads a byte within it. The last instruction tells us which register gets the result and how far to shift it. We can compile a run of these because there are no stores, branches or flag changes in the group. A partial group at either end of a time slice still has to leave the intermediate registers exactly as the ARM2 would. On a failed address translation, ordinary dispatch gets the faulting instruction back.

</details>

By R25 the texture code covered 49% of guest steps in the opening 90 seconds. In the slowest 7½ seconds it covered just 8%. The proportion spent calculating slopes had nearly quadrupled. That rather put paid to my plan of making the texture code go faster again.

We moved on to projecting vertices, clipping polygons, stepping down columns and handling short runs of pixels. The useful benchmark became a fixed amount of work in the flying demo, with a separate eye on the last section.

![Fifteen physical Presto runs. The full window rose from 68.31% at R25 to 98.34% at R39. The last section rose from 52.61% to 94.74%. R29 was the first 266 MHz build in this series.](assets/flight.svg)

*100% here means eight million guest steps per second. Each run covers 2,987,872,000 steps. It's a repeatable speedometer for this emulator. I wouldn't use it to certify the timing of an original ARM2.* [All fifteen runs and the clock comparison](measurements.md#star-fighter-3000)

### Which changes actually paid for themselves?

![Biggest Presto time savings relative to the preceding build. R29 saved 67.94 seconds, R27 saved 22.66, R28 saved 20.37, R30 saved 19.69 and R31 saved 17.78.](assets/gains.svg)

Those five steps account for **89% of the net time saved** from R25 to R39. Each bar measures the whole build against its predecessor. The largest step combined a software change with a faster clock. For R27 we could also pull the code apart and count the instructions saved by each change.

**R27 got rid of work on the common path.** Imagine checking for self-modifying code on every pixel store. For a write wholly within a 4 KiB physical page which has never held decoded code, we already know the answer. The word *physical* matters. Two logical addresses can refer to the same RAM. Write through one and you must invalidate code fetched through the other. [Here is the invalidation code](../../src/machines/a3000/arm2.c).

We also grouped consecutive ROM fetch counts and put a sentinel at the end of each 32-word decode line. In one replay, 631,787 of 836,043 consecutive texture probes reused the previous tile. Remembering its base address seemed worth a go.

![Two Cortex-M33 replays of R27 changes. Filtering writes helped scene 10 most. Counting ROM fetches together helped scene 4 most. The full set gained 8.15% and 9.21% respectively.](assets/r27.svg)

*Local Cortex-M33 instruction-count replays against R26. The first two rows isolate each change. From row three onwards the changes accumulate. The Presto has to contend with the real memory bus as well.*

**R28 took advantage of the fact that both processors are Arm.** We tagged handlers which needed a condition check, skipped the lookup on unconditional instructions and used the M33's `CMP` and `CMN` to work out the guest flags. We kept the mode and interrupt bits from the emulated processor. Rotation and clipping could now take a 71-instruction shortcut, with a separate exit when the object was already off the screen.

**R29 was the big one.** If you've just rotated a point in 3D, there's a fair chance you'll want to know where it goes on the screen. We moved the common decoder lookup inline, shared checked 32 KiB page translations with the indexed reader and extended the rotation path through projection. In one demanding replay, 4,255 of 5,851 rotations carried straight on into projection. Previously we'd gone back round the dispatcher in between.

We did turn the wick up from 250 to 266 MHz. Both are overclocks. How much of that big step at R29 was the clock? Running **R26 at both speeds** took it from 69.52% to 72.75%. R27 at 250 MHz managed 72.58%, almost matching R26 at 266 MHz. We never ran the 250 MHz R29 control on hardware, so I can't honestly tell you how many of those 67.94 seconds belonged to the clock.

**R30 and R31 went after the short runs.** A span is a run of pixels along a scan line. If it's three pixels long you can spend longer setting up the loop than drawing it. R30 chained horizontal span calculations to the stores that followed and reused translated code for part of a span. R31 batched vertex updates, masked columns and short byte plots. Look at the orange line. The last section went from 74.70% on R29 to 87.31% on R31. That's the part I wanted to play.

### The last few seconds

My favourite near miss came at R37. A fast path for rotation and clipping occasionally charged one extra instruction on an early exit. A RAM checksum caught it. Once corrected, all 15,000 sampled register and disc-read checks agreed. At R39 we could reuse a pair of address translations across successive byte transfers until a page changed. Code, cursor and screen writes still took the checked route.

The R25 run took 546.74 seconds. R39 took 379.78. The target was 373.484.

I was now looking for six seconds in a six-minute flight.

### The picture in memory was perfect

That was of limited consolation when the LCD was tearing horizontally. In R23 the linker had put time-critical display routines in flash. R23.1 moved them back to SRAM and the bands disappeared. There's now a [post-link check](../../src/machines/a3000/check_display.cmake) which fails the build if `scan`, `desktop` or the audio refill interrupt moves out of SRAM.

Missing vertical strokes were a different problem. We could shift the RGB data by one cycle of the programmable I/O block (PIO) relative to the pixel clock without altering the line period. That became the fixed A3000 phase in R39Z. I also kept the clearer text and greyscale static in R35. We recorded 96.87% against 96.91% on R34. I'd quite like to be able to read the speed indicator.

![Enlarged R34 and R35 renderings of the Star Fighter intro, QuickGuide and Elite icons](assets/text.png)

*R34 on the left, R35 on the right. Enlarged local renders. Look at the small letters in QuickGuide. A digital capture can show the difference in scaling. It couldn't show me the fault on the LCD.*

## The most demanding part of Elite

It was the keyboard reference card.

I opened Elite's Keystrip file in Draw and dragged the horizontal scrollbar from one end to the other. On R39Z, 19½ seconds of non-idle Presto samples averaged **31.69%**. Executing guest code accounted for 94.83% of wall time. Converting the desktop for the LCD accounted for 0.65%.

| Launch and Trade | Hold and Desktop |
|:---:|:---:|
| ![Left end of the Keystrip in Draw, with the scrollbar at the left](assets/keystrip-left.png) | ![The same Draw document scrolled right to Hold and Desktop](assets/keystrip-right.png) |

*Two frames from the Mac replay. Quite a lot of engineering went into moving that little grey rectangle.*

The Wimp was searching task lists and drawing outlines. Draw was searching memory, moving pixels and repainting. We sped up the [line drawing](../../src/machines/a3000/desktop_line.inc) and [search loops](../../src/machines/a3000/desktop_search.inc) and replayed the same operations on R39Z and R40.

| Operation on the Mac | R39Z CPU time | R40 CPU time | Reduction |
|---|---:|---:|---:|
| Drag a window | 24.871 ms | 11.651 ms | 53.2% |
| Open Keystrip | 264.918 ms | 228.145 ms | 13.9% |
| Drag the horizontal scroll thumb | 19.230 ms | 13.560 ms | 29.5% |
| Repaint on release | 79.748 ms | 71.588 ms | 10.2% |

These are medians from seven **Mac replay pairs**. All 287 paired checkpoints agreed, including RAM, display data, PC and status. A 53% saving on the Mac doesn't entitle me to write “twice as fast on Presto” in the README.

Incidentally, `F12`, `HELP`, Return was an excellent display test. RISC OS can scroll by moving the start of the display through a circular buffer. In this case there were 235 complete lines and **64 bytes of the next one** before the wrap. We had to finish that line from the start of the buffer. Against a linear reference, 21 wrong rows became zero. [The test is here if you'd like to try it.](../a3000-r40-desktop.md)

## Why playing Elite cost Star Fighter 48 seconds

[The five-machine v0.9.12 release](../releases/v0.9.12.md) went out with **R40.8**. We checked switching between all five machines on the Presto. The A3000 requested 266 MHz and the other four went back to 250 MHz. The following experiments came later.

I had two Prestos on the go. One was busy flying Elite. On the other I stopped the pilot, changed discs, quit Elite and started Star Fighter again, without rebooting RISC OS.

**86.85%.** Where on earth had the other eleven percentage points gone?

RISC OS lets software put itself in the queue to handle an operating system call. Elite had quit, but a little piece of software it loaded was still in that queue.

The module was `CLockUtils 1.07e`. The queue was the RISC OS `ByteV` chain. Every time Star Fighter asked the OS the same question, the call now went the long way round. An `OS_Byte 176` poll that used to take 71 or 80 guest steps now took 83 or 92. Our [poll accelerator](../../src/machines/a3000/poll.inc) quite correctly refused to recognise it. Quitting one game had slowed down another.

R47a watched for a return to the dispatcher within 71–96 instructions. It checked the CPU state, including the banked registers, allowing for the exception counter. A store that changed memory, I/O, a mapping change or an interrupt ruled out a replay. Once we knew the period, we could reproduce the state at the next event boundary, even part-way round the loop.

| After quitting Elite on the Presto | First demo | Wall time |
|---|---:|---:|
| R46d · Old poll lengths | 86.85% | 430.03 s |
| R47a · Learn the actual period | 97.88% | 381.59 s |
| R47b · Recognise a 22-instruction sample loop | 98.39% | 379.58 s |
| R47c · Pace the audio during loading | 98.36% | 379.71 s |

![Warm launch on Presto. Section nine of the demo went from 56.28% to 99.94% of target. The other nine sections together saved just over 19 seconds.](assets/warm.svg)

Learning the period recovered **48.44 seconds**. Look at section nine. R46d went round the slow way every time. R47a skipped nearly 54 million redundant steps there alone, saving **29 seconds**.

Then I chose the slightly slower of the last two builds.

R47b had dropped **20,898 audio samples** and stalled once between the disc change and the intro. We'd got rather good at emulating waiting. The loudspeaker was still operating in real time.

R47c paced accelerated ROM waits once the audio queue was half full, limited how far the playback routine could advance in one go and grouped large, aligned FileCore reads into short bursts. On the same loading test we lost **zero samples** and had **zero stalls**. The disc swap itself emptied a silent queue once on both builds.

I listened. It sounded clean. The repeat gave **98.37%** and the USB log stayed clear for 38 minutes and 14 seconds after the swap. Classic B68.2 was in Manual throughout, with its callback time included. That test earns Jameson precisely no combat points.

## Teaching Jameson to fly

I'd already got an [Elite Agent](https://github.com/andriodious/elite-agent) for the BBC machines. I wanted the same arrangement on the Archimedes. The Agent flies Commander Jameson's Cobra, trades, fights and tries to get home with enough of it left to save the game. Install it from the web page, change the pilot without having to reflash the emulator and let the firmware pick the right version for the machine.

One shared slot now holds a package with three pilots, for the Model B, Master and A3000. C64 and Spectrum ignore it. Firmware builds have `R` numbers. These Classic pilot experiments have `B` numbers. They changed independently, sometimes several times before lunch.

The [A3000 interface](../../src/machines/a3000/plugin.inc) lets the pilot read logical memory through the current MEMC map. It checks the supported disc and the running program before interpreting those bytes as ships, orientation, fuel, equipment and score. To fly it operates the emulated keys, mouse and buttons. It has to buy its kit in the shop like the rest of us.

![The Archimedes Elite Equip Ship screen with Fuel selected, the buy button and the Cobra](../images/a3000-equipment.png)

*The Equip Ship screen with a new commander's 100 credits. The important bit here is the orange bar.*

At Leesti we had **1,049.5 credits** and wanted to buy an ECM system for 600. In the [regression test](https://github.com/andriodious/elite-agent/blob/f2fd154c38787e9f8c8d4d62266994da3ada3fb1/tests/a3000_equipment.c) the mouse click gets lost. The orange bar stays on **Fuel**. Would you press Buy?

The [equipment fix](https://github.com/andriodious/elite-agent/releases/tag/acorn-leesti-f2fd154) checks the highlighted row and the item details before confirming. Afterwards it checks that the ECM is fitted and that there are exactly 449.5 credits left. If confirmation has already gone through and the figures don't agree, it stops. There's a limit to how often I'd like a computer to have another go with my credit balance.

### Attitude unavailable

On one Presto, B59 reached Mostly Harmless with 51 points safely on disc. The other got to 18 live, 17 saved, reported `Attitude unavailable` and left me looking at the title screen.

A local replay found a component of the ship's orientation matrix at −34,109. The pilot's guard was ±34,000. Both copies of the matrix agreed. One axis had shrunk to 89.67% of its nominal length.

Simply widening the limit would have made the warning disappear. I still wanted to know which way the ship was pointing.

B60 checked the lengths, angles and handedness of the axes. For small, consistent errors it reconstructed **its own copy** for steering. It left the game alone. If the checks failed it released the controls and sampled again, with tighter rules near the station. We reproduced the rejection locally. We never recorded the exact matrix from the board that stopped.

### How much better did Classic get?

I kept seeing Jameson turning round and round after another ship. Occasionally he'd break the monotony by firing at where it had been.

The useful distinction was **where to steer and when to fire**. They need different answers.

- **B60** steered two movement updates ahead of a receding ship. The laser used the current sight picture.
- **B61.2** led by three or four updates as a target moved across the sights. **B62** also used the type of ship and its turn to decide when to throttle back. At full throttle you can overshoot a perfectly good pirate.
- **B63** dealt with the chap behind. In one B62.1 flight the dashboard recorded ten rear evasions, no combat braking and no shots in 4 minutes 48 seconds. A local replay showed that on the inbound leg the pilot could evade but couldn't brake and pick up the attacker again. B63 followed the attacker through the turn with pitch, roll and braking, handing back to normal pursuit as soon as the target came into the forward hemisphere.
- **B64** favoured targets already near the sights. With a military laser, ECM, energy unit and healthy shields it could stay out for up to six unbanked points. **B65** insisted on a current sight lock for long-range shots and added a brake for slower docking traffic.

In a separate test we gave Jameson three seconds to return fire after an attack from behind on the way in. B62.1 fired back **0 times in 24 attacks**. B63 managed **9 in 21**, damaging the attacker on eight occasions. The numbers of attacks differ because, rather inconveniently for the statistician, the pirates react to what you do.

How do you compare them? Start each pilot with the same commander at the same place, delay launch by the same number of frames and let it fly six legs. Do that for the **24 starts common to all six builds**. Count the points that made it back to disc. Include the time spent getting killed and doing it all over again.

![Classic banked points per emulated hour in matched local patrols. B60 11.74, B61.2 16.02, B62 18.38, B63 27.35, B64 36.80, B65 35.41.](assets/patrol.svg)

**B60 banked 212 points and died 91 times. B65 banked 471 and died 30 times.** Allowing for the time taken, that's **3.02 times the banked points per emulated hour**. Every build finished 144 saves in this comparison. These were local emulator runs. Once the pilot changes its inputs, subsequent encounters can diverge.

![On the same 24 starts the share of trigger bursts associated with damage rose from 9.78% to 40.29%. Deaths per emulated hour fell from 5.04 to 2.26, with a low of 1.75 on B64.](assets/combat.svg)

B60 squeezed the trigger 10,635 times and 1,040 bursts were associated with damage. B65 managed 1,588 damaging bursts from just 3,941 attempts.

B63 was the turning point for survival. B64 banked the most points per hour. B65 fired more selectively and a greater proportion of bursts coincided with damage, yet its banked rate slipped slightly. The larger 47-start comparison between those two confirmed the improvement in burst accuracy. It couldn't settle which banked faster. One burst can contain several laser pulses. [The underlying figures are here.](measurements.md#classic-pilot)

On an actual Presto, a later B68.1 session banked 92 points in 2 h 23 min 7 s of emulated time, including five deaths and reloads. That's **38.57 points per hour** on that outing. I kept it off the graph because Jameson hadn't obligingly met the same pirates.

### Please wait for the ship in front

I watched B62.1 catch up with a ship which was also docking. I rather assumed it would wait.

It didn't.

The traffic check was looking for a ship travelling out of the station. Both ships were going **in**. In a local reproduction the gap fell from 953 to 110 units in 90 frames. The front shield went from 26 to 2. The pilot applied the brakes 49 frames after the impact.

![The B62.1 replay shows the shrinking gap up to impact. The B65 replay first braked with 793 units left, 67 frames before the old collision. B62.1 braked 49 frames late.](assets/following.svg)

B65 tracked the same hull and compared the separation every five frames. On the replay it braked **67 frames before** the original impact. A ship travelling in the right direction can still be travelling rather too slowly for the chap behind it. I believe this principle has also been tried on the M11.

Outbound traffic needed a second check. An arriving ship could hide one coming out. There was also a rather useful clue in Elite itself. All nine launches we saw in four instrumented patrols occurred when the game's tick counter divided by 500 left a remainder of 499.

B68 could now work out where the Cobra would be when the station next had the opportunity to launch a ship. Sometimes the best thing to do was to get a move on. It also looked beyond the ship in front for outbound traffic.

In a separate local comparison, B67 and B68 each completed 192 saves. Recorded final-approach collisions that destroyed a ship fell from **10 to 2**. The counter misses scrapes. Two remaining collisions are quite sufficient reason to keep testing.

### A 284-byte commander and an 800 KiB disc

Jameson still had to save. The first Save As involved dragging the icon to the floppy window. Once Elite remembered the pathname, Return would do. The pilot waited for the SD write to finish. A fresh load checked the commander we'd actually saved.

The original approach rewrote the whole ADF. On R45c we kept a bitmap of the 1 KiB blocks changed since mounting the disc. Eight hundred bits cost **100 bytes**. We needed the accumulated changes because the spare copy being reused could be more than one save behind.

On two separate hardware sessions the first three writes were **800 KiB, 800 KiB, 5 KiB**. The two full saves established the working copies. The third updated the marked blocks in the spare, synchronised it and checked the entire image before rotating the files.

Writing just 1/160 of the image took the SD portion of the save from about 3.58 seconds on R43a to 1.53 seconds on the two warm R45c saves. Checking the source and reading back the result accounted for most of what remained. I was quite happy to spend a second making sure Jameson was still there.

### Ten seconds of absolutely nothing

I wanted to see the data on the next system before Jameson set off. B68.4 paused for ten seconds. The web panel counted down beautifully. Where was the page?

![Local Elite replay. The top pair shows Data on Riedquat at 2 and 9.8 seconds. The lower pair shows Local Systems at the same times when F7 is deliberately missed.](assets/riedquat.png)

*Left to right, 2 and 9.8 seconds. Above, we get the data on Riedquat. Below, we deliberately lose the F7 keypress.*

Both replays counted exactly 500 frames. Both pilots went to Riedquat. Only one of them told me about the inhabitants. The timer measured how long we'd waited. It couldn't tell us whether Elite had drawn the page. That reproduced the symptom locally. We still had to establish what happened on the Presto.

## Did he ever make Elite?

| Mostly Harmless at Uszaa | Elite at Lave |
|:---:|:---:|
| ![Local commander status at Uszaa showing Mostly Harmless](assets/mostly-harmless.png) | ![Local commander status at Lave showing Elite after a cold reload](assets/elite.png) |

Yes, in a separate **local** campaign. We used several controllers, selected launch timings and repeated encounters. From 51 to 9,800 points took 2,544 saves, 137 deaths and 203.74 emulated hours. We cold-loaded the commander and checked the boundary. At 9,799 he was Very Deadly. At 9,800 he was Elite.

On the **Presto**, Classic B68.4 restored a commander with 1,357 points, a military laser, ECM and an energy unit. He was **Average**. Later he saved at 1,382. He was killed, reloaded and still had 1,382. I'm rather more pleased with that one.

So, did we get an A3000 running at full speed? In ordinary Elite flight, yes. Star Fighter averaged a shade over 98% in that last demo, with slower patches. Draw still had plenty to teach us. If you're testing your own emulator, by all means fly under the bridge. Then try scrolling the instructions.

One last request came out of watching him die. I'd asked for turbo whilst loading, saving and getting on with the less interesting bits of space travel. Somehow we'd included Game Over. B68.3 dropped turbo and cancelled the temporary jump mute when Jameson died, then allowed acceleration again when the pilot asked for the Filer to reload. Six local death sequences passed. I still wanted to hear it on the hardware.

Having gone to all that trouble to get the sound working, I think I'm entitled to hear the explosion.

---

**Your turn.** Which A3000 game would you put in the drive, and what would you do in the first five minutes to break the emulator?

[Back to RP2350 8-bit Retro](../../README.md) · [Set up the A3000](../acorn-a3000.md) · [Measurements and test conditions](measurements.md) · [A3000 source](../../src/machines/a3000) · [Credits](../../CREDITS.md)
