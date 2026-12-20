# RP2350 8-bit Retro

A multi-machine emulator platform for **Pimoroni Presto**, bringing the BBC Model B,
BBC Master 128, Commodore 64, ZX Spectrum 48K and **Acorn Archimedes A3000** together on one RP2350 board.

This project continues [8bitkick/rp2350-bbc-micro](https://github.com/8bitkick/rp2350-bbc-micro)
as a broader emulator platform. The original project remains focused on its BBC
experiment. Original Git history, source notices and licence files are retained.

**[Developer blog · How I got an Acorn A3000 running on a Pimoroni Presto](docs/a3000-dev/README.md)**

Why did playing *Elite* first cost *Star Fighter 3000* 48 seconds, even after I'd quit? From the first RISC OS prompt to a Classic pilot who learnt to brake *before* hitting the ship in front.

## v0.9.13 · Acorn Archimedes A3000 on Presto

![RISC OS 3.11 desktop on the A3000 with Apps open](docs/images/a3000-desktop.png)

Boot RISC OS 3.11, open Apps and fly Elite or Starfighter 3000 on the same Presto as your four 8-bit machines. Bring your own `RISCOS.ROM` and ADF discs. [Set up the A3000](docs/acorn-a3000.md) · [See the web keyboard](#web-keyboards)

## Download and try it

R47c-FS2 keeps the LCD steady during settings saves, speeds up repeat ADF saves and improves audio timing in Star Fighter 3000. If you already have the combined RC3-FS2 firmware, you can keep it.

**[Download v0.9.13 firmware for Pimoroni Presto](https://github.com/andriodious/rp2350-8-bit-retro/releases/download/v0.9.13/rp2350-8-bit-retro-presto.uf2)** — no compilation required.

See the **[v0.9.13 release and first-time setup instructions](https://github.com/andriodious/rp2350-8-bit-retro/releases/tag/v0.9.13)** for flashing, Wi-Fi setup, source downloads and checksums. After flashing and power cycling, press BOOT to browse SD titles on the original machines. On A3000, press BOOT then SETTINGS. The web interface at **http://8bitretro.local/** remains optional. Existing Wi-Fi settings are retained.

### A3000 SD card

The UF2 and full ELF files retain the existing BBC and C64 ROMs and built-in Elite content from the four-machine build. The A3000 loads its own files from the **root of the microSD card**. Neither A3000 file is bundled.

| Filename | When needed | Where to look |
|---|---|---|
| `RISCOS.ROM` | Required to boot the A3000. Use one merged 2 MiB RISC OS 3.11 image, CRC32 `54c0c963`. | [RISC OS Classic ROMs](https://www.riscos.com/shop/products/101/index.htm) lists 3.11 in its collection for emulators. Check the extracted image against the CRC before renaming it. |
| `ELITE.ADF` | Required for Archimedes Elite and its Agent. The desktop can boot without it. | On [Ian Bell’s Archimedes Elite page](http://www.elitehomepage.org/arc/index.htm) choose **Emulable Arc Elite** (`b5052420.zip`). Extract the 800 KiB `ELITE.ADF` from the ZIP. The SparkFS download is a different package. |

The original `ELITE.ADF` has SHA-256 `f547de606363ac47c2cd66cc48a4a848ad7811a10701840d9835305a3687e689`. Keep a backup and use a writable copy on the card. Saving changes its checksum. Leave an existing commander disc in place when upgrading. Use media you have permission to use.

## Machines and features

| Machine | Emulator foundation | Media support | Controller support |
|---|---|---|---|
| BBC Model B | beebjit, including the upstream RP2350 JIT work | BBC disk loading through SD/web | Analogue joystick/fire or keyboard mappings |
| BBC Master 128 | Kieran Connell's kc-beeb integration | BBC disk loading through SD/web | Analogue joystick/fire or keyboard mappings |
| Commodore 64 PAL | FRANK C64 / Frodo | D64/D81, T64/P00 programs and supported CRT cartridges through SD/web | Joystick port 1/2 or keyboard mappings |
| ZX Spectrum 48K | Pinned [chips fork](https://github.com/andriodious/chips) | SNA/Z80 snapshots and TAP/TZX tapes through SD/web | Kempston joystick/fire or keyboard mappings |
| Acorn Archimedes A3000 | ARM2 with cached Thumb-2 translation | RISC OS 3.11 from SD and writable 800 KiB E-format ADFs | Touch pointer, web mouse and keyboard, Classic Bluetooth input |

- Operate all five machines directly from the touchscreen: enter keys, load SD titles, switch machines, adjust sound and LEDs, and configure Bluetooth devices. No browser, keyboard or joystick is required for menu selection.
- Keyboard and Nimbus menu controls still work; the web interface remains available for uploads, remote controls and diagnostics.
- Classic Bluetooth keyboard support on all five machines, with scanning, remembered pairing, automatic reconnection and up to 32 custom key mappings per machine.
- Sound output, volume controls and ambient LEDs on supported builds. See the [Presto Sound Mod](docs/presto/sound-mod.md) for an external speaker.
- Original SteelSeries Nimbus support: pairing, saved per-machine mappings,
  dead zone/inversion controls and reconnection across machine switches.
- C64 video conversion and key chip data run in SRAM, with a guarded startup path for physical resets. The original four machines run at 250 MHz. The A3000 requests 266 MHz.

### Elite and the optional three-machine Agent

| Elite on the Archimedes | Ship equipment |
|:---:|:---:|
| ![Archimedes Elite title screen](docs/images/a3000-elite.png) | ![Elite equipment and ship display](docs/images/a3000-equipment.png) |

**[Download Elite Agent B68.5 (elite-agent.bin)](https://github.com/andriodious/elite-agent/releases/download/acorn-b68.5/elite-agent.bin)** · [Release notes and checksum](https://github.com/andriodious/elite-agent/releases/tag/acorn-b68.5) · [Previous Leesti release](https://github.com/andriodious/elite-agent/releases/tag/acorn-leesti-f2fd154)

B68.5 retains the Leesti equipment fix. On the A3000 it checks the destination and fuel before launch and returns Game Over to normal speed. Choose Classic, Explorer, Trader or Mercenary in the web panel.

Install v0.9.13 first for the updated A3000 controls. Save your game, then open **Plugin → Install plugin** in the Presto web interface on any Acorn machine and select `elite-agent.bin`. This replaces the plugin in the shared slot for BBC Master, Model B and A3000. The Agent stays inactive on C64 and Spectrum. Firmware updates preserve the installed plugin and user data.

The Agent can trade, upgrade equipment, save commanders and manage turbo. The A3000 panel also lets you select a pilot and control docking music. This view shows Adaptive controls with replay data. The B68.5 hardware tests used Classic.

![Elite Agent web panel with flight data, Adaptive pilot and docking controls](docs/images/a3000-agent.png)

### Starfighter 3000

| Takeoff | Flypast |
|:---:|:---:|
| ![Starfighter 3000 takeoff on A3000](docs/images/a3000-takeoff.png) | ![Starfighter 3000 flypast on A3000](docs/images/a3000-flypast.png) |

### How the A3000 fits on Presto

- **Processor.** The emulator caches decoded ARM2 instructions and translates frequently used sequences to Thumb-2. Writes invalidate cached code. Short batches return control in time to service emulated devices.
- **Desktop.** Fast paths for moving pixels and searching memory reduce the cost of scrolling and dragging. The renderer follows the display buffer when it wraps. In a [paired desktop replay](docs/a3000-r40-desktop.md), median host CPU time fell 53% for window dragging and 14% for opening Keystrip. Those measurements were made on a Mac.
- **Games.** Specialised drawing routines accelerate indexed textures, clipped spans and movement in Starfighter 3000. When the pilot is idle it avoids reading game memory on ordinary desktop and game frames.
- **Memory and audio.** External PSRAM holds guest memory and media. The two cores share the work of emulation, display and DMA audio. The A3000 sets its clock when it starts, so switching back restores the original machines’ 250 MHz clock.

See the [v0.9.13 release notes](docs/releases/v0.9.13.md) for firmware identifiers, checksums and test coverage.

Version **v0.9.11** frees about 6 KiB of SRAM on each BBC machine and 1 KiB each on C64 and Spectrum before runtime allocations. It also verifies BBC save imports and reduces profiling overhead. The [release notes](docs/releases/v0.9.11.md) list the four image IDs and link to matching source and symbols. If you installed RC1, you already have this firmware.

Version **v0.9.10** adds **Save to flash now** for built-in BBC discs, improves Model B bank switching and DFS reads, fixes BBC muted audio glitches and improves C64 reset reliability. The [release notes](docs/releases/v0.9.10.md) include the four image IDs, matching source and debug symbols.

On BBC Master and Model B, save in the game first. In the web panel, choose **Disc → Save to flash now** when changes are pending. Wait for confirmation before powering off. See [built-in flash saves](docs/flash-save.md) and [SD saving](docs/master-sd-saving.md).

Version **v0.9.9** publishes the clean CI build that passed hardware testing on all four machines: touch input, sound, menu resume and save/load. The release includes the exact tested source and matching ELF/map symbols for the launcher and all four machines, with checksums. It retains the v0.9.8 touch and audio improvements and includes the CI repairs. See the [release notes and image IDs](https://github.com/andriodious/rp2350-8-bit-retro/releases/tag/v0.9.9).

Version **v0.9.8** improves touchscreen key taps across all four machines and removes Spectrum audio noise during silence. On the BBC Model B, taps now wait for the keyboard scan, fixing missed or carried-over taps in Elite. The combined firmware was tested on Presto. See the [release notes](https://github.com/andriodious/rp2350-8-bit-retro/releases/tag/v0.9.8).

Version **v0.9.7** adds **palette-only VideoNuLA support** to the BBC Model B, faster sideways-bank handling for Solid Elite, clean disc-cache reclamation, and SD SSD saving for the Model B. Lander's VideoNuLA and Archimedes-colour modes are hardware-tested at **99% speed**, with clean graphics and sound. See the [release notes and validation limits](docs/releases/v0.9.7.md).

### VideoNuLA on the BBC Model B

Lander detects VideoNuLA and offers its enhanced colour modes:

![Lander startup detecting VideoNuLA and offering 16-colour and Archimedes-colour modes](docs/images/lander-videonula-startup.png)

Option 4 — Archimedes colours:

![Lander gameplay using the Archimedes-colour palette, option 4](docs/images/lander-videonula-archimedes.png)

These are captures from the local emulator tests using the accepted source. Both colour modes were also checked on Presto hardware. This is palette support, not full emulation of every VideoNuLA display feature.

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
Elite, Manic Miner TZX and YU_SKOOL TAP have been tested on hardware. This is a
48K machine; 128K snapshots and every possible TZX encoding are not supported.

### Touchscreen and BOOT controls

On the A3000, touch controls the RISC OS pointer. Press **BOOT** for the keyboard, then **SETTINGS** for SD Titles. The first two shortcuts below apply to the four 8-bit machines.

- **Tap the running emulator** to open its keyboard. Tap a key to resume and send that keypress. **SHIFT OFF/ON** changes the legends and the next keypress; **KEYS / MORE KEYS** opens additional keys where available. **RESET** resets the emulator; **SETTINGS** opens SD Titles.
- **Press physical BOOT** to open SD Titles directly. Use **PG-UP / PG-DOWN** to move a page at a time. Tap a filename to load it, or select it with keyboard/Nimbus controls and activate **BOOT**. The **KEYBOARD** button returns to key entry.
- **NEXT** opens Configuration: choose a machine, toggle sound or LEDs, and adjust volume or brightness. LED changes apply immediately. The selected machine is remembered for the next power-on; selecting the current machine resumes it.
- **NEXT** again opens System Status, including **JOYSTICK SETUP** and **KEYBOARD SETUP**. Pair, reconnect or forget devices, configure game controls and add/delete keyboard mappings on the Presto itself. Diagnostics remain web-only.
- **PREVIOUS / NEXT / EXIT** navigate the settings screens. Repeated physical BOOT presses cycle **SD Titles → Configuration → System Status → emulator**.

Keyboard arrows/Return and Nimbus directions/A or mapped Fire remain available.
Emulation pauses and audio is temporarily muted in menus; the web interface stays
responsive. Closing a menu resumes at normal speed without carrying menu keys into
the game. Sound, volume, LEDs, brightness and input mappings are saved per machine.
See the [touchscreen guide](docs/touchscreen.md).

Version v0.3.0 adds read-only C64 `.t64` loading from SD or web upload, with a program selector for multi-entry archives. See [T64 support and limitations](docs/c64-t64.md).

Current source also supports P00 programs and standard 8/16 KiB and EasyFlash CRT cartridges, with SD/web loading and cartridge eject. Tested on Presto with Commando P00 and Monkey Island EasyFlash. EasyFlash saves are not supported. See [cartridge and P00 support](docs/c64-cartridge-p00.md).

Pimoroni Presto is the first supported board. Nimbus validation is for the
**original Nimbus**, not Nimbus+ or arbitrary Bluetooth gamepads. Compatibility
with every game or disk fastloader is not guaranteed; for the supplied C64 Elite
image, choose **N** when asked to use its fastloader.

<img src="presto-nimbus-elite.jpeg" alt="Pimoroni Presto running Elite with an original SteelSeries Nimbus controller" width="480">

### Web keyboards

**Acorn A3000** — open the web keyboard for RISC OS keys and use the Mouse controls to move the pointer.

![Acorn A3000 web keyboard](docs/images/a3000-web-keyboard.png)

**Commodore 64** — front-face graphics, function keys and joystick controls.

![Current C64 on-screen keyboard](c64-web-interface.png)

**ZX Spectrum 48K** — grey keys, rainbow case stripe and Kempston controls.

![Current Spectrum 48K on-screen keyboard](spectrum-web-keyboard.png)

### Touchscreen controls — BBC Master examples

These earlier examples show the original four choices. Configuration now includes the A3000 on the second row.

Captures from the firmware's screen renderer, with example SD filenames and
connection states. These are the same layouts shown on the Presto; the status
example demonstrates Bluetooth connected while Wi-Fi is unavailable.

| Keyboard input | SD game selection |
|---|---|
| ![Master touchscreen keyboard with Shift and Settings](docs/images/master-touch-keyboard.png) | ![Master SD game selector with Boot and navigation buttons](docs/images/master-touch-sd-titles.png) |

| Machine, sound and LED settings | System status and Bluetooth setup |
|---|---|
| ![Touchscreen configuration with four machines and volume and brightness sliders](docs/images/master-touch-configuration.png) | ![Master system status with joystick and keyboard setup buttons](docs/images/master-touch-status.png) |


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

## Build on a Raspberry Pi or Linux computer

Start in the extracted release source folder or clone this repository:

```sh
git clone --branch v0.9.13 https://github.com/andriodious/rp2350-8-bit-retro.git
cd rp2350-8-bit-retro
```

```sh
scripts/setup.sh --no-build --roms
. deps/env.sh
scripts/build-five-test.sh build-release
```

On Debian/Raspberry Pi OS, add `--apt` to the setup command if host packages need
installing. Setup downloads the pinned compiler/SDK, BBC assets and dependencies;
C64 configuration fetches the pinned FRANK fork and checksum-verified Elite image.
Spectrum uses the pinned chips fork; its Elite snapshot is downloaded and checksum-verified during configuration, rather than stored in Git.
The source archive contains no downloaded commercial game images, commercial ROM set or Wi-Fi secrets. The licensed OpenSE ROM and synthetic tape test fixtures remain included.

Result: **`build-release/rp2350-8-bit-retro-presto.uf2`** containing the launcher and
all five machines. Sound, ambient LEDs, Classic Bluetooth keyboard and original Nimbus support are enabled;
profiling, startup tracing and the C64 runtime diagnostic endpoint are disabled. A source rebuild can have a different image ID from the hardware-tested UF2. See [build instructions](docs/build-retro.md)
for options and an explanation of the legacy build entry points.

## Install and use

Before upgrading, save in the game and let the disc finish writing. On older firmware, switch machines from the web panel and wait for startup to finish so the firmware can commit pending built-in disc changes.

1. Hold the Presto's BOOT button, tap RESET and release BOOT to expose its USB drive.
2. Copy `rp2350-8-bit-retro-presto.uf2` to that drive.
3. Power cycle. On A3000, use BOOT then SETTINGS. On the other machines, tap the display for key entry, or press BOOT to load a title from SD and open settings.
4. Wi-Fi is optional for local operation. For web access, follow [the Presto network guide](docs/presto/wifi.md), then open `http://8bitretro.local/` or the startup IP address. Existing credentials are retained. Bluetooth needs no saved Wi-Fi credentials. When a network is configured, Bluetooth waits for DHCP or the full 30-second timeout before starting. Local touch and SD menus need no Wi-Fi configuration.

After flashing this version, use `8bitretro.local` instead of the previous
`beeb.local` or interim `retro8bit.local` address. Saved Wi-Fi credentials are retained.
The tested flash layout and machine identifiers remain compatible. Normal combined
builds do not include save-disk overwrite payloads. Saved Nimbus pairing and
profiles from test 3 onwards are retained. Refresh the browser after updating.

## Controller setup

On the Presto, open **SETTINGS → NEXT → NEXT → JOYSTICK SETUP**, or use the web **Nimbus controller** pane, and pair the original Nimbus once. Under **Game controls**,
choose Default mappings or configure your own, then Apply controls. Each machine
saves its own configuration. Defaults use left stick/D-pad and A for fire, BBC
joystick 1 or C64 port 2. Games may need their own joystick option enabled.

Reconnect is automatic for the remembered controller; one click on Reconnect
resumes it after an explicit Disconnect. Forget removes pairing but keeps mappings.
Machine switches cleanly close Bluetooth before restarting. See the detailed
[Nimbus notes](docs/nimbus-test.md) for controls, storage and diagnostics.

## Bluetooth keyboard setup

1. Disconnect the keyboard from other computers/tablets and put it in pairing mode (usually its Connect button).
2. On the Presto, open **SETTINGS → NEXT → NEXT → KEYBOARD SETUP**, or use the web **Bluetooth keyboard** pane. Scan for keyboards, choose the matching name or address, then **Connect**. **Stop scan** ends discovery early. If a pairing PIN is shown, follow the displayed instructions.
3. The pairing is remembered. The keyboard and Nimbus reconnect independently after a power cycle or machine switch. A sleeping keyboard may need a keypress to wake before reconnecting. **Reconnect** resumes after an explicit Disconnect; **Forget** removes the remembered pairing.
4. Under **Key mappings**, choose **Add mapping**, press a key on the Bluetooth keyboard, then choose its destination from the touchscreen key list or web emulator keyboard. Release the physical key after mapping. Choose a saved mapping and **Delete mapping** to restore that key's normal behaviour.

Mappings are saved separately for Master, BBC Model B, C64 and Spectrum. Up to 32
overrides are supported per machine; unmapped keys retain their default mapping.
Capture temporarily suppresses keyboard input and expires after 60 seconds;
Reset and joystick buttons are not mapping destinations.

This release supports **Classic Bluetooth HID keyboards**, not BLE-only keyboards.
A generic keyboard advertised as “Bluetooth Keyboard” was tested alongside an
original Nimbus. See [keyboard support and troubleshooting](docs/bluetooth-keyboard.md).

Settings are upgraded to integrity-checked v2 records. Older firmware may not read
these records, so rolling back can require re-pairing devices and restoring settings.

## Status and contributions

The v0.9.13 download is the exact five-machine firmware tested on Presto hardware. See the [release notes](https://github.com/andriodious/rp2350-8-bit-retro/releases/tag/v0.9.13) for validation, image IDs, matching source and symbols, installation and the firmware checksum.

Future rebuilds are not automatically hardware verified. v0.9.1 and previous checkpoints remain unchanged. Compatibility with every game or Bluetooth device is not implied.

See [release notes](https://github.com/andriodious/rp2350-8-bit-retro/releases/tag/v0.9.13), [credits](CREDITS.md), and
[contribution guidance](CONTRIBUTING.md). The inherited [upstream README](UPSTREAM-README.md)
and technical documents remain available as historical and engineering references.

## Licences and assets

`LICENSE`, `COPYING`, component licence files and source headers are retained.
Different components carry their own terms; this project does not relicense them.
ROMs and Elite are separate copyrighted assets. Fetching or crediting them does
not change their ownership or grant new redistribution rights. Review the relevant
upstream notices before distributing firmware with embedded assets.

### Startup banner

A power-on screen shows the build, DHCP address, joystick and keyboard status. With Wi-Fi
configured it waits for an address, then holds it for two more seconds (30-second
network timeout); otherwise it shows for three seconds.
Machine switching skips the banner. See [startup banner details](docs/boot-banner.md).
