# Acorn Archimedes A3000 on Presto

[Install v0.9.18](../README.md#install-and-use) · [Two-player Elite manual](elite-link/README.md) · [Use a hard disc](#using-a-hard-disc-image) · [Pair a mouse](#pairing-a-mouse) · [Read PilotLog](#reading-pilotlog) · [Resume a paused save](#if-the-card-is-missing)

## What goes on the card

The UF2 and full ELF files retain the existing BBC and C64 ROMs and built-in Elite content from the four-machine build. The A3000 loads its own files from the **root of the microSD card**. Supply your own ROM and media.

| Filename | When needed | Where to look |
|---|---|---|
| `RISCOS.ROM` | Required to boot the A3000. Use one merged 2 MiB RISC OS 3.11 image, CRC32 `54c0c963`. | [RISC OS Classic ROMs](https://www.riscos.com/shop/products/101/index.htm) lists 3.11 in its collection for emulators. Check the extracted image against the CRC before renaming it. |
| `ELITE.ADF` | Required for Archimedes Elite and its Agent. The desktop can boot without it. | On [Ian Bell’s Archimedes Elite page](http://www.elitehomepage.org/arc/index.htm) choose **Emulable Arc Elite** (`b5052420.zip`). Extract the 800 KiB `ELITE.ADF` from the ZIP. The SparkFS download is a different package. |
| `HD4.IMG` | Optional writable hard disc on drive 4. | Use your own [compatible FileCore image](#using-a-hard-disc-image). |

The original `ELITE.ADF` has SHA-256 `f547de606363ac47c2cd66cc48a4a848ad7811a10701840d9835305a3687e689`. Keep a backup and use a writable copy on the card. Saving changes its checksum. Leave an existing commander disc in place when upgrading. Use media you have permission to use.

## Boot from SD

1. Put your own 2 MiB RISC OS 3.11 image in the root of the card as `RISCOS.ROM`. The firmware checks CRC32 `54c0c963`. A missing, short or different ROM stops startup with an installation prompt.
2. Copy any 800 KiB E-format ADFs you want to run to the card. Use working copies. The emulator can write changes, including saved games, back to the selected image. Let writes finish before removing power or switching machines.
3. Choose **Acorn A3000** from Configuration or the web selector. The launcher remembers your choice. If you see the ROM prompt, check the card and filename before restarting.

The firmware checks the plugin first. A compatible splash appears for about one second. The information screen shows the build, network connection and separate joystick, keyboard and mouse states, followed by ROM and disc progress. **Searching** means a connection attempt is underway. With Wi-Fi available the Acorn can also set its clock from the network. Startup prefers `ELITE.ADF`, then tries other suitable ADFs. You can reach the desktop without a disc.

## Using a hard disc image

Use **a working copy** of an existing raw Acorn FileCore hard disc image. The emulator expects 512-byte sectors, a valid FileCore boot block and an image no larger than **512 MiB**. It reads the geometry and disc size from the image. Renaming a blank file, an ADF or a PC hard disc image won't format it for RISC OS.

1. Back up the original on your computer. Put the working copy in the root of the microSD card as `HD4.IMG` alongside `RISCOS.ROM`. Leave free space on the card for the recovery log.
2. For a desktop start, leave `ELITE.ADF` off the card or give **the floppy** another name. With a recognised `ELITE.ADF` present, the A3000 starts *Elite* even with the hard disc mounted. The pilot is optional.
3. Start the A3000. Open the hard disc icon to the left of floppy drive **0**. Our test image calls it **HardDisk4**. Your disc name and directories may differ.
4. Open the Filer menu in the hard disc window and choose **New directory**. Give it a fresh name. Open **Apps → !Edit**, type a few words and press **F3**. Name the file and drag its icon from the Save as dialogue into your new directory.
5. Close and reopen the file. Once writes have finished, restart the A3000, reopen the directory and read the file again. Delete only your test file and directory when finished.

| Create a directory on the hard disc | Find !Edit in Apps |
|:---:|:---:|
| ![New directory in the HardDisk4 Filer menu](a3000-dev/assets/hd4-new.png) | ![Apps window above HardDisk4 with Edit in the second row](a3000-dev/assets/hd4-apps.png) |

**No drive, or a protected disc?** With the A3000 running, open `/api/profile` on the Presto's web server. Under `hd4`, `mounted` tells you whether the drive is present and `writable` whether writes are enabled. Check the filename, format, free space and write permissions. The firmware also needs to identify the card before enabling writes. A failed write can disable further writes until restart. The counters include `reads`, `writes`, `errors` and `recovered`.

**Found `hd4.img.presto-log` on the card?** Keep it with the original image on the same card. Don't delete the log or edit the image. At startup the firmware checks a pending log and can finish a valid interrupted write. If it cannot safely replay the log, it leaves drive 4 unmounted. Preserve the card and use a separate known-good backup for further tests. The log covers one disc request at a time. Keep backups even when the counters are clear.

[See the file before and after reboot](a3000-dev/README.md#a-hard-disc-for-six-characters) · [Read the bench notes](a3000-dev/measurements.md#drive-4-and-the-ripples)

## Controls and Elite

Use touch for the RISC OS pointer or use the web keyboard and Mouse controls. Press **BOOT** for the panel keyboard, **SETTINGS** for SD Titles and **NEXT** for Configuration. Select another machine to restart into it.

## Pairing a mouse

The A3000 supports a Bluetooth Low Energy (BLE) mouse. The other four machines also [support mouse input](../README.md#machines-and-features). A Bluetooth keyboard still needs Classic Bluetooth support.

1. Disconnect the mouse from any other computer and put it into pairing mode.
2. On the A3000 press **BOOT → SETTINGS → NEXT → NEXT → MOUSE**. Choose **SCAN**, select the mouse by name or address and choose **CONNECT**.
3. Move the pointer on the desktop. Press left for **Select**, right for **Adjust**, or both together for **Menu**. On the touchscreen use one, two or three fingers for **Select**, **Menu** or **Adjust** respectively.

If you have [web controls](../README.md#web-keyboards) set up, you can pair from **Bluetooth mouse → Scan for mice** instead. Choose the mouse and select **Connect**.

## Installing Elite Agent

Install [v0.9.15](../README.md#download-and-try-it) before uploading the optional [Elite Agent B71b Guard](https://github.com/andriodious/rp2350-8-bit-retro/releases/download/v0.9.15/elite-agent.bin) file, `elite-agent.bin`. Back up your writable `ELITE.ADF` first. Keep a copy of the previous plugin because installing a new one replaces it. On A3000, wait for the desktop, close open menus and use **Plugin → Install plugin** in the web interface. Allow the progress gauge and restart to complete. If Elite has not started automatically, open the floppy and launch **!Elite**. Choose Classic, Explorer, Trader or Mercenary in the Agent panel.

The same file also contains the two BBC pilots. All three loaders must understand the splash-capable package. Older installers can erase a plugin before rejecting the replacement. The web interface can remove the shared plugin. The firmware UF2 never writes that slot.

## Reading PilotLog

PilotLog keeps the pilot's settings and its last 20 visits alongside the game save. The plugin includes the reader. You don't need to find a separate application or edit the disc yourself.

1. Start the A3000 with the plugin installed and a supported writable `ELITE.ADF` at the top of the microSD card. The firmware checks the reader before opening the disc for RISC OS. Let setup finish.
2. Let the pilot dock and save. Check that the panel reports **Committed** with a number and the save to the card has finished. The number identifies a log entry. Your combat points are shown separately.
3. On the RISC OS desktop, open the floppy drive at the bottom of the screen, open the `PilotLog` directory and double-click `!PilotLog`. The table lists the most recent visits first.

![PilotLog on the RISC OS desktop, showing Jameson at Lave after visiting Leesti](a3000-dev/assets/pilotlog-reader.png)

*An example from a test disc. The `Jameson` file at the top of the floppy is the game's commander. The file of the same name inside `PilotLog` is the accompanying log. Keep the whole ADF together when backing it up.* [How the two files stay together](a3000-dev/README.md#two-jamesons-on-one-floppy)

## If the card is missing

These prompts cover floppy images. For drive 4, see [hard disc recovery](#using-a-hard-disc-image).

Leave the board powered while a save is pending. When prompted, reinsert the original card with the original disc and choose **OKAY**. A different card or disc can produce **DISC MISMATCH**. Wait for the operation to finish before removing the card or switching off.

| Prompt | What **CANCEL** does |
|---|---|
| **SETUP PAUSED** | Opens the desktop without mounting the disc. Setup will retry at the next boot. |
| **SAVE PAUSED** | Leaves the latest save in memory only. Press **BOOT** to retry before switching off or changing machines. |

<img src="a3000-dev/assets/disc-mismatch.png" alt="Save paused with Disc mismatch. OKAY retries with the original card and disc. Cancel leaves the save in memory." width="300">

## Diagnostics

The v0.9.15 release uses the RC2 firmware. The A3000 reports `R52a-HD2`.

If you use the web panel, open `/api/profile` on your Presto and check `version` and `mhz` for the running A3000 build and clock speed. The A3000 requests 266 MHz and falls back to 250 MHz if the clock cannot be generated. This fallback does not detect instability under load. Both speeds are overclocks. The other machines select 250 MHz independently at boot.

See [the desktop benchmarks](a3000-r40-desktop.md) and [the release checks](releases/v0.9.15.md).
