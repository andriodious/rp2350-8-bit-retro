# Acorn Archimedes A3000 on Presto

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

The firmware checks the plugin first. A compatible splash appears for about one second. The information screen shows the build, Wi-Fi and Bluetooth, followed by ROM and disc progress. Startup prefers `ELITE.ADF`, then tries other suitable ADFs. You can reach the desktop without a disc.

## Controls and Elite

Use touch for the RISC OS pointer or use the web keyboard and Mouse controls. Press **BOOT** for the panel keyboard, **SETTINGS** for SD Titles and **NEXT** for Configuration. Select another machine to restart into it.

Install the five-machine firmware before uploading the optional `elite-agent.bin`. Keep a copy of the previous plugin because installing a new one replaces it. On A3000, wait for the desktop, close open menus and use **Plugin → Install plugin** in the web interface. Allow the progress gauge and restart to complete. If Elite has not started automatically, open the floppy and launch **!Elite**. B68.5 offers Classic, Explorer, Trader and Mercenary in the Agent panel. Back up the disc before enabling automatic saves.

The same file also contains the two BBC pilots. All three loaders must understand the splash-capable package. Older installers can erase a plugin before rejecting the replacement. The web interface can remove the shared plugin. The firmware UF2 never writes that slot.

## Diagnostics

Check `version` and `mhz` in `/api/profile`. The paused status screen has an older R05 label. The boot screen and profile identify R47c-FS2. The A3000 requests 266 MHz and falls back to 250 MHz if the clock cannot be generated. This fallback does not detect instability under load. Both speeds are overclocks. The other machines select 250 MHz independently at boot.

See [the desktop benchmarks](a3000-r40-desktop.md) and [the release checks](releases/v0.9.13.md).
