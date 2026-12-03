# What was tested, and how

Everything below ran in an emulator of the OP-1 Field, [op1emu](https://github.com/atticusmas/op1emu), which runs the unit's own firmware (OS 1.7.3+0) with open-field's loader. Each run counted ran to its end (op1emu's verdict `RUN-OK`); a run that did not finish counts as a failure.

A test in an emulator is not a test on a unit. What ran on a unit is in the README, under "What was tested".

## vtape 8 (this repository's `vtape.pack`, SHA-256 `b6a04a97…`)

With the author's 34 packs (`8 tracks` 14 among them) on base 53. The tests that read the list's rows ran on a build of the same source with log lines for the rows added back, kept outside this repository; the soak ran on `vtape.pack` itself.

The rules vtape is held to come from stock runs of the same gestures without vtape: TE's CLONE copies into its first free slot, names the copy (`abc` → `abc2`, `x9` → `x10`, raised while the name is taken), loads it and shows the tape screen; with all eight used it does nothing. TE's DELETE loads the row above, else the last tape from the bottom up. TE's NEW fills the first free slot. vtape applies each over 24 rows.

| Test | What it does | Result |
| --- | --- | --- |
| Copies keep their settings (7 kinds) | Three originals at 100 BPM with a metronome and a mixer of their own, every other tape at 125 BPM; a 125 BPM tape loaded before each CLONE. Copies from TE's slot, the slot's own tape, a library row and the library tape in the slot; into the library, the slot's own row, TE's slots | PASS 7 of 7: each copy's document is the original's, key for key, apart from the place it was stopped and `8 tracks`' tape id. vtape 7, like TE's own copy, FAILS all 7 (125 BPM, default mixer) |
| Every kind of copy (9 cases) | TE's eight used; holes in the library; all 24 used (LIBRARY FULL); a copy larger than the room kept free (NO ROOM); the library begun by a copy; the slot's own row; copies into TE's slots; 3,785 chunks with `8 tracks`' tracks 5 to 8; four clips on tracks 5 to 8. Each case is a run, then a start on the same disk | PASS 9 of 9: every chunk byte for byte the original's; the list's rows and the tape loaded after each step as TE's rules over 24 rows want; no marker or spare file left |
| Power cuts in a copy (9 cases) | A build stopped at each of five steps of a copy (the marker written; half the chunks; the files written; named; the marker gone), into a library row, the slot's own row and TE's slot; then a start | PASS 9 of 9: no copy, or a whole one. A control build whose start skips the clean-up FAILS, as it should |
| The rows (vtape 6 and 7) | Two matrices: delete the slot's own tape, NEW, LOAD, delete a library tape in the slot, TE's NEW, delete the first row, the free-room row; 15 NEWs to a full library, a delete, NEW | PASS: 12 and 39 builds of the list, none out of TE's order; the tape loaded after each step as TE's rule wants |
| Deletes (vtape 6 and 7) | Eight cases: the slot's own tape aside or loaded, library rows, the first row, the free-room row; then a start | PASS 8 of 8; power cuts at six steps of a delete PASS 6 of 6 |
| Active soak, 31.3 minutes | On the emulator's model of the card (TE's own file system, `--msi yaffs`) at the unit's timing (`--timing unit`). 16 minutes of takes (some on tracks 5 to 8), NEW, LOAD, DELETE and CLONE, ended by a power cut in the middle of a copy; a start, then 14 minutes of naming, ended by a power cut; then a start | ALL HELD: no fault, no assert. The start after the first cut found the unfinished copy and took it away |

The shots of copies (`shots/vtape-copies.png`, `shots/vtape-library-full.png`) were taken with vtape 7, the free-room row's (`shots/vtape-free-row.png`) with vtape 6. vtape 8 draws these screens the same: it changes only what a copy's document holds.

## vtape 4 (SHA-256 `3a1e3276…`, in this repository's history)

With the author's 30 packs (`8 tracks` 14 among them), each test once on base 50 and once on base 51 (open-field's `builder/base.pack` at `7462c91`). Every start ran all 30 packs and left none out.

| Test | What it does | Base 50 | Base 51 |
| --- | --- | --- | --- |
| Naming, key by key (`type-porch`, `all-keys`, `first-half`, `shift-digits`, `shift-signs`, `long-shift-space`) | Every key types its sign: `a`..`l`, `m`..`x`, `1`..`0`, `y z # - ` and the space; backspace; CANCEL; OK. The audio recorded in `all-keys`: the keybed is silent while the entry is open, and a note plays after OK | PASS | PASS |
| Naming on every kind of row (`name-lib-a`, then `name-lib-b` as the next start) | Three NEW on a full unit, a take on track 5 with `8 tracks` on, then names typed on two library rows, the loaded library tape, the slot's own tape and one of TE's slots. Then a restart | PASS: every name in the library's list and in TE's index, still there after the restart | PASS |
| The gestures (`in-gest`) | NEW, LOAD, DELETE, the copy and the free room's row | Ran; the same operations, library files and names as vtape 3 on the same disk | Ran, the same |
| The rows' order (`in-rows`) | NEW, LOAD, NAME and DELETE in many orders; every build of TE's list read from the log | PASS: 21 builds, no row out of place | PASS |
| `8 tracks`, two tapes (`in-8a`, then `in-8b` as the next start) | Two library tapes, a take of its own note on each of tracks 1 to 8; then LOAD back and forth | PASS: every track of both tapes byte for byte the same after the switches | PASS |
| Active soak, 25.3 minutes | On the emulator's model of the card (TE's own file system, `--msi yaffs`) at the unit's timing (`--timing unit`). 12 minutes of takes (some on tracks 5 to 8), NEW, LOAD, DELETE (`soak_input.py`), ended as a power cut ends it right after a take; 12 minutes of naming (`name_soak.py`), ended by a power cut; then a start | ALL HELD: no fault, no late audio block; 26 operations, all done | ALL HELD, the same |

The rows' order is read from a log line that the released pack does not write. That test ran on a build of the same source with that one line added back, kept outside this repository.

## vtape 3 (the same tape code; its tests are not repeated for vtape 4)

| Test | What it does | Result |
| --- | --- | --- |
| The start's guard (`in-guard`, seven cases) | A library tape loaded, its files then damaged in seven ways (a bad tape type, no document, no audio file, a short document, map or audio file, and none) | PASS, 7 of 7: a tape that stops the start is set aside, and the next start is on the slot's own tape |
| Active soak, 37.6 minutes | The card model at the unit's timing, the author's 26 packs and `8 tracks` 14. Three segments of 12 minutes, each ended as a power cut ends it, then a start | ALL HELD: no fault, no late audio block; 44 operations, all done; 60 names set or cancelled; a switch 122 to 127 ms on average, 148 ms at most |
| Idle soak, 62 minutes | Two library tapes with takes on tracks 1 to 8, then tape A played from its start every 5 minutes | ALL HELD: no fault, no late audio block |
| Naming soak, 32 minutes | Seeded random naming gestures with notes in other modes | PASS: no fault, no late audio block |

Measured with vtape 2: 56.5 frames a second with four tracks playing from a library tape and 54.8 with eight, against 57.8 from the slot's own storage; a chunk read 14.5 ms on average and 23.5 ms at most; a full four-track tape costs 489 MB of the disk, a full eight-track tape 978 MB.

One late audio block (1.6 ms) was seen once, in vtape 2's active soak, at a start after a power cut. A replay of that start without vtape has it at the same moment, right after `8 tracks`' snapshot of the tape at the start. It is not vtape's.

## The key scripts

`qa/inputs/` holds the key scripts of the tests above, in op1emu's input form: one event a line, `TIME_MS down|up|press KEY`, `TIME_MS turn KNOB STEPS`, `TIME_MS shot NAME`. Key 38 is shift, 4 is tape, 6 to 9 are T1 to T4; the keybed's keys are numbered as op1emu's README says. They expect a disk whose eight slots all hold a tape, so that NEW reaches the library.

| Script | |
| --- | --- |
| `qa/name_soak.py SEED MINUTES` | Writes a seeded naming soak: NAME on rows of the list, keys typed plain and with shift, DELETE, the cursor, OK or CANCEL, LOAD now and then, notes in other modes |
| `qa/soak_input.py SEED MINUTES [--end take\|list\|rest] [--tracks8]` | Writes a seeded soak of the library's gestures: takes (on tracks 5 to 8 with `--tracks8`), LOAD, NEW, DELETE, other modes |
| `qa/vtlib.py show DISK` | What the library on an emulator's disk folder holds. `vtlib.py make` and `vtlib.py bad` make a library offline and damage it, for the guard's tests |

To run one, with op1emu built and your own unit's files in place (op1emu's README, "Step 1"):

```bash
./op1emu --seconds 40 --disk <a copy of your disk folder, vtape.pack in user/pk/> --out out/vtape --input <this repository>/qa/inputs/type-porch.txt <your open-field-os.ldr>
```

The shots land in `out/vtape/shots/`. Shots of the unit's screen may be shared; the disk, the firmware and the unit's files may not.
