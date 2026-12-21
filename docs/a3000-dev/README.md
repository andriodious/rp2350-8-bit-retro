# How I got an Acorn A3000 running on a Pimoroni Presto

*Andy Nightingale · 16–20 December 2026 · Flight tests updated 21 December*

[8bitkick and the contributors to *BBC Micro on the RP2350*](https://github.com/8bitkick/rp2350-bbc-micro) had already got a BBC Micro Model B and a BBC Master 128 running on a [Pimoroni Presto](https://shop.pimoroni.com/products/presto). You chose which BBC you wanted when you installed the software.

We put both BBCs on the same menu and added the Commodore 64 and ZX Spectrum 48K. Four 8-bit computers on one little board. We called it *8-bit Retro*.

So naturally I decided to add a 32-bit computer.

The **Acorn Archimedes A3000** was a computer built into its keyboard. It had an ARM2 processor, a 3½-inch floppy drive and a three-button mouse. Switch it on and you could be looking at Acorn's **RISC OS** desktop, with its grey background and a row of icons along the bottom. I wanted to open the floppy disc, double-click `!Elite` and fly a spaceship.

The **Presto** is a four-inch touchscreen with a Raspberry Pi RP2350 microcontroller behind it. That little chip would have to run the whole show. Here's what I wanted to fit on it.

| RISC OS 3.11 · Open Apps | Archimedes Elite · Equip the Cobra |
|:---:|:---:|
| ![Acorn desktop with the Apps directory open above the icon bar](../images/a3000-desktop.png) | ![Elite equipment screen with a Cobra and 100 credits](../images/a3000-equipment.png) |

*Two screen captures from the finished emulator. On the Presto, one, two or three fingers give you the three mouse buttons. I was quite pleased with that.*

An emulator has to convince the original software that its computer is still there. When *Elite* asks for a sector from the floppy drive, the Presto finds those bytes in a file on a microSD card. When the game draws a ship, it writes to what it thinks is the A3000's memory. The Presto has to get the picture out of that memory and onto the glass in time for the next one.

At 11.49 pm on 16 December I asked Codex, the AI coding assistant I worked with on the project, what it thought the chances were of doing all that at full speed.

The estimate came back at 40–60%.

I took that as a yes.

By the following evening I could fly the ship. By the weekend I was trying to work out why flying it was quicker than scrolling through the instructions.

[First boot](#no-keyboard-present) · [Star Fighter 3000](#enter-star-fighter-3000) · [Biggest gains](#which-changes-actually-paid-for-themselves) · [The desktop](#the-most-demanding-part-of-elite) · [Elite Agent](#teaching-jameson-to-fly) · [Pilot results](#how-much-better-did-classic-get) · [The new flight tests](#the-long-way-to-the-shops)

> **Fancy a go?** [Install the five-machine software](../../README.md#install-and-use), then [add your A3000 operating system and discs](../acorn-a3000.md). The [Christmas release](../releases/v0.9.13.md) also offers an optional autopilot for *Elite*. You can play perfectly happily without it.

## What was on the desk?

[8bitkick's project](https://github.com/8bitkick/rp2350-bbc-micro) gave us a head start. We already had code to drive the Presto's display, read the memory card and talk to a keyboard. Our menu now lets you pick which of five computers to start. Only one runs at a time, so they can all use the same memory.

My development computer was an Apple MacBook. Alongside it were two Prestos. I could do a lot of the testing on the Mac, but there was only one way to find out whether a four-inch Acorn was any use.

| On the desk | What I used it for |
|---|---|
| **Mac** | Build the software and replay a test from a known starting point. I could make the same window move or the same ship turn hundreds of times and compare two versions. |
| **Presto** | Run the emulator on the actual chip. This is where I timed the games, looked at the screen and listened to the sound. It only needs power to keep playing. |
| **USB cable** | Copy each new version of the software to the board and bring back a running commentary from the Presto. During a flying test it reported roughly every 1½ seconds how much work it had done, how long it took and whether anything had gone wrong. |

For each **replay** I started with the same contents of memory and fed in the same mouse movements or keypresses. Getting a video to play twice would have been considerably less trouble. I could use the slow, straightforward version of the emulator as a reference and check that the faster one left the same numbers in the processor's registers and the same bytes in memory. A fast result on the Mac earned a trip down the USB cable. Every so often the Presto expressed a completely different opinion.

Each time we made a new test version, or **build**, it got a number. On the graphs **v** marks an early stand-alone prototype, **R** an A3000 build within the five-machine software and **B** an *Elite* autopilot build. The Christmas release pairs R47c-FS2 with B68.5. You can [inspect the measurements](measurements.md) without having to install any of them.

## An Arm emulating an ARM. How hard can it be?

The original A3000 and the Presto both have Arm processors. Annoyingly, they speak different dialects. An A3000 program contains ARM2 instructions. The two Cortex-M33 cores in the Presto run a newer instruction set called Thumb. We had to translate between the two.

I'll call the simulated A3000 the **guest** and the processor doing the work the **host**. Here's the sum that made me think it might just be possible.

The A3000's ARM2 ran at 8 MHz. I was already running the Presto at 250 MHz, well above its standard 150 MHz. On a rather generous assumption of four million ARM2 instructions a second, that gives one Cortex-M33 core **62.5 clocks per instruction**. Out of that we have to fetch the instruction, work out what it means, decide whether it should execute, do the work and keep the rest of the machine ticking.

An ARM2 instruction can say, in effect, “only do this if the previous answer was zero”. Even when the answer was seven, I still had to fetch that instruction and check. We called each opportunity to execute an instruction a **slot**. Budget for eight million slots a second and we're down to **31¼ host clocks per slot**. That includes any time spent waiting for memory.

The Presto has a small amount of fast memory on the chip (SRAM) and 8 MiB of slower memory outside it (PSRAM). The A3000's memory and the screen have to share that second lot. Measuring the processor with the memory bus all to itself would have been a lovely way of getting the wrong answer.

So the first test used tiny ARM2 programs on one core. The other read 80 KiB from external memory for every simulated picture, as a busy display might. I loaded the test itself into temporary memory. Switching off got me back to the other machines.

![Mixed ARM2 test on Presto at 250 MHz. Throughput rose from 1.79 to 3.78, 3.91 and 4.07 million fetched slots per second from v3 to v6.](assets/cache.svg)

The jump at v4 came from remembering how to execute an instruction the second time round. We kept that information in a small table called a **decode cache**. Find your instruction in the table and you've got a hit. Miss and you have to work it all out again. Our first loop fitted beautifully. So we wrote one that didn't.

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

On the deliberate clash test that took us from 1.33 to 5.39 million slots per second. On the mixed loop in the graph, the very same change took us from 3.91 to 4.07. If you're ever offered a fourfold improvement in an emulator, do ask what was running at the time.

## No keyboard present

The A3000 kept its operating system in read-only memory (ROM). I had a 2 MiB file containing a copy of RISC OS 3.11. The next job was to let the ARM2 start at its first instruction and see how far it got before it asked for a piece of hardware we hadn't built yet.

We divided the external memory into 2 MiB of working memory for the A3000, 2 MiB for that ROM and a temporary 4 MiB drive called `ARCROM`. The drive appeared on my Mac when I plugged in the Presto. I copied the ROM onto it and watched the diagnostic messages come back up the cable. That was the prototype. Today's version reads `RISCOS.ROM` from the microSD card.

We used our reference interpreter, which works through one ARM2 instruction at a time. At reset the memory controller, MEMC, makes the ROM visible at address zero. Once the processor jumps up into high ROM, the operating system can start mapping RAM. The input/output controller (IOC) supplies interrupts and timers. Writes to the video controller (VIDC) tell us how to turn the contents of memory into a picture.

After 140 million steps, 710 changes to the memory map and 1,235 writes to the video controller, I had a star prompt. That's the RISC OS command line. Getting from the picture on the left to the one on the right took another two prototypes.

| v7 · Supervisor | v9 · The Apps directory |
|:---:|:---:|
| ![RISC OS 2048K, No keyboard present – autobooting, Supervisor and a star prompt](assets/supervisor.png) | ![The first desktop with the Apps directory open](../images/a3000-desktop.png) |

*These are the pictures as they appeared in the A3000's screen memory, known as the framebuffer. The v7 prototype only managed to put part of the left-hand one on the Presto's display.*

“No keyboard present” was an entirely reasonable assessment of the situation.

At power-on the real keyboard and computer exchange a short sequence of bytes to say they're ready. In v8 we taught the emulator to carry on both sides of that conversation. RISC OS accepted `HELP` and Return, and acknowledged a mouse packet. Typing `DESKTOP` produced “File not found”.

The A3000 remembered which desktop and screen mode to start in, even with the power off. We'd forgotten to give it anything to remember them in. The crucial part turned out to be two bits on the I/O controller. Acorn used them to talk to a little chip that stored the configuration. We [emulated both wires](../../src/machines/a3000/rtc.inc) of that connection, called I²C, and put the settings where the ROM expected to find them, at address `0x50`. We chose the desktop as the startup environment and screen mode 12. The unmodified ROM did the rest.

The first mouse test moved the pointer to Apps, pressed Select and released it. Ten movement packets, two button changes and twelve acknowledgements later, up came the directory.

Naturally, I opened `!Configure`, the program for changing the machine's settings. It crashed.

## The stack pointer that belonged to somebody else

When a program calls the operating system, the processor switches from user mode to supervisor mode. Each has its own stack, a place to leave things you'll need when you come back. We'd managed to tidy up the wrong stack.

This was the instruction that caught us out.

```armasm
LDMIA sp!, {pc}^
```

In this case the ARM2 loads the return address off the supervisor stack, advances the stack pointer and returns to user mode. The two modes have separate stack pointers. We'd switched modes too early, so the write-back went to the wrong one.

<details>
<summary>How one ARM2 instruction can corrupt a perfectly good stack</summary>

On this early Arm, the program counter (PC) shares a register with the processor status. Only 26 bits are available for addresses. Our [ARM2 state](../../src/machines/a3000/arm2.h) keeps the next instruction address separately from the flags, interrupt masks and mode bits. An ordinary read of the PC as an operand sees the pipeline eight bytes ahead. On this return we have to split the loaded word back into an address (`0x03fffffc` mask) and status, and do it in the right order.

The [regression test](../../src/machines/a3000/testcases.h) is rather smaller than RISC OS. Give the user a stack pointer of 42 and the supervisor one of 256. Put `0x80` on the supervisor stack. Execute that one instruction. The PC should now be `0x80`, the user should still have 42 and the supervisor should have 260.

</details>

I'd have been quite happy with a working Configure at this stage. Preferably before the kettle boiled.

![The same RISC OS desktop checkpoint took 122.88 seconds in v9, 31.09 in v10, 30.79 in v10.1 and 21.32 in v11.](assets/boot.svg)

The graph times the same stretch of startup each time. The first attempt took two minutes. RISC OS spent a surprising amount of that time waiting for things. In v10, once we'd recognised a countdown or a loop polling the IOC, we could work out how many iterations would fit before the next hardware event. We charged the guest for those iterations and stopped in time to service the event. That one build saved **91.79 seconds**. We still booted the ROM from scratch.

<details>
<summary>Three loops worth accelerating and how to catch a bad shortcut</summary>

- **`SUBS` followed by a `BNE` back to the `SUBS`.** For a non-zero counter, execute `min(counter, slots_left / 2)` complete pairs. Derive NZCV from the *last* subtraction. If the slice ends after a lone `SUBS`, leave the PC at the branch. A starting value of zero wraps, so treating that as zero iterations is a bug.
- **IOC polling.** Recognise the seven instructions in ROM, check the base register and processor mode, and latch the timer. While the value is unchanged, subsequent trips round the inner loop take four slots. Keep the read and write counts and the final flags. Stop at the next IOC tick.
- **The Wimp task list.** The window manager was walking inactive slots. Check the memory mapping and permissions, advance ten guest slots per empty entry and give control back at the first live task, the table end or the event boundary.

The test I like here is to run a loop with a budget of one instruction, then two, then three, and so on. Compare the intermediate registers, flags, memory and device state against the slow interpreter. A test that only checks the answer at loop exit can be spectacularly reassuring.

</details>

The stack fix went into v10.1. In v11 we found some spare memory in an unlikely place. The Presto's wireless chip needs code loaded at startup. Once we'd unpacked it, we could reuse the on-chip memory that held the compressed copy. That gave us room for 8,192 decoded instructions. We also sped up block transfers and grouped some of the bookkeeping. The same desktop appeared in just over 21 seconds. We checked the screen contents by computing a single number from the pixels, a checksum. All four came out at `DC56F9BC`. The timer started after loading the ROM.

## A floppy disc, a mouse and a loudspeaker

| v10.1 · Configure, still running | v12.1 · A rather better test program |
|:---:|:---:|
| ![The RISC OS Configuration window open over Apps](assets/configure.png) | ![Archimedes Elite title screen from the v12.1 local replay](../images/a3000-elite.png) |

Warren Burch and Clive Gringras had very kindly provided an entire galaxy with which to test the floppy drive.

In *Elite* you start as Commander Jameson, trading cargo and fighting pirates in a Cobra Mk III. My copy was in an Archimedes disc image (ADF), a file containing every sector of a floppy. An 800 KiB E-format disc gave us 80 tracks, two sides and five 1 KiB sectors per track. FileCore is the part of RISC OS that looks after discs. Our first [virtual drive](../../src/machines/a3000/drive.c) answered its requests using a copy of the image in external memory. It was read-only. Opening `!Elite` got me as far as Jameson. Clicking on him exposed two more faults.

Some of the data was going to the wrong place. We'd swapped two bits of the address when the memory controller was working in 32 KiB chunks. Worse, RISC OS was waiting for a signal from the floppy drive to say it had finished. Our drive had already finished. It had neglected to mention this.

We corrected the addresses and told FileCore when it first asked about the drive that our transfers completed immediately. Up came Mode 13, the game's 320 × 256 colour display. Four pixels across the game screen became six on the 480-pixel panel.

Before attempting the music, I wanted one note. RISC OS comes with BBC BASIC, so the sound test fitted on one line.

```basic
SOUND 1,-15,100,100
```

Acorn's video chip also handles sound. We decoded its eight audio channels and mixed them down to one for my loudspeaker. On one output pin, GPIO43, the Presto varies the width of electrical pulses to reproduce the waveform. A filter and a small amplifier take it from there. There was a slight snag. Whenever the emulator slowed down, so did the music. We kept a small queue of sound samples ready to play. A hardware feature called direct memory access (DMA) fed them to the output in batches, leaving the processor free to get on with the next job. Later, [overlapping similar bits of the waveform](../../src/machines/a3000/audio.c) let us vary how much audio we consumed whilst keeping the pitch much steadier.

<img src="../presto/sound-mod-build.jpg" alt="Inside the Presto case showing the loudspeaker, stripboard filter and amplifier" width="480">

*My [Presto sound modification](../presto/sound-mod.md). Eight channels in, one little loudspeaker out.*

The first build to sit alongside the four 8-bit machines was **R01**. I wanted the whole touchscreen for the mouse. One, two and three fingers gave me Select, Menu and Adjust. The Presto's physical BOOT button brought up the keyboard and settings. A SteelSeries Nimbus gamepad could move the pointer too. For longer typing sessions I could open a web page served by the Presto over Wi-Fi and use its keyboard from a browser.

![The web keyboard with the A3000's red function keys](../images/a3000-web-keyboard.png)

*Keyboard now present. I couldn't very well leave off the red function keys.*

We now had a fifth machine. I could play Elite. I should probably have left it there.

## Enter Star Fighter 3000

*Star Fighter 3000* puts you at the controls of an aircraft over a 3D landscape. Leave the game alone and it flies a demonstration for you.

| Take-off | Flypast |
|:---:|:---:|
| ![Star Fighter 3000 taking off in demonstration mode](../images/a3000-takeoff.png) | ![Star Fighter 3000 flying under a bridge in demonstration mode](../images/a3000-flypast.png) |

This is an unusually considerate benchmark. The aircraft obligingly flies the same route every time. There are textured hills, buildings, bridges and an awful lot of ground coming towards you.

For the games I gave the emulator a speedometer. **100%** means the Presto delivers our target of eight million guest steps in one real second. At **50%** the same work takes two seconds. It's a useful comparison between versions, with no claim that every instruction takes exactly as long as on a real ARM2.

An early busy scene managed **16.3%**. One second's work took just over six seconds. No disc errors. No memory faults. Just a very long time to contemplate the scenery.

A great deal of the time was going into emulating the ARM2 instructions which *drew* the picture. By the time the Presto came to display it, most of the damage had been done.

The ground is covered in little pictures, or **textures**, that the game has to stretch and tilt as the aircraft moves. If the game is going to paint the next few hundred pixels the same way, why make the emulator rediscover the recipe for every pixel? We taught it to recognise short sequences of ARM2 instructions, check the actual opcodes and emit [native Thumb-2 code](../../src/machines/a3000/thumb.inc) for the M33. One such sequence fetches texture colours by index and packs the pixels together. The addresses still come from the current memory map. If the guest changes the code, the cached version has to go. If an interrupt is due halfway across a polygon, the polygon can wait.

There's no test for the name of the game in that recogniser. Change a single unexpected opcode and the fast path declines the job.

<details>
<summary>How eleven ARM2 instructions turn into a texture lookup</summary>

The [indexed reader](../../src/machines/a3000/indexed.inc) is worth a look. The recogniser checks groups of eleven instructions. The first lookup finds a tile address, the second reads a byte within it. The last instruction tells us which register gets the result and how far to shift it. We can compile a run of these because there are no stores, branches or flag changes in the group. A partial group at either end of a time slice still has to leave the intermediate registers exactly as the ARM2 would. On a failed address translation, ordinary dispatch gets the faulting instruction back.

</details>

By R25 the texture code covered 49% of guest steps in the opening 90 seconds. In the slowest 7½ seconds it covered just 8%. The proportion spent calculating slopes had nearly quadrupled. That rather put paid to my plan of making the texture code go faster again.

We switched to the geometry. For each patch of ground the game has to work out where its corners land on the screen, cut off the bits outside the view and fill what's left. We made each of those operations cheaper. The useful benchmark became a fixed amount of work in the flying demo, with a separate eye on the last section.

![Fifteen physical Presto runs. The full window rose from 68.31% at R25 to 98.34% at R39. The last section rose from 52.61% to 94.74%. R29 was the first 266 MHz build in this series.](assets/flight.svg)

*Each run covers the same 2,987,872,000 steps on a Presto. Green shows the whole flight and orange picks out the last section, where the emulator had to work particularly hard.* [All fifteen runs and the clock comparison](measurements.md#star-fighter-3000)

### Which changes actually paid for themselves?

![Biggest Presto time savings relative to the preceding build. R29 saved 67.94 seconds, R27 saved 22.66, R28 saved 20.37, R30 saved 19.69 and R31 saved 17.78.](assets/gains.svg)

Those five steps account for **89% of the net time saved** from R25 to R39. Each bar measures the whole build against its predecessor. The largest step combined a software change with a faster clock. For R27 we could also pull the code apart and count the instructions saved by each change.

**R27 saved time on every trip round the drawing loop.** Games can change the very instructions we're keeping in the cache. When they do, those old translations must go. Imagine checking for self-modifying code on every pixel store. For a write wholly within a 4 KiB physical page which has never held decoded code, we already know the answer. The word *physical* matters. Two logical addresses can refer to the same RAM. Write through one and you must invalidate code fetched through the other. [Here is the invalidation code](../../src/machines/a3000/arm2.c).

We also counted consecutive reads from ROM in one go. A marker at the end of each 32-word cache line saved us a check on the way through. In one replay, 631,787 of 836,043 consecutive texture probes reused the previous tile. Remembering its base address seemed worth a go.

![Two Cortex-M33 replays of R27 changes. Filtering writes helped scene 10 most. Counting ROM fetches together helped scene 4 most. The full set gained 8.15% and 9.21% respectively.](assets/r27.svg)

*On the Mac I used QEMU, a program that can simulate the Presto's processor, to count the instructions needed for the same work in two scenes. Each row compares against R26. The first two rows isolate each change. From row three onwards the changes accumulate. The Presto has to contend with the real memory bus as well.*

**R28 let the Presto do some of the arithmetic bookkeeping.** Both processors record whether an answer was zero, negative or produced a carry. These are called flags. We tagged handlers which needed a condition check, skipped the lookup on unconditional instructions and used the M33's `CMP` and `CMN` to work out the guest flags. We kept the mode and interrupt bits from the emulated processor. Rotation and clipping could now take a 71-instruction shortcut, with a separate exit when the object was already off the screen.

**R29 was the big one.** If you've just rotated a point in 3D, there's a fair chance you'll want to know where it goes on the screen. We joined rotation to projection, the calculation that turns a 3D point into a position on the screen. We also moved the common decoder lookup into the main loop and shared the work of turning A3000 addresses into real memory addresses for the texture reader. In one demanding replay, 4,255 of 5,851 rotations carried straight on into projection. Previously we'd gone back to the main instruction loop in between.

We did turn the wick up from 250 to 266 MHz. Both are overclocks. How much of that big step at R29 was the clock? Running **R26 at both speeds** took it from 69.52% to 72.75%. R27 at 250 MHz managed 72.58%, almost matching R26 at 266 MHz. We never ran the 250 MHz R29 control on hardware, so I can't honestly tell you how many of those 67.94 seconds belonged to the clock.

**R30 and R31 went after the short runs.** A span is a run of pixels along a scan line. If it's three pixels long you can spend longer setting up the loop than drawing it. R30 chained horizontal span calculations to the stores that followed and reused translated code for part of a span. R31 batched vertex updates, masked columns and short byte plots. Look at the orange line on the [flight graph](assets/flight.svg). The last section went from 74.70% on R29 to 87.31% on R31. That's the part I wanted to play.

### The last few seconds

My favourite near miss came at R37. A fast path for rotation and clipping occasionally charged one extra instruction on an early exit. A checksum of the A3000's working memory disagreed with the reference. Once corrected, all 15,000 sampled register and disc-read checks agreed. At R39 we could reuse a pair of address translations across successive byte transfers until a page changed. Code, cursor and screen writes still took the checked route.

The R25 run took 546.74 seconds. R39 took 379.78. The target was 373.484.

I was now looking for six seconds in a six-minute flight.

### The picture in memory was perfect

I could take a perfect screenshot and still see horizontal bands across the game on my desk.

The game draws into A3000 memory. The emulator takes those pixels, scales them to fit the Presto's 480 × 480 display and feeds the Presto's liquid crystal display (LCD) one row at a time. My screenshot came from memory. It could tell me what the picture *should* look like. To find out what got through the last few inches of electronics I had to look at the Presto.

**Horizontal bands.** In R23 the tool that puts the finished program together had placed some time-critical display routines in flash, the chip that stores the software when the power is off. Fetching code from there could hold up a row of pixels. R23.1 put those routines back in fast on-chip memory and the bands disappeared. A [check at build time](../../src/machines/a3000/check_display.cmake) now catches the same mistake before it gets near the board.

**Tiny lettering.** Try fitting a wide desktop onto a square screen. Which columns do you keep? Get it wrong and the thin strokes in the letters start disappearing. Here's a case where comparing the digital pictures *did* help.

![Enlarged R34 and R35 renderings of the Star Fighter intro, QuickGuide and Elite icons](assets/text.png)

*R34 on the left, R35 on the right. Look at QuickGuide and the little exclamation mark on !Elite. These are enlarged pictures from the Mac test.*

I kept the clearer text and the corrected greyscale TV static in the game's intro. R35 recorded 96.87% against 96.91% on R34, well within the scatter I'd expect from two runs. I'd quite like to be able to read the speed indicator.

**Missing vertical strokes on the panel.** A different fault came and went on the desktop. The LCD samples each pixel's colour on a clock signal. We could adjust when the red, green and blue data arrived by one tick of the Presto's programmable I/O hardware without changing the length of a line. R39Z kept that timing.

A later test for [the Christmas build](../releases/v0.9.13.md) was wonderfully low tech. Turn the volume down. Saving a setting writes to flash, just when we still need to feed the screen. With the display code running from fast on-chip memory during the write, both Prestos kept the picture steady.

## The most demanding part of Elite

It was the keyboard reference card.

*Elite* comes with a file called **Keystrip**. It's a long, thin guide to the function keys that you can print and keep by the keyboard. Acorn's drawing program, `!Draw`, opens it. On our little screen you can only see part of it at once.

I dragged the horizontal scrollbar from one end to the other. On R39Z the Presto averaged **31.69%** during the 19½ seconds when the A3000 was busy. The figures coming back over USB gave me a fairly good clue where to look. Executing guest code accounted for 94.83% of wall time. Converting the desktop for the LCD accounted for 0.65%.

| Launch and Trade | Hold and Desktop |
|:---:|:---:|
| ![Left end of the Keystrip in Draw, with the scrollbar at the left](assets/keystrip-left.png) | ![The same Draw document scrolled right to Hold and Desktop](assets/keystrip-right.png) |

*Two frames from the Mac replay. Quite a lot of engineering went into moving that little grey rectangle.*

The RISC OS window manager, known as the Wimp, was searching task lists and drawing outlines. Draw was searching memory, moving pixels and repainting. We sped up the [line drawing](../../src/machines/a3000/desktop_line.inc) and [search loops](../../src/machines/a3000/desktop_search.inc) and replayed the same operations on R39Z and R40.

| Operation on the Mac | R39Z CPU time | R40 CPU time | Reduction |
|---|---:|---:|---:|
| Drag a window | 24.871 ms | 11.651 ms | 53.2% |
| Open Keystrip | 264.918 ms | 228.145 ms | 13.9% |
| Drag the horizontal scroll thumb | 19.230 ms | 13.560 ms | 29.5% |
| Repaint on release | 79.748 ms | 71.588 ms | 10.2% |

I ran each action seven times on the Mac with the old code and seven times with the new. The table shows the middle result for processor time in each set. All 287 paired checkpoints agreed, including RAM, display data, PC and status. A 53% saving on the Mac doesn't entitle me to write “twice as fast on Presto” in the README.

Press F12 to bring up the command line, type `HELP` and press Return. The list of commands makes the screen scroll. It was an excellent display test. RISC OS can scroll by moving the start of the display through a circular buffer. In this case there were 235 complete lines and **64 bytes of the next one** before the wrap. We had to finish that line from the start of the buffer. Against a linear reference, 21 wrong rows became zero. [The test is here if you'd like to try it.](../a3000-r40-desktop.md)

## Why playing Elite cost Star Fighter 48 seconds

[Version 0.9.12](../releases/v0.9.12.md) shipped with R40.8. We checked switching between all five machines on the Presto. The A3000 requested 266 MHz and the other four went back to 250 MHz. I thought I'd finished timing that flying demo.

By now I had two Prestos on the desk running *Elite*. The optional **Elite Agent** plugin was flying the ships for me while I tested the emulator. On one board I stopped the pilot, changed the virtual floppy, quit *Elite* and started *Star Fighter 3000*. I left RISC OS running, just as you would between games on an A3000.

The same stretch of flying that had taken about 380 seconds in my earlier tests now took **430 seconds**. Both games worked. There was no error. I'd changed the order in which I'd played them.

How on earth could *Elite* slow down a game I started after I'd quit it?

RISC OS lets software put itself in the queue to handle an operating system call. Elite had quit, but a little piece of software it loaded was still in that queue.

The module was `CLockUtils 1.07e`. The queue was the RISC OS `ByteV` chain. Every time Star Fighter asked the OS the same question, the call now went the long way round. One call, `OS_Byte 176`, was being made repeatedly while the game waited. Such a loop is called polling. A poll that used to take 71 or 80 guest steps now took 83 or 92. Our [poll accelerator](../../src/machines/a3000/poll.inc) quite correctly refused to recognise it. Quitting one game had slowed down another.

The fix was to let the emulator measure a trip round the loop before deciding how many repeats it could safely skip.

<details>
<summary>When is it safe to skip another trip round the loop?</summary>

R47a watched for a return to the dispatcher within 71–96 instructions. It checked the CPU state, including the banked registers, allowing for the exception counter. A store that changed memory, I/O, a mapping change or an interrupt ruled out a replay. Once we knew the period, we could reproduce the state at the next event boundary, even part-way round the loop.

</details>

| After quitting Elite on the Presto | First demo | Wall time |
|---|---:|---:|
| R46d · Old poll lengths | 86.85% | 430.03 s |
| R47a · Learn the actual period | 97.88% | 381.59 s |
| R47b · Recognise a 22-instruction sample loop | 98.39% | 379.58 s |
| R47c · Pace the audio during loading | 98.36% | 379.71 s |

![Warm launch on Presto. Section nine of the demo went from 56.28% to 99.94% of target. The other nine sections together saved just over 19 seconds.](assets/warm.svg)

Running both versions after *Elite* gave us a fairer comparison. Learning the period recovered **48.44 seconds** between R46d and R47a. Look at section nine. R46d went round the slow way every time. R47a skipped nearly 54 million redundant steps there alone, saving **29 seconds**.

Then I chose the slightly slower of the last two builds.

R47b had dropped **20,898 audio samples** and stalled once between the disc change and the intro. We'd got rather good at emulating waiting. The loudspeaker was still operating in real time.

R47c paced accelerated ROM waits once the audio queue was half full, limited how far the playback routine could advance in one go and grouped large, aligned FileCore reads into short bursts. On the same loading test we lost **zero samples** and had **zero stalls**. The disc swap itself emptied a silent queue once on both builds.

I listened. It sounded clean. The repeat gave **98.37%** and the USB log stayed clear for 38 minutes and 14 seconds after the swap. I left the optional pilot installed but switched to Manual. The figures include the time the emulator spent checking in with it. The pilot version was Classic B68.2. That test earns Jameson precisely no combat points.

## Teaching Jameson to fly

My first ambition was to fly *Elite* on an Archimedes. Having achieved that, I put quite a lot of effort into finding somebody else to fly it.

In *Elite*, you buy cargo on one planet, fly to another system and try to sell it at a profit. Pirates take an interest. To save your progress you have to get home in one piece and fly through a slot in a rotating space station.

[8bitkick's original Elite Agent](https://github.com/8bitkick/elite-agent) was a plug-in pilot for the BBC Master. By now [our version](https://github.com/andriodious/elite-agent) could fly on either BBC. I wanted to give the A3000 the same treatment, installing the pilot from the Presto's web page so I could change it without reinstalling the whole emulator. That meant I could leave the computer alone while I taught Jameson a little road sense.

One reserved area in the Presto's permanent memory holds a file containing three pilots. The Model B, Master and A3000 each pick out their own. The C64 and Spectrum ignore it. On the A3000, **Classic** is the default flying style. I used it as my yardstick while changing the way the pilot handled a fight.

The [A3000 interface](../../src/machines/a3000/plugin.inc) lets the pilot look up the game's instruments in memory, following the same address map as the ARM2. It checks the supported disc and the running program before interpreting those bytes as ships, orientation, fuel, equipment and score. To fly it operates the emulated keys, mouse and buttons. It has to buy its kit in the shop like the rest of us.

Remember the orange bar on the ship equipment screen at the top of this article? It shows which item you're about to buy. On the planet Leesti we had **1,049.5 credits** and wanted to spend 600 on electronic countermeasures (**ECM**), the device that deals with incoming missiles.

In the [test that recreates the fault](https://github.com/andriodious/elite-agent/blob/f2fd154c38787e9f8c8d4d62266994da3ada3fb1/tests/a3000_equipment.c) the mouse click gets lost. The orange bar stays on **Fuel**. Would you press Buy?

The [equipment fix](https://github.com/andriodious/elite-agent/releases/tag/acorn-leesti-f2fd154) checks the highlighted row and the item details before confirming. Afterwards it checks that the ECM is fitted and that there are exactly 449.5 credits left. If confirmation has already gone through and the figures don't agree, it stops. There's a limit to how often I'd like a computer to have another go with my credit balance.

### Attitude unavailable

A kill earns combat points. Earn enough and your rating improves, starting at *Harmless* and eventually reaching *Elite*. The live score includes the current flight. I call a point **banked** once it's in the save on disc and will still be there after a fatal encounter.

On one Presto, B59 reached Mostly Harmless with 51 points safely on disc. The other got to 18 live, 17 saved, reported `Attitude unavailable` and left me looking at the title screen.

Attitude is which way the Cobra is pointing. The game stores three directions corresponding to the ship's axes as a table of numbers. In a Mac replay one number in that table, called an orientation matrix, was −34,109. The pilot's guard was ±34,000. Both copies of the matrix agreed. One axis had shrunk to 89.67% of its nominal length.

Simply widening the limit would have made the warning disappear. I still wanted to know which way the ship was pointing.

B60 checked the lengths, angles and handedness of the axes. For small, consistent errors it reconstructed **its own copy** for steering. It left the game alone. If the checks failed it released the controls and sampled again, with tighter rules near the station. We reproduced the rejection locally. We never recorded the exact matrix from the board that stopped.

### How much better did Classic get?

I kept seeing Jameson turning round and round after another ship. Occasionally he'd break the monotony by firing at where it had been.

The useful distinction was **where to steer and when to fire**. They need different answers.

- **B60** steered two movement updates ahead of a receding ship. The laser used the current sight picture.
- **B61.2** led by three or four updates as a target moved across the sights. **B62** also used the type of ship and its turn to decide when to throttle back. At full throttle you can overshoot a perfectly good pirate.
- **B63** dealt with the chap behind. In one B62.1 flight the dashboard recorded ten rear evasions, no combat braking and no shots in 4 minutes 48 seconds. A replay on the Mac showed that on the inbound leg the pilot could evade but couldn't brake and pick up the attacker again. B63 followed the attacker through the turn with pitch, roll and braking, handing back to normal pursuit as soon as the target came into the forward hemisphere.
- **B64** favoured targets already near the sights. With a military laser, ECM, energy unit and healthy shields it could stay out for up to six unbanked points. **B65** insisted on a current sight lock for long-range shots and added a brake for slower docking traffic.

In a separate test we gave Jameson three seconds to return fire after an attack from behind on the way in. B62.1 fired back **0 times in 24 attacks**. B63 managed **9 in 21**, damaging the attacker on eight occasions. The numbers of attacks differ because, rather inconveniently for the statistician, the pirates react to what you do.

How do you compare them? I counted points per **emulated hour**, an hour on the game's clock. A pilot can't improve that figure by running the emulator in fast-forward.

Start each pilot with the same commander at the same place, delay launch by the same number of frames and let it fly six legs. Do that for the **24 starts common to all six builds**. Count the points that made it back to disc. Include the time spent getting killed and doing it all over again.

![Classic banked points per emulated hour in matched local patrols. B60 11.74, B61.2 16.02, B62 18.38, B63 27.35, B64 36.80, B65 35.41.](assets/patrol.svg)

**B60 banked 212 points and died 91 times. B65 banked 471 and died 30 times.** Allowing for the time taken, that's **3.02 times the banked points per emulated hour**. Every build finished 144 saves in this comparison. I ran these patrols on the Mac. Once the pilot changes its inputs, subsequent encounters can diverge.

![On the same 24 starts the share of trigger bursts associated with damage rose from 9.78% to 40.29%. Deaths per emulated hour fell from 5.04 to 2.26, with a low of 1.75 on B64.](assets/combat.svg)

B60 squeezed the trigger 10,635 times and 1,040 bursts were associated with damage. B65 managed 1,588 damaging bursts from just 3,941 attempts.

B63 was the turning point for survival. B64 banked the most points per hour. B65 fired more selectively and a greater proportion of bursts coincided with damage, yet its banked rate slipped slightly. The larger 47-start comparison between those two confirmed the improvement in burst accuracy. It couldn't settle which banked faster. One burst can contain several laser pulses. [The underlying figures are here.](measurements.md#classic-pilot)

On an actual Presto, a later B68.1 session banked 92 points in 2 h 23 min 7 s of emulated time, including five deaths and reloads. That's **38.57 points per hour** on that outing. I kept it off the graph because Jameson hadn't obligingly met the same pirates.

### Please wait for the ship in front

On the Presto I watched B62.1 catch up with a ship which was also docking. I rather assumed it would wait.

It didn't.

The traffic check was looking for a ship travelling out of the station. Both ships were going **in**. In a Mac replay the gap fell from 953 to 110 units in 90 frames. The front shield went from 26 to 2. The pilot applied the brakes 49 frames after the impact.

![The B62.1 replay shows the shrinking gap up to impact. The B65 replay first braked with 793 units left, 67 frames before the old collision. B62.1 braked 49 frames late.](assets/following.svg)

B65 tracked the same hull and compared the separation every five frames. On the replay it braked **67 frames before** the original impact. A ship travelling in the right direction can still be travelling rather too slowly for the chap behind it. I believe this principle has also been tried on the M11.

Outbound traffic needed a second check. An arriving ship could hide one coming out. There was also a rather useful clue in Elite itself. All nine launches we saw in four instrumented patrols occurred when the game's tick counter divided by 500 left a remainder of 499.

B68 could now work out where the Cobra would be when the station next had the opportunity to launch a ship. Sometimes the best thing to do was to get a move on. It also looked beyond the ship in front for outbound traffic.

In a separate set of Mac trials, B67 and B68 each completed 192 saves. Recorded final-approach collisions that destroyed a ship fell from **10 to 2**. The counter misses scrapes. Two remaining collisions are quite sufficient reason to keep testing.

### A 284-byte commander and an 800 KiB disc

A saved commander occupies 284 bytes. RISC OS makes saving a fairly physical business. The first time round the pilot had to drag a file icon out of the Save As box and drop it into the window for the floppy disc. Once Elite remembered the pathname, Return would do. The pilot waited for the SD write to finish. A fresh load checked the commander we'd actually saved.

The original approach rewrote the whole ADF. On R45c we kept a bitmap of the 1 KiB blocks changed since mounting the disc. Eight hundred bits cost **100 bytes**. We needed the accumulated changes because the spare copy being reused could be more than one save behind.

On two separate hardware sessions the first three writes were **800 KiB, 800 KiB, 5 KiB**. The two full saves established the working copies. The third updated the marked blocks in the spare, synchronised it and checked the entire image before rotating the files.

Writing just 1/160 of the image took the SD portion of the save from about 3.58 seconds on R43a to 1.53 seconds on the two warm R45c saves. Checking the source and reading back the result accounted for most of what remained. I was quite happy to spend a second making sure Jameson was still there.

### Ten seconds of absolutely nothing

One pleasure of *Elite* is reading the occasionally outrageous descriptions of the inhabitants of each planet. Press F7 with a destination selected and up comes its information page. I asked the pilot to show it for ten seconds before launching, skipping any system in the last 20 arrivals.

B68.4 paused for ten seconds. The web panel counted down beautifully. Where was the page?

![Local Elite replay. The top pair shows Data on Riedquat at 2 and 9.8 seconds. The lower pair shows Local Systems at the same times when F7 is deliberately missed.](assets/riedquat.png)

*Left to right, 2 and 9.8 seconds. Above, we get the data on Riedquat. Below, we deliberately lose the F7 keypress.*

Both replays counted exactly 500 frames. Both pilots went to Riedquat. Only one of them told me about the inhabitants. The timer measured how long we'd waited. It couldn't tell us whether Elite had drawn the page. I could now reproduce the fault on the Mac by losing a keypress. That still didn't tell me why it had happened on the Presto.

**B68.5 waited for the words `DATA ON`.** The game can draw into either of two areas of screen memory. An old page might still be in the other one. The pilot checks that the game has entered the right screen, then looks for the white pixels that form the heading. The heading moves sideways with the length of the planet's name. Even the alphabet was doing its best to help.

Only then does the ten-second clock start. If the page is missing, the pilot tries F7 again after one second and once more after two. After three seconds it gives up on the preview and checks the course and fuel before allowing a launch.

On the Mac all 12 normal previews worked. I deliberately swallowed the first keypress on another 12. All 12 recovered. This time we also looked at **both actual Presto screens**. The correct planet data appeared on each one, followed by a launch, docking and a save to the card. That's the version in the [Christmas release](../releases/v0.9.13.md).

### The long way to the shops

*21 December · The following tests use experimental pilots. The downloadable pilot is [B68.5](https://github.com/andriodious/elite-agent/releases/tag/acorn-b68.5).*

Overnight, the two Prestos had been playing *Elite* while I wasn't. One commander had gone from 981 to 1,659 banked points. The other had gone from 1,389 to 1,541. Before declaring one Presto a much better pilot, I had a look at what was fitted to the ships.

The second ship had lost its electronic countermeasures (ECM).

This mattered twice. Jameson had lost his missile defence. He'd also lost some of his ability to aim, because I'd made part of the steering logic depend on having the equipment fitted. I've yet to find a convincing reason why losing the ability to jam a missile should affect your eyesight.

**B69 kept the predictive steering and went shopping.** With a military laser fitted, losing the ECM or energy unit now diverts the ship via Lave to Leesti. It can trade until it can afford a replacement. That little test of the orange bar had become rather important.

![Matched Mac replays. Starting without ECM, Classic B68.5 banked 4.36 points per emulated hour and died 45 times. B69 managed 23.20 and six deaths. Equipped controls tied at 31.66.](assets/recovery.svg)

*Ten matching starts with the missile defence missing, then eight with the full kit. These are Mac tests. Each row shows the total deaths across all its runs.*

B69 bought the replacement on all ten repair runs. With everything fitted the two pilots achieved **exactly the same score in exactly the same time**. The useful improvement was in getting out of trouble once something had gone wrong.

Back on the Presto, the damaged Cobra left Lave for Leesti. It was killed, reloaded at Lave, set off again and was killed again. The instruments couldn't tell me what had killed it. Eventually it reached Leesti, bought the ECM and saved. In that session it banked **25 points in 47 minutes 25 seconds** of game time, with four deaths and four reloads. The line I was looking for on the instruments was `ECM fitted`.

### What about that endless chase?

I'd watched Jameson spend ages chasing a ship, give up and come away with nothing. The score couldn't tell me whether he ever had it in his sights. B69 records the range, how often the sights locked on, bursts fired and how the chase ended. That will help with the next one. It can't tell me who got away yesterday.

I also tried a braking turn after eight seconds without doing any damage. If the target is off to one side and it's safe to turn, the pilot can slow down and try a fresh pass, at most twice per encounter.

It didn't use the manoeuvre once in the ordinary comparison. So I disabled the trigger for a while to force a long chase. One test ended seven points apiece. The other ended **22–21 to the pilot without my improvement**. I shall spare you the victory speech.

The next useful clue came during the countdown to a hyperspace jump. Three of four deaths in a set of repair trials happened while the ship was waiting to leave. If the ship is short of equipment, B70 tries a turn lasting up to 1.8 seconds once it's clear of the station exit. It survived all three original cases. On 32 fresh starts each pilot recovered its equipment 32 times, with two deaths on B69 and one on B70. A difference of one death is too close to call.

We also taught B70 to remember the last reading on the instruments before the ship blew up. In one flight on the Presto, the front shield was empty, the rear shield read 14 and there were four units of energy left. That was one frame before Game Over. Enough to tell us the state Jameson was in. Still no evidence to convict a particular pirate.

### Is there anywhere else in this galaxy?

Lave. Riedquat. Lave. Riedquat.

Classic had a reasonable excuse. I was measuring combat points per hour and it had found a productive commute. The **Explorer** pilot was supposed to see a bit more of the galaxy. In three test flights of ten saved legs each, even Explorer made 15 of its 30 saves at Riedquat.

The BBC Master's pilot already remembered where it had been. For the A3000 experiment we generated the first chart's 256 systems and worked backwards from the shop at Leesti. Mark everywhere within one jump. From those places, mark everywhere another jump away. Keep going until each system has a next hop home. That's a breadth-first search, with the added incentive of a working missile defence at the far end.

The new Explorer favours places it hasn't seen recently, considers distance and the type of government, and allows for the money it'll need to get back. The furthest system in that model is 22 jumps from Leesti.

![First-galaxy map from matching Explorer replays. The old planner reached five systems around Lave. The B70 trial reached eighteen, including seventeen where it saved. Both visited Lave.](assets/explorer.svg)

*Same three starts on the Mac, same 30 saves per planner. Each mark is a system reached. Ribiso gets a hollow circle. We arrived, but never saved there.*

The experimental Explorer reached **18 different systems instead of five** and made saves in 17 of them. Combat earnings fell from 21.63 to 15.78 banked points per emulated hour. On one pair of runs both pilots earned 16 points and died once. One saved in five different places, the other in ten.

Now, which one had the better holiday?

On the two Prestos I left **Classic** in the pilot's seat. Both commanders reloaded and saved again under B70. I'll give Explorer credit for those 18 systems on the Mac. He's yet to send me a postcard from the Presto.

[Flight results and test conditions](measurements.md#equipment-recovery-and-exploration) · [Compare the earlier Classic pilots](#how-much-better-did-classic-get)

## Did he ever make Elite?

| Mostly Harmless at Uszaa | Elite at Lave |
|:---:|:---:|
| ![Local commander status at Uszaa showing Mostly Harmless](assets/mostly-harmless.png) | ![Local commander status at Lave showing Elite after a cold reload](assets/elite.png) |

Yes, in a separate **campaign on the Mac**. We used several versions of the pilot, selected launch timings and repeated encounters. From 51 to 9,800 points took 2,544 saves, 137 deaths and 203.74 emulated hours. We restarted the emulator, loaded the commander from disc and checked the boundary. At 9,799 he was Very Deadly. At 9,800 he was Elite.

On the **Presto**, the earlier Classic B68.4 test restored a commander with 1,357 points, a military laser, ECM and an energy unit. He was **Average**. Later he saved at 1,382. He was killed, reloaded and still had 1,382. I'm rather more pleased with that one.

So, did we get an A3000 running at full speed? In ordinary Elite flight, yes. Star Fighter averaged a shade over 98% in that last demo, with slower patches. Draw still had plenty to teach us. If you're testing your own emulator, by all means fly under the bridge. Then try scrolling the instructions.

One last request came out of watching him die. I'd asked for turbo, the emulator's fast-forward button, whilst loading, saving and getting on with the less interesting bits of space travel. Somehow we'd included Game Over. From B68.3, as soon as Jameson dies the pilot switches turbo off and cancels any temporary mute left over from a jump. Fast-forward can start again when the pilot asks the RISC OS file manager to reload the game. Six Mac replays passed. At the time of writing, the physical listening test is still outstanding.

Having gone to all that trouble to get the sound working, I think I'm entitled to hear the explosion.

---

**Your turn.** Which A3000 game would you put in the drive, and what would you do in the first five minutes to break the emulator?

[Back to RP2350 8-bit Retro](../../README.md) · [Set up the A3000](../acorn-a3000.md) · [Measurements and test conditions](measurements.md) · [A3000 source](../../src/machines/a3000) · [Credits](../../CREDITS.md)
