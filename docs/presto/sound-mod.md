# Presto Sound Mod

Add a PAM8302 amplifier and an 8 Ω speaker to the Pimoroni Presto. This build uses the existing GPIO43 audio PWM and leaves GPIO40 and GPIO41 available for Qwiic/STEMMA QT. The tested build was practically noise free.

![GPIO43 audio filter and PAM8302 wiring](sound-mod.svg)

![Completed Sound Mod showing the speaker, PAM8302 amplifier and stripboard filter inside the case](sound-mod-build.jpg)

## Parts

| Qty | Part | Notes |
| ---: | --- | --- |
| 1 | PAM8302 mono amplifier breakout | Use a module with AC-coupled A+ and A− inputs. [Amazon example](https://amzn.eu/d/0gU5nCGd) |
| 1 | 8 Ω speaker | [Amazon example](https://amzn.eu/d/01q08XSh) |
| 1 | Enclosure | [Amazon example](https://amzn.eu/d/0e4zJAmK) |
| 2 | 1 kΩ resistors | R1 and R2, ⅛ W or higher |
| 2 | 10 nF ceramic capacitors | C1 and C2, marked 103 when using the three-digit code |
| 1 | 100 µF electrolytic capacitor | Supply bypass, rated 10 V or higher |
| 1 | 100 nF ceramic capacitor | Supply bypass, rated 16 V or higher; often marked 104 |
| As needed | Stripboard, fine insulated wire and heat-shrink | For the filter, connections and strain relief |

## Assembly

1. Unplug USB and disconnect any battery. Locate Q1 beside the onboard piezo. In the rear-board orientation with the piezo to the left of Q1 and Q1's two leads above its single lead, **upper right is the gate (GPIO43)** and **upper left is the source (GND)** for the BSS138PW shown in the [Presto schematic](https://core-electronics.com.au/attachments/localcontent/pico_presto_schematic_10676bfb19e.pdf). Verify the pads on your board before soldering. With power off, the source should read near zero ohms to known board ground. The gate should have continuity to GPIO43 (RP2350B pin 54) on the documented board.
2. Build the two-stage filter on stripboard. Wire the GPIO43 tap through R1, then R2, then into amplifier **A+**. Connect C1 from the R1/R2 junction to the audio reference and C2 from A+ to the same reference.
3. Run a separate audio-reference lead from verified ground near Q1 (Q1 source or a nearby ground pad) to **A−** and the two filter capacitor returns. Route it alongside the GPIO43 wire. Remove any local jumper between A− and the amplifier's power GND. The two ground connections share the Presto ground plane but use separate wires back to the board.
4. Connect **VIN** to the verified supply at the glow LED pads (about **4.8 V** on the tested board with USB power), and **power GND** to the verified glow LED ground pad. Check voltage and polarity with a meter at the intended power source. Fit 100 µF and 100 nF in parallel across VIN and power GND close to the amplifier. Put the electrolytic's positive leg on VIN.
5. Wire the speaker directly across **OUT+ and OUT−**, with both speaker leads isolated from ground. Insulate the stripboard and secure the wires so they cannot pull on Q1 when opening the case.

## Firmware and first test

Use the normal Presto firmware with sound enabled. The mod uses the default GPIO43 output. For a custom build, follow the [firmware build guide](../build-retro.md) with `-DSOUND=ON` and leave the sound-pin override unset.

Start with the amplifier gain low. Power on, verify that the speaker is quiet at idle while the glow LEDs are active, then play a known sound and raise the gain to a comfortable level. If noise returns, check for a local A− to power GND link and verify that C1 and C2 return to the Q1-side audio reference. Double-check the stripboard track cuts if the audio is silent.
