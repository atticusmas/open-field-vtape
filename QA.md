# What was tested, and how

Everything in the table below ran in an emulator of the OP-1 Field, [op1emu](https://github.com/atticusmas/op1emu), which runs the unit's own firmware (OS 1.7.3+0) with open-field's loader and base 50. Each run counted ran to its end (op1emu's verdict `RUN-OK`); a run that did not finish counts as a failure. The pack in every run is `vtape.pack` of this repository (SHA-256 `e0e7447c…`), unless a row says otherwise.

A test in an emulator is not a test on a unit. What ran on a unit is in the README, under "What was tested".

## The tests

| Test | What it does | Result |
| --- | --- | --- |
| Naming, key by key (`type-porch`, `all-keys`, `first-half`, `shift-digits`, `shift-signs`, `long-shift-space`) | Every key types its sign: `a`..`l`, `m`..`x`, `1`..`0`, `y z # - ` and the space; backspace; CANCEL; OK. The audio recorded in `all-keys`: the keybed is silent while the entry is open, and a note plays after OK | PASS, six runs. Backspace over a typed space failed before its fix (`porcy` for `porchy`) and passes after |
| Naming on every kind of row (`name-lib-a`, then `name-lib-b` as the next start) | Three NEW on a full unit, a take on track 5 with `8 tracks` on, then names typed on two library rows, the loaded library tape, the slot's own tape and one of TE's slots. Then a restart | PASS: every name in the library's list and in TE's index, still there after the restart. The same script with vtape 2 fails (its keys type nothing) |
| The rows' order (`in-rows`) | NEW, LOAD, NAME and DELETE in many orders; every build of TE's list is read from the log | PASS: 21 builds, no row out of place |
| `8 tracks`, two tapes (`in-8a`, then `in-8b` as the next start) | Two library tapes, a take of its own note on each of tracks 1 to 8; then LOAD back and forth five times | PASS: every track of both tapes byte for byte the same after the switches; the two tapes differ on every track; `8 tracks` finds tracks 5 to 8 at every load |
| The start's guard (`in-guard`, seven cases) | A library tape loaded, its files then damaged in seven ways (a bad tape type, no document, no audio file, a short document, map or audio file, and none) | PASS, 7 of 7: a tape that stops the start is set aside, and the next start is on the slot's own tape |
| Active soak, 37.6 minutes | On the emulator's model of the card (TE's own file system, `--msi yaffs`) at the unit's timing (`--timing unit`), with the author's 26 packs and `8 tracks` 14. Three segments of 12 minutes, each ended as a power cut ends it, then a start. Segments 1 and 3: takes (half on tracks 5 to 8), overdubs, lifts and drops, LOAD, NEW, DELETE (`soak_input.py`). Segment 2: naming (`name_soak.py`) | ALL HELD: no fault, no late audio block. 44 operations of ours, all done (22 NEW, 16 LOAD, 6 DELETE); 60 names set or cancelled; 183 builds of the list, no row out of place. A switch 122 to 127 ms on average, 148 ms at most |
| Idle soak, 62 minutes | The same card model and packs; two library tapes with takes on tracks 1 to 8, then tape A played from its start every 5 minutes | ALL HELD: no fault, no late audio block; the OS heap flat after the start |
| Naming soak, 32 minutes (`name_soak.py`, seed 32) | Seeded random naming gestures with notes in other modes, the author's 26 packs | PASS: no fault, no late audio block; every name left uses only TE's signs |

Measured with vtape 2, whose tape code vtape 3 keeps as it is: 56.5 frames a second with four tracks playing from a library tape and 54.8 with eight, against 57.8 from the slot's own storage; a chunk read 14.5 ms on average and 23.5 ms at most; a full four-track tape costs 489 MB of the disk, a full eight-track tape 978 MB.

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
