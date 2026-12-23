# Debug 17 • BLE mouse pairing checkpoint

This five-machine development snapshot is based on v0.9.15 (8fbb4f4).
The reference tag is `reference/debug17-m240`. The published release stays unchanged.

## Pairing behaviour

After explicit selection of an unbonded mouse, controller error 0x3E during
connection or security setup allows two retries for that peer, after 500 ms
and 1500 ms. Disconnect and Forget cancel the wait. Security rejection and
established-device reconnection keep their existing handling. The debug
counter `ble.pair_retries` counts retries within the current selection.

## Hardware evidence

On one Presto running A3000 at 266 MHz with sound muted, a Logitech M240
reconnected after a power cycle. Forget and re-pair then reproduced 0x3E.
The first automatic retry succeeded without restarting. Selection to ready
took 2.669 seconds. The mouse delivered 375 new reports with none invalid
or dropped. This test covers the A3000 pairing path. It does not establish
a success rate across devices or validate every machine on hardware.

The local suite passed 24 checks. The combined image's 19,554 blocks matched
the launcher and five payloads. The launcher matched Debug 16. Local checks
include `bash tests/bluetooth/trace-local.sh` and
`bash tests/bluetooth/mouse_ble.sh` with PICO_SDK_PATH set.

## Private build reference

The tested UF2 SHA-256 was
`c3e5ff55fa980627485b6c66835e98c8e9191d7aef9b9ce3c454286612888070`.
This identifies the private test image. Rebuilds with a different lab token
or source identity may differ. Keep credentials, firmware, symbols, media
and raw hardware logs local.

The build used Pico SDK a1438dff1d38bd9c65dbd693f0e5db4b9ae91779,
PRESTO_USB_LAB enabled with an external PRESTO_LAB_TOKEN_FILE, C64_1581_SERIAL_WAIT
and C64_P7_FLASH_LAYOUT enabled, and A3000_TEST_266 and A3000_HANG_TRAP enabled.
See [USB lab instructions](../USB-LAB.md).
