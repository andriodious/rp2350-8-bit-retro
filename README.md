# RP2350 8-bit Retro

Turn a [Pimoroni Presto](https://shop.pimoroni.com/products/presto) into a BBC Micro Model B, BBC Master 128, Commodore 64, ZX Spectrum or Acorn Archimedes A3000. Pick a computer on the touchscreen and the Presto remembers it next time you switch on.

| [BBC Model B](#bbc-micro-model-b) | [BBC Master](#bbc-master-128) | [Commodore 64](#commodore-64) | [ZX Spectrum](#zx-spectrum) | [Acorn A3000](#acorn-archimedes-a3000) |
|:---:|:---:|:---:|:---:|:---:|
| ![Lander approaching the pad in VideoNuLA colour](docs/images/beeb-lander3.png) | ![Solid Elite showing the inhabitants of Inorle](docs/images/master-inorle.png) | ![Guybrush meets the lookout on Mêlée Island](docs/images/c64-monkey-island.png) | ![Miner Willy in Central Cavern](docs/images/spectrum-cavern.png) | ![RISC OS showing the Demos folder on drive 4](docs/a3000-dev/assets/hd4-demos.png) |
| *Lander* | *Solid Elite* | *Monkey Island* | *Manic Miner* | RISC OS |

One download installs all five emulators on the Presto’s RP2350 chip. It runs one computer at a time. The four 8-bit computers come with *Elite* ready to play. For the 32-bit A3000, bring your own copy of RISC OS on a microSD card. The gallery shows our Presto tests. Supply your own copies of the other games shown.

[Install](#install-and-use) · [Choose a machine](#machines-and-features) · [Set up controls](#controls) · [Watch the videos](#gameplay-videos) · [Read the developer blog](docs/a3000-dev/README.md)

## Download and try it

**[Download v0.9.17 firmware for Pimoroni Presto](https://github.com/andriodious/rp2350-8-bit-retro/releases/download/v0.9.17/rp2350-8-bit-retro-presto.uf2)** · [Release notes, checksums and source](https://github.com/andriodious/rp2350-8-bit-retro/releases/tag/v0.9.17)

**What's new in v0.9.17?**

- **ZX Spectrum** can now use your own [48K and 128K ROMs](#spectrum-roms-on-sd).
- **Commodore 64** missed fewer audio samples while loading *Monkey Island* from a D81 disc image. Loading times were too close to call.
- **Acorn A3000** now avoids a slowdown in *Star Fighter 3000* after playing *Elite*.
- **BBC Model B and Master** keep the emulators from v0.9.16. We checked both VideoNuLA colour modes in *Lander* on the Model B.

We tested sound on all five machines. [Release notes and hardware checks](docs/releases/v0.9.17.md)

**Already running v0.9.17 RC2?** You're up to date. The second release candidate passed testing and became the final release, so the RC2 label stayed on screen.

<details>
<summary>Which version numbers matter?</summary>

| Label you might see | What it means |
|---|---|
| `v0.9.17` | The firmware version for the whole Presto. Copy the `.uf2` file above to install it. |
| `R52a-HD2-RC2` | The A3000 build number. It updates with the other four machines. |
| `P7A`, `P7B` and `P9` | Test labels in the release notes. The first two cover Spectrum processor changes and ROM loading. The third covers the C64 disc drive. All three changes are included. |
| `B96 Explorer` | The separate [Elite Agent autopilot](#elite-and-the-optional-three-machine-agent). You only need this download if you want the computer to fly. |

</details>

## Install and use

You'll need a Presto, a USB **data** cable and a computer to copy the firmware across. After that, USB power alone is enough for a game on any of the four 8-bit machines.

**Before you upgrade**, check the microSD card for `WIFI.TXT`. A valid file replaces the saved Wi-Fi settings. [Wi-Fi setup](docs/presto/wifi.md)

<details>
<summary>Keep your saved games when upgrading</summary>

Save your game first. Wait for disc writes to finish and back up writable discs. For a BBC disc that came with the firmware, use **Disc → Save to flash now** in the web panel if changes are pending. On older versions, switching machines from the web panel and waiting for startup lets the firmware finish saving.

</details>

1. Connect the Presto to your computer with the USB data cable. Hold the physical **BOOT** button, tap **RESET**, then release **BOOT**. A drive called `RP2350` appears on the computer.
2. Copy `rp2350-8-bit-retro-presto.uf2` onto that drive. Once copying finishes, disconnect and reconnect power.
3. On a fresh installation the **BBC Master** starts. Tap the screen to bring up its keyboard. Tap a key to send it to the Master. The keyboard disappears and your game resumes.
4. To switch machines, use the last column below. The Presto restarts with your choice.

| Currently running | Open the keyboard | Browse the microSD card | Change computer |
|---|---|---|---|
| BBC Model B, Master, C64 or Spectrum | Tap the screen | Press **BOOT** | **BOOT → NEXT** → choose a computer |
| A3000 desktop or game | Press **BOOT** | **BOOT → SETTINGS** | **BOOT → SETTINGS → NEXT** → choose a computer |

**BOOT** on its own opens a menu while the emulator is running. Holding **BOOT** during a reset is how you install firmware. The distinction is quite handy halfway through a game.

<a name="startup-banner"></a>

<details>
<summary>What the startup banner means</summary>

The four 8-bit machines show the software version and controller status for about three seconds at power-on. If you've set up Wi-Fi, the Presto waits up to 30 seconds for a network address and shows it for at least two seconds once connected. Bluetooth then starts. Without saved Wi-Fi settings it starts straight away. Switching machines skips the [8-bit startup banner](docs/boot-banner.md). The A3000 has its own screen showing ROM and disc loading.

</details>

## Machines and features

Choose the computer first, then open the card browser. It shows the files that machine understands. A disc or tape image holds a copy of the original media. A snapshot restores a running program to the point where it was saved. Use working copies of writable discs and let writes finish before you switch off.

<a name="bbc-micro-and-master"></a>
<a name="videonula-on-the-bbc-model-b"></a>

### BBC Micro Model B

Load a copy of *Lander* and try **option 3** for 16 colours, then **option 4** for the Archimedes palette. Both run on the Model B thanks to VideoNuLA, a colour expansion whose extended palette the emulator supports. Landing remains entirely your problem.

Use BBC disc images from the card or web panel. For a game that saves back to disc, choose a supported single-sided DFS `.ssd` image from the card. A disc uploaded directly to memory lasts only for that session.

[Compare the colour options](docs/images/lander-videonula-startup.png) · [Option 4 in flight](docs/images/lander-videonula-archimedes.png) · [Saving to microSD](docs/master-sd-saving.md)

### BBC Master 128

The Master starts first on a fresh installation. Try the built-in *Elite* with the touchscreen keyboard, or load a BBC disc from the card. For *Repton 3*, you might prefer a [gamepad](#controller-setup). Both BBCs support analogue joystick controls and keyboard mappings.

To keep your commander on the built-in disc, save in the game first. If the web panel shows changes pending, choose **Disc → Save to flash now** and wait for confirmation before resetting. This works on the Model B too.

[How BBC disc saves work](docs/flash-save.md) · [Watch Repton 3](#repton-3--bbc-master) · [Watch Solid Elite](#solid-elite--bbc-master-running-elite-agent)

### Commodore 64

On the PAL C64, answer **N** when the supplied *Elite* asks whether to use its fastloader. For joystick games, start with port 2 and try port 1 if the game ignores you.

Load D64 or D81 discs, P00 programs, or standard 8 or 16 KiB and EasyFlash cartridges. EasyFlash saves are unsupported. Choose a read-only T64 archive with **BOOT** to run its first runnable program, or pick an entry in the web panel under **T64 programs**.

[T64 archives](docs/c64-t64.md) · [Cartridges and P00 files](docs/c64-cartridge-p00.md) · [Watch Ghosts ’n Goblins](#ghosts-n-goblins--commodore-64)

<a name="spectrum-snapshots-and-turbo"></a>

### ZX Spectrum

Start with *Elite* in 48K or load a supported 48K or 128K SNA or Z80 snapshot. For the authentic wait, choose a TAP or TZX tape. The web panel’s **Turbo** button shortens the wait. Turn it off before Miner Willy has to jump.

To choose 48K or 128K yourself, tap **Model** beside ZX Spectrum or use **Spectrum model** on the web. Confirming the restart clears memory and ejects the tape. Powering on starts in 48K. Choose Kempston in games that support a joystick.

[Tape and snapshot formats](docs/spectrum-media.md) · [Try a test tape](test-assets/media/tape-test.tzx) · [Use your own Spectrum ROMs](#spectrum-roms-on-sd)

<a name="v0915--acorn-archimedes-a3000-on-presto"></a>
<a name="acorn-archimedes-a3000-on-presto"></a>
<a name="starfighter-3000"></a>
<a name="star-fighter-3000"></a>

### Acorn Archimedes A3000

With [RISC OS 3.11 on the card](#a3000-sd-card), open **Apps** and double-click `!Draw`. The exclamation mark really is part of the name. One, two and three fingers on the screen give you the Acorn mouse buttons **Select**, **Menu** and **Adjust**.

Use **BOOT → SETTINGS** to choose an 800 KiB E-format ADF floppy image such as *Star Fighter 3000*. You can also keep a writable hard disc on drive 4 alongside the floppy on drive 0.

[A3000 setup](docs/acorn-a3000.md#what-goes-on-the-card) · [Try a hard disc](docs/acorn-a3000.md#using-a-hard-disc-image) · [How we tested Star Fighter](docs/a3000-dev/README.md#enter-star-fighter-3000)

## ROMs and discs

A ROM image is a copy of a computer's built-in software. The Spectrum includes OpenSE, so its extra files are optional. The A3000 needs a RISC OS ROM to start. Use files you have permission to use.

### Spectrum ROMs on SD

OpenSE supports 128K memory paging but lacks the original 128K menu. To use your own Spectrum ROMs, copy raw **16,384-byte** banks to these paths from the root of the SD card.

| Model | Files |
| --- | --- |
| 48K | `/roms/spectrum/48.rom` |
| 128K | `/roms/spectrum/128-0.rom` and `/roms/spectrum/128-1.rom` |

For a 32 KiB image in bank order, put the first half in `128-0.rom` and the second in `128-1.rom`. Each model is checked independently. A missing, incomplete or rejected pair falls back to OpenSE in this release. The two banks must differ.

**Insert the card before power-on.** After changing ROM files, finish any saves and press physical RESET with the card seated. Opening the tape browser does not rescan ROMs. Check **Active ROM** in the web panel or the touchscreen **Model** panel. Choose 128K and confirm the restart to see the original menu with a compatible pair. Restarting clears the current session.

TAP and TZX autoload temporarily use 48K OpenSE. Reloading the supplied *Elite* snapshot returns to the 48K SD ROM when available.

### A3000 SD card

Put your files at the top level of the microSD card, outside any folders. **Only the ROM is required for the desktop.** The CRC32 checksum helps you check that you have the right version.

| Filename | When needed | Where to look |
|---|---|---|
| `RISCOS.ROM` | Required to boot the A3000. Use one merged 2 MiB RISC OS 3.11 image, CRC32 `54c0c963`. | [RISC OS Classic ROMs](https://www.riscos.com/shop/products/101/index.htm) lists 3.11 in its collection for emulators. Check the extracted image against the CRC before renaming it. |
| `ELITE.ADF` | Required for Archimedes Elite and its Agent. The desktop can boot without it. | On [Ian Bell’s Archimedes Elite page](http://www.elitehomepage.org/arc/index.htm) choose **Emulable Arc Elite** (`b5052420.zip`). Extract the 800 KiB `ELITE.ADF` from the ZIP. The SparkFS download is a different package. |
| `HD4.IMG` | Optional writable hard disc on drive 4. | Use an existing raw FileCore image with 512-byte sectors, up to 512 MiB. [Setup and recovery](docs/acorn-a3000.md#using-a-hard-disc-image) |

For the desktop, leave `ELITE.ADF` off the card or rename it. A recognised `ELITE.ADF` starts automatically, even with a hard disc attached. If needed, open the floppy and run `!Elite`. Keep your existing disc when upgrading so you keep your commander. [Check a fresh disc image](docs/acorn-a3000.md#what-goes-on-the-card)

**Stuck at the ROM prompt?** When you see `BOOT FOR BBC MASTER`, press **BOOT** to return to the Master. Check the card, filename and ROM version before you try again. [Full A3000 setup and troubleshooting](docs/acorn-a3000.md)

## Controls

### Touchscreen and BOOT controls

**SD Titles** is the list of programs on your card. Tap a filename to load it. **PG-UP** and **PG-DOWN** move five titles at a time. From this list, **NEXT** opens Configuration and **NEXT** again opens System Status. Use **PREVIOUS** to go back or **EXIT** to resume.

- **Keyboard** lets you type one key at a time. **SHIFT** changes the next keypress. **KEYS** or **MORE KEYS** reveals additional keys where available. **RESET** restarts the emulated computer.
- **Configuration** lets you choose the computer, set the volume and adjust the lights. Sound, brightness and input settings are saved for each machine. For an external loudspeaker see the [Presto sound modification](docs/presto/sound-mod.md).
- **System Status** shows connections and opens **JOYSTICK SETUP** and **KEYBOARD SETUP**. You can navigate with keyboard arrows and Return, or the Nimbus gamepad and its A button.

The menus pause the game and mute sound temporarily. Closing a menu resumes normal speed. [Four 8-bit machines](docs/touchscreen.md) · [A3000 controls](docs/acorn-a3000.md)

<a name="touchscreen-controls--bbc-master-examples"></a>

<details>
<summary>See the touchscreen keyboard and card browser on the BBC Master</summary>

| Keyboard input | SD game selection |
|---|---|
| ![Master touchscreen keyboard with Shift and Settings](docs/images/master-touch-keyboard.png) | ![Master SD game selector with Boot and navigation buttons](docs/images/master-touch-sd-titles.png) |

</details>

### Web keyboards

To control the Presto from a browser, select a BBC machine, connect a USB data cable and follow the [Wi-Fi guide](docs/presto/wifi.md). On the same network, open [8bitretro.local](http://8bitretro.local/) or the address on the startup screen. Refresh the page after an upgrade. The touchscreen and card browser work offline.

[C64 web keyboard](c64-web-interface.png) · [Spectrum web keyboard](spectrum-web-keyboard.png) · [A3000 web keyboard](docs/images/a3000-web-keyboard.png)

### Controller setup

<img src="presto-nimbus-elite.jpeg" alt="Presto running Elite with an original SteelSeries Nimbus gamepad" width="360">

Use an original **SteelSeries Nimbus**. Other models, including Nimbus+, haven't been validated. From the on-screen keyboard, choose **SETTINGS → NEXT → NEXT → JOYSTICK SETUP**, or open **Nimbus controller** on the web. Pair the gamepad, then set **Game controls** for each machine. The left stick or D-pad moves and **A** fires. Enable joystick control in the game too. [Nimbus guide](docs/nimbus-test.md)

### Bluetooth keyboard setup

Choose a **Classic Bluetooth** keyboard with the standard HID keyboard profile. A keyboard that supports only Bluetooth Low Energy won't work. Put it in pairing mode, then choose **SETTINGS → NEXT → NEXT → KEYBOARD SETUP** from the on-screen keyboard or **Bluetooth keyboard** on the web. Scan, select the keyboard, choose **Connect** and follow any PIN prompt.

The keyboard and Nimbus reconnect independently. Each machine remembers up to 32 custom key mappings. Rolling back to older firmware can require pairing again. [Key mappings and troubleshooting](docs/bluetooth-keyboard.md)

### Mouse

A **Bluetooth Low Energy mouse** or the web mouse controls work on all five machines. The BBCs see an AMX mouse, the C64 a 1351 on port 1 and the A3000 a three-button desktop mouse. On the Spectrum, movement and fire act as a Kempston joystick. Choose software that supports the corresponding device.

## Elite and the optional three-machine Agent

In *Elite* you start as Commander Jameson with a Cobra Mk III, 100 credits and a pressing need to learn how to dock. [8bitkick's original Elite Agent](https://github.com/8bitkick/elite-agent) flies the BBC Master version. [Our pilot](https://github.com/andriodious/elite-agent) also trades, fights, docks and saves on the Model B and A3000. On the C64 and Spectrum you fly by hand.

**For firmware v0.9.17**, the optional pilot is **B96 Explorer**. On the A3000, if Explorer selects a neighbouring star on the chart, it tries once more. If the destination still looks wrong, the ship stays docked.

**[Download Elite Agent B96 Explorer (elite-agent.bin)](https://github.com/andriodious/elite-agent/releases/download/acorn-b96-explorer/elite-agent.bin)** · [SHA-256 checksum](https://github.com/andriodious/elite-agent/releases/download/acorn-b96-explorer/elite-agent.bin.sha256) · [Release notes and source](https://github.com/andriodious/elite-agent/releases/tag/acorn-b96-explorer)

<details>
<summary>Install the pilot and keep your commander</summary>

1. Install the five-machine firmware first. Set up the [web controls](#web-keyboards) and keep a copy of any previous plugin. Back up your commander disc before enabling automatic saves.
2. With the BBC Model B, Master or A3000 running, open **Plugin → Install plugin** in the web panel and select `elite-agent.bin`. On the A3000 wait for the desktop and close any menus first.
3. Let the installation finish and the Presto restart. Launch *Elite* if needed. On the A3000 choose **Classic**, **Explorer**, **Trader** or **Mercenary** in the Agent panel. Classic is the pilot used in the [flight tests](docs/a3000-dev/README.md#how-much-better-did-classic-get).

One plugin updates all three pilots. Normal firmware updates preserve the installed plugin, saves and Wi-Fi settings. Install pilot updates separately.

**On the BBC Master and Model B**, the pilot checks that the right commander has loaded before trading or saving. If it can't confirm a load, it stops and offers **Retry**. On a fresh disc, save your first commander by hand.

**On the A3000**, PilotLog remembers the last 20 visits and your pilot settings. Back up your writable `ELITE.ADF` first. With the new plugin installed, the A3000 prepares the reader on a supported disc at startup. On the RISC OS desktop open the floppy disc, then `PilotLog` and double-click `!PilotLog`. [Reading your log](docs/acorn-a3000.md#reading-pilotlog)

</details>

**[Did Jameson ever make Elite?](docs/a3000-dev/README.md#did-he-ever-make-elite)** An earlier version of the Classic pilot reached 9,800 combat points on the approach to Relaes. The last saved game was six points short. There was still the small matter of getting through the rotating letterbox.

## Gameplay videos

These clips were recorded on a Presto with sound. Open a recording to watch it here.

<a name="elite--commodore-64"></a>

<details>
<summary>Elite — Commodore 64</summary>

https://github.com/user-attachments/assets/acca71d1-84e7-4a5f-bc91-ceeebc5a8c98

</details>

<a name="ghosts-n-goblins--commodore-64"></a>

<details>
<summary>Ghosts ’n Goblins — Commodore 64</summary>

https://github.com/user-attachments/assets/c2f20f99-e762-4cea-ad45-c583d763a71b

</details>

<a name="repton-3--bbc-master"></a>

<details>
<summary>Repton 3 — BBC Master</summary>

https://github.com/user-attachments/assets/648c8668-27c7-495a-b540-f22d90917808

</details>

<a name="solid-elite--bbc-master-running-elite-agent"></a>

<details>
<summary>Solid Elite — BBC Master running Elite Agent</summary>

https://github.com/user-attachments/assets/800951e4-7087-40e6-84e7-5db02f64080f

</details>

## Behind the scenes

[8bitkick and the contributors to **BBC Micro on the RP2350**](https://github.com/8bitkick/rp2350-bbc-micro) brought the BBC Model B and BBC Master 128 to the Presto, with a web page for switching between them. Andy Nightingale built the [touchscreen selector](#touchscreen-and-boot-controls) and added support for the Commodore 64 and ZX Spectrum 48K. The Acorn A3000 came later. [Full credits](CREDITS.md)

<a name="how-the-a3000-fits-on-presto"></a>

The RP2350 normally runs at 150 MHz. This project overclocks it to 250 MHz for the four 8-bit machines. The A3000 requests 266 MHz and can fall back to 250 MHz.

[Model B emulation](docs/beebjit.md) · [Inside the Master](docs/master/README.md) · [C64 performance](docs/c64-optimised-release.md) · [Spectrum tape timing](docs/spectrum-media.md) · [A3000 developer blog](docs/a3000-dev/README.md)

## Build on a Raspberry Pi or Linux computer

This section is for developers who want to compile the software. If you're using the [ready-made download](#download-and-try-it), you can skip it.

Start in the extracted release source folder, or clone this version first.

```sh
git clone --branch v0.9.17 https://github.com/andriodious/rp2350-8-bit-retro.git
cd rp2350-8-bit-retro
```

<a name="roms"></a>

The setup script fetches the [BBC ROMs](UPSTREAM-README.md#roms). Keep the build options below as written. `C64_P7_FLASH_LAYOUT` selects where C64 code sits in flash memory, even in later versions.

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

[v0.9.17 changes and hardware tests](docs/releases/v0.9.17.md) · [v0.9.16 mouse and Spectrum updates](docs/releases/v0.9.16.md) · [v0.9.15 writable hard discs](docs/releases/v0.9.15.md) · [All releases](https://github.com/andriodious/rp2350-8-bit-retro/releases)

## Licences and assets

`LICENSE`, `COPYING`, component licence files and source headers are retained.
Different components carry their own terms. This project does not relicense them.
ROMs and Elite are separate copyrighted assets. Fetching or crediting them does
not change their ownership or grant new redistribution rights. Review the relevant
upstream notices before distributing firmware with embedded assets.
