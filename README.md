# vtape

More tapes on the OP-1 Field, in TE's own tape list. When all eight tape slots are used, NEW still makes a tape: up to 16 more, each a row of its own under TE's eight. LOAD, NAME and DELETE work on them as on TE's own. And while you name a tape, the keybed types the letters.

vtape is a pack for [open-field](https://github.com/LaP0573/open-field), on an OP-1 Field running **OS 1.7.3** (the original release, `1.7.3+0`).

![TE's tape list with vtape: TE's rows, then the library's tapes MAPLE, OAK and CEDAR under them](shots/vtape-library.png)

| | |
| --- | --- |
| ![naming a tape: the keys' map covers the reels, PORCH typed with the keybed](shots/vtape-keys-map.png) | ![shift held: the second layer, digits and signs](shots/vtape-keys-shift.png) |

The pictures are the unit's screen with vtape on it, taken in an emulator that runs the unit's own firmware (OS 1.7.3). The tape names are test names and TE's own date names.

## What it does

- **More tapes, in TE's own list.** There is no new page. Open the tape list as always (shift + tape). The library's tapes are rows under TE's eight, in TE's letters, scrolled by TE's own screen. The last row says how much room the disk has left (`FREE 1.9G`).
- **Every tape keeps its row.** The rows stay in the order the tapes were made. The loaded tape is marked as TE marks its own: the highlight is on it when the list opens, and LOAD is dim on it.
- **Saved as you record.** A take lands in the tape's own file as TE records it, as in stock. There is no save step. A switch of tapes is TE's own eject and load, about 0.13 seconds.
- **Power-cut safe.** A switch writes a marker first, so a start after a power cut finishes or undoes it. The tape's file is flushed about a second after the last write. If a tape ever stops the unit at its start, the next start goes back to the slot's own tape by itself.
- **8 tracks rides along.** With Faust's `8 tracks`, tracks 5 to 8 of each tape and its other data travel with the tape. Nothing is tied to the slot.
- **Name a tape with the keys.** While TE's name entry is open, the 24 keys type the letters, and a map of the keys covers the reels. It is drawn in TE's palette, with TE's own letters.

## How to use it

### The library

The library starts once your eight slots are all used. Until then NEW is TE's own and vtape does nothing.

| In TE's tape list (shift + tape) | What happens |
| --- | --- |
| **T3 NEW**, all eight slots used | A new empty tape, named by TE's own namer (the date and a number), and loaded. The first one makes the loaded tape's slot the library's slot. NEW stays lit while the library has room for another tape (16 in all) |
| **T2 LOAD** on a library row | That tape goes into the library's slot and is loaded. Then the tape screen, as stock |
| **T2 LOAD** on the slot's own row | The slot's own tape comes back |
| **T1 NAME** | TE's own name entry, plus the keybed (below) |
| **T4 DELETE** | TE's own question, answered with the four track keys. On a library row, that tape and its files go. On the loaded library tape, the slot's own tape comes back first |
| The highlight | The red part of the row shows the tape's length, as TE shows it for its own rows |

![three new tapes in the library, the last one loaded](shots/vtape-new-tapes.png)

The library's slot keeps its own tape on its own row. Its row always stands for that tape, whichever tape is loaded.

### Naming with the keys

Press T1 (NAME) in the tape list, wait about a second for the cursor, then play keys.

| Keys | Type |
| --- | --- |
| The 24 keys, from the lowest F | `a` to `x`, in pitch order |
| Shift + the white keys, from the left | `1 2 3 4 5 6 7 8 9 0` |
| Shift + the first five black keys | `y`, `z`, `#`, `-` and a space |
| T4 DELETE, after the end of the name | Goes back one letter |
| T4 DELETE, inside the name | Erases the letter under the cursor, as TE does |
| T1 OK | Keeps the name |
| T3 CANCEL | Puts the old name back |
| Blue knob, `<<` and `>>` | Move the cursor, as TE has them |
| Ochre knob | Steps the letter under the cursor, as TE has it |

- The first key replaces the old name. To change only part of it, move the cursor first.
- The keys type at most 12 signs, so TE's row shows the whole name.
- While the entry is open, the map covers the reels. Hold shift and it shows the second layer. An ochre bar marks the last key typed.
- While the entry is open, the keybed plays no notes, as in stock. After OK or CANCEL it plays again.
- Names typed with the keys work on every row: TE's own tapes and the library's.

![OK: the name PORCHY is kept](shots/vtape-name-kept.png)

### The room it keeps free

A tape costs what is recorded on it. An empty tape costs a few KB, a full four-track tape about 489 MB, a full eight-track tape about 978 MB.

Hold **shift** and press **COM**, then **T1** (the unit's settings) > **PACKS** > **vtape** > **KEEP FREE**: `1 GB` (the first choice), `500 MB` or `100 MB`. NEW makes no library tape when less than that would be left free. A take on a library tape stops being written when less than 64 MB are free, and TE's popup box says `DISK FULL`.

## Install

You need open-field installed on the unit, on OS 1.7.3, with base 32 or later. vtape was tested with base 50 (on a unit and in the emulator) and base 51 (in the emulator).

- **The install page** (once vtape is listed): open [the install page](https://lap0573.github.io/open-field/), tick **vtape** under "tape", and apply.
- **By hand:** download `vtape.pack`, put the unit in disk mode, copy the file into the folder `packs`, leave disk mode and restart.

Over an earlier vtape, it reads the library as it is: the same files, the same layout.

vtape writes a few lines to the unit's log: one at each start (`vtape: start: ...`), one for each NEW, LOAD and DELETE of a library tape (`vtape: op ...`), and one when the disk is full.

If a pack ever acts up, hold the help key while you switch on: the unit starts without any packs, that one time. Read "Going back" first if a library tape is loaded.

## Going back

**Before you take vtape off, LOAD the slot's own tape** (its row in the list). Then remove vtape: untick it on the install page, or delete `packs/vtape.pack` in disk mode.

Why: the library's tapes live in files that only vtape reads. Without vtape, the library's slot reads its own storage. If a library tape is loaded then, the slot shows that tape's clips over the slot's own audio, and a take or an edit there can write over the slot's own tape. The same holds for a start without packs (help held): if a library tape is loaded, do not record or edit on that tape; start again normally.

If you took vtape off with a library tape loaded: put vtape back, LOAD the slot's own tape, then take it off again.

The library's files stay on the unit after vtape is taken off. Put vtape back and the library is there again.

## What was tested

- **On a unit:** the author's own OP-1 Field, with base 50, `8 tracks` 14 and about 27 other packs. vtape 1 (the library in TE's own list) ran there from 2026-11-30 and vtape 3 from 2026-12-01: it loaded with every pack, with no fault or refusal in the log, and the author used the library and named tapes with the keybed, which worked. vtape 4 is vtape 3 with its test code and test log lines taken out; it has run on the same unit since 2026-12-01 (then with 29 other packs and a base 50 build with one fix), loaded with every pack, and the author used it there. That is everyday use, not a measured test: the full tests ran in the emulator. The picture below is that unit's screen with vtape 3 on it (its library empty at the time).

  ![TE's tape list on the author's unit, with vtape 3 loaded](shots/vtape-on-a-unit.png)
- **In an emulator** of the unit (the author's [op1emu](https://github.com/atticusmas/op1emu), running the unit's own firmware), with `vtape.pack` itself and the author's 30 packs (`8 tracks` 14 among them), once on **base 50** and once on **base 51**:
  - naming by keys: every key and shift sign, backspace, OK and CANCEL, the keybed silent while naming; on TE's own rows, library rows and the loaded library tape, with `8 tracks` on and a take on track 5; every name still there after a restart;
  - the rows keep their order (21 builds of the list, none out of place);
  - two library tapes with a take on each of tracks 1 to 8, switched back and forth: every track byte for byte the same;
  - an active soak of 25 minutes on the emulator's model of the card at the unit's timing: takes on tracks 5 to 8, NEW, LOAD, DELETE, a naming soak, two power cuts and a start after each. No fault, no late audio block.

  With vtape 3, whose tape code vtape 4 keeps as it is, also: the start's guard (seven kinds of damaged tape files, each brought back to the slot's own tape), a 37.6-minute active soak with three power cuts and a 62-minute idle soak with two eight-track tapes, each without a fault or a late audio block. With a library tape playing four tracks, the screen drew 56.5 frames a second, against 57.8 from the slot's own storage (measured with vtape 2). [QA.md](QA.md) has the details and the key scripts.
- **Not tested:** the computer's side of disk mode with a library tape loaded; going back from vtape 4 to an older vtape.

## Known limits

- A tape already in one of TE's eight slots cannot be moved into the library, and a library tape cannot be moved into another slot.
- The library's slot's own tape cannot be deleted while the library holds other tapes. vtape keeps it, because the start's way back needs it.
- Shift + T3 (copy) does nothing on a library row that is not loaded. On the loaded one it copies, as stock does.
- 16 library tapes at most, as far as the disk goes. With tapes of about 126 MB each, about 15 fit beside TE's eight.
- With `8 tracks`, a library tape that has anything on tracks 5 to 8 is a sparse file 1 GB long. It costs only what is recorded. But a tool that copies it byte for byte would move 1 GB.
- vtape changes thirteen places of the firmware. Another pack that changes one of the same places cannot load beside it: the loader leaves one of them out. No listed pack is known to clash, but not every pack was tried.

## Size

| | |
| --- | --- |
| `vtape.pack` | 44,049 bytes, version 4 (13.8 KB of it is the keys' map's picture instructions) |
| SHA-256 | `3a1e32763b572ccf0ec9113155da1550dd2d029d62cb8e9f13622454c8f4d229` |
| Pack room on the unit | 29,660 bytes (body 19,456 + lists 10,204) |
| Working memory | 73,728 bytes, asked of the base at the start |
| Places of the firmware changed | 13 |

## For pack authors

**Where the tapes are.** One of the eight slots is the library's. Its own tape stays on its own storage, as in stock. Every other library tape is in the hidden folder `user/pf/vtape/`:

| File | What |
| --- | --- |
| `tNN.raw` | The tape's audio. Chunk c of the tape is at c × 128 KiB, as on a slot's storage. A chunk never written is a hole and costs nothing |
| `tNN.json`, `tNN.map`, `tNN.ext` | The tape's document, its map and `8 tracks`' map (`.ext`, when there is one), kept here while the tape is not loaded |
| `t00.json`, `t00.map`, `t00.ext` | The slot's own tape's three files, kept here while a library tape is loaded |
| `lib.bin` | The library's list: for each tape, whether it is used, its type, its length in seconds, the order it was made in and its name (15 signs) |
| `cur.bin` | Which slot is the library's and which tape is in it |
| `sw.bin`, `fb.bin`, `arm.bin` | A switch that has begun, and the start's guard. They are there only for a moment |

`lib.bin` and `cur.bin` end with a sum. [`qa/vtlib.py`](qa/vtlib.py) reads and writes them on a computer.

**How a tape is loaded.** vtape answers the firmware's reads and writes of the library slot's storage from the loaded tape's file, at the same offsets. A switch is TE's own eject, then the slot's three small files (`user/tapeNN.json`, `user/tapeNN_map.bin`, `user/tapeNN_ext.bin`) traded for the other tape's, then TE's own load. So to TE, and to every other pack, the loaded library tape is the slot's tape.

**How `8 tracks`' data rides along.** `8 tracks` keeps all of a tape's data in that tape's three small files, which vtape moves with every switch:

- the chunk tables of tracks 5 to 8 are in `tapeNN_ext.bin`;
- the tape's document holds the id that binds that file to the document (`op1f_tape_id`), the strip of tracks 5 to 8 and the selected track;
- the audio of tracks 5 to 8 is on the slot's storage, so it goes into the tape's file like the rest.

`8 tracks` reads everything again at each load. Only its clipboard belongs to the unit rather than a tape, as TE's own clipboard does.

**To keep your own data per tape**, keep it in the tape's document (the base's keeps) or in a file named by the tape's `op1f_tape_id`. Data kept by slot number stays with the slot, not with the tape.

vtape offers no names to other packs and wants none but the base's.

## Building

[BUILDING.md](BUILDING.md) says how. In short, with open-field cloned beside this repository:

```bash
python -I build.py --open-field ../open-field
```

## Credit

open-field, its base, its loader and its build tools are Faust's ([LaP0573/open-field](https://github.com/LaP0573/open-field), MIT). `build.py` is adapted from the build of Faust's [open-field-packs](https://github.com/LaP0573/open-field-packs) (MIT). The way vtape carries `8 tracks`' data follows how Faust's `8 tracks` keeps it.

## License

MIT: see [LICENSE](LICENSE).

Not affiliated with Teenage Engineering. "OP-1" and "OP-1 Field" are Teenage Engineering's names, used here only to say which instrument vtape runs on. No Teenage Engineering firmware, firmware bytes or unit files are in this repository or in `vtape.pack`. The keys' map is made on the unit from its own pictures by picture instructions: the pack carries no picture or letter of TE's. The screenshots in `shots/` are pictures of the unit's screen with vtape on it; no file of the unit is in them or beside them.
