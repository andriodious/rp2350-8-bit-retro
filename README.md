# RP2350 8-bit Retro

Turn a [Pimoroni Presto](https://shop.pimoroni.com/products/presto) into a BBC Micro Model B, BBC Master 128, Commodore 64, ZX Spectrum or Acorn Archimedes A3000. Pick a computer on the touchscreen and the Presto remembers it next time you switch on.

The Presto runs one machine at a time on its Raspberry Pi RP2350 microcontroller. The four-inch screen doubles as a keyboard or, on the A3000, a mouse. Once you've installed the firmware, all you need for a first game on the BBC Master is USB power.

**[Download v0.9.17](#download-and-try-it)** · [Choose a computer](#install-and-use) · [Start the A3000](#a3000-sd-card) · [Watch it running](#gameplay-videos) · [Read the developer blog](docs/a3000-dev/README.md)

**[27 December · Commander Jameson reaches Elite on the Presto](docs/a3000-dev/README.md#did-he-ever-make-elite)**

Commander Jameson earned his 9,800th combat point on the approach to Relaes in the Archimedes version of *Elite*. His last save was six points short. To keep the rank, the [Elite Agent autopilot](#elite-and-the-optional-three-machine-agent) still had to fly through the space station's rotating entrance.

<img src="presto-nimbus-elite.jpeg" alt="Pimoroni Presto running Elite with an original SteelSeries Nimbus controller" width="480">

*Elite on the Presto with an optional SteelSeries Nimbus gamepad. You can also use the touchscreen keyboard.*

[8bitkick and the contributors to **BBC Micro on the RP2350**](https://github.com/8bitkick/rp2350-bbc-micro) brought the BBC Model B and BBC Master 128 to the Presto, with a web page for switching between them. Andy Nightingale built the [touchscreen selector](#touchscreen-controls--bbc-master-examples) and added support for the Commodore 64 and ZX Spectrum 48K. The Acorn A3000 came later. [Full credits](CREDITS.md)

## Download and try it

**[Download v0.9.17 firmware for Pimoroni Presto](https://github.com/andriodious/rp2350-8-bit-retro/releases/download/v0.9.17/rp2350-8-bit-retro-presto.uf2)** · [Release notes, checksums and source](https://github.com/andriodious/rp2350-8-bit-retro/releases/tag/v0.9.17)

[What's new in v0.9.17](docs/releases/v0.9.17.md) · [Spectrum ROMs on SD](#spectrum-roms-on-sd), C64 drive improvements and an A3000 fix for running Star Fighter 3000 after Elite.

The firmware is the software that stays on the board. It includes an **emulator** for each computer, a program that lets the original games and applications run on the Presto. One download, a file ending in `.uf2`, installs all five. You can try the four 8-bit computers straight away. The A3000 also needs a copy of its operating system on a microSD card.

| What would you like to do? | What you'll need |
|---|---|
| Play a built-in game | A Presto, a USB data cable and a computer to copy the firmware across once |
| Load your own games | A microSD memory card with [files for the computer you choose](#machines-and-features), or the optional [web controls](#web-keyboards) on supported machines |
| Start the A3000 desktop | A microSD card and your own [RISC OS 3.11 ROM image](#a3000-sd-card) |
| Use a hard disc on the A3000 | The A3000 ROM and a working copy of a [FileCore hard disc image](docs/acorn-a3000.md#using-a-hard-disc-image) |
| Watch a computer pilot fly *Elite* | The game and the separate [Elite Agent plugin](#elite-and-the-optional-three-machine-agent). You can play by hand without the plugin. |

## Install and use

**Before you upgrade**, check the microSD card for `WIFI.TXT`. A valid file replaces the saved Wi-Fi settings. [Wi-Fi setup](docs/presto/wifi.md)

<details>
<summary>Already running 8-bit Retro? How to keep your saved games</summary>

If you installed v0.9.17 RC2, you already have the release firmware.

Save your game first. Wait for disc writes to finish and back up writable discs. For a BBC disc that came with the firmware, use **Disc → Save to flash now** in the web panel if changes are pending. On older versions, switching machines from the web panel and waiting for startup lets the firmware finish saving.

</details>

1. Connect the Presto to your computer with the USB data cable. Hold the physical **BOOT** button, tap **RESET**, then release **BOOT**. A drive called `RP2350` appears on the computer.
2. Copy `rp2350-8-bit-retro-presto.uf2` onto that drive. Once copying finishes, disconnect and reconnect power.
3. On a fresh installation the **BBC Master** starts. Tap the screen to bring up its keyboard. Tap a key to send it to the Master. The keyboard disappears and your game resumes.
4. To try a different computer, follow the appropriate row below. Wait for the selected machine to restart.

| Currently running | Open the keyboard | Browse the microSD card | Change computer |
|---|---|---|---|
| BBC Model B, Master, C64 or Spectrum | Tap the screen | Press **BOOT** | **BOOT → NEXT** → choose a computer |
| A3000 desktop or game | Press **BOOT** | **BOOT → SETTINGS** | **BOOT → SETTINGS → NEXT** → choose a computer |

**BOOT** on its own opens a menu while the emulator is running. Holding **BOOT** during a reset is how you install firmware. The distinction is quite handy halfway through a game.

On the A3000, touching the screen moves the mouse pointer. That's why its keyboard needs a button. [See the touchscreen menus](#touchscreen-controls--bbc-master-examples) or [set up a Bluetooth keyboard](#bluetooth-keyboard-setup).

<a name="startup-banner"></a>

<details>
<summary>What the startup banner means</summary>

The four 8-bit machines show the software version and controller status for about three seconds at power-on. If you've set up Wi-Fi, the Presto waits up to 30 seconds for a network address and shows it for at least two seconds once connected. Bluetooth then starts. Without saved Wi-Fi settings it starts straight away. Switching machines skips the [8-bit startup banner](docs/boot-banner.md). The A3000 has its own screen showing ROM and disc loading.

</details>

<a name="v0915--acorn-archimedes-a3000-on-presto"></a>

## Acorn Archimedes A3000 on Presto

The A3000 is the 32-bit member of the family. It boots into **RISC OS**, Acorn's mouse-driven desktop. You can open the Apps folder, draw in `!Draw`, or open a floppy disc and launch a game. The exclamation mark really is part of the application name.

You can save files on a [writable hard disc image](#a3000-sd-card) and open them again on drive 4 after a restart. The floppy stays in drive 0 alongside it.

| Open a directory on drive 4 | Run `!2DWaves` from the hard disc |
|:---:|:---:|
| ![The RISC OS Demos directory with HardDisk4 and floppy drive 0 side by side](docs/a3000-dev/assets/hd4-demos.png) | ![Colour waves from the first application in Demos running on Presto](docs/a3000-dev/assets/hd4-waves.png) |

*Presto captures from the development tests. The applications shown came from the test disc. Supply your own ROM and media.*

[How I got an Acorn A3000 running on a Pimoroni Presto](docs/a3000-dev/README.md) follows the project from the first flashing prompt to *Star Fighter 3000*. For the disc tests, jump to [the six-character file that survived a reboot](docs/a3000-dev/README.md#a-hard-disc-for-six-characters) or [the two files called Jameson](docs/a3000-dev/README.md#two-jamesons-on-one-floppy).

### A3000 SD card

The A3000 kept its operating system in read-only memory (ROM). A **ROM image** is a file containing a copy of that memory. An **ADF** is the equivalent of a floppy disc. Put the files at the top level of the microSD card, outside any folders. Supply your own files. Only the ROM is required for the desktop.

The codes marked CRC32 and SHA-256 are checksums. They let you check that your files match the ones we tested.

| Filename | When needed | Where to look |
|---|---|---|
| `RISCOS.ROM` | Required to boot the A3000. Use one merged 2 MiB RISC OS 3.11 image, CRC32 `54c0c963`. | [RISC OS Classic ROMs](https://www.riscos.com/shop/products/101/index.htm) lists 3.11 in its collection for emulators. Check the extracted image against the CRC before renaming it. |
| `ELITE.ADF` | Required for Archimedes Elite and its Agent. The desktop can boot without it. | On [Ian Bell’s Archimedes Elite page](http://www.elitehomepage.org/arc/index.htm) choose **Emulable Arc Elite** (`b5052420.zip`). Extract the 800 KiB `ELITE.ADF` from the ZIP. The SparkFS download is a different package. |
| `HD4.IMG` | Optional writable hard disc on drive 4. | Use an existing raw FileCore image with 512-byte sectors, up to 512 MiB. [Setup and recovery](docs/acorn-a3000.md#using-a-hard-disc-image) |

**To use drive 4**, put a working copy of `HD4.IMG` beside `RISCOS.ROM`. Open the hard disc icon at the bottom left of the desktop. In `!Edit`, type a few words, press **F3**, name the file and drag the file icon into a folder on the hard disc. [Follow the illustrated write test](docs/acorn-a3000.md#using-a-hard-disc-image).

**To start at the desktop**, leave `ELITE.ADF` off the card or rename that floppy image. With its usual name, a recognised `ELITE.ADF` starts automatically even with drive 4 mounted. This works with or without Elite Agent. Your commander and the optional pilot's flight log stay on the floppy.

Back up both images before use. Let writes finish before removing the card or switching off. **Keep your existing disc when upgrading** if it contains your saved commander. Use media you have permission to use.

<details>
<summary>Check a fresh Elite disc image</summary>

The original `ELITE.ADF` has SHA-256 `f547de606363ac47c2cd66cc48a4a848ad7811a10701840d9835305a3687e689`. Once you've saved a game, expect a different checksum.

</details>

With the card inserted and the BBC Master running, press **BOOT**, tap **NEXT** to open Configuration and choose **Acorn A3000**. The desktop works with just the ROM. For *Elite*, open the floppy disc and run `!Elite` if it hasn't started automatically. On the desktop, one, two and three fingers give you the three Acorn mouse buttons, **Select**, **Menu** and **Adjust**.

**Stuck at the ROM prompt?** When you see `BOOT FOR BBC MASTER`, press **BOOT** to return to the Master. Check the card, filename and ROM version before you try again. [Full A3000 setup and troubleshooting](docs/acorn-a3000.md)

### Elite and the optional three-machine Agent

*Elite* is a space trading and combat game. You start as Commander Jameson with a Cobra Mk III, 100 credits and a pressing need to learn how to dock. [8bitkick's original Elite Agent](https://github.com/8bitkick/elite-agent) is an optional autopilot for the BBC Master. [Our version](https://github.com/andriodious/elite-agent) also flies on the Model B and A3000. It reads the running game and operates the controls to trade, fight, dock and save your commander.

**Which pilot do I get?** For firmware v0.9.17, download **B96 Explorer** separately. On the A3000, Explorer can retry once while docked if the chart selects a neighbouring star. The original [flight to Elite](docs/a3000-dev/README.md#did-he-ever-make-elite) used **Classic B79F**.

| Elite on the Archimedes | Ship equipment |
|:---:|:---:|
| ![Archimedes Elite title screen](docs/images/a3000-elite.png) | ![Elite equipment and ship display](docs/images/a3000-equipment.png) |

**[Download Elite Agent B96 Explorer (elite-agent.bin)](https://github.com/andriodious/elite-agent/releases/download/acorn-b96-explorer/elite-agent.bin)** · [SHA-256 checksum](https://github.com/andriodious/elite-agent/releases/download/acorn-b96-explorer/elite-agent.bin.sha256) · [Release notes and source](https://github.com/andriodious/elite-agent/releases/tag/acorn-b96-explorer)

1. Install the five-machine firmware first. Set up the [web controls](#web-keyboards) and keep a copy of any previous plugin. Back up your commander disc before enabling automatic saves.
2. With the BBC Model B, Master or A3000 running, open **Plugin → Install plugin** in the web panel and select `elite-agent.bin`. On the A3000 wait for the desktop and close any menus first.
3. Let the installation finish and the Presto restart. Launch *Elite* if needed. On the A3000 choose **Classic**, **Explorer**, **Trader** or **Mercenary** in the Agent panel. Classic is the pilot used in the [flight tests](docs/a3000-dev/README.md#how-much-better-did-classic-get).

The plugin contains a pilot for each of the three Acorn computers. Installing it replaces all three pilots. The C64 and Spectrum ignore it. Normal firmware updates preserve the installed plugin, saves and Wi-Fi settings. If you're upgrading from an earlier version, install the new plugin separately.

**On the A3000**, PilotLog remembers the last 20 visits and your pilot settings. Back up your writable `ELITE.ADF` first. With the new plugin installed, the A3000 prepares the reader on a supported disc at startup. On the RISC OS desktop open the floppy disc, then `PilotLog` and double-click `!PilotLog`. [Reading your log](docs/acorn-a3000.md#reading-pilotlog)

**On the BBC Master and Model B**, the pilot checks that the right commander has loaded before trading or saving. If it can't confirm a load, it stops and offers **Retry**. On a fresh disc, save your first commander by hand.

<details>
<summary>What does the Agent panel show?</summary>

This earlier example uses a recorded flight and the older Adaptive controls. It shows where to find the ship's equipment, flight data and docking settings. The pilot choices have since changed.

![Elite Agent web panel with flight data, Adaptive pilot and docking controls](docs/images/a3000-agent.png)

</details>

<a name="starfighter-3000"></a>

### Star Fighter 3000

*Star Fighter 3000* is a 3D flight game. Its built-in demonstration flies the same route across a landscape of roads, buildings and bridges. That made it a useful [speed test for the emulator](docs/a3000-dev/README.md#enter-star-fighter-3000). To play, put your own compatible 800 KiB disc image on the card and select it with **BOOT → SETTINGS**.

| Takeoff | Flypast |
|:---:|:---:|
| ![Star Fighter 3000 takeoff on A3000](docs/images/a3000-takeoff.png) | ![Star Fighter 3000 flypast on A3000](docs/images/a3000-flypast.png) |

## Machines and features

Choose the machine first. The card browser lists the file types it understands. A disc or tape image is a copy of the original media. A snapshot resumes the computer in a saved state.

| Computer | Files it can load | Controls |
|---|---|---|
| BBC Model B | BBC disc images from the card or web panel | Analogue joystick, fire button or keyboard mappings |
| BBC Master 128 | BBC disc images from the card or web panel | Analogue joystick, fire button or keyboard mappings |
| Commodore 64 PAL | D64/D81 discs, T64/P00 programs and supported CRT cartridges | Joystick port 1 or 2, or keyboard mappings |
| ZX Spectrum 48K / 128K paging | SNA/Z80 snapshots and TAP/TZX tapes | Kempston joystick or keyboard mappings |
| Archimedes A3000 | RISC OS 3.11 ROM, writable 800 KiB E-format ADF floppies and an optional [writable hard disc](#a3000-sd-card) | Touch pointer, web mouse and keyboard, Bluetooth controls |

A **Bluetooth Low Energy mouse** or the web mouse controls work on all five machines. The BBCs see an AMX mouse, the C64 a 1351 on port 1 and the A3000 a three-button desktop mouse. On the Spectrum, movement and fire act as a Kempston joystick. Choose software that supports the corresponding device.

- **BBC games.** Save within the game before asking the Presto to write a built-in disc back to permanent memory. [Built-in disc saves](docs/flash-save.md) · [Saving to microSD](docs/master-sd-saving.md)
- **Commodore 64.** For the supplied *Elite*, answer **N** when asked to use its fastloader. [T64 archives](docs/c64-t64.md) are read-only. You can load P00 files and eject standard 8 or 16 KiB and EasyFlash cartridges. EasyFlash saving is unsupported. [Cartridge and P00 guide](docs/c64-cartridge-p00.md)
- **Spectrum.** Start in 48K with *Elite*, or load a [supported 128K snapshot](#spectrum-snapshots-and-turbo).

<details>
<summary>27 December development tests on the Spectrum and C64</summary>

These measurements come from muted development builds at 250 MHz. The v0.9.17 release includes Spectrum P7A/B and C64 P9.

**Spectrum.** We ran BASIC for 30 seconds at normal speed, then for 30 seconds in Turbo, the emulator's fast-forward mode. We tried two Spectrum builds, P6 and P7. At normal speed the two builds averaged 99.55% and 99.52% of real time. In Turbo the same test went from 220.16% to **232.23%**. P7 also loaded all six tape blocks of *Manic Miner* and ran Central Cavern at 99.47%.

**Commodore 64.** While loading *Monkey Island* from a D81 disc image, we counted missing sound samples. In each of two sessions we ran the same test three times, putting the experimental C64 build P9 between two runs of the older P7. In both sessions P9 missed fewer samples than either P7 run. The loading times were too close to call.

The next experiment moved some drive code in flash. On the same test, P10 missed **18.2% more samples** than the average of the two P9 runs either side of it. We kept P9 for further tests. The counters tell us how many samples went missing. A listening test is still due.

</details>

### BBC Micro and Master

The BBCs use different emulators, each with its own way of speeding up the display. In the [v0.9.15 development tests](docs/releases/v0.9.15.md), the Model B could send a whole row of pixels in packed form when the colour palette allowed it. The Master took a different shortcut. If four groups of eight pixels matched, it converted the pattern once and reused it.

| BBC Model B · *Lander* option 3 | BBC Master · *Solid Elite* |
|:---:|:---:|
| ![The purple craft above the landing pad on a Presto running Lander](docs/images/beeb-lander3.png) | ![Planet data on a Presto running Solid Elite on the Master](docs/images/master-inorle.png) |

The Model B was already running *Lander* at about 99% speed. The gain showed up in the workload of the second processor core. In the game's VideoNuLA colour mode (option 3), it fell from **29.23% to 18.48%**. In both colour modes the stationary scene matched the earlier build pixel for pixel.

![Model B core 1 load before and after BBC P4. Solid Elite fell from 14% to 13%, Lander option 3 from 29.23% to 18.48% and option 4 from 29.10% to 19.39%.](docs/images/beeb-core.svg)

On the **Master**, *Solid Elite* held **100%** throughout a minute of normal flight, with average core loads of 40.6% and 31.9%. We have no matching earlier Master flight for comparison.

*Presto development runs at 250 MHz with sound muted. The graph uses one settled 30-second sample window per game and build. Loading and Turbo are excluded.*

### VideoNuLA on the BBC Model B

VideoNuLA is a colour expansion for the BBC Micro. The emulator supports its extended palette. In *Lander*, choose option 4 to see the Archimedes colours on the Model B.

![Lander startup detecting VideoNuLA and offering 16-colour and Archimedes-colour modes](docs/images/lander-videonula-startup.png)

*Here's what option 4 looks like in flight.*

![Lander gameplay using the Archimedes-colour palette, option 4](docs/images/lander-videonula-archimedes.png)

*Images from a computer replay of the emulator. Both colour modes were also checked on a Presto. Other VideoNuLA hardware features are outside this implementation.*

### Spectrum snapshots and Turbo

Select **Model** beside ZX Spectrum on the touchscreen or use **Spectrum model** in the web panel. Confirming a restart clears RAM and ejects the tape. The preference defaults to 48K at power-up.

Load a supported **128K SNA or Z80 snapshot** and the Spectrum switches memory banks as the program requests them. Reset keeps the selected model. Reload the supplied *Elite* snapshot to return to 48K. The default OpenSE ROM supports 128K paging but lacks the original 128K menu.

| Screen bank 5 | Shadow screen bank 7 | Back in 48K · *Manic Miner* |
|:---:|:---:|:---:|
| ![Cyan 5 on the normal screen](docs/images/spectrum-bank5.png) | ![Yellow 7 on the shadow screen](docs/images/spectrum-bank7.png) | ![Central Cavern after loading all six TZX blocks](docs/images/spectrum-cavern.png) |

The test program alternates a cyan **5** and a yellow **7**. Each digit lives in a different bank, so you can see the screen switch. The ordinary tape test was rather more entertaining. *Manic Miner* loaded all six TZX blocks and ran at **99.47%** in Central Cavern over 18 seconds.

**Turbo** runs the emulator as fast as it can. It's handy for getting through a long tape load. These earlier trials compared two Spectrum builds, P3 and P4, as we added 128K memory paging.

![Spectrum P3 and P4 on Presto. Elite and BASIC remain close to 100%. Turbo drops from 203.10% to 185.23% in Elite and from 221.81% to 201.77% in BASIC.](docs/images/spectrum-speed.svg)

With P4, *Elite*, BASIC and the paging test all returned from Turbo without a timeout. The web status page responded within 0.53 seconds in each test. **Turbo itself was slower** than on P3. Normal play changed by less than a tenth of a percentage point.

*Presto development runs at 250 MHz with sound muted. Each bar averages about 30 seconds. The paging test checks bank switching. Individual captures can't show whether the panel flickers.*

### Spectrum ROMs on SD

OpenSE works without extra files. To use your own Spectrum ROMs, copy raw **16,384-byte** banks to these paths from the root of the SD card.

| Model | Files |
| --- | --- |
| 48K | `/roms/spectrum/48.rom` |
| 128K | `/roms/spectrum/128-0.rom` and `/roms/spectrum/128-1.rom` |

For a 32 KiB image in bank order, put the first half in `128-0.rom` and the second in `128-1.rom`. Each model is checked independently. A missing, incomplete or rejected pair falls back to OpenSE in this release. The two banks must differ.

**Insert the card before power-on.** After changing ROM files, finish any saves and press physical RESET with the card seated. Opening the tape browser does not rescan ROMs. Check **Active ROM** in the web panel or the touchscreen **Model** panel. Choose 128K and confirm the restart to see the original menu with a compatible pair. Restarting clears the current session.

TAP and TZX autoload temporarily use 48K OpenSE. Reloading the supplied *Elite* snapshot returns to the 48K SD ROM when available.

### Touchscreen and BOOT controls

**SD Titles** is the list of programs on your card. Tap a filename to load it. **PG-UP** and **PG-DOWN** move five titles at a time. From this list, **NEXT** opens Configuration and **NEXT** again opens System Status. Use **PREVIOUS** to go back or **EXIT** to resume.

- **Keyboard** lets you type one key at a time. **SHIFT** changes the next keypress. **KEYS** or **MORE KEYS** reveals additional keys where available. **RESET** restarts the emulated computer.
- **Configuration** lets you choose the computer, set the volume and adjust the lights. Sound, brightness and input settings are saved for each machine. For an external loudspeaker see the [Presto sound modification](docs/presto/sound-mod.md).
- **System Status** shows connections and opens **JOYSTICK SETUP** and **KEYBOARD SETUP**. You can navigate with keyboard arrows and Return, or the Nimbus gamepad and its A button.

The menus pause the game and mute sound temporarily. Closing a menu resumes normal speed. [Four 8-bit machines](docs/touchscreen.md) · [A3000 controls](docs/acorn-a3000.md)

### Touchscreen controls — BBC Master examples

These examples show an earlier four-machine menu. The current Configuration screen adds the A3000 on the second row. The A3000 status screen also offers **MOUSE**. The filenames and connection states are examples.

| Keyboard input | SD game selection |
|---|---|
| ![Master touchscreen keyboard with Shift and Settings](docs/images/master-touch-keyboard.png) | ![Master SD game selector with Boot and navigation buttons](docs/images/master-touch-sd-titles.png) |

| Machine, sound and LED settings | System status and Bluetooth setup |
|---|---|
| ![Touchscreen configuration with four machines and volume and brightness sliders](docs/images/master-touch-configuration.png) | ![Master system status with joystick and keyboard setup buttons](docs/images/master-touch-status.png) |

### Web keyboards

The Presto can serve a control panel to a browser on the same Wi-Fi network. Use it to send keypresses, install the Agent or inspect the machine while it runs. The touchscreen and card browser work offline. The network connection is optional for playing games by hand.

For initial Wi-Fi setup, select a BBC machine and connect the USB data cable. Follow the [network guide](docs/presto/wifi.md) to save the network name and password using the supplied Python tool. Then open [8bitretro.local](http://8bitretro.local/) or the numeric address on the startup screen. Refresh the page after an upgrade. Older guides used `beeb.local` or `retro8bit.local`.

**Acorn A3000** — open the web keyboard for RISC OS keys and use the Mouse controls to move the pointer.

![Acorn A3000 web keyboard](docs/images/a3000-web-keyboard.png)

**Commodore 64** — front-face graphics, function keys and joystick controls.

![Current C64 on-screen keyboard](c64-web-interface.png)

**ZX Spectrum 48K** — grey keys, rainbow case stripe and Kempston controls.

![Current Spectrum 48K on-screen keyboard](spectrum-web-keyboard.png)

## Controller setup

The supported gamepad is the original **SteelSeries Nimbus**. Other models, including Nimbus+, haven't been validated.

From the [on-screen keyboard](#install-and-use), choose **SETTINGS → NEXT → NEXT → JOYSTICK SETUP**, or use the web **Nimbus controller** pane, and pair the original Nimbus once. Under **Game controls**,
choose Default mappings or configure your own, then Apply controls. Each machine
saves its own configuration. Defaults use left stick/D-pad and A for fire, BBC
joystick 1 or C64 port 2. Games may need their own joystick option enabled.

The remembered controller reconnects automatically. One click on Reconnect
restores it after an explicit Disconnect. Forget removes pairing but keeps mappings.
Machine switches cleanly close Bluetooth before restarting. See the detailed
[Nimbus notes](docs/nimbus-test.md) for controls, storage and diagnostics.

## Bluetooth keyboard setup

Choose a keyboard that supports **Classic Bluetooth** using the standard keyboard profile (HID). Bluetooth Low Energy (BLE) alone won't work.

1. Disconnect the keyboard from other computers/tablets and put it in pairing mode (usually its Connect button).
2. From the [on-screen keyboard](#install-and-use), choose **SETTINGS → NEXT → NEXT → KEYBOARD SETUP**, or use the web **Bluetooth keyboard** pane. Scan for keyboards, choose the matching name or address, then **Connect**. **Stop scan** ends discovery early. If a pairing PIN is shown, follow the displayed instructions.
3. The pairing is remembered. The keyboard and Nimbus reconnect independently after a power cycle or machine switch. A sleeping keyboard may need a keypress to wake before reconnecting. **Reconnect** resumes after an explicit Disconnect. **Forget** removes the remembered pairing.
4. Under **Key mappings**, choose **Add mapping**, press a key on the Bluetooth keyboard, then choose its destination from the touchscreen key list or web emulator keyboard. Release the physical key after mapping. Choose a saved mapping and **Delete mapping** to restore that key's normal behaviour.

Each of the five computers remembers its own key mappings. Up to 32
overrides are supported per machine. Other keys keep their defaults.
Capture temporarily suppresses keyboard input and expires after 60 seconds.
Reset and joystick buttons are not mapping destinations.

A generic keyboard advertised as “Bluetooth Keyboard” was tested alongside an
original Nimbus. See [keyboard support and troubleshooting](docs/bluetooth-keyboard.md).

Settings are upgraded to integrity-checked v2 records. Older firmware may not read
these records, so rolling back can require re-pairing devices and restoring settings.

## Gameplay videos

Recorded on Pimoroni Presto, with sound.

### Elite — Commodore 64

https://github.com/user-attachments/assets/acca71d1-84e7-4a5f-bc91-ceeebc5a8c98

### Ghosts ’n Goblins — Commodore 64

https://github.com/user-attachments/assets/c2f20f99-e762-4cea-ad45-c583d763a71b

### Repton 3 — BBC Master

https://github.com/user-attachments/assets/648c8668-27c7-495a-b540-f22d90917808

### Solid Elite — BBC Master running Elite Agent

https://github.com/user-attachments/assets/800951e4-7087-40e6-84e7-5db02f64080f

## How the A3000 fits on Presto

The A3000's ARM2 processor and the two Arm cores on the Presto understand different instructions. The emulator remembers decoded instructions and translates frequently used sequences into code the Presto can run directly. If a program writes over its own instructions, the emulator discards the old translation.

One core runs the A3000 while the other helps with the display and sound. External memory holds the A3000's RAM, operating system and floppy image. The hard disc stays on microSD. The emulator reads it in chunks of up to 512 bytes and [logs changes before writing them](docs/a3000-dev/README.md#what-if-i-pull-the-plug).

In v0.9.17 the A3000 identifies itself as `R52a-HD2-RC2`. It requests 266 MHz and can fall back to 250 MHz. The four 8-bit machines use 250 MHz. Both speeds exceed the chip's standard 150 MHz, a practice known as overclocking.

[How the emulator works](docs/a3000-dev/README.md) · [Desktop tests](docs/a3000-r40-desktop.md) · [v0.9.17 tests and limitations](docs/releases/v0.9.17.md)

## Build on a Raspberry Pi or Linux computer

This section is for developers who want to compile the software. If you're using the [ready-made download](#download-and-try-it), you can skip it.

Start in the extracted release source folder, or clone this version first.

```sh
git clone --branch v0.9.17 https://github.com/andriodious/rp2350-8-bit-retro.git
cd rp2350-8-bit-retro
```

```sh
scripts/setup.sh --no-build --roms
. deps/env.sh
EXTRA_OS_CMAKE_ARGS="-DC64_1581_SERIAL_WAIT=ON -DC64_P7_FLASH_LAYOUT=ON" scripts/build-five-test.sh build-release
```

On Debian/Raspberry Pi OS, add `--apt` to the setup command if host packages need
installing. Setup downloads the pinned compiler/SDK, BBC assets and dependencies.
C64 configuration fetches the pinned FRANK fork and checksum-verified Elite image.
Spectrum uses the pinned [chips fork](https://github.com/andriodious/chips). Its Elite snapshot is downloaded and checksum-verified during configuration, and kept out of Git.
The source archive contains no downloaded commercial game images, commercial ROM set or Wi-Fi secrets. The licensed OpenSE ROM and synthetic tape test fixtures remain included.

The finished file is **`build-release/rp2350-8-bit-retro-presto.uf2`**. It contains the launcher and
all five machines. Sound, ambient LEDs, Classic Bluetooth keyboard and original Nimbus support are enabled.
Profiling, startup tracing and the C64 runtime diagnostic endpoint are disabled. A source rebuild can have a different image ID from the hardware-tested UF2. See [build instructions](docs/build-retro.md)
for options and an explanation of the legacy build entry points.

## Status and contributions

We retain the Git history, source notices and licences from [8bitkick's BBC Micro and Master project](https://github.com/8bitkick/rp2350-bbc-micro). The Model B uses Chris Evans' beebjit and the Master uses Kieran Connell's kc-beeb. The C64 uses FRANK C64 and Frodo, and the Spectrum uses chips. See the [credits](CREDITS.md), [contribution guide](CONTRIBUTING.md) and [original README](UPSTREAM-README.md).

The v0.9.17 download is the five-machine build tested on Presto hardware. Rebuilding from source produces a separate image. Compatibility varies by game and controller. The [release notes](docs/releases/v0.9.17.md) describe the tests, known limits and checksums.

<details>
<summary>Earlier releases and changes</summary>

[v0.9.15](docs/releases/v0.9.15.md) added writable A3000 hard discs, mouse support across the five machines and Spectrum 128K snapshot paging.

[v0.9.14](docs/releases/v0.9.14.md) added A3000 Bluetooth mouse support and PilotLog, with extra checks when loading a BBC commander.

[v0.9.13](docs/releases/v0.9.13.md) brought the Christmas A3000 update with faster floppy saves and recovery prompts.

Version **v0.9.12** added the Acorn Archimedes A3000 as the fifth machine. [First A3000 release](docs/releases/v0.9.12.md)

Version **v0.9.11** frees about 6 KiB of SRAM on each BBC machine and 1 KiB each on C64 and Spectrum before runtime allocations. It also verifies BBC save imports and reduces profiling overhead. The [release notes](docs/releases/v0.9.11.md) list the four image IDs and link to matching source and symbols. If you installed RC1, you already have this firmware.

Version **v0.9.10** adds **Save to flash now** for built-in BBC discs, improves Model B bank switching and DFS reads, fixes BBC muted audio glitches and improves C64 reset reliability. The [release notes](docs/releases/v0.9.10.md) include the four image IDs, matching source and debug symbols.

Version **v0.9.9** publishes the clean CI build that passed hardware testing on all four machines: touch input, sound, menu resume and save/load. The release includes the exact tested source and matching ELF/map symbols for the launcher and all four machines, with checksums. It retains the v0.9.8 touch and audio improvements and includes the CI repairs. See the [release notes and image IDs](https://github.com/andriodious/rp2350-8-bit-retro/releases/tag/v0.9.9).

Version **v0.9.8** improves touchscreen key taps across all four machines and removes Spectrum audio noise during silence. On the BBC Model B, taps now wait for the keyboard scan, fixing missed or carried-over taps in Elite. The combined firmware was tested on Presto. See the [release notes](https://github.com/andriodious/rp2350-8-bit-retro/releases/tag/v0.9.8).

Version **v0.9.7** adds **palette-only VideoNuLA support** to the BBC Model B, faster sideways-bank handling for Solid Elite, clean disc-cache reclamation, and SD SSD saving for the Model B. Lander's VideoNuLA and Archimedes-colour modes are hardware-tested at **99% speed**, with clean graphics and sound. See the [release notes and validation limits](docs/releases/v0.9.7.md).

Version **v0.9.6** saves Master SSD images selected from SD back to the card. Solid Elite commander saves have been verified across a power cycle. See [SD saving and verification](docs/releases/v0.9.6.md).

Version **v0.9.5** fixes Master touchscreen menus with Elite Agent installed and includes a separate [updated Solid Elite plugin](https://github.com/andriodious/rp2350-8-bit-retro/releases/download/v0.9.5/elite-agent.bin). See [installation and verification notes](docs/releases/v0.9.5.md). Firmware flashing preserves installed plugins; update the plugin separately through the web page.

Version **v0.9.4** automatically loads and runs C64 T64 titles selected from the touchscreen BOOT menu.

Version **v0.9.3** silences the C64 audio output between sounds, reduces BOOT-menu pops, and rounds the C64 speed indicator to the nearest percent.

Version **v0.9.2** gives Wi-Fi the full startup window before connecting Bluetooth: paired devices wait for DHCP or 30 seconds. Without saved Wi-Fi credentials, Bluetooth starts immediately. SD browsing now has PG-UP/PG-DOWN buttons for five-title pages, alongside individual touch and keyboard/Nimbus selection.

Version **v0.9.1** preserves fast flash reads after saving settings, fixing the persistent C64 D81 slowdown and distorted sound that could follow a menu volume change. It also improves C64 audio-clock accuracy to reduce underruns. The exact clean build passed the requested four-machine hardware checks; all v0.9.0 stability fixes are retained.

Version **v0.9.0** fixes network timer exhaustion that could restart C64, extends startup recovery and corrects display DMA restart ordering. Repeated physical resets from C64 Elite and Monkey Island passed; all four machines passed startup, display, menus, sound and web checks. Its release download remains the exact hardware-tested firmware, with a separate clean source build and host regression checks also completed.

Version **v0.8.0** makes Presto usable independently of the web interface. Touch opens a full machine keyboard; SETTINGS opens SD titles, machine/audio/LED configuration and system status, with dedicated joystick and keyboard setup screens. Wi-Fi failure no longer leaves the keyboard waiting indefinitely. All four machines passed hardware testing, including offline and restored Wi-Fi, both Bluetooth devices and web responsiveness.

Version **v0.7.0** adds Bluetooth keyboard SD selection and a BOOT machine selector. Use Up/Down and Return, or Nimbus Up/Down and A/Fire, to load a title or switch machines without the web page. The exact clean GitHub build was hardware-verified on all four machines, including BOOT cycling, keyboard/Nimbus reconnection, sound and web responsiveness.

Version **v0.6.0** adds Classic Bluetooth keyboards alongside Nimbus, saved per-machine keyboard mappings, matching connection/scan controls, keyboard status on the startup/status screens, and C64 web function-key highlighting. All four machines were hardware-tested with reconnection, saved mappings, sound and web responsiveness.

Version **v0.5.0** adds the ZX Spectrum 48K, verified at 50 fps with Elite, with
beeper audio, a grey-key web keyboard on a black rainbow-striped case, and
Kempston controls. Reset returns to BASIC; Restart Elite loads the built-in snapshot.
Elite, Manic Miner TZX and YU_SKOOL TAP have been tested on hardware. That first release was 48K only. [v0.9.15 adds 128K snapshot paging](#spectrum-snapshots-and-turbo).

Version v0.3.0 adds read-only C64 `.t64` loading from SD or web upload, with a program selector for multi-entry archives. See [T64 support and limitations](docs/c64-t64.md).

</details>

## Licences and assets

`LICENSE`, `COPYING`, component licence files and source headers are retained.
Different components carry their own terms. This project does not relicense them.
ROMs and Elite are separate copyrighted assets. Fetching or crediting them does
not change their ownership or grant new redistribution rights. Review the relevant
upstream notices before distributing firmware with embedded assets.
