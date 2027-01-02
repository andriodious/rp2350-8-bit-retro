# Two-player Elite · Pilot's manual

**Elite Link on Pimoroni Presto · [v0.9.18](../releases/v0.9.18.md)**

Two Prestos, two Nimbus controllers, one dogfight. Each of you flies the Archimedes version of *Elite* on your own screen. The other ship on the scanner is your opponent. There's no host computer to leave running.

[Get ready](#get-ready) · [Launch](#launch) · [Controls](#controls) · [First pass](#your-first-pass) · [Missiles](#missiles-and-ecm) · [Regroup](#pause-regroup-or-finish) · [Trouble](#if-you-get-stuck)

## Get ready

Do this **on both Prestos** before you start.

1. Back up the cards. [Install the same five-machine firmware](../../README.md#install-and-use) on each board. The released v0.9.18 still says **RC4**. That's the right one.
2. Put your own merged RISC OS 3.11 ROM (`RISCOS.ROM`, 2 MiB) and Archimedes *Elite* floppy (`ELITE.ADF`, 800 KiB) in the root of each FAT32 microSD card. [Check the images and filenames](../acorn-a3000.md#what-goes-on-the-card). You can leave the hard disc and Elite Agent out.
3. [Save the Wi-Fi settings](../presto/wifi.md) on each board. Use the same trusted local network and subnet. The two devices need to hear each other's broadcasts. A guest network that isolates clients won't work. Start just **one pair**. This version has no opponent list, manual address box or internet relay.
4. Select **Acorn A3000** on both. Pair one original SteelSeries Nimbus to each Presto. From the running A3000 use **BOOT → SETTINGS → NEXT → NEXT → JOYSTICK SETUP**. Put one controller at a time into pairing mode so you know which is which. Check both work before launching.
5. Save any ordinary game you want to keep and let card writes finish. Starting Link **restarts** the A3000. Your current flight ends. Link reads the disc into memory and keeps the duel and scores there. Neither pilot wins credits, combat rank or a new career save.

## Launch

![A3000 Configuration with Elite Link beside Acorn A3000, then the role screen with Commander A selected and Start as A available](commander-a.png)

*The two screens in order, rendered from the release menu code. On the second machine choose B.*

1. On each running A3000 press **BOOT** once, tap **SETTINGS → NEXT**, then tap **ELITE LINK** in Configuration.
2. Choose **COMMANDER A → START AS A** on one Presto and **COMMANDER B → START AS B** on the other. **CANCEL** backs out before the restart. The letters identify the pilots, regardless of their network addresses.
3. Let **BOOTING ELITE** finish. **WAITING FOR PEER** is normal while the other machine catches up. Wake both controllers. Centre the sticks and release all buttons.
4. At **PEER CONNECTED / PRESS FIRE TO JOIN**, each pilot presses and **releases** the **A button**. Either pilot can go first. Yes, Commander B presses A as well.
5. **READY** means your part is done. When both pilots have joined and released fire, the cockpits open automatically.

## Controls

| Nimbus | In the cockpit |
|---|---|
| Left stick sideways | Roll. Rotate the target above or below your sights. |
| Left stick up or down | Pitch. Bring the target towards the centre. |
| **A** | Fire the forward laser. Use short bursts. |
| **B** / **Y** | Accelerate / slow down. Pressing both cancels the speed command. |
| **R1** / **R2** | Upper right selects the front view. Lower right looks astern. Tap **R1** to come back. |
| **L1** | Upper left requests a missile lock and launch from the front view. Tap once and keep the ship in your sights. |
| **L2** | Lower left activates electronic countermeasures (ECM) against missiles. |
| **MENU** | Show the score and controls, or return to the cockpit. **BOOT** also switches views. |

**Opening the score screen leaves the ships flying.** Tap **PAUSE** if you'd like the other pilot to stop shooting. On the panel, tap **SOUND ON/OFF** to toggle audio or drag the bottom slider for volume.

## Your first pass

1. Both pilots press **Y** to slow down. Keep **R1** selected. Agree that A will fire first.
2. Find the green contact on the oval scanner. The nose points up. Read the **foot** of the stalk for left/right and ahead/behind. Its raised or lowered end shows height. Distant contacts sit on the rim. The small compass beside the scanner is a different instrument.
3. Roll until the ship is vertically in line with your sights, then pitch towards it. If it slips behind, check **R2**, return to **R1** and turn. Looking backwards doesn't turn the ship.
4. A fires a short burst with the ship centred. Check **MENU → HITS**. A beam alone proves very little. A scored hit takes four points from the facing shield, with any remainder coming out of energy. **LOST** counts ships lost, not shots missed.
5. Swap attackers. If you've ended up at opposite ends of the universe, use **REGROUP** below. For a simple match, agree to play until one of you has lost three ships. You'll need to keep count yourselves if you end Link.

On a lethal hit, the winner sees **RIGHT ON COMMANDER!** and the other pilot sees **SHIP DESTROYED** with a respawn countdown. Wait for flight to resume. The score carries on.

## Missiles and ECM

Try this with the ships lined up immediately after a regroup. Leave the lasers alone for a moment.

- **Attacker** — face forwards, centre the ship and tap **L1** once. Keep aiming while *Elite* tries to lock. Changing view cancels the launch sequence.
- **Defender** — on the red **INCOMING MISSILE** warning, tap **L2**. The cyan **ECM ACTIVE** countdown lasts two seconds. You can also use it just before an expected launch. It won't stop a laser.
- **Both** — check the score, regroup and reverse roles. A missile impact counts as one hit. The missile flies in the attacker's game, so the defender should watch for the banner.

## Pause, regroup or finish

| Situation | What to do |
|---|---|
| Need a break | Either pilot chooses **MENU → PAUSE**. Both tap **RESUME** to fly again. **READY** means you're waiting for the other pilot. |
| Lost sight of each other | Choose **MENU → REGROUP**. The other pilot taps **ACCEPT**. The requester can **CANCEL**. If the request expires, ask again. Centre both sticks through the three-second countdown. You reappear facing each other. |
| **LINK SEPARATED / SOLO FLIGHT** | You can still fly locally. Give the network time to recover. When **SOLO / MENU TO REGROUP** appears, open **MENU** on each board and both tap **REGROUP**. Wait through **REGROUP / SYNC**. |
| Still waiting to launch | Tap **BACK TO A3000**, lift your finger, then tap **TAP TO CONFIRM** within five seconds. This returns just that Presto. |
| Finished flying | Either pilot chooses **MENU → END LINK → CONFIRM END**. Both boards normally restart in A3000 mode. If you see **LOCAL STOP / PEER UNCONFIRMED**, end the other session locally too. |

Normal A3000 startup can launch *Elite* again if `ELITE.ADF` is present. Your usual save settings and any installed Agent apply again.

## If you get stuck

| Message or symptom | Check |
|---|---|
| No **ELITE LINK** button | Open Configuration from the A3000 itself. Check that both boards have v0.9.18 or the matching RC4. |
| **SAVE INCOMPLETE** | The restart was cancelled. Resolve the [pending save](../acorn-a3000.md#if-the-card-is-missing) before trying again. |
| **CHECK SD CARD** or an error during boot | Return to normal A3000. Check both files, sizes and the supported game version. A renamed archive won't work. |
| **CHECK WIFI**, **AUTH / RETRY** or two waiting screens | Verify saved Wi-Fi, one A and one B, and the same subnet. Local broadcast and peer traffic on UDP 49221 must be allowed. No port forwarding is needed. |
| **CONNECT NIMBUS** or **RELEASE FIRE** | Wake the correct pad and let go of **A**. If needed, go back to A3000 and check pairing. Wait for the join prompt before pressing again. |
| I can see the ship but can't hit it | Return to **R1**, close the range and centre the target. A brief network gap can leave a ship visible while hit scoring is suspended. If the other Presto has rebooted, end both sessions and start a fresh pair. |

[How I built and tested Elite Link](../a3000-dev/README.md#two-players-one-elite) · [A3000 setup](../acorn-a3000.md) · [Project home](../../README.md)
