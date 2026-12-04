# BBC SD SSD persistence

Master (v0.9.6 onward) and Model B (v0.9.7 onward) images selected from the SD card (touchscreen or web SD selector) now save
emulated DFS writes back to the same SSD. Direct RAM uploads remain session-only.
This implementation supports single-sided DFS SSDs with 400 or 800 catalogue sectors,
up to 71 filename bytes. C64, Spectrum and DSD support are unchanged.

Writes are committed after one second without further emulated disk writes, or
before eject/replacement/planned machine switch. A short SSD is expanded to the
catalogue's capacity. Dirty sectors are decoded with CRC validation; clean sectors
come from the original image. No full-image SRAM buffer is allocated.

The original file's length and hash must match the mounted source. A temporary
copy is written, synced, reopened and verified, then replaces the original through
a backup rename. `<image>.presto-bak` retains the preceding image;
`<image>.presto-tmp` is reserved for in-progress saves. Do not use those filenames
for unrelated files. Interrupted replacements with a missing original appear in
the selector under the original name and are restored from the backup on load.
FAT and card hardware cannot guarantee survival of arbitrary power loss during
writes; keep an independent backup of valuable commander files.

`/api/status` includes `sd_save.enabled`, `pending`, `error` and `commits`.
On failure the emulated disk stays dirty and retries after five seconds.
Eject/replacement is refused if the pending save cannot be committed. Physical
RESET/power-off cannot flush a pending write. Wait for a new commit, pending=false
and error=null before resetting. The existing `saves` count concerns the built-in
flash disk and is not an SD confirmation.

Hardware acceptance (save/load across power cycle confirmed by the user):
1. Back up the original SSD and use a copy on the card.
2. Flash the combined candidate (retains installed plugin/settings), power-cycle,
   confirm Master image c000d21e7fde4085.
3. Select the SSD from SD, confirm sd_save.enabled=true. Run the existing Solid
   Elite agent or save a commander manually in Elite.
4. Confirm commits increases, pending=false, error=null. Let the game finish its
   save interaction before restarting.
5. Power-cycle, select the same SSD, and load the same commander. Verify its
   name, credits, equipment and location. Repeat after changing commander data.
6. Check menu resume, sound, web response, and normal built-in Elite saves.

Host checks passed with address/undefined sanitizers: sector merge, short-image
expansion, repeat save, prior-image backup, interrupted temporary file, missing
original recovery, injected open/read/write/sync/close/rename/unlink failures,
card-unavailable retry, source mismatch rejection, dirty decode failure and status.
The real Master FM disk codec round-tripped all 800 sectors of the supplied short
Solid Elite SSD. Existing touchscreen tests pass for all four machines; Master
borrow and pacing tests pass, including SD delay inside and outside menus.

This changes firmware persistence, not the agent's save/error reporting. An agent
message alone does not prove a successful game save or an SD commit. Existing
JAMESON-not-found messages are not repaired until a commander has actually been
saved to this SSD. Published v0.9.5 and verified checkpoints remain untouched.


## Model B validation

The Model B also exports its RAM-backed DFS sectors and flushes pending track
writes before replacing/ejecting an image. Local tests cover 1,000 repeated
save/reload cycles with reusable file slots. The user confirmed built-in Elite
saves across reboot and Solid Elite SSD commander save/load across a power cycle
during the BBC optimisation work. Built-in Elite still uses its established flash
save path; `sd_save.enabled` applies only to an SSD selected from SD. The v0.9.7
firmware retains that tested behaviour alongside the VideoNuLA display changes.
