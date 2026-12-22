# Presto regression firmware

Build with the five-machine preset in fresh, separate output directories. Both modes use optimised machine code. Release is the default. It has no lab commands or endpoint. Existing USB commands, periodic A3000 diagnostics and normal web features remain.

For Debug, add the following options to the SDK arguments before invoking the five-machine script. Pass the same options to the standalone A3000 CMake project. A token file is optional. Omit the file argument for USB-only Debug. Never publish the private file, generated headers, Debug images or symbols. Use a trusted, isolated LAN. Ordinary HTTP sends the token in clear text. The token protects only the lab route. Do not expose the Presto to the internet.

```sh
(umask 077 && python3 -c 'import secrets;print(secrets.token_hex(16))' > "$HOME/.presto-test-key")
export SDK_CMAKE_ARGS="$SDK_CMAKE_ARGS -DPRESTO_USB_LAB=ON -DPRESTO_LAB_TOKEN_FILE=$HOME/.presto-test-key"
sh scripts/build-five-test.sh build-lab
```

The Python driver requires pyserial for USB. It never scans for other devices. Use the verified serial port for the active machine. If a reboot changes the port, reconnect explicitly or use Wi-Fi. Each quoted action runs in sequence.

```sh
python3 tools/presto_lab.py --port "$PORT" 'expect a3000' stats 'shot desktop.png'
python3 tools/presto_lab.py --host "$IP" --token "$HOME/.presto-test-key" 'expect a3000' 'mouse 10 0 0' 'wait 200' stats
```

USB commands are ASCII `!lab OP` followed by newline. The HTTP equivalent is POST /api/lab with the 32-character token, one space and OP in the body. Keep one request in flight. Stats return JSON, prefixed by LAB and a space on USB. USB input replies are LAB OK or LAB ERR. HTTP input returns JSON and a non-200 status for rejection. The desktop must be live for A3000 USB requests.

| OP | Meaning |
|---|---|
| stats | Existing speed and core counters or A3000 render, disc and input counters. Microsecond totals wrap at 32 bits. |
| shot | 480 × 480 little-endian RGB565. USB sends a SHOT 480 480 header line. Use 'shot file.png' in the driver. |
| key K D | SDL scancode 4–255 with 1 down or 0 up. Mapping depends on the machine. |
| joy X Y F | Signed axes −32767 to 32767, positive right and down, fire 0 or 1. Configured port. A3000 uses pointer and Select. |
| mouse X Y B | Relative motion −4095 to 4095. Button bits 1 left, 2 right, 4 middle. |
| release | Clear test inputs. A 1.5 s inactivity timeout also releases input at the next controller tick. |
| reset | Software reboot of the current machine. |
| machine NAME | Select master, beeb, c64, spectrum or a3000. Changes the stored launcher choice. Same machine is a no-op. |

Use 'wait 100' between press and release actions so the guest can sample them. The driver releases outstanding input at script end. Test input and screenshots may alter timing. Benchmark separately, using stats only. Network screenshots stream live rows and can show multiple animation frames. USB capture can pause guest execution. Do not use a screenshot to assess smoothness or audio. Only reboot from an idle, saved state. Firmware storage guards cannot detect unsaved work inside an application. A software reboot is separate from a physical RESET test.

Run `sh tests/lab/run.sh` from the source root for host regression tests.

### Small captures

Use `preview name.png` in a lab script, `!lab preview` over USB or the
authenticated `preview` operation over HTTP. This samples every fourth
row and column (120 × 120, 28,800 bytes). Keep captures outside performance
measurement windows. Use `shot` for full-resolution comparison.

### Wi-Fi setup from SD (also available without the lab)

On a trusted card, put a plain text file named WIFI.TXT in the root.
Replace both example values before use.

    SSID=My network
    PASSWORD=example-only

Boot any of the five machines with the card inserted. This replaces any
saved network. Use 1–32 bytes for SSID, 8–63 printable ASCII characters
for a passphrase or 64 hexadecimal digits for a key. An explicitly empty
PASSWORD= selects an open network. Use LF or CRLF, without quotes. Spaces
in the values are significant. Do not add extra lines.

The file is removed after flash readback, before network association.
A typo can therefore require a new file. If the file remains, check the
format, card write protection and USB boot log. Identical credentials do
not rewrite flash. Keep power applied and leave the card in during setup.
Treat the card as sensitive. FAT deletion does not securely erase data.
