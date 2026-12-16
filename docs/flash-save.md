# Saving the built-in BBC disc to flash

On the BBC Master or Model B, save in the game first. In the web panel's
**Disc** section, choose **Save to flash now** when changes are pending.
Wait for confirmation before resetting or updating firmware. The button
persists completed writes to the active built-in disc. Progress still in
the game's working memory requires an in-game save. SD cards, uploaded
discs, C64 and Spectrum keep their own existing behaviour.

The first automatic save follows 50 quiet frames. Subsequent automatic
writes are spaced by 180,000 frames (about an hour at normal speed) to
limit flash wear. If the deadline arrives during a disc write, the firmware
waits for 50 quiet frames after the latest write. A manual save skips the
hourly wait and keeps the same quiet period. Saving unchanged data costs
no erase. A physical reset can lose pending changes.

## Save command

Use an empty POST to `/api/flash-save/flush` or `!flash-flush` over USB.
The JSON response is `{"saved":true}` when changed blocks were written and
verified, or `{"saved":false}` when no changes needed writing. HTTP 409
means the drive is busy or the built-in save is unavailable. HTTP 500
means the save could not be verified. Keep power connected and retry.
A lost reply leaves the result uncertain. Check the status again.

The BBC `flash_save` field in `/api/status` reports `idle`, `busy`,
`pending`, `failed` or `unavailable`. The button is enabled for pending
changes and retries. A successful command confirms the disc write only.
For a particular game file, inspect its checksum as described below.

## Read-only inspector

Use the same GET endpoint on Master and Model B. It reads the running
machine's built-in save disc through the uncached flash mapping. No GET request
flushes a save, changes media or alters the normal save schedule.

| Request | Result |
|---|---|
| `/api/flash-save` | Built-in title, flash status, SD status and the DFS catalogue when a matching save disc exists |
| `/api/flash-save?file=$.SCORES` | File size and CRC32 from flash |
| `/api/flash-save?file=$.SCORES&bytes=64` | CRC32 of exactly the first 64 bytes, or a short file indication |

Use the directory letter or $ followed by a dot and the DFS filename.
Lookup ignores ASCII case. Percent-encode special characters in a URL.
On USB use `!api flash-save` or `!api flash-save file=$.SCORES`.

## Reading the results

- The top-level fields describe flash only. If `builtin_active` is false,
  a catalogue still refers to the built-in title. For an SD image, read
  `sd_save.enabled`, `sd_save.pending`, `sd_save.error` and `sd_save.commits`.
  These track SD writes. They do not read files back from the card.
  Session-only media may have neither form of persistence enabled.
- `pending` covers drive writes during the quiet period or hourly delay
  and unresolved commit failures. A previous file can still be present.
  `commit_failed` indicates a failed commit in this session. `commits`
  counts successful built-in disc commits with changed blocks since boot.
  A game can change multiple files in one commit. Unsaved game progress
  cannot be inferred from these fields.
- `catalogue` lists all DFS files, including game files. `found` reports
  the checksum of the selected file. Compare `crc32` and `checked_bytes`
  with an earlier result or an independent reference. A changed checksum
  indicates changed bytes. It does not certify the game's save format.
  For frequent checks use the catalogue or small files. A full checksum
  reads the selected file on demand and can take longer for large files.
- `no_save_disc`, `different_disc`, `unavailable`, `invalid_catalogue`,
  `duplicate`, `missing` and `short_file` return no checksum. The inspector returns checksums only. Repeated prefix checksums can
  reveal file contents, so use a trusted network. Non-DFS games still have drive write status.
- The endpoint is accessible on the same network as the web interface.
  It adds no background polling.

## Optional desktop checks

With Python 3, run from the directory containing check_save.py.

```sh
python3 check_save.py 192.0.2.21
python3 check_save.py 192.0.2.21 '$.SCORES' --compare scores.bin
python3 check_save.py 192.0.2.21 --agent
```

The last option is specific to built-in Master Elite with Elite Agent running.
Only the desktop helper knows the commander layout. It uses the existing
read-only agent peek commands and compares the last in-memory record's
76 bytes with the CRC32 of the same prefix on flash. It checks both game
checksum bytes and reports the system, galaxy, credits and tally only on a
match. A mismatch can mean a newer record is still waiting to be written.
A single checksum cannot identify an earlier commander without reference data.

## Local test

Run `python3 tests/flash_save/test.py` with the two built-in SSDs available.
Passing a native Model B SSD containing a fresh E.JAMESON save as the first
argument additionally uses that image in the simulated drive.

Run `node tests/flash_save/web_test.cjs` with Playwright available to test
the panel against simulated responses. Set `CHROME_PATH` to use a local Chrome installation.
