# Acorn Archimedes A3000 on Presto

[Install v0.9.14](../README.md#install-and-use) · [Pair a mouse](#pairing-a-mouse) · [Read PilotLog](#reading-pilotlog) · [Resume a paused save](#if-the-card-is-missing)

## What goes on the card

The UF2 and full ELF files retain the existing BBC and C64 ROMs and built-in Elite content from the four-machine build. The A3000 loads its own files from the **root of the microSD card**. Neither A3000 file is bundled.

| Filename | When needed | Where to look |
|---|---|---|
| `RISCOS.ROM` | Required to boot the A3000. Use one merged 2 MiB RISC OS 3.11 image, CRC32 `54c0c963`. | [RISC OS Classic ROMs](https://www.riscos.com/shop/products/101/index.htm) lists 3.11 in its collection for emulators. Check the extracted image against the CRC before renaming it. |
| `ELITE.ADF` | Required for Archimedes Elite and its Agent. The desktop can boot without it. | On [Ian Bell’s Archimedes Elite page](http://www.elitehomepage.org/arc/index.htm) choose **Emulable Arc Elite** (`b5052420.zip`). Extract the 800 KiB `ELITE.ADF` from the ZIP. The SparkFS download is a different package. |

The original `ELITE.ADF` has SHA-256 `f547de606363ac47c2cd66cc48a4a848ad7811a10701840d9835305a3687e689`. Keep a backup and use a writable copy on the card. Saving changes its checksum. Leave an existing commander disc in place when upgrading. Use media you have permission to use.

## Boot from SD

1. Put your own 2 MiB RISC OS 3.11 image in the root of the card as `RISCOS.ROM`. The firmware checks CRC32 `54c0c963`. A missing, short or different ROM stops startup with an installation prompt.
2. Copy any 800 KiB E-format ADFs you want to run to the card. Use working copies. The emulator can write changes, including saved games, back to the selected image. Let writes finish before removing power or switching machines.
3. Choose **Acorn A3000** from Configuration or the web selector. The launcher remembers your choice. If you see the ROM prompt, check the card and filename before restarting.

The firmware checks the plugin first. A compatible splash appears for about one second. The information screen shows the build, network connection and separate joystick, keyboard and mouse states, followed by ROM and disc progress. **Searching** means a connection attempt is underway. With Wi-Fi available the Acorn can also set its clock from the network. Startup prefers `ELITE.ADF`, then tries other suitable ADFs. You can reach the desktop without a disc.

## Controls and Elite

Use touch for the RISC OS pointer or use the web keyboard and Mouse controls. Press **BOOT** for the panel keyboard, **SETTINGS** for SD Titles and **NEXT** for Configuration. Select another machine to restart into it.

## Pairing a mouse

The A3000 supports a Bluetooth Low Energy (BLE) mouse. The other four machines don't use it. A Bluetooth keyboard still needs Classic Bluetooth support.

1. Disconnect the mouse from any other computer and put it into pairing mode.
2. On the A3000 press **BOOT → SETTINGS → NEXT → NEXT → MOUSE**. Choose **SCAN**, select the mouse by name or address and choose **CONNECT**.
3. Move the pointer on the desktop. Press left for **Select**, right for **Adjust**, or both together for **Menu**. On the touchscreen use one, two or three fingers for **Select**, **Menu** or **Adjust** respectively.

If you have [web controls](../README.md#web-keyboards) set up, you can pair from **Bluetooth mouse → Scan for mice** instead. Choose the mouse and select **Connect**.

## Installing Elite Agent

Install [v0.9.14](../README.md#download-and-try-it) before uploading the optional [Elite Agent B70.1 Guard](https://github.com/andriodious/elite-agent/releases/tag/acorn-b70.1-guard) file, `elite-agent.bin`. Back up your writable `ELITE.ADF` first. Keep a copy of the previous plugin because installing a new one replaces it. On A3000, wait for the desktop, close open menus and use **Plugin → Install plugin** in the web interface. Allow the progress gauge and restart to complete. If Elite has not started automatically, open the floppy and launch **!Elite**. Choose Classic, Explorer, Trader or Mercenary in the Agent panel. The A3000 pilot identifies itself as `Classic B70.1-log pursuit` when Classic is selected.

The same file also contains the two BBC pilots. All three loaders must understand the splash-capable package. Older installers can erase a plugin before rejecting the replacement. The web interface can remove the shared plugin. The firmware UF2 never writes that slot.

## Reading PilotLog

PilotLog keeps the pilot's settings and its last 20 visits alongside the game save. The plugin includes the reader. You don't need to find a separate application or edit the disc yourself.

1. Start the A3000 with the plugin installed and a supported writable `ELITE.ADF` at the top of the microSD card. The firmware checks the reader before opening the disc for RISC OS. Let setup finish.
2. Let the pilot dock and save. Check that the panel reports **Committed** with a number and the save to the card has finished. The number identifies a log entry. Your combat points are shown separately.
3. On the RISC OS desktop, open the floppy drive at the bottom of the screen, open the `PilotLog` directory and double-click `!PilotLog`. The table lists the most recent visits first.

![PilotLog on the RISC OS desktop, showing Jameson at Lave after visiting Leesti](a3000-dev/assets/pilotlog-reader.png)

*An example from a test disc. The `Jameson` file at the top of the floppy is the game's commander. The file of the same name inside `PilotLog` is the accompanying log. Keep the whole ADF together when backing it up.* [How the two files stay together](a3000-dev/README.md#two-jamesons-on-one-floppy)

## If the card is missing

Leave the board powered while a save is pending. When prompted, reinsert the original card with the original disc and choose **OKAY**. A different card or disc can produce **DISC MISMATCH**. Wait for the operation to finish before removing the card or switching off.

| Prompt | What **CANCEL** does |
|---|---|
| **SETUP PAUSED** | Opens the desktop without mounting the disc. Setup will retry at the next boot. |
| **SAVE PAUSED** | Leaves the latest save in memory only. Press **BOOT** to retry before switching off or changing machines. |

<img src="a3000-dev/assets/disc-mismatch.png" alt="Save paused with Disc mismatch. OKAY retries with the original card and disc. Cancel leaves the save in memory." width="300">

## Diagnostics

The release uses the tested firmware image unchanged. Its labels `v0.9.14-rc1` and `R50a-local` are expected. The paused status screen can still show the older R05 label. If you use the web panel, open `/api/profile` on your Presto and check `version` and `mhz` for the running A3000 build and clock speed. The A3000 requests 266 MHz and falls back to 250 MHz if the clock cannot be generated. This fallback does not detect instability under load. Both speeds are overclocks. The other machines select 250 MHz independently at boot.

See [the desktop benchmarks](a3000-r40-desktop.md) and [the release checks](releases/v0.9.14.md).
