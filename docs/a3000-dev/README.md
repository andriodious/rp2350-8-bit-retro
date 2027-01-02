# How I got an Acorn A3000 running on a Pimoroni Presto

*Andy Nightingale · Started 16 December 2026*

*Latest update · 2 January 2027 · [Two players, one Elite](#two-players-one-elite)*

I owe the first two computers on my [Pimoroni Presto](https://shop.pimoroni.com/products/presto) to [8bitkick and the contributors to *BBC Micro on the RP2350*](https://github.com/8bitkick/rp2350-bbc-micro). Their software already ran both the BBC Micro Model B and the BBC Master 128. I could [switch between them in a web browser](https://github.com/8bitkick/rp2350-bbc-micro/blob/d1ae5b43764e708259e428b971f17612c35ca554/docs/dual-boot.md).

It did occur to me that I had a perfectly good touchscreen under my nose. Why was I reaching for another screen to tell the Presto which BBC to be?

I built a selector so I could tap the BBC I wanted on the Presto itself. I also added support for two more machines, first the Commodore 64 and then the ZX Spectrum 48K.

Four 8-bit computers on one little board. I called it *8-bit Retro*.

So naturally I decided to add a 32-bit computer.

The machine I had in mind was the **Acorn Archimedes A3000**, a computer built into its keyboard. It had an ARM2 processor, a 3½-inch floppy drive and a three-button mouse. I wanted to switch on, see the familiar grey **RISC OS** desktop with its row of icons along the bottom, open the floppy disc, double-click `!Elite` and fly a spaceship.

I had a four-inch touchscreen and a Raspberry Pi RP2350 microcontroller to do it with. Here's what I wanted to fit on the Presto.

| RISC OS 3.11 · Open Apps | Archimedes Elite · Equip the Cobra |
|:---:|:---:|
| ![Acorn desktop with the Apps directory open above the icon bar](../images/a3000-desktop.png) | ![Elite equipment screen with a Cobra and 100 credits](../images/a3000-equipment.png) |

*Two screen captures from the finished emulator. On the Presto, one, two or three fingers give you the three mouse buttons. I was quite pleased with that.*

My little Acorn would have to convince the original software that the whole computer was still there. That's the job of an emulator. When *Elite* asks for a sector from the floppy drive, the Presto finds those bytes in a file on a microSD card. When the game draws a ship, it writes to what it thinks is the A3000's memory. The Presto has to get that picture out of memory and onto the glass in time for the next one.

At 11.49 pm on 16 December I asked Codex, OpenAI's coding assistant, what it thought my chances were of doing all that at full speed.

The estimate came back at 40–60%.

I took that as a yes.

A word about the “I” in the title. **Codex was my main programmer and tester.** It wrote most of the A3000 emulator and its *Elite* pilot, built the software, ran the tests and analysed the results. I decided what to tackle next, tried it on the hardware and occasionally had to explain why a perfectly good screenshot bore so little resemblance to the thing on my desk.

By the following evening I could fly the ship. By the weekend I was trying to work out why flying it was quicker than scrolling through the instructions.

**Building the Acorn** · [First boot](#no-keyboard-present) · [Star Fighter 3000](#enter-star-fighter-3000) · [Biggest gains](#which-changes-actually-paid-for-themselves) · [The desktop](#the-most-demanding-part-of-elite) · [A writable hard disc](#a-hard-disc-for-six-characters)

**Flying the Cobra** · [Elite Agent](#teaching-jameson-to-fly) · [Combat trials](#how-much-better-did-classic-get) · [Repair flights](#the-long-way-to-the-shops) · [Two Jamesons](#two-jamesons-on-one-floppy) · [Docking](#why-did-the-acorn-slow-down-at-the-station) · [Who had the throttle?](#whos-got-the-throttle) · [Relaes](#did-he-ever-make-elite) · [Ribiso](#a-postcard-from-ribiso) · [Two-player Elite](#two-players-one-elite) · [Press coverage](#meanwhile-in-the-papers)

> **Fancy a go?** [Install the five-machine firmware](../../README.md#install-and-use) and [add your A3000 operating system and discs](../acorn-a3000.md). [Version 0.9.16](../releases/v0.9.16.md) supports a Bluetooth mouse and a [writable hard disc](../acorn-a3000.md#using-a-hard-disc-image). The optional [Elite Agent B71b Guard](../../README.md#elite-and-the-optional-three-machine-agent) flies the ship and keeps a log. The later pilots in this story are development versions.

## What was on the desk?

I had a considerable head start. [8bitkick's project](https://github.com/8bitkick/rp2350-bbc-micro) already had code to drive the Presto's display, read a memory card and talk to a keyboard. I'd only be running one computer at a time, so I could give the A3000 the same memory the other four used.

<img src="../images/master-touch-configuration.png" alt="My four-machine touchscreen selector with BBC Master selected alongside BBC Micro, Commodore 64 and ZX Spectrum" width="320">

*My four-machine touchscreen menu. Note the generous space I'd left for a fifth button.*

My development computer was an Apple MacBook. By the time I got to testing the games I had two Prestos on the desk as well.

| On my desk | What happened there |
|---|---|
| **MacBook** | Codex built the software and could make the same window move or the same ship turn hundreds of times to compare two versions. |
| **Presto** | The chip ran the emulator. I could play the games, watch the screen and listen to the sound. Once loaded, it only needed power. |
| **USB cable** | I used it to get the software onto the board and the measurements back to the Mac. During a flying test the Presto reported roughly every 1½ seconds how much work it had done, how long it took and whether anything had gone wrong. |

A **replay** meant restoring the contents of memory and feeding in the same mouse movements or keypresses. Playing a video twice would have been considerably less trouble. Codex could then compare a faster version of the emulator with the slow, straightforward one. Did the processor's registers contain the same numbers? Had the same bytes changed in memory?

A fast result on the Mac earned a trip down the USB cable. Every so often the Presto expressed a completely different opinion.

I numbered the test versions, or **builds**, as I went along. On the graphs **v** marks an early stand-alone prototype, **R** an A3000 build within the five-machine software and **B** an *Elite* autopilot build. The pilot has its own number because I can replace it without touching the emulator. I've put the [measurements and test conditions](measurements.md) on a separate page.

## An Arm emulating an ARM. How hard can it be?

I had an Arm processor and I wanted to run software written for an Arm processor. Annoyingly, they speak different dialects. An A3000 program contains ARM2 instructions. The two Cortex-M33 cores in the Presto run a newer instruction set called Thumb. Every instruction would need interpreting or translating.

I'll call the simulated A3000 the **guest** and the processor doing the work the **host**. Here's the sum that made me think it might just be possible.

The A3000's ARM2 ran at 8 MHz. I was already running the Presto at 250 MHz, well above its standard 150 MHz. On a rather generous assumption of four million ARM2 instructions a second, that gives one Cortex-M33 core **62.5 clocks per instruction**. In that time the emulator has to fetch the instruction, work out what it means, decide whether it should execute, do the work and keep the rest of the machine ticking.

An ARM2 instruction can say, in effect, “only do this if the previous answer was zero”. Even when the answer was seven, the emulator still had to fetch the instruction and check. I'll call each opportunity to execute an instruction a **slot**. Allow eight million slots a second and my budget shrinks to **31¼ host clocks per slot**. That includes any time spent waiting for memory.

The Presto has a small amount of fast memory on the chip (SRAM) and 8 MiB of slower memory outside it (PSRAM). The A3000's memory and the screen have to share that second lot. Measuring the processor with the memory bus all to itself would have been a lovely way of getting the wrong answer.

To see how much of my budget the screen would eat, Codex ran tiny ARM2 programs on one core. The other read 80 KiB from external memory for every simulated picture, as a busy display might. I could load the test into temporary memory. Switching off got me back to the other machines.

![Mixed ARM2 test on Presto at 250 MHz. Throughput rose from 1.79 to 3.78, 3.91 and 4.07 million fetched slots per second from v3 to v6.](assets/cache.svg)

I liked the jump at v4. The emulator was remembering how to execute an instruction the second time round. It kept the information in a small table called a **decode cache**. Find your instruction in the table and you've got a hit. Miss and you have to work it all out again. The first loop fitted beautifully. The next one didn't.

In v5 each block of code had exactly one place it could go in the cache. The test deliberately jumped between blocks which wanted the same place. **4,325,376 fetches. Zero hits.** Quite an achievement for a cache.

For v6 Codex kept the same 4,096 entries, shortened the lines, mixed some higher address bits into the index and gave each block four possible homes. On that particular test I now had 4,316,928 hits. Same answer, same clock, same amount of decoded storage.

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

The layout changed from 16 lines of 1 KiB of guest code to 128 lines of 128 bytes. The extra 112 tags, 112 source pointers and 128 age bytes cost 1 KiB. Each new line arrived at age 2. A hit reset it to 0. If a full set had no line at 3, the cache aged all four until the oldest reached 3. A line seen only once was soon somebody else's problem.

</details>

Had I just got myself an Acorn four times as fast? On the deliberate clash test the rate went from 1.33 to 5.39 million slots per second. On the mixed loop in the graph, the very same change took it from 3.91 to 4.07. If you're ever offered a fourfold improvement in an emulator, do ask what was running at the time.

## No keyboard present

The A3000 kept its operating system in read-only memory (ROM). I had a 2 MiB file containing a copy of RISC OS 3.11. I wanted to let the ARM2 start at its first instruction and see how far it got before it asked for a bit of hardware that didn't exist yet.

Of my 8 MiB of external memory, 2 MiB went to the A3000's RAM, 2 MiB to the ROM and the remaining 4 MiB to a temporary drive called `ARCROM`. The drive appeared on my Mac when I plugged in the Presto. I copied the ROM onto it and watched the diagnostic messages come back up the cable. That was the prototype. Today's version reads `RISCOS.ROM` from the microSD card.

For this experiment I was happy to wait. The reference interpreter took one ARM2 instruction at a time. At reset the memory controller, MEMC, makes the ROM visible at address zero. Once the processor jumps up into high ROM, the operating system can start mapping RAM. The input/output controller (IOC) supplies interrupts and timers. Writes to the video controller (VIDC) tell the emulator how to turn the contents of memory into a picture.

After 140 million steps, 710 changes to the memory map and 1,235 writes to the video controller, I had a star prompt. That's the RISC OS command line. Getting from the picture on the left to the one on the right took another two prototypes.

| v7 · Supervisor | v9 · The Apps directory |
|:---:|:---:|
| ![RISC OS 2048K, No keyboard present – autobooting, Supervisor and a star prompt](assets/supervisor.png) | ![The first desktop with the Apps directory open](../images/a3000-desktop.png) |

*These are the pictures as they appeared in the A3000's screen memory, known as the framebuffer. The v7 prototype only managed to put part of the left-hand one on the Presto's display.*

“No keyboard present” was an entirely reasonable assessment of the situation.

At power-on the real keyboard and computer exchange a short sequence of bytes to say they're ready. The v8 keyboard could answer back. I now had a machine that accepted `HELP` and Return, and acknowledged a mouse packet. Asking it to start the desktop by typing `DESKTOP` produced “File not found”.

I'd overlooked one of the more useful attributes of a real A3000. It remembered which desktop and screen mode to start in, even with the power off. My A3000 had nowhere to keep the settings.

The answer came down to two bits on the I/O controller. Acorn used them to talk to a little chip that stored the configuration. Codex [emulated both wires](../../src/machines/a3000/rtc.inc) of that connection, called I²C, and put the settings where the ROM expected to find them, at address `0x50`. With the desktop selected as the startup environment and the screen set to mode 12, the unmodified ROM did the rest.

I got my first proper look at the desktop courtesy of a mouse that didn't exist either. The test moved the pointer to Apps, pressed Select and released it. Ten movement packets, two button changes and twelve acknowledgements later, up came the directory.

The obvious thing to try next was `!Configure`, the program for changing the machine's settings. It crashed.

## The stack pointer that belonged to somebody else

When a program calls the operating system, the processor switches from user mode to supervisor mode. Each has its own stack, a place to leave things you'll need when you come back. The emulator had tidied up the wrong one.

Codex traced it to this instruction.

```armasm
LDMIA sp!, {pc}^
```

In this case the ARM2 loads the return address off the supervisor stack, advances the stack pointer and returns to user mode. The two modes have separate stack pointers. The emulator switched modes too early, so the write-back went to the wrong one.

<details>
<summary>How one ARM2 instruction can corrupt a perfectly good stack</summary>

On this early Arm, the program counter (PC) shares a register with the processor status. Only 26 bits are available for addresses. The [ARM2 state](../../src/machines/a3000/arm2.h) keeps the next instruction address separately from the flags, interrupt masks and mode bits. An ordinary read of the PC as an operand sees the pipeline eight bytes ahead. On this return the emulator has to split the loaded word back into an address (`0x03fffffc` mask) and status, and do it in the right order.

I like this [regression test](../../src/machines/a3000/testcases.h). It's rather smaller than RISC OS. Give the user a stack pointer of 42 and the supervisor one of 256. Put `0x80` on the supervisor stack. Execute that one instruction. The PC should now be `0x80`, the user should still have 42 and the supervisor should have 260.

</details>

For the full test Codex scripted a rather more thorough visit to the desktop. Open Apps, double-click `!Configure` and open its window from the icon bar without changing any settings. The test checked the screen after 166.4 million ARM2 steps. I'd have been quite happy to see the window open before the kettle boiled.

![The same RISC OS desktop checkpoint took 122.88 seconds in v9, 31.09 in v10, 30.79 in v10.1 and 21.32 in v11.](assets/boot.svg)

The graph times the same stretch of startup from the moment the ROM had loaded. My first desktop took two minutes. Most irritatingly, the Presto was working flat out to emulate an Acorn waiting for things.

In v10 Codex taught the emulator to recognise a countdown or a loop repeatedly checking the IOC. It could calculate how many trips round the loop would fit before the next hardware event, charge the Acorn for the elapsed time and stop to service the event. That one build saved **91.79 seconds**. I still got a fresh boot from the original ROM.

<details>
<summary>Three loops worth accelerating and how to catch a bad shortcut</summary>

- **`SUBS` followed by a `BNE` back to the `SUBS`.** For a non-zero counter, execute `min(counter, slots_left / 2)` complete pairs. Derive NZCV from the *last* subtraction. If the slice ends after a lone `SUBS`, leave the PC at the branch. A starting value of zero wraps, so treating that as zero iterations is a bug.
- **IOC polling.** Recognise the seven instructions in ROM, check the base register and processor mode, and latch the timer. While the value is unchanged, subsequent trips round the inner loop take four slots. Keep the read and write counts and the final flags. Stop at the next IOC tick.
- **The Wimp task list.** The window manager was walking inactive slots. Check the memory mapping and permissions, advance ten guest slots per empty entry and give control back at the first live task, the table end or the event boundary.

Here's how I'd catch a shortcut that runs too far. Run a loop with a budget of one instruction, then two, then three, and so on. Compare the intermediate registers, flags, memory and device state against the slow interpreter. A test that only checks the answer at loop exit can be spectacularly reassuring.

</details>

The stack fix went into v10.1. In v11 Codex found some spare memory in an unlikely place. The Presto's wireless chip needs code loaded at startup. After unpacking it, the emulator could reuse the space occupied by the compressed copy. That made room for 8,192 decoded instructions. Faster block transfers and a bit of shared bookkeeping helped too.

I now had my desktop in just over 21 seconds. To check it was the *same* desktop, each test calculated a single number from the pixels, a checksum. All four came out at `DC56F9BC`.

## A floppy disc, a mouse and a loudspeaker

| v10.1 · Configure, still running | v12.1 · A rather better test program |
|:---:|:---:|
| ![The RISC OS Configuration window open over Apps](assets/configure.png) | ![Archimedes Elite title screen from the v12.1 local replay](../images/a3000-elite.png) |

Warren Burch and Clive Gringras, the authors of the Archimedes version of *Elite*, had very kindly provided an entire galaxy with which to test the floppy drive.

I started as Commander Jameson, trading cargo and fighting pirates in a Cobra Mk III. My copy of *Elite* was in an Archimedes disc image (ADF), a file containing every sector of a floppy. An 800 KiB E-format disc has 80 tracks, two sides and five 1 KiB sectors per track. FileCore is the part of RISC OS that looks after discs. The prototype [virtual drive](../../src/machines/a3000/drive.c) answered its requests using a read-only copy of the image in external memory.

Opening `!Elite` got me as far as Jameson. Clicking on him exposed two more faults.

Some of the data was going to the wrong place. Two bits of the address were the wrong way round when the memory controller was working in 32 KiB chunks. Worse, RISC OS was waiting for a signal from the floppy drive to say it had finished. My drive had already finished. It had neglected to mention this.

Codex corrected the addresses and arranged for the drive to tell FileCore, at the first enquiry, that transfers completed immediately. Up came Mode 13, the game's 320 × 256 colour display. Four pixels across the game screen became six on my 480-pixel panel.

Before attempting the music, I wanted one note. RISC OS comes with BBC BASIC, so the sound test fitted on one line.

```basic
SOUND 1,-15,100,100
```

Acorn's video chip also handles sound. The emulator decodes its eight audio channels and mixes them down to one for my loudspeaker. On one output pin, GPIO43, the Presto varies the width of electrical pulses to reproduce the waveform. A filter and a small amplifier take it from there.

I could now hear when the emulator was struggling. The music slowed down. Codex added a small queue of sound samples and used a hardware feature called direct memory access (DMA) to feed them to the output in batches. That left the processor free to get on with the next job. Later, [overlapping similar bits of the waveform](../../src/machines/a3000/audio.c) let the emulator vary how much audio it consumed whilst keeping the pitch much steadier.

<img src="../presto/sound-mod-build.jpg" alt="Inside the Presto case showing the loudspeaker, stripboard filter and amplifier" width="480">

*My [Presto sound modification](../presto/sound-mod.md). Eight channels in, one little loudspeaker out.*

With **R01** I could finally select the A3000 alongside the four 8-bit machines. That presented me with a rather Acorn-specific problem. On the other four I tapped the screen to bring up a keyboard. On the A3000 I wanted the whole touchscreen for the mouse.

I settled on one, two and three fingers for Select, Menu and Adjust. The Presto's physical BOOT button brought up the keyboard and settings. I could also move the pointer with a SteelSeries Nimbus gamepad. For longer typing sessions I could open a web page served by the Presto over Wi-Fi and use its keyboard from a browser.

![The web keyboard with the A3000's red function keys](../images/a3000-web-keyboard.png)

*Keyboard now present. I couldn't very well leave off the red function keys.*

I had my fifth machine. I could play *Elite*. I should probably have left it there.

## Enter Star Fighter 3000

For my next test I picked *Star Fighter 3000*. It puts you at the controls of an aircraft over a 3D landscape. Leave the game alone and it flies a demonstration for you.

| Take-off | Flypast |
|:---:|:---:|
| ![Star Fighter 3000 taking off in demonstration mode](../images/a3000-takeoff.png) | ![Star Fighter 3000 flying under a bridge in demonstration mode](../images/a3000-flypast.png) |

I couldn't have asked for a more considerate test pilot. The aircraft obligingly flies the same route every time. There are textured hills, buildings, bridges and an awful lot of ground coming towards you.

To make sense of the figures I used the emulator's speedometer. **100%** means the Presto delivers my target of eight million guest steps in one real second. At **50%** the same work takes two seconds. It's a useful comparison between versions. I'm making no claim that every instruction takes exactly as long as on a real ARM2.

An early busy scene managed **16.3%**. One second's work took just over six seconds. No disc errors. No memory faults. Just a very long time to contemplate the scenery.

Where had my six seconds gone? Most of the time went into emulating the ARM2 instructions which *drew* the picture. By the time the Presto came to display it, most of the damage had been done.

The ground is covered in little pictures, or **textures**, that the game has to stretch and tilt as the aircraft moves. If the game is going to paint the next few hundred pixels the same way, why make the emulator rediscover the recipe for every pixel?

Codex built a translator that recognises short sequences of ARM2 instructions, checks the actual opcodes and emits [native Thumb-2 code](../../src/machines/a3000/thumb.inc) for the M33. One such sequence fetches texture colours by index and packs the pixels together. The addresses still come from the current memory map. If the guest changes the code, the cached version has to go. If an interrupt is due halfway across a polygon, the polygon can wait.

One detail I particularly like is that the recogniser never asks which game I'm playing. Change a single unexpected opcode and the fast path declines the job.

<details>
<summary>How eleven ARM2 instructions turn into a texture lookup</summary>

The [indexed reader](../../src/machines/a3000/indexed.inc) is worth a look. The recogniser checks groups of eleven instructions. The first lookup finds a tile address, the second reads a byte within it. The last instruction specifies which register gets the result and how far to shift it. The emulator can compile several groups together because there are no stores, branches or flag changes in the group. A partial group at either end of a time slice still has to leave the intermediate registers exactly as the ARM2 would. On a failed address translation, ordinary dispatch gets the faulting instruction back.

</details>

By R25 the texture code covered 49% of guest steps in the opening 90 seconds. I asked Codex to dig into the slow bits before I put the next build on the Presto. In the slowest 7½ seconds that figure fell to just 8%. The proportion spent calculating slopes had nearly quadrupled. That rather put paid to my plan of making the texture code go faster again.

I was now rather keen on geometry. For each patch of ground the game has to work out where its corners land on the screen, cut off the bits outside the view and fill what's left. Those were the operations to tackle next. I settled on a fixed amount of work in the flying demo and kept a separate eye on the last section.

![Fifteen physical Presto runs. The full window rose from 68.31% at R25 to 98.34% at R39. The last section rose from 52.61% to 94.74%. R29 was the first 266 MHz build in this series.](assets/flight.svg)

*I used the same 2,987,872,000 steps for each run on the Presto. Green shows the whole flight and orange picks out the last section, where the emulator had to work particularly hard.* [All fifteen runs and the clock comparison](measurements.md#star-fighter-3000)

### Which changes actually paid for themselves?

![Biggest Presto time savings relative to the preceding build. R29 saved 67.94 seconds, R27 saved 22.66, R28 saved 20.37, R30 saved 19.69 and R31 saved 17.78.](assets/gains.svg)

If I had to pick five builds to explain how I got from R25 to R39, these would be the ones. They account for **89% of the net time saved**. Each bar measures a whole build against its predecessor. The largest step combined a software change with a faster clock. R27 was one build where I could see how much each change had saved in instructions.

**R27 saved time on every trip round the drawing loop.** What on earth has writing to the screen got to do with the instruction cache? Games can change their own code. When they do, the emulator has to throw away the old translations. Imagine doing that check for every pixel.

If a write stays within a 4 KiB physical page which has never held decoded code, the answer is known in advance. The word *physical* matters. Two logical addresses can refer to the same RAM. Write through one and the emulator must invalidate code fetched through the other. [Here is the invalidation code](../../src/machines/a3000/arm2.c).

R27 also counted consecutive reads from ROM in one go. A marker at the end of each 32-word cache line saved a check on the way through. The number that caught my eye in one replay was **631,787**. That's how many of 836,043 consecutive texture probes reused the previous tile. Remembering its base address seemed worth a go.

![Two Cortex-M33 replays of R27 changes. Filtering writes helped scene 10 most. Counting ROM fetches together helped scene 4 most. The full set gained 8.15% and 9.21% respectively.](assets/r27.svg)

*Codex used QEMU on my Mac to simulate the Presto's processor and count the instructions for the same work in two scenes. Each row compares against R26. The first two rows isolate each change. From row three onwards the changes accumulate. The Presto has to contend with the real memory bus as well.*

**R28 let the Presto do some of the arithmetic bookkeeping.** Both processors record whether an answer was zero, negative or produced a carry. These are called flags. I already had an Arm processor perfectly capable of working them out. In R28 the M33's `CMP` and `CMN` did just that, leaving the emulated processor's mode and interrupt bits intact. A tag identified handlers that needed a condition check, so unconditional instructions could skip the lookup. Rotation and clipping also got a 71-instruction shortcut, with a separate exit when the object was already off the screen.

**R29 was the big one.** In one demanding replay, 4,255 of 5,851 rotations carried straight on into projection, the calculation that turns a 3D point into a position on the screen. I was paying for a trip back to the main instruction loop between the two, thousands of times.

Codex joined rotation to projection, moved the common decoder lookup into the main loop and shared the work of turning A3000 addresses into real memory addresses for the texture reader.

I also turned the wick up from 250 to 266 MHz. Both are overclocks. How much of that big step at R29 was the clock? Running **R26 at both speeds** took it from 69.52% to 72.75%. R27 at 250 MHz managed 72.58%, almost matching R26 at 266 MHz. I haven't got an R29 run at 250 MHz on the hardware, so I can't honestly tell you how many of those 67.94 seconds belonged to the clock.

**R30 and R31 went after the short runs.** A span is a run of pixels along a scan line. If it's three pixels long you can spend longer setting up the loop than drawing it. R30 chained horizontal span calculations to the stores that followed and reused translated code for part of a span. R31 batched vertex updates, masked columns and short byte plots. Look at the orange line on the [flight graph](assets/flight.svg). The last section went from 74.70% on R29 to 87.31% on R31. That's the part I wanted to play.

### The last few seconds

My favourite near miss came at R37. A fast path for rotation and clipping occasionally charged one extra instruction on an early exit. Codex caught it because a checksum of the A3000's working memory disagreed with the reference. After the fix, all 15,000 sampled register and disc-read checks agreed. By R39 the emulator could reuse a pair of address translations across successive byte transfers until a page changed. Code, cursor and screen writes still took the checked route.

The R25 run took 546.74 seconds. R39 took 379.78. The target was 373.484.

I was now looking for six seconds in a six-minute flight.

### The picture in memory was perfect

Here's where I earned my keep as the bloke at the other end of the USB cable. I could take a perfect screenshot and still see horizontal bands across the game on my desk.

The game draws into A3000 memory. The emulator scales the picture to fit the 480 × 480 screen and feeds the Presto's liquid crystal display (LCD) one row at a time. The screenshot came from memory. It showed Codex what I *ought* to be seeing. I could see what actually got through the last few inches of electronics.

**Horizontal bands.** I'd reported these back at R23. Codex found that the linker, the tool that puts the finished program together, had placed some time-critical display routines in flash, the chip that stores the software when the power is off. Fetching code from there could hold up a row of pixels. R23.1 put those routines back in fast on-chip memory. I waited for the title screen. The bands had gone. A [check at build time](../../src/machines/a3000/check_display.cmake) now catches the same mistake before it gets near my desk again.

**Tiny lettering.** Squeeze a wide desktop onto a square screen and some columns have to go. Pick the wrong ones and the thin strokes in the letters disappear. This time comparing the digital pictures *did* help.

![Enlarged R34 and R35 renderings of the Star Fighter intro, QuickGuide and Elite icons](assets/text.png)

*R34 on the left, R35 on the right. Look at QuickGuide and the little exclamation mark on !Elite. These are enlarged pictures from the Mac test.*

I checked R35 on the Presto. I could read the small text on the desktop and in the game again. Even the TV static in the intro was back to the proper greyscale. R35 recorded 96.87% against 96.91% on R34, well within the scatter I'd expect from two runs. I rather like being able to read the speed indicator.

**Missing vertical strokes on the panel.** I still had a different fault that came and went on the desktop. The LCD samples each pixel's colour on a clock signal. Codex adjusted when the red, green and blue data arrived by one tick of the Presto's programmable I/O hardware without changing the length of a line. I kept that timing in R39Z.

A later test for [the Christmas build](../releases/v0.9.13.md) was wonderfully low tech. Turn the volume down. Why should that affect the picture? Saving my new setting writes to flash, just when the Presto has to keep feeding the screen. With the display code running from fast on-chip memory during the write, both Prestos kept the picture steady.

## The most demanding part of Elite

It was the keyboard reference card.

*Elite* comes with a file called **Keystrip**. It's a long, thin guide to the function keys that you can print and keep by the keyboard. I opened it in Acorn's drawing program, `!Draw`. On my little screen I could only see part of it at once.

All I wanted to do was scroll from “Launch” and “Trade” to “Hold” and “Desktop”. I dragged the horizontal scrollbar from one end to the other. On R39Z the Presto averaged **31.69%** during the 19½ seconds when the A3000 was busy. The figures coming back over USB gave me a fairly good clue where to look. Executing guest code accounted for 94.83% of wall time. Converting the desktop for the LCD accounted for 0.65%.

| Launch and Trade | Hold and Desktop |
|:---:|:---:|
| ![Left end of the Keystrip in Draw, with the scrollbar at the left](assets/keystrip-left.png) | ![The same Draw document scrolled right to Hold and Desktop](assets/keystrip-right.png) |

*Two frames from the Mac replay. Quite a lot of engineering went into moving that little grey rectangle.*

The RISC OS window manager, known as the Wimp, was searching task lists and drawing outlines. Draw was searching memory, moving pixels and repainting. Codex sped up the [line drawing](../../src/machines/a3000/desktop_line.inc) and [search loops](../../src/machines/a3000/desktop_search.inc), then replayed the same operations on R39Z and R40.

| Operation on the Mac | R39Z CPU time | R40 CPU time | Reduction |
|---|---:|---:|---:|
| Drag a window | 24.871 ms | 11.651 ms | 53.2% |
| Open Keystrip | 264.918 ms | 228.145 ms | 13.9% |
| Drag the horizontal scroll thumb | 19.230 ms | 13.560 ms | 29.5% |
| Repaint on release | 79.748 ms | 71.588 ms | 10.2% |

Codex ran each action seven times with each version on the Mac. I've shown the middle result for processor time in each set. All 287 paired checkpoints agreed, including RAM, display data, PC and status. A 53% saving on the Mac doesn't entitle me to write “twice as fast on Presto” in the README.

One of my best display tests came free with the operating system. Press F12 to bring up the command line, type `HELP` and press Return. The list of commands makes the screen scroll. RISC OS can do this by moving the start of the display through a circular buffer. In this case there were 235 complete lines and **64 bytes of the next one** before the wrap. The emulator had to finish that line from the start of the buffer. Against a simple linear reference, 21 wrong rows became zero. [The test is here if you'd like to try it.](../a3000-r40-desktop.md)

So, had I got my Acorn running at full speed? In ordinary *Elite* flight, yes. *Star Fighter* averaged a shade over 98% in the full demo, with slower patches. If you're testing your own emulator, by all means fly under the bridge. Then try scrolling the instructions.

## Why playing Elite cost Star Fighter 48 seconds

[Version 0.9.12](../releases/v0.9.12.md) shipped with R40.8. The switching tests on the Presto showed the A3000 requesting 266 MHz and the other four going back to 250 MHz. I thought I'd finished timing that flying demo.

By now I had two Prestos on the desk running *Elite*. The optional **Elite Agent** plugin was flying the ships for me while I tested the emulator. On one board I stopped the pilot, changed the virtual floppy, quit *Elite* and started *Star Fighter 3000*. I left RISC OS running, just as you would between games on an A3000.

The same stretch of flying that had taken about 380 seconds in my earlier tests now took **430 seconds**. Both games worked. There was no error. I'd changed the order in which I'd played them.

How on earth could *Elite* slow down a game I started after I'd quit it?

Codex followed the trail into RISC OS. Software can put itself in the queue to handle an operating system call. I'd quit *Elite*, but a little piece of software it had loaded was still in that queue.

The module was `CLockUtils 1.07e`. The queue was the RISC OS `ByteV` chain. *Star Fighter* kept making the same call, `OS_Byte 176`, while it waited. That's called polling. Each time round, the call now went the long way. A poll that used to take 71 or 80 guest steps now took 83 or 92. The [poll accelerator](../../src/machines/a3000/poll.inc) quite correctly refused to recognise it.

A game I'd finished playing was costing me twelve extra steps *every time round the loop*.

The solution was to let the emulator measure a trip round the loop before deciding how many repeats it could safely skip. The fix added **40 bytes** to the program.

<details>
<summary>When is it safe to skip another trip round the loop?</summary>

R47a watched for a return to the dispatcher within 71–96 instructions. It checked the CPU state, including the banked registers, allowing for the exception counter. A store that changed memory, I/O, a mapping change or an interrupt ruled out a replay. With the period known, the emulator could reproduce the state at the next event boundary, even part-way round the loop.

Codex replayed the whole business on my Mac, including saving the commander, stopping the pilot, changing the disc and quitting *Elite*. Across 4.16 billion instructions after launching *Star Fighter*, the two versions agreed at 28 checkpoints on RAM, ROM, processor and device state. The comparison excluded a diagnostic counter that recorded batched operations.

</details>

| After quitting Elite on the Presto | First demo | Wall time |
|---|---:|---:|
| R46d · Old poll lengths | 86.85% | 430.03 s |
| R47a · Learn the actual period | 97.88% | 381.59 s |
| R47b · Recognise a 22-instruction sample loop | 98.39% | 379.58 s |
| R47c · Pace the audio during loading | 98.36% | 379.71 s |

![Warm launch on Presto. Section nine of the demo went from 56.28% to 99.94% of target. The other nine sections together saved just over 19 seconds.](assets/warm.svg)

For a fair comparison I wanted **both** versions to run on the Presto after *Elite*. Learning the period recovered **48.44 seconds** between R46d and R47a. Look at section nine. R46d went round the slow way every time. R47a skipped nearly 54 million redundant steps there alone, saving **29 seconds**.

Then I chose the slightly slower of the last two builds.

R47b had dropped **20,898 audio samples** and stalled once between the disc change and the intro. My Acorn was getting rather good at waiting faster. My loudspeaker was still operating in real time.

In R47c Codex paced the accelerated ROM waits once the audio queue was half full, limited how far the playback routine could advance in one go and grouped large, aligned FileCore reads into short bursts. On the same loading test the log showed **zero samples lost** and **zero stalls**. The disc swap itself emptied a silent queue once on both builds.

I listened. It sounded clean. The repeat gave **98.37%** and the USB log stayed clear for 38 minutes and 14 seconds after the swap. I left the optional pilot installed but switched to Manual. The figures include the time the emulator spent checking in with it. The pilot version was Classic B68.2. That test earns Jameson precisely no combat points.

## Teaching Jameson to fly

My first ambition was to fly *Elite* on an Archimedes. Having achieved that, I put quite a lot of effort into finding somebody else to fly it.

In *Elite*, you buy cargo on one planet, fly to another system and try to sell it at a profit. Pirates take an interest. To save your progress you have to get home in one piece and fly through a slot in a rotating space station.

[8bitkick's original Elite Agent](https://github.com/8bitkick/elite-agent) was a plug-in pilot for the BBC Master. I already had [a version that could fly on either BBC](https://github.com/andriodious/elite-agent). I wanted the same arrangement on the A3000. If I could install a replacement pilot from the Presto's web page, I wouldn't have to reinstall the entire emulator every time Jameson did something daft.

This turned out to be quite a time-saver.

All three pilots fit in one file, in a reserved area of the Presto's permanent memory. Each Acorn picks out its own pilot. The C64 and Spectrum ignore it. I chose **Classic**, the default A3000 flying style, as my yardstick for the combat tests.

So who was actually flying? Codex wrote and tested the pilot. **The pilot flies the Cobra on the Presto.** I can shut the MacBook and go to bed.

The [A3000 interface](../../src/machines/a3000/plugin.inc) lets the pilot read the game's instruments in memory, following the same address map as the ARM2. It checks the disc and the running program before interpreting those bytes as ships, orientation, fuel, equipment and score. It flies by operating the emulated keys, mouse and buttons. It has to buy its kit in the shop just as I do.

In *Elite*'s equipment shop an orange bar shows which item you're about to buy. At Leesti my commander had **1,049.5 credits**. I wanted him to spend 600 on electronic countermeasures (**ECM**), the device that deals with incoming missiles.

Codex [recreated a lost mouse click](https://github.com/andriodious/elite-agent/blob/f2fd154c38787e9f8c8d4d62266994da3ada3fb1/tests/a3000_equipment.c) in the shop. The orange bar stayed on **Fuel**. Would you press Buy?

The [equipment fix](https://github.com/andriodious/elite-agent/releases/tag/acorn-leesti-f2fd154) checks the highlighted row and the item details before confirming. Afterwards it checks that the ECM is fitted and that there are exactly 449.5 credits left. If confirmation has already gone through and the figures don't agree, it stops. There's a limit to how often I'd like a computer to have another go with my credit balance.

### Attitude unavailable

A kill earns combat points. Earn enough and your rating improves, starting at *Harmless* and eventually reaching *Elite*. The live score includes the current flight. I call a point **banked** once it's in the save on disc and will still be there after a fatal encounter.

On one Presto, B59 reached Mostly Harmless with 51 points safely on disc. The other got to 18 live, 17 saved, reported `Attitude unavailable` and left me looking at the title screen.

In this instance the attitude in question was the direction my Cobra was pointing. The game stores the directions of the ship's three axes in a table of numbers called an orientation matrix. In a replay on my Mac, Codex found a value of −34,109. The pilot's limit was ±34,000. Both copies of the matrix agreed. One axis had shrunk to 89.67% of its nominal length.

Simply widening the limit would have made the warning disappear. I still wanted to know which way the ship was pointing.

In B60 the pilot checked the lengths, angles and handedness of the axes. For small, consistent errors it reconstructed **its own copy** for steering. It left the game alone. If the checks failed it released the controls and sampled again, with tighter rules near the station.

I can tell you exactly why the pilot rejected that matrix on my Mac. I can't tell you that it saw the same numbers on the Presto. The board hadn't recorded them.

### How much better did Classic get?

I kept seeing Jameson turning round and round after another ship. Occasionally he'd break the monotony by firing at where it had been.

I wanted him to aim ahead of a moving target. There was a small flaw in that request. The ship takes time to turn. The laser doesn't. **Where to steer and when to fire** needed different answers.

- **B60** steered two movement updates ahead of a receding ship. The laser used the current sight picture.
- **B61.2** led by three or four updates as a target moved across the sights. **B62** also used the type of ship and its turn to decide when to throttle back. At full throttle you can overshoot a perfectly good pirate.
- **B63** dealt with the chap behind. In one B62.1 flight the dashboard recorded ten rear evasions, no combat braking and no shots in 4 minutes 48 seconds. A replay on the Mac showed that on the inbound leg the pilot could evade but couldn't brake and pick up the attacker again. B63 followed the attacker through the turn with pitch, roll and braking, handing back to normal pursuit as soon as the target came into the forward hemisphere.
- **B64** favoured targets already near the sights. With a military laser, ECM, energy unit and healthy shields it could stay out for up to six unbanked points. **B65** insisted on a current sight lock for long-range shots and added a brake for slower docking traffic.

In a separate test I allowed Jameson three seconds to return fire after an attack from behind on the way in. B62.1 fired back **0 times in 24 attacks**. B63 managed **9 in 21**, damaging the attacker on eight occasions. The numbers of attacks differ because, rather inconveniently for the statistician, the pirates react to what you do.

I wanted to know whether Jameson was getting better or simply meeting more obliging pirates. My measure was points banked per **emulated hour**, an hour on the game's clock. A pilot can't improve that figure by running the emulator in fast-forward.

Codex ran the patrols on my Mac. For each comparison the pilots started with the same commander at the same place, waited the same number of frames before launch and flew six legs. I used the **24 starts common to all six builds**. Only points that made it back to disc counted. The clock kept running while Jameson got himself killed and did it all over again.

![Classic banked points per emulated hour in matched local patrols. B60 11.74, B61.2 16.02, B62 18.38, B63 27.35, B64 36.80, B65 35.41.](assets/patrol.svg)

**B60 banked 212 points and died 91 times. B65 banked 471 and died 30 times.** Allowing for the time taken, that's **3.02 times the banked points per emulated hour**. Every build finished 144 saves in this comparison. I could match the starts. Once a pilot turned left where the previous one had turned right, the pirates were under no obligation to stick to the script.

![On the same 24 starts the share of trigger bursts associated with damage rose from 9.78% to 40.29%. Deaths per emulated hour fell from 5.04 to 2.26, with a low of 1.75 on B64.](assets/combat.svg)

B60 squeezed the trigger 10,635 times and 1,040 bursts were associated with damage. B65 managed 1,588 damaging bursts from just 3,941 attempts.

I'd pick B63 as the turning point for survival. B64 banked the most points per hour. B65 fired more selectively and a greater proportion of bursts coincided with damage, yet its banked rate slipped slightly. One burst can contain several laser pulses. A larger comparison over 47 starts confirmed the improvement in burst accuracy. It still couldn't settle which pilot banked faster. [The underlying figures are here.](measurements.md#classic-pilot)

On an actual Presto, a later B68.1 session banked 92 points in 2 h 23 min 7 s of emulated time, including five deaths and reloads. That's **38.57 points per hour** on that outing. I kept it off the graph because it was a single, different patrol.

### Please wait for the ship in front

On the Presto I watched B62.1 catch up with a ship which was also docking. I rather assumed it would wait.

It didn't.

The traffic check was looking for a ship travelling out of the station. Both ships were going **in**. Codex reproduced the collision on my Mac. The gap fell from 953 to 110 units in 90 frames. My front shield went from 26 to 2. Jameson applied the brakes 49 frames after the impact.

![The B62.1 replay shows the shrinking gap up to impact. The B65 replay first braked with 793 units left, 67 frames before the old collision. B62.1 braked 49 frames late.](assets/following.svg)

B65 tracked the same hull and compared the gap every five frames. On the replay it braked **67 frames before** the original impact. A ship travelling in the right direction can still be travelling rather too slowly for the chap behind it. I believe this principle has also been tried on the M11.

That left me with a second problem. An arriving ship could hide one coming out. I rather liked the clue that turned up in the flight logs. Across four instrumented patrols, all nine launches occurred when the game's tick counter divided by 500 left a remainder of 499.

B68 could now work out where the Cobra would be when the station next had the opportunity to launch a ship. Sometimes the best thing to do was to get a move on. It also looked beyond the ship in front for outbound traffic.

In a separate set of Mac trials, B67 and B68 each completed 192 saves. Recorded final-approach collisions that destroyed a ship fell from **10 to 2**. The counter misses scrapes. As far as I'm concerned, that's still two collisions too many.

### A 284-byte commander and an 800 KiB disc

I'd started to take a personal interest in how often Jameson saved. A commander occupies 284 bytes. RISC OS makes saving those bytes a fairly physical business. The first time round, the pilot had to drag a file icon out of the Save As box and drop it into the window for the floppy disc. Once *Elite* remembered the pathname, Return would do. The pilot waited for the card to finish writing. A fresh load checked what had actually made it onto the disc.

I was rewriting an entire 800 KiB floppy to save 284 bytes. In R45c Codex gave each 1 KiB block on the disc a single bit to say whether it had changed since the disc was mounted. Eight hundred bits cost **100 bytes**. Why keep track of every change since mounting? Because the spare copy about to be updated could be more than one save behind.

I wanted to see the size of each write on the Presto. A counter telling me I'd saved three times wouldn't do. In two separate hardware sessions the first three writes were **800 KiB, 800 KiB, 5 KiB**. The two full saves established the working copies. The third updated the marked blocks in the spare, synchronised it and checked the entire image before rotating the files.

Writing just 1/160 of the image took the SD portion of the save from about 3.58 seconds on R43a to 1.53 seconds on the two warm R45c saves. Checking the source and reading back the result accounted for most of what remained. I was quite happy to spend a second making sure Jameson was still there.

On one of the Prestos, Classic B68.4 saved an *Average* commander with 1,382 points. He was killed, reloaded and still had 1,382. I was beginning to take a rather more relaxed view of the occasional funeral.

### The speed of sound

By now I'd asked for Turbo, the emulator's fast-forward button, whilst loading, saving and getting on with the less interesting bits of space travel. Somehow that included Game Over.

From B68.3, as soon as Jameson dies the pilot switches Turbo off and cancels any temporary mute left over from a jump. Fast-forward can start again when the pilot asks the RISC OS file manager to reload the game. Codex checked the timing in six replays on the Mac. I still wanted to hear it on the Presto. Having gone to all that trouble to get the sound working, I think I'm entitled to hear the explosion.

### Ten seconds of absolutely nothing

One of my favourite bits of *Elite* is reading the occasionally outrageous descriptions of the inhabitants of each planet. Press F7 with a destination selected and up comes its information page. I asked for ten seconds to read it before launch, skipping any system in the last 20 arrivals.

B68.4 gave me my ten seconds. The web panel counted down beautifully.

I was rather hoping for a planet to read about while I waited.

![Local Elite replay. The top pair shows Data on Riedquat at 2 and 9.8 seconds. The lower pair shows Local Systems at the same times when F7 is deliberately missed.](assets/riedquat.png)

*Two Mac replays at 2 and 9.8 seconds. The top pair shows the data on Riedquat. In the bottom pair the test deliberately loses the F7 keypress.*

Both replays counted exactly 500 frames. Both pilots went to Riedquat. Only one told me about the inhabitants. I'd been looking at a timer that measured how long the pilot had waited. It knew nothing about what was on my screen. Dropping a keypress reproduced the symptom on the Mac. It still didn't tell me why the page had failed to appear on the Presto.

**B68.5 waited for the words `DATA ON`.** That sounds easy until you realise that the game can draw into either of two areas of screen memory. I didn't want to spend ten seconds reading about the last planet. The pilot now checks which screen is active and looks for the white pixels that form the heading. The heading moves sideways with the length of the planet's name. Even the alphabet was doing its best to help.

Only then does the ten-second clock start. If the page is missing, the pilot tries F7 again after one second and once more after two. After three seconds it gives up on the preview and checks the course and fuel before allowing a launch.

Codex ran 12 normal previews on the Mac, then arranged for the first keypress to go missing on another 12. All 12 normal previews worked and all 12 missed ones recovered. I was rather more interested in the view from my desk. The right planet appeared on **both Presto screens**. Each pilot then launched, docked and saved to the card. That's the version in the [Christmas release](../releases/v0.9.13.md).

### The long way to the shops

*21 December · I used [B68.5](https://github.com/andriodious/elite-agent/releases/tag/acorn-b68.5), the Christmas pilot, as the starting point for these B69 and B70 experiments. [The next release](#two-jamesons-on-one-floppy) followed on 22 December.*

Overnight, the two Prestos had been playing *Elite* while I wasn't. One commander had gone from 981 to 1,659 banked points. The other had gone from 1,389 to 1,541. Before declaring one Presto a much better pilot, I had a look at what was fitted to the ships.

The second ship had lost its electronic countermeasures (ECM).

That mattered twice. Jameson had lost his missile defence. Part of the code for steering ahead of a moving target depended on the ECM being fitted, too. I've yet to find a convincing reason why losing the ability to jam a missile should affect your eyesight.

**B69 kept the predictive steering and went shopping.** With a military laser fitted, losing the ECM or energy unit now diverts the ship via Lave to Leesti. It can trade until it can afford a replacement. That little test of the orange bar had become rather important.

![Matched Mac replays. Starting without ECM, Classic B68.5 banked 4.36 points per emulated hour and died 45 times. B69 managed 23.20 and six deaths. Equipped controls tied at 31.66.](assets/recovery.svg)

*Codex ran ten matching starts on my Mac with the missile defence missing, then eight with the full kit. Each row shows the total deaths across all its runs.*

B69 bought the replacement on all ten repair runs. My favourite result is at the bottom of the chart. With everything fitted, the two pilots achieved **exactly the same score in exactly the same time**. The improvement came when something had gone wrong.

Back on the Presto, the damaged Cobra left Lave for Leesti. It was killed, reloaded at Lave, set off again and was killed again. The instruments couldn't tell me what had killed it. Eventually it reached Leesti, bought the ECM and saved. In that session it banked **25 points in 47 minutes 25 seconds** of game time, with four deaths and four reloads. The line I was looking for on the instruments was `ECM fitted`.

### What about that endless chase?

I'd watched Jameson spend ages chasing a ship, give up and come away with nothing. Had he even got it in his sights? The score couldn't tell me. In B69 Codex added a record of the range, how often the sights locked on, bursts fired and how the chase ended. That gives me a fighting chance of understanding the next one. It can't tell me who got away yesterday.

One idea I wanted to try was a braking turn after eight seconds without doing any damage. If the target is off to one side and it's safe to turn, the pilot can slow down and try a fresh pass, at most twice per encounter.

The pilot didn't use the manoeuvre once in the ordinary comparison. To force a long chase, Codex temporarily stopped Jameson firing. With firing disabled for 460 frames, six pairs of runs produced seven points apiece. At 740 frames, ten pairs produced **22–21 to the pilot without the improvement**. I shall spare you the victory speech.

What caught my eye next was the countdown to a hyperspace jump. Three of four deaths in a set of repair trials happened while the ship was waiting to leave. If the ship is short of equipment, B70 tries a turn lasting up to 1.8 seconds once it's clear of the station exit. It survived all three original cases. On 32 fresh starts each pilot recovered its equipment 32 times, with two deaths on B69 and one on B70. I'd call a difference of one death too close to judge.

B70 also remembers the last reading on the instruments before the ship blows up. On one flight on the Presto my front shield was empty, the rear shield read 14 and I had four units of energy left. That was one frame before Game Over. I now know the state Jameson was in. I still haven't got enough evidence to convict a particular pirate.

### Is there anywhere else in this galaxy?

Lave. Riedquat. Lave. Riedquat.

I was getting to know the inhabitants of both planets rather well. Classic had a reasonable excuse. I was measuring combat points per hour and it had found a productive commute. The **Explorer** pilot was supposed to see a bit more of the galaxy. In three test flights of ten saved legs each, even Explorer made 15 of its 30 saves at Riedquat.

I asked Codex to have a look at how the BBC Master's pilot got about. It already remembered where it had been. The new A3000 planner generated the first chart's 256 systems and worked backwards from the shop at Leesti.

I find it easiest to picture this with a paper star chart. Mark everywhere within one jump of Leesti. From those places, mark everywhere another jump away. Keep going until each system has a next hop home. That's a breadth-first search, with the added incentive of a working missile defence at the far end.

The new Explorer favours places it hasn't seen recently, considers distance and the type of government, and allows for the money it'll need to get back. The furthest system in that model is 22 jumps from Leesti.

![First-galaxy map from matching Explorer replays. The old planner reached five systems around Lave. The B70 trial reached eighteen, including seventeen where it saved. Both visited Lave.](assets/explorer.svg)

*Same three starts on the Mac, same 30 saves per planner. Each mark is a system reached. I've given Ribiso a hollow circle. Jameson arrived, but never saved there.*

The experimental Explorer reached **18 different systems instead of five** and made saves in 17 of them. Combat earnings fell from 21.63 to 15.78 banked points per emulated hour. On one pair of runs both pilots earned 16 points and died once. One saved in five different places, the other in ten.

Now, which one had the better holiday?

On the two Prestos I left **Classic** in the pilot's seat. Both commanders reloaded and saved again under B70. I'll give Explorer credit for those 18 systems on the Mac. He's yet to send me a postcard from the Presto.

[Flight results and test conditions](measurements.md#equipment-recovery-and-exploration) · [Compare the earlier Classic pilots](#how-much-better-did-classic-get)

## Two Jamesons on one floppy

*22 December · [8-bit Retro v0.9.14](../releases/v0.9.14.md) and [Elite Agent B70.1 Guard](https://github.com/andriodious/elite-agent/releases/tag/acorn-b70.1-guard)*

Having spent a fair amount of time working out how to operate an Acorn three-button mouse with my fingers, I've added support for a rather ingenious alternative. A mouse.

The A3000 now accepts a Bluetooth Low Energy mouse alongside the keyboard and joystick. Squeeze the left and right buttons together and up pops the RISC OS menu. The Presto shows the three connections separately at startup. It can also set the Acorn's clock over the network. [Here's how to pair the mouse.](../acorn-a3000.md#pairing-a-mouse)

Meanwhile, I'd found a snag with teaching Jameson to remember where he'd been. What happened when I switched him off?

The original 284-byte commander file had served me perfectly well. I wasn't about to start stuffing my choice of docking music into it. I wanted to put a writable copy of my usual `ELITE.ADF` on the card, install the pilot and let it get on with the job. And if the log was going to live on an Acorn disc, I rather fancied reading it on the Acorn.

![RISC OS showing the PilotLog folder, the !PilotLog reader and Jameson's two visits, to Leesti and Lave](assets/pilotlog-reader.png)

*An early test on my Mac. Read up the table from Leesti to Lave. Jameson has seven combat points, 176 credits and a marked preference for the Blue Danube. That's save number two. I asked for the galaxy number as well. I have plans for this chap.*

When the A3000 starts with a supported writable disc, the plugin supplies the little `!PilotLog` application and the firmware [prepares the disc](../../src/machines/a3000/boot_media.inc) before RISC OS opens it. The original `Jameson` stays where *Elite* expects it. Inside the `PilotLog` directory there's another `Jameson`, a 1,024-byte record with room for the last 20 visits and my pilot settings.

The awkward bit was getting both Jamesons to agree. Suppose the pilot wrote “Leesti”, the game saved “Lave” and each file passed its own checks. I'd have two perfectly good files describing different flights.

Codex made the pilot prepare its entry and wait. Once *Elite* had written the commander, the [firmware calculated a checksum](../../src/machines/a3000/pl_live.c) of those exact 284 bytes and put it in the log. It then calculated a second checksum over the log itself. The two files went to the card in the same disc image. Now I could tell which commander a log belonged to.

### What came back when I pulled the plug?

I used a spare card for this bit. On an earlier test build, **R49-M6 with B70.1-log**, I waited until the panel said the save had finished at Leesti. Then I switched off.

On the Mac, Codex found three generations of the disc. The main image held log entry **#13**, the backup **#12** and the working copy **#11**. Each log matched its own commander. I put the card back, switched on and got Jameson back at Leesti with his pulse laser, 13 points and the right docking tune.

I then did what any sensible person checking an *Elite* save would do. I played *Star Fighter 3000*.

![Presto storage times for saves 11 to 16. The first two writes after each mount used 800 KiB each and the third used 8 KiB. Average time fell from 2.880 to 1.397 seconds.](assets/pilotlog-saves.svg)

*I stopped the pilot for the flying demo. Back in Elite, the same pattern repeated. I switched off again after #16. On the next boot Jameson was at Lave, still on 13 points. The log number counts saves. His combat score is a separate matter.*

The green part is the time spent writing the changes and waiting for the card to finish. The first two saves after each mount established the working copies. On the third, only 8 KiB needed writing. That's **99% fewer bytes**. Why did the whole job only get **51.5% shorter**? Because I still wanted every byte of that 800 KiB disc read back and checked. That's most of the blue.

There's a clue to my next test in the word *removable*.

<img src="assets/disc-mismatch.png" alt="The Presto pauses a save when the inserted card or disc doesn't match, offering OKAY to retry or CANCEL to keep the save in memory." width="280">

*Here's the [recovery screen](../acorn-a3000.md#if-the-card-is-missing). If the card goes missing, the Presto holds the save in memory. I can put the original card back and tap OKAY. CANCEL buys me time, provided I leave the power on.*

On [the five-machine build that became v0.9.14](../releases/v0.9.14.md), the A3000 reached **PilotLog #52 at Lave**. Then I switched machines and loaded JAMESON on the BBC Master. He was Deadly. Different computer, different commander, same remarkably popular surname.

### The day I lost the J

On the A3000, a [missed F7](#ten-seconds-of-absolutely-nothing) had deprived me of some light reading. On the BBC Master, a test dropped the **J** while the pilot was typing **JAMESON** to load a commander. In the Mac replay the old pilot announced that the commander had loaded, went trading and saved a commander with a combat tally of zero.

I can forgive a pilot for getting shot down. Saving over my commander before he's even loaded him is pushing it.

That's the **Guard** in B70.1 Guard. On the Master and Model B the pilot now checks the exact name and looks for evidence that a load actually changed something, such as the cash, tally, location or galaxy. It checks again after 25 steady frames on the Status screen. If it can't be sure, it lets go of the controls and waits for me.

Codex ran 20 tests on the Mac. All 20 passed. The results that mattered most to me were the 13 failed loads. **Every byte of all 13 disc images stayed put.** Both retry tests subsequently saved and reloaded the right commander. [The BBC test results](measurements.md#a-lost-key-on-the-bbc)

[Try PilotLog on your own disc](../acorn-a3000.md#reading-pilotlog) · [Save timings and checks](measurements.md#two-jamesons-on-one-floppy)

## Why did the Acorn slow down at the station?

I had a ship on final approach, the station rotating, the docking music playing and the speed indicator doing a rather good impression of a fuel gauge.

In one 1½-second sample at Leesti on R49-M6 the speed fell to **58.54%**. Was my pilot spending too long deciding what to do? It accounted for **0.93%** of the time. Running the Acorn's instructions took **91.76%**. The sound counters were clean.

One expensive job was drawing a sloping edge. Imagine the side of the station cutting across successive rows of the screen. For each row, the game has to work out where that edge has got to. On the next row it's moved a little further along. I was paying to interpret the same little piece of arithmetic again and again.

For **R50a**, the version in v0.9.14, Codex [recognised four of those loops](../../src/machines/a3000/edge.inc) and did the work directly. Unlike the general texture trick in *Star Fighter*, this one checks the *Elite* disc and the actual instructions. A write to the physical page holding the code means checking again. Across three local replays, the R50a changes together left the simulated Presto processor with about **7.2% fewer instructions** to execute. I still needed to see what that bought me on the board.

### The last thirteen and a half seconds

*Development tests on one Presto at 266 MHz, with the experimental Classic B71b-log pilot. The v0.9.14 download paired R50a with the optional B70.1 Guard.*

I lined up three successful approaches per build by the moment *Elite* returned to the desktop to save. I took the last nine complete samples before that change. The card hadn't started writing yet.

![Presto development tests of the last nine samples before returning to the desktop. The largest dip is in samples five and six. Average emulation speed rose from 90.00% on R50a to 94.82% on R50b and 95.78% on R50c.](assets/approach.svg)

*Look at sample five. On the orange line my Acorn was doing about 70% of the work I wanted. On the green line it was doing 94%.*

The biggest step came with **R50b**. Codex grouped more of the drawing operations and sped up the keyboard scan. **R50c** handled runs of solid or transparent pixels together and skipped through whole rows of the keyboard when no keys were down. I do like the idea that one way to dock a spaceship faster is to get better at finding out that I haven't pressed anything.

The model had predicted **97.01%** for R50c. The board gave me **95.78%**. The destinations varied, so I checked the two stations common to all three builds as well. The order stayed the same. I'll take the measurement. The graph also explains why I'd still like a few more goes at sample six.

### A season ticket to Riedquat

Explorer had learnt to travel. Could I persuade **Classic** to take the occasional day out without ruining his combat score?

Codex tried diverting a well-equipped ship after three repeats of the same patrol, then after four. Three cost me points. Four looked promising, so Codex tried fresh launch timings. Here are all three pairs of 20-leg patrols on the Mac.

![Classic pilot route experiment on the Mac. The diversion improved pairs one and three but lost pair two by 47.09 to 38.47 banked points per emulated hour.](assets/diversion.svg)

The original pilot made all 60 saves at Lave or Riedquat. The trial pilot squeezed in three at Orerve and three at Uszaa. His overall rate went from **34.90 to 38.16** banked points per emulated hour. Look at the middle pair before buying him a galactic hyperdrive.

These were tests of the route choice in isolation. The later B71b-log test pilot could also carry combat earnings across a restart. On the Presto, its first save on a replacement card was at Riedquat with 2,177 points banked. That's evidence of a save. I'll need more flying before I can put a figure on what the detour is worth on the hardware.

[Docking measurements and matched patrols](measurements.md#docking-and-diversions)

I was beginning to wonder what else I could save on the Acorn. That took me back to the desktop.

## A hard disc for six characters

*22 December · [v0.9.15](../releases/v0.9.15.md) · A3000 R52a-HD2*

The most satisfying thing I saw on the Presto that day was a mostly empty window containing six characters.

**HD2 OK**

I'd asked Codex to try saving a file. By the time I saw those six characters again, the Acorn had rebooted.

| Before I shortened the file | After a restart and a fresh double-click |
|:---:|:---:|
| ![The first version of HELLO in Edit reads PRESTO DISK TEST](assets/hd4-first.png) | ![HELLO reopened from HardDisk4 after reboot. Only HD2 OK remains.](assets/hd4-reboot.png) |

Look at the bottom left of either picture. There's a new neighbour to the left of the floppy drive. That little grey box marked **HardDisk4** was the reason I'd been so interested in a text file.

### A rather large floppy

I'd noticed that Arculator could use hard disc images. As it happened, I had one on my Mac called `hd4.img`. What would happen if I put it on the Presto's microSD card? More to the point, could I write to it from RISC OS?

My usual *Elite* floppy was 800 KiB. Codex could fit the whole thing in the Presto's external memory. My hard disc image was **488.74 MiB**. I had **8 MiB** of external memory, with an Acorn already living in it.

Fortunately, RISC OS seldom asks for half a gigabyte in one go. Its disc software, FileCore, asks for particular bits of the disc. Codex gave it drive 4 and fetched the data from the image on the card in chunks of at most 512 bytes. RISC OS got on with the job of making sense of the directories.

| Seven diversions in the Demos directory | The first one, `!2DWaves` |
|:---:|:---:|
| ![HardDisk4 open at Demos, with 2DWaves at the top left and drive 0 still on the icon bar](assets/hd4-demos.png) | ![Coloured ripples in 2DWaves running on the Presto](assets/hd4-waves.png) |

On the Mac, the first R52a test found eleven entries at the top of the disc, seven inside `Demos` and, reassuringly, Jameson on the floppy in drive 0. The first attempt to write produced exactly the result I'd hoped for.

`Protected disc`

I wanted to make quite sure we knew which disc was which before letting Codex loose with a pencil.

### The bit left over at the end

Once writes were enabled, Codex tried a little experiment on the Presto. Create a directory, open `!Edit`, type `PRESTO DISK TEST` and save it as `HELLO`. Close it. Open it again and replace the lot with `HD2 OK`.

| Make a directory on drive 4 | Drag the file icon into it |
|:---:|:---:|
| ![RISC OS Filer menu with New directory selected in HardDisk4](assets/hd4-new.png) | ![Edit Save as dialogue over the new P2TRIAL directory](assets/hd4-save.png) |

Why make the second message shorter? If I'd managed to change the contents without changing the length, I'd have got `HD2 OK DISK TEST`. A perfectly legible account of a failed test.

After the restart, Codex opened `P2TRIAL` on the hard disc and double-clicked `HELLO`. There were my six characters, with nothing trailing behind them. Then it deleted the test file and directory. I'd acquired a hard disc and immediately used it to store absolutely nothing.

### What if I pull the plug?

I'd rather you didn't. But I did want to know what would happen to a write halfway through.

Before changing the image, the emulator writes a small recovery file alongside it. For each sector it keeps the **new contents** and checksums for both the old and new versions. Here's what that costs for a single sector.

![Layout of a 560-byte journal for one 512-byte sector, including a header, old and new checksums and a final seal. Save the log, check the target, then update the image.](assets/hd4-log.svg)

Suppose the first sector went through and the power failed before the second. On the next boot the Presto checks the card, the identity of the image and the whole log. If the first sector already contains the new data, it leaves it alone. If the second still matches the old checksum, it can finish the job. An unexpected third version is a good reason to stop.

There's a limit here. The log covers one FileCore write request. Saving a document can take several requests, including changes to the directory. I still keep the original image safely on the Mac. [How to set up drive 4 and what to do if a log remains](../acorn-a3000.md#using-a-hard-disc-image)

### Who moved the floppy?

I had, apparently.

I'd asked Codex to start *Elite* for me. The Presto used to move the pointer to the first drive on the icon bar and click. Now the first drive was the hard disc. The floppy was exactly where I'd expect to find it, one icon along. Unfortunately I'd neglected to tell the mouse.

<img src="assets/hd4-floppy.png" width="640" alt="RISC OS test capture showing the Elite floppy window open, HardDisk4 first on the icon bar and drive 0 second">

*From the startup test on the Mac. The title of the window says Elite. The first icon on the bar still says HardDisk4.*

In **R52a-HD2**, with drive 4 present, the [startup code](../../src/machines/a3000/elite_boot.inc) checks the disc, the filename and the picture of the floppy. It moves the pointer, checks again and only then clicks. The optional pilot can take over later. Without him I get the title screen and the opportunity to demonstrate why I asked Codex for an autopilot.

If I want the desktop, I simply give `ELITE.ADF` another name. `HD4.IMG` stays put.

### A very colourful speed trap

I went back to those ripples. On the face of it, `!2DWaves` was doing splendidly. The Presto was refreshing the display nearly 60 times a second. I had a look at how much Acorn work it was getting through between refreshes.

![Three one-minute 2DWaves runs. Emulated speed fell from 61.28% on the first debug build to 58.21% and 57.82% on the second.](assets/hd4-speed.svg)

In each minute the display counter advanced by **3,579 frames**. In the first minute the Acorn got through 294 million steps. In the last it managed 278 million. And my splendid new hard disc? **No reads and no writes** during any of those minutes. Once the demo was running, the disc had an excellent alibi.

That's the awkward thing about optimising an emulator. Earlier that day Codex had found a little more time by leaving the keyboard and mouse alone when neither had anything to say. It kept the deadlines for sound, timers and interrupts. Codex tried the change against ten sections of the same *Star Fighter 3000* demo on a model of the Presto's processor.

![All ten sections of Star Fighter needed less simulated processor work on R51c than R51b, with a combined saving of 0.96%.](assets/idle-input.svg)

It saved work in every section, and in all 120 samples around *Elite* docking as well. I'd happily keep that change. I still had a slower set of ripples on the real board, and those tests couldn't tell me why.

For years I've thought of a hard disc as a way of making a computer faster. The first thing mine did was provide me with a directory full of new ways of making it slow.

[Drive 4 tests, timings and source](measurements.md#drive-4-and-the-ripples) · [Try it on your Presto](../acorn-a3000.md#using-a-hard-disc-image)

## Who's got the throttle?

*23 December · The A3000 in [v0.9.16](../releases/v0.9.16.md) still reported R52a-HD2. I could try a new pilot simply by changing the plugin.*

With the hard disc working, I went back to the floppy to see how Jameson was getting on. At Lave he'd had four goes at docking. On the Mac, Codex reproduced the missed approach. Jameson assumed the Cobra was down to minimum speed and opened the throttle.

I'd have been happier if he'd consulted the speedometer.

The Cobra was still closing on the station about **six times** as fast as the pilot thought. Codex made him brake on the way back and check how quickly he was actually closing on the station before accelerating again. In the longer test that check intervened on **13 approaches**. All 13 ended with a saved commander.

### A BBC Master to the rescue

That left the small matter of getting to the station. The Cobra has a shield at each end. When either gave out, I tried lending the controls to the BBC Master.

Codex had adapted some of the Master's pilot code to fly the Archimedes version of *Elite*. We called it **Interceptor**. In my experimental **B81H**, Interceptor got the steering and throttle when a shield collapsed. Classic kept the guns, decided when to make a run for it and did the docking. All of this ran inside the A3000 pilot. I didn't need a second computer to turn left.

On my Mac, Codex started 24 new commanders for each of three pilots and kept each going until he'd saved 66 times. With the new docking check, Classic B79F banked **35.75 combat points per hour** on the game's clock. B81H managed **37.58**, a gain of **5.1%**. Deaths per hour fell from **2.04 to 1.86**. I'd have settled for getting him killed less often without costing me any points.

I then asked what happened when he tried to get away. Of the 105 occasions when B81H died within three seconds of an escape manoeuvre, **96 followed repeated attempts**. That seemed a fairly broad hint.

Codex tried turning away earlier. In the first test the rate of fatal repeat escapes fell by 8%, at the cost of some points. When we tried another 16 careers, the survival benefit disappeared. I'm glad we ran the second test.

On one Presto, B81H picked up the commander saved by B79F at Quator and saved him again at Reorte. When I next switched off and back on I got him back at Lave, equipment intact and two unsaved points missing. On the other Presto I'd left the earlier B79F flying.

There's a wrinkle in that **5.1%** advantage on the Mac. On 27 December I found that the B79F flying on the second Presto lacked the extra docking check I'd given its namesake in the test. When Codex repeated the affected flights with the original pilot, Classic averaged **36.24 points per hour** across the 24 starts and the lead shrank to **3.7%**. The results varied enough between starts that I wouldn't pick a winner on that evidence.

[Three pilots, 4,752 saves and the follow-up tests](measurements.md#who-had-the-controls)

## Did he ever make Elite?

*27 December 2026 · Archimedes Elite on a Pimoroni Presto · Classic B79F*

**Yes. At Relaes, with exactly 9,800 combat points.** The bit I hadn't bargained for was how interested I'd become in the number 9,794.

If you've joined me here, [Elite Agent](#teaching-jameson-to-fly) is the little program doing the flying. It runs on the Presto, reads the game in memory and works the controls. I'm the one watching a spaceship approach a rotating letterbox and wondering whether teaching it to fly a bit faster was such a good idea.

Jameson had left Zasoer with **9,794** points safely on disc. At about 12.03 pm he was approaching Relaes with **9,799**. In this version of *Elite* that makes you *Very Deadly*. One more point and you're *Elite*.

At 12.04 the live score read **9,800**.

Had he come to grief at that point, I'd have had a Very Deadly commander at Zasoer and a rather nice story about the time I nearly got to Elite.

![Three readings from the Presto. At 12:03 Jameson had 9,799 points in flight, at 12:04 he had 9,800, and at 12:05 all 9,800 were on disc.](assets/relaes.svg)

*The times are approximate, taken when I checked the instruments. PilotLog counts saves. The game counts combat points.*

By 12.05 he was docked at Relaes. The flight log had moved on from **#2261 to #2262**, the card had finished writing and the pilot had stopped. It had two words for me.

**Elite achieved**

I thought I'd better make a backup.

### Two Jamesons, one spare card

Remember the [two files called Jameson](#two-jamesons-on-one-floppy)? I now had a fairly compelling reason to keep them together. The commander took up 284 bytes. His flight log occupied another 1,024. **1,308 bytes** seemed a remarkably modest amount of luggage for a man who'd been away that long.

I put a spare card in the Mac. Codex copied both files into the *Elite* floppy image on that card, read the image back and booted it in the emulator on the Mac. There he was at **Relaes**, still **Elite**, with **21,218.2 credits** and log entry **#2262**. Both files matched the originals byte for byte.

![Commander Jameson docked at Relaes with a clean legal status, 21,218.2 credits and a combat rating of Elite](assets/elite-relaes.png)

*The game's own Status screen, captured on my Mac after loading the commander's save from the Presto. The important “Elite” is the one beside “Combat Rating”. The one under the scanner was there when I was Harmless.*

That last session on the Presto began with a well-equipped commander on **4,891** points. He banked another **4,909** in **126 hours, 40 minutes and 54 seconds** of game time. He made **1,457 saves** and died **296 times**. He also reloaded **296 times**. I have never been so pleased to see two numbers agree.

<details>
<summary>Wasn't there already a picture of Jameson at Elite?</summary>

There was. Look at the name of the planet.

| Mostly Harmless at Uszaa | Elite at Lave |
|:---:|:---:|
| ![Local commander status at Uszaa showing Mostly Harmless](assets/mostly-harmless.png) | ![Local commander status at Lave showing Elite after a cold reload](assets/elite.png) |

*These are both from a separate campaign on my Mac.* Codex ran several versions of the pilot with selected launch timings and repeated encounters. From 51 to 9,800 points took 2,544 saves, 137 deaths and 203.74 emulated hours. After a cold reload he was Elite at **Lave**. The Presto commander earned his rating at **Relaes**.

</details>

[The final approach, session totals and disc checks](measurements.md#elite-at-relaes)

### A postcard from Ribiso

I'd asked the pilot to stop when it had saved an Elite commander. It had done exactly that. Then I looked at the flight log. Of the 256 systems on the first chart, it had recorded saves in **nine**.

I'd spent days teaching him how to earn a living. It seemed only fair to let him go on holiday.

For the next experiment Codex gave a **copy** of the Relaes save to a new pilot, B87E, on the Mac. Once the promotion is safely on disc, the pilot can switch to Explorer and look for an unvisited system it can reach in the fewest jumps. Sometimes that means going back through familiar territory. Four stops into his grand tour, Jameson was back at Lave.

![Mac replay of Explorer B87E. From Relaes via Azaqu and Lave to Ontimaxe, then after a restart to Ribiso, Anxebiza, Inonri and Xeeranre.](assets/postcard.svg)

*Each line joins successive saves in the Mac test. The Classic flight on the Presto ended at Relaes. [All 18 stops](measurements.md#a-postcard-from-ribiso)*

After 14 saves I asked Codex to restart the emulator and load Jameson at Ontimaxe. The very next stop was **Ribiso**. On [my first Explorer map](#is-there-anywhere-else-in-this-galaxy) I'd drawn a hollow circle round it. Jameson had got there, but he'd never managed to save.

This time he did. PilotLog **#2277**.

I can fill that circle in now.

### How far apart are two stars?

*27–28 December 2026 · [B94 Explorer](https://github.com/andriodious/elite-agent/releases/tag/acorn-b94-explorer) and [B96 Explorer](https://github.com/andriodious/elite-agent/releases/tag/acorn-b96-explorer) were both public releases of the optional Elite Agent plugin.*

Two pixels, as it turned out.

I went back to the little Pimoroni Presto on my desk, still emulating an Acorn A3000. This time I let B94 take the actual commander I'd saved at Relaes on his holidays. Explorer, the part of the pilot that looks for places he hasn't visited, flew him to Azaqu. The game saved Jameson and the pilot saved its travelling diary, PilotLog, to the memory card.

Ninety-five saves into the trip, at Larais, he stopped.

**Check chart selection**

In *Elite* you choose your next destination by clicking on a star on the local chart. The screen said **Laeden**. At 6.9 light years it was within range. What was the pilot complaining about?

Then Codex replayed the trip. The pilot had asked for **Legees**.

| Where I tried the click in the replay | Where *Elite* offered to take me |
|---|---|
| Original position | Laeden |
| One pixel higher | Laeden |
| Two pixels higher | Legees, 6.8 light years away |

I'd given Jameson a perfectly good reason to check the name of the place before setting off. I'd rather neglected to tell him what to do if it was wrong.

B96 remembers where it meant to go. If *Elite* picks a close neighbour, the pilot opens the chart again and tries **one** click a little further away from the wrong star. It checks the system, position, distance and fuel, then checks the course again before launch. Codex then made that second click disappear in the simulator. Jameson stayed docked, let go of the controls and wrote nothing to disc.

Back on the Presto I loaded the very save that had left him stranded at Larais. One extra click, a flight to **Legees** and both files were safely on the card. Off he went towards Teaatis.

I'd been quite prepared to spend Christmas teaching a computer to fly a spaceship. I hadn't allowed for the mouse lesson.

### What happened when he tried to get away?

There was another loose end. [Jameson had a habit of getting killed on his second or third attempt to leave a fight.](#whos-got-the-throttle) B94 could roll the ship and pull the nose round at the same time. It also aimed the turn a little ahead of a moving attacker. The laser still fired at what was in the sights.

Despite the name on the download, I tested this in **Classic**, the pilot that flies a regular patrol. On my Mac, Codex gave B81H and B94 the same equipped commander and the same 16 new launch timings. Each pilot made 66 saves from each start. I counted the time spent dying and reloading. Jameson had certainly put the hours in.

B94 banked **43.09 combat points per simulated hour** against **36.35** for B81H, up **18.5%**. Deaths per hour fell **37.4%**. The figure I'd been waiting for was deaths after at least two attempts to break away in the same fight. Those fell from **1.10 to 0.64 per hour**.

He did abandon **155** docking attempts against **142**. Apparently he'd learnt to think twice about going *in* as well.

Those are hours on the simulated game clock. I haven't measured that advantage on a Presto. B96 kept B94's combat behaviour, so I can hardly award it another 18.5% for moving the mouse.

[The chart replay, the Presto flight and all 16 pairs of patrols](measurements.md#two-pixels-between-stars)

## Neural nets and half a victory roll

*28 December 2026 · [Elite Agent B97 Calm](https://github.com/andriodious/elite-agent/releases/tag/acorn-b97-calm) · Acorn A3000*

I asked Codex to get Jameson to look over his shoulder occasionally and, after a particularly good shot, do a victory roll. On the Mac he managed seven and a half.

I can be quite precise about the half. It was 183.2 degrees.

![Two B97 rolls recorded on the Mac. One reached 360.9 degrees in two seconds. The other stopped at 183.2 degrees after 0.94 seconds.](assets/victory-roll.svg)

You can hold down a control for two seconds and hope for the best. Fortunately, I'd already had to find out [which way the Cobra was pointing](#attitude-unavailable). Codex used the same three axes to measure how far the ship actually turned. Seven complete revolutions in eight attempts. I declined to award half a victory.

Jameson already had two neural networks to help him get out of trouble before B97. Which one decided when to show off?

Neither. That was my idea. Codex wrote the rules.

### Who has the controls in a fight?

Earlier I mentioned [borrowing a pilot from the BBC Master](#a-bbc-master-to-the-rescue). Here's how he earns his keep. The A3000 plug-in reads the game's memory to find out where the other ship is, how fast it's moving and what sort of a state my own ship is in. It can then move the mouse and press the controls. Next time round it can see what effect that had. As I discovered with the throttle, that last bit is rather important.

![Simplified A3000 combat loop. A risk warning can prompt a brief dodge. Otherwise the usual Classic pilot steers unless Interceptor gets a short turn at the controls. The pilot checks commands, sends them to Elite and reads the result.](assets/flight-control.svg)

*I've picked out two decisions in a fight with a military laser and an energy unit. Collision avoidance and emergency escape can take priority. The boxes in green are where the neural nets come in.*

**Would you turn away now?** In one flight on the Mac, Jameson had just taken a hit. His front shield was gone. He had 6 out of 26 left on the back one and 68 out of 104 in the energy bank.

I wanted a little warning *before* he had to run for it. To teach the first net, Codex went back through earlier flights and asked the same question at each sample. Within the next 2.4 seconds, did Jameson make an emergency withdrawal or get killed?

Training adjusted a set of numbers called weights. On the Presto, five little sums each give different weights to the same readings, including how much damage Jameson has taken and how recently. A final sum combines the five answers into a danger score. The whole set of weights and offsets fits in **92 bytes**. The numbers stay fixed while he flies.

Codex put that one set of readings through the released code for each pilot style. The answer came out at **−230** every time. Explorer and Trader take the warning at −512. Classic waits for +1,024 and Mercenary for +4,096. So Explorer and Trader would consider a quick sideways dodge. Classic and Mercenary would ignore that particular warning. Even Explorer will pass up the dodge if he's got the other chap in his sights.

I rather like the fact that I can give a pilot a more nervous disposition by changing a single number.

**Which way would you roll?** The second net, **Interceptor**, comes from 8bitkick's BBC pilot. When a shield fails it can take the controls briefly. It gets 23 numbers, including where the target is relative to the nose, how fast it's moving across the sky and how much of the previous turn is still working its way through the mouse controls.

The clever bit about 8bitkick's approach was to write the flying instructions directly into the weights. The calculation runs through five hidden layers. Each passes its positive answers on to the next and replaces the negative ones with zero. A final layer suggests how fast to roll and pitch, whether to fire and what speed to aim for. The A3000 pilot still checks the shot.

For this one Codex ran a little bench test on the Mac. Put a ship ahead and off to one side. Now put it exactly the same distance off the other side. Leave everything else alone.

| Target position relative to the Cobra | Roll request | Horizontal mouse movement | Fire? |
|---|---:|---:|:---:|
| Horizontal offset −600 | +31 | +55 | No |
| Horizontal offset +600 | −31 | −57 | No |

I was expecting the two mouse movements to be equal and opposite. The network had reversed the roll perfectly. It was our conversion to A3000 mouse movements that added the odd couple of units. [I've put the arithmetic in the bench notes.](measurements.md#two-neural-nets-in-a-cobra)

Give Jameson a clear shot and Classic takes over again. In any case, Interceptor gets at most **1.2 seconds**. A fairly short career for a relief pilot.

### Permission to show off

Back to my victory roll. Select **Enable flourishes** in the plug-in panel and Jameson gets one optional manoeuvre per leg. He can look back at a lone, neutral ship receding astern, or roll after a scoring shot made in one pass with one or two bursts. For the roll he needs full shields, full energy, clear space and a steady course. The switch goes back to off on restart.

I found a rather better reason to look at the camera code. In one of the earlier trials, with both shields gone, Jameson glanced away to check for an attacker. He was dead 14 ticks later. That's just over a quarter of a second. It was a defensive look, the sort he could make even with the flourishes switched off.

With flourishes enabled, B97 keeps the view forward when both shields have gone and energy is critical. We left the escape steering alone.

On the Mac, with flourishes on, B96 looked back at passing ships **eight** times and completed **one** roll. B97 managed **25** looks and **seven** rolls. Over 336 saved legs apiece, I lost 39 ships with B96 and 26 with B97. I shan't be recommending aerobatics as a means of prolonging life. B97 edged ahead on points saved per game hour, 16.58 to 16.18. In a second, overlapping check it fell behind, 15.81 to 16.18. I'm still waiting for a convincing pay rise.

On the two real Prestos I wanted to know whether I'd get both my Jamesons back. Classic was docked at Orerve when we sent **Stop**. By the time he stopped, he'd taken off.

Fortunately all 7,422 points were already on the card. After the upgrade he was back at Orerve with the lot. Explorer picked up his 10,326 points at Anisor and by Oresle he'd saved another four. Both Prestos wrote fresh saves without a card error.

I'd asked him to look behind him. I ought to have asked him to wait for me.

[Flight results, the scoring caveat and both Presto saves](measurements.md#seven-and-a-half-rolls)

## Two players, one Elite

*2 January 2027 · [Fly it yourself](../elite-link/README.md) · [Test results](measurements.md#elite-link) · [v0.9.18](../releases/v0.9.18.md)*

I'd spent a fortnight trying to stop Jameson being shot down. I now wanted to do it myself.

I had two Prestos on the desk. Each could run the Archimedes version of *Elite*. If I stood them side by side, I could see two perfectly good spaceships. Unfortunately, neither of the spaceships could see the other one.

I wanted to fly past you, look out of the rear window and watch you turn round to come after me. That last bit matters. I could easily have put a dot on the scanner. What I wanted to see was **which way up you were**.

### Borrowing a spaceship

The first useful ship was sitting on the title screen.

I asked Codex, my long-suffering programmer and tester, to follow it through the memory of an emulated Acorn on the Mac. At frame 300 we took a copy of its 55 words. That's 220 bytes for a revolving type 17 ship. A little later, with four ships already in the encounter, we borrowed a spare entry in the game's list and added a fifth. We moved it from side to side and read back where *Elite* thought it had drawn it.

That proved I could put a ship in the game. It had, however, brought its job on the title screen with it. It revolved.

We cleared the spin and put the model under matrix control. A matrix here is just three directions and a position. The three directions tell me where your right wing, roof and nose point. The game uses them one way round to work out what you can see. I need them the other way round to draw your ship in my sky. We swapped the rows and columns of the rotation, leaving the position alone.

![Three pairs of Mac captures. The left column freezes the other ship's attitude. On the right the same flight shows its roll and pitch.](assets/link-attitude.png)

*Same controls, same flight. On the left I held the model at its starting angle. On the right I let it turn. Top to bottom, B watches A roll, A watches B roll, then A watches B pitch. Look at the underside of the ship in the bottom pair.*

The useful control experiment was to leave both pilots alone and change **only** the angle at which the other ship appeared. Codex checked that their own positions and headings were identical in both runs. The windows had changed. The flying hadn't.

### The view out of the side window

We started two copies of the emulator on the Mac. A little Python program passed the numbers between them over local sockets and waited for both Acorns at every screen refresh. I gave B a head start of 850 game units and put the ship 300 to port. After that the test supplied mouse movements and button presses. *Elite* did the flying.

![Separation falls from 900.9 to 292.01 game units, rises above 1,100 as the pilots turn, then settles at 784.49.](assets/link-pass.svg)

*The 401-frame overtake. Both pilots eventually turned through 180 degrees. In the last 111 frames the range varied by less than one game unit.*

The interesting bit was two frames after the bottom of the curve. At frame 2317 B was still eight units ahead of A. At 2319 B was six units **behind**. The ships had passed. We could read it straight out of the Acorn's own view of the world, even with the pilot looking sideways.

I'd tried a closer pass, 180 units to port. The game's list of ships changed and our test stopped. I can't tell you from that whether we'd collided. I can tell you that carrying on writing to what used to be a spaceship would have been a fairly adventurous way of finding out.

### How far behind is the present?

The Mac could politely wait for both Acorns. Two Prestos on Wi-Fi have their own clocks, their own controllers and quite independent views on punctuality.

Before trying the radios we sent 60-byte position reports between two local programs, 25 times a second, with the guests stepping 50 times a second. Then we delayed some reports, threw others away and played the **same arrivals** through three ways of drawing the ship.

| What I showed the pilot | Mean error now | Biggest jump in one tick |
|---|---:|---:|
| Last position received | 78.0 | 217.2 |
| A point between two known positions | 145.2 | 81.5 |
| That point projected forwards | 17.3 | 163.3 |

*Game units, moderate delay and loss on the Mac. Error is distance from the other pilot's actual position at that instant. A jump is the distance the displayed estimate moves between ticks.*

The smoothest ship was the furthest from where it really was. We'd bought ourselves a lovely steady view of the past. Projecting the ship forwards helped enormously, until the pilot turned and we missed the news.

![Under the heavier simulated loss, interpolation gives a worst step of 120.7 units. Prediction jumps 392.4.](assets/link-steps.svg)

*Same three calculations with two sets of simulated delivery conditions. [Delay, loss and sample details](measurements.md#drawing-yesterdays-spaceship). These were experiments on the Mac. The released firmware uses a different protocol.*

### Taking the Mac off the desk

An intermediate version used the Prestos as wireless controllers for two games on the Mac. We even tried allocating power between engines, shields and lasers, and repairing a damaged wing. Good fun, but it left me explaining why my pocket-sized computer needed a considerably larger computer behind it.

In **Elite Link** each Presto runs the Acorn, reads its own Nimbus and draws its own cockpit. We gave the shoulder buttons to the two views, missiles and electronic countermeasures. The Mac can go back in the bag.

![Each Nimbus feeds its own Presto. Both exchange movement and weapon state over local Wi-Fi. A computes both scanner bearings and scores.](assets/link-pair.svg)

*The two machines share a duel. They don't share a galaxy, a floppy disc or a bank balance.*

There was one small snag with starting both games at precisely the same place, pointing in precisely the same direction. That's where the other chap was.

I used the launch position as an origin. We turn the other pilot through half a turn about the original up axis and put the ship 4,150 units ahead and 450 to one side. After a deliberate regroup it's 3,400 straight ahead. It works from either end. Turn it through another half turn and the sideways and forward offsets cancel out.

Once per guest display interrupt we read the pilot's twelve numbers. The Acorn can be halfway through changing them. We check the lengths of the direction vectors before publishing a new set. For the scanner we keep the forward direction, use cross products to rebuild square axes and calculate **both** views from the same pair of positions on A. We send B its view as well. Two pilots can quite properly see the same ship on opposite sides of their scanners.

The original compass stays put. We clear the old green contact pixels inside the scanner, plot the bearing on an ellipse and draw the little stalk for height. It took rather a lot of arithmetic to put back a green dot.

### Who decides whether I hit you?

A does, even when B fires. Put the other ship into the firing pilot's coordinates. Call sideways distance *x*, height *y* and distance ahead *z*. A laser scores if **0 &lt; z &lt; 6,000** and **x² + y² ≤ 10,000**. That's a tube 100 units in radius. A ship behind me can be beautifully centred and still be perfectly safe.

A sends running hit totals. Each pilot applies the change to the appropriate shield bank in their own Acorn, four points per hit, with the excess coming off energy. Repeating a packet doesn't give me another four points. Several trigger events between observations can still merge. We haven't built a tournament referee.

Missiles were more awkward. I wanted *Elite* to acquire the target and launch its own missile. The upper left button asks for a lock, waits, then asks for launch. We leave a spare object slot for the projectile. The attacker's game follows the type 54 missile aimed at the borrowed ship. The defender gets a warning and can send back an ECM pulse. That pulse has to do its work **on the machine running the missile**.

| What disappears? | What the Link code can reasonably conclude |
|---|---|
| A missile during the 12-frame remote ECM window | Count a clearance. |
| A missile last seen within 220 units of its target, outside the exclusion windows | Infer an impact and award one hit. |
| The other ship's entry in the object list | Recover the guest. Its absence alone earns nobody a victory. |

Only lethal combat damage starts the victory sequence. There's a second for the explosion, then three for the survivor to read **RIGHT ON COMMANDER!** and the other pilot to consider the circumstances. The losing Acorn starts copying its saved state back at 3.6 seconds. The score lives outside that copy.

### The joystick that wasn't there

In one test we switched **both controllers off**. The two real Prestos flew under scripted control. We interrupted reception for five seconds at a time, once in each direction. Both machines went solo, carried on flying, then found one another on the first countdown.

We stopped sending the simulated controls. Shortly afterwards the ships parted company again.

| Outgoing search for a missing Nimbus | Time spent trying | Gap in that board's reports | Age of the last update at the other end |
|---|---:|---:|---:|
| A | 2.567 s | 2.802 s | 2.553 s |
| B | 2.565 s | 2.631 s | 2.470 s |

The first search coincided with the split. By the second we were already apart. The Bluetooth software was conscientiously looking for the very joysticks I'd switched off. Our limit for deciding the other pilot had gone away was 1.2 seconds.

We deferred outgoing searches during play, including solo flight and regrouping. In the short repeat we saw no new outgoing attempts and the ships stayed paired after the scripted inputs stopped. We still saw gaps on later builds. I've resisted the temptation to blame every wireless problem in the house on the Nimbus.

### I can see you, but I can't shoot you

Suppose I can hear every word you say and you can't hear me. Checking when I last heard you gives me a clean bill of health. That's why each report also tells me **which of my reports you've heard**.

![Combat stops at 250 ms. The contact can remain visible until 1,100 ms. At 1,200 ms the pilots separate. Recovery requires stable contact, votes, a countdown, a restore and a fresh acknowledgement.](assets/link-gap.svg)

*The two clocks measure time since a valid report arrived and time since an acknowledgement advanced. Either can stop the shooting. The diagram follows a sustained gap in an otherwise active pair.*

The distinction between drawing a ship and allowing a hit turned out to be useful. I can carry on turning, so your last known position still moves across my windscreen. I can't claim a hit on the strength of information we no longer trust.

To get back together, we wait for two seconds of good two-way contact and both pilots' agreement. After the countdown each Presto restores a 2 MiB copy of the Acorn's RAM. Early copies took **265 and 267 ms**. Spot the difficulty. We'd just spent longer than our own combat timeout putting the ships back.

We split each copy into 64 lots of 32 KiB, polling the radio between them. A packet sent halfway through still describes the old flight. Both Acorns therefore wait for an acknowledgement covering a transmission **after** the copy before resuming. Otherwise we could have been absolutely certain of the whereabouts of two ships which had just ceased to exist.

### Finding room for the second pilot

I didn't have room for another Acorn on either Presto. Fortunately I had a perfectly serviceable screen buffer which the normal A3000 couldn't possibly be using while it was switched off.

The release build puts Link in the existing A3000 slot. Choosing A or B leaves a one-use request in a watchdog scratch register and goes through the normal save check and restart. Link takes over before the ordinary desktop, writable drives and Elite Agent start. It reads the two files, unmounts the card and refuses a writable floppy. We check the expected ARM instructions and list layout at frame 2180 before changing the temporary game in RAM. Random encounters are suppressed and ECM is fitted there.

We reuse 60,400 of the ordinary display buffer's 62,464 bytes for a 32-row queue, two sets of 14 prepared top rows and the colour tables. The larger external RAM holds the checkpoint and two indexed pictures. Each picture remembers which rows it still needs. Updating only the rows changed since the *other* picture was on screen is a good way to bring back yesterday's pixels.

One processor runs the guest and services the link. The other feeds the display. Four Acorn pixels become six across the panel. We prepare the first rows before handing over a picture, fetch later rows into spare space and check the display hasn't overtaken us before committing them. [The memory layout and source files](measurements.md#where-the-bytes-went) are rather more informative than a photograph of a working screen.

### Two machines back on the desk

| What I wanted to know | What we actually checked |
|---|---|
| Could either player join first? | Two host processes running the release logic, both orders. We also withheld 48 updates, paused, resumed and ended from each side. Zero disc writes or lost ship contacts. |
| Would missiles and ECM work over real radios? | An earlier automated two-board diagnostic recorded 235 launches, 118 clearances and 117 impacts. Both scoreboards read **58 to 59** at the sampled endpoints. |
| Could I see both cockpits on the released build? | I checked the two physical displays during paired flight on RC4. Both were stable. I ended Link on one Presto and watched both return to the normal A3000. |
| Could either pilot get out without the other? | I also tried **Back to A3000** separately on each machine. Afterwards both machines made ordinary automatic saves. |

The diagnostic is the one with the counters. It also recorded an update age of **12.415 seconds** on one machine at the end of the trace. I wouldn't quote the good bit of that flight without mentioning the bad bit. The [bench notes](measurements.md#two-real-radios) separate those observations from what I could see on the release build. I haven't measured a sustained RC4 cockpit rate or signed off a long human dogfight.

The [five-machine v0.9.18 release](https://github.com/andriodious/rp2350-8-bit-retro/releases/tag/v0.9.18) is the RC4 firmware we tested. If you have a second Presto and a friend with a reasonable sense of humour, here are the [pilot's instructions](../elite-link/README.md).

For years, if somebody shot me down in *Elite*, I could always switch the computer off.

He can now come round and tell me how he did it.

### Meanwhile, in the papers

On 31 December Richard Speed wrote about the little Acorn in [*The Register*](https://www.theregister.com/offbeat/2026/12/31/acorn-a3000-finds-new-life-in-a-modern-desktop-companion/5318707). He picked up on the bit that had amused me in the first place. Here was a modern Arm chip spending most of its time working out what an old Arm chip meant.

[The Express Gazette](https://www.express-gazette.com/technology-ai/acorn-archimedes-a3000-runs-on-a-modern-arm-microcontroller-347084) and [remio](https://www.remio.ai/articles/acorn-a3000-emulator-runs-on-pimoroni-presto) also covered the emulator, drawing on Richard's report. Those pieces cover the RISC OS and *Star Fighter* story. The second player arrived in the public build on 2 January.

---

**Your turn.** Which A3000 game would you put in the drive, and what would you do in the first five minutes to break the emulator?

[Back to RP2350 8-bit Retro](../../README.md) · [Set up the A3000](../acorn-a3000.md) · [Measurements and test conditions](measurements.md) · [A3000 source](../../src/machines/a3000) · [Credits](../../CREDITS.md)
