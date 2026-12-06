# vtape

[![Ko-fi: tips welcome](https://img.shields.io/badge/Ko--fi-tips%20welcome-FF5E5B?logo=ko-fi&logoColor=white)](https://ko-fi.com/antinomicus)

More tapes on the OP-1 Field, in TE's own tape list. With vtape, the list behaves as if TE had made it with 24 slots: TE's eight, then 16 more. Every tape has a row of its own that never moves. NEW, LOAD, NAME, DELETE and CLONE work on every row. And while you name a tape, the keybed types the letters.

vtape is a pack for [open-field](https://github.com/LaP0573/open-field), on an OP-1 Field running **OS 1.7.3** (the original release, `1.7.3+0`).

![TE's tape list with vtape: TE's rows, then the library's tapes MAPLE, OAK and CEDAR under them](shots/vtape-library.png)

| | |
| --- | --- |
| ![naming a tape: the keys' map covers the reels, PORCH typed with the keybed](shots/vtape-keys-map.png) | ![CLONE past eight tapes: the copies on their own rows, the last one loaded](shots/vtape-copies.png) |

The pictures are the unit's screen with vtape on it, taken in an emulator that runs the unit's own firmware (OS 1.7.3). The tape names are test names and TE's own date names.

## What it does

- **24 tapes, in TE's own list.** There is no new page. Open the tape list as always (shift + tape). TE's eight slots come first. Under them are the library's 16 rows, in TE's letters, scrolled by TE's own screen. The last row says how much room the disk has left (`FREE 1.9G`).
- **Every tape keeps its row.** A tape stays on its row whichever tape is loaded, as TE's own tapes do. The loaded tape is marked as TE marks its own: the highlight is on it when the list opens, and LOAD is dim on it.
- **TE's rules, over all 24 rows.** NEW fills the first free row, as TE's NEW fills the first free slot. DELETE then loads the tape TE's own rule picks. CLONE copies into the first free row.
- **Copies keep their settings.** A copy has the original's tempo, metronome and mixer. TE's own copy loses them (below).
- **Saved as you record.** A take lands in the tape's own file as TE records it, as in stock. There is no save step. A switch of tapes is TE's own eject and load, about 0.13 seconds.
- **Power-cut safe.** A switch, a delete and a copy each write a marker first. A start after a power cut finishes or undoes what was cut. A copy that was cut never shows as a whole tape. The tape's file is flushed about a second after the last write. If a tape ever stops the unit at its start, the next start goes back to the slot's own tape by itself.
- **8 tracks rides along.** With Faust's `8 tracks`, tracks 5 to 8 of each tape and its other data travel with the tape, and with its copies. Nothing is tied to the slot.
- **Name a tape with the keys.** While TE's name entry is open, the 24 keys type the letters, and a map of the keys covers the reels. It is drawn in TE's palette, with TE's own letters.
- **TE's popup when something is refused.** If vtape cannot do what you asked, TE's popup box says so, with the reason (for example NOT COPIED / LIBRARY FULL).

## How to use it

### The list

The library starts once your eight slots are all used. Until then NEW is TE's own. The first library tape makes the loaded tape's slot the library's slot.

| In TE's tape list (shift + tape) | What happens |
| --- | --- |
| **T3 NEW** | A new empty tape in the first free row, named by TE's own namer (the date and a number), and loaded. NEW stays lit while any of the 24 rows is free and the disk has room |
| **T2 LOAD** | That tape is loaded, then the tape screen, as stock. On a library row it goes into the library's slot |
| **T1 NAME** | TE's own name entry, plus the keybed (below) |
| **T4 DELETE** | TE's own question, answered with the four track keys. That tape and its files go. Then the tape TE's rule picks is loaded: the row above, else the last tape from the bottom up |
| **Shift + T3 CLONE** | A copy of the highlighted tape into the first free row (below) |
| The highlight | The red part of the row shows the tape's length, as TE shows it for its own rows. Tracks 5 to 8 count when `8 tracks` is installed |

The library's slot also has its own tape, on its own row. That row always stands for that tape, whichever tape is loaded. It can be deleted like any other: its row is then free, and the next NEW or CLONE that reaches it fills it.

![three new tapes in the library, the last one loaded](shots/vtape-new-tapes.png)

### Copies (CLONE)

Put the highlight on any tape and press **shift + T3**.

- **Where the copy goes:** the first free row of the 24. That is one of TE's slots if one is free, else a library row. A hole left by a delete is filled first.
- **Its name:** TE's own rule. The last digit is counted up, else a 2 is added: `abc` becomes `abc2`, `x9` becomes `x10`. The name is raised again while any of the 24 tapes has it.
- **What it carries:** the whole tape. Its audio, chunk for chunk the same as the original's, its clips, and `8 tracks`' tracks 5 to 8.
- **Its settings:** the original's tempo, its metronome (type and level) and its mixer, `8 tracks`' strip of tracks 5 to 8 too.
- **After it:** the copy is loaded and the tape screen comes up, as after TE's own copy. While it copies, TE's copy bar shows and the keys wait, as with TE's own copy. A 70 MB tape should take some 30 seconds on the unit.

**Why a copy keeps its settings.** TE's own copy copies the tape's document whole, but then loads the copy as a fresh tape. That resets its mixer to the defaults, and it takes the tempo and metronome of the tape loaded before. So a copy made with stock firmware does not sound like its original until you set them again. vtape loads the copy as a plain tape, so it reads the copied document whole. This is the one place where vtape does better than TE on purpose. It holds for every copy vtape makes, copies between two of TE's own slots included.

**When it is refused:**

| TE's popup box | Why |
| --- | --- |
| NOT COPIED / LIBRARY FULL | All 24 rows hold a tape |
| NOT COPIED / NO ROOM | The copy would leave less room on the disk than vtape keeps free |
| DISK FULL | The disk is already below the room vtape keeps free |

![all 24 rows used: TE's popup box says NOT COPIED, LIBRARY FULL](shots/vtape-library-full.png)

### The free-room row

The last row is not a tape. It says how much room the disk has: `FREE 1.9G`. LOAD on it only goes to the tape screen. NAME opens the name entry and keeps nothing. DELETE asks for the four keys, then says NOT DELETED / NOT A TAPE.

![a full library, the free-room row at the bottom](shots/vtape-free-row.png)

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

A tape costs what is recorded on it. An empty tape costs a few KB, a full four-track tape about 489 MB, a full eight-track tape about 978 MB. A copy costs what its original does.

Hold **shift** and press **COM**, then **T1** (the unit's settings) > **PACKS** > **vtape** > **KEEP FREE**: `1 GB` (the first choice), `500 MB` or `100 MB`. NEW makes no library tape, and CLONE no copy, when less than that would be left free. A take on a library tape stops being written when less than 64 MB are free, and TE's popup box says `DISK FULL`.

## Install

You need open-field installed on the unit, on OS 1.7.3, with base 32 or later. vtape 8 was tested with base 53 (on a unit and in the emulator).

- **The install page** (once vtape is listed): open [the install page](https://lap0573.github.io/open-field/), tick **vtape** under "tape", and apply.
- **By hand:** download `vtape.pack`, put the unit in disk mode, copy the file into the folder `packs`, leave disk mode and restart.

Over vtape 4 to 7, it reads the library as it is: the same files, the same layout. vtape 4 to 7 read vtape 8's library too, and copies made by vtape 8 are ordinary library tapes to them.

vtape writes a few lines to the unit's log: one at each start (`vtape: start: ...`), one for each NEW, LOAD, DELETE and copy (`vtape: op ...`, `vtape: copy ...`), one when TE's popup box says something was refused, and one when the disk is full.

If a pack ever acts up, hold the help key while you switch on: the unit starts without any packs, that one time. Read "Going back" first if a library tape is loaded.

## Going back

**Before you take vtape off, LOAD the slot's own tape** (its row in the list). Then remove vtape: untick it on the install page, or delete `packs/vtape.pack` in disk mode.

Why: the library's tapes live in files that only vtape reads. Without vtape, the library's slot reads its own storage. If a library tape is loaded then, the slot shows that tape's clips over the slot's own audio, and a take or an edit there can write over the slot's own tape. The same holds for a start without packs (help held): if a library tape is loaded, do not record or edit on that tape; start again normally.

If you deleted the slot's own tape, its row is free: make a tape there first (NEW or CLONE fill it when it is the first free row), and LOAD it.

If you took vtape off with a library tape loaded: put vtape back, LOAD the slot's own tape, then take it off again.

The library's files stay on the unit after vtape is taken off. Put vtape back and the library is there again.

To go back to an earlier vtape, install its `vtape.pack` from this repository's history (vtape 4 is commit `325ece3`). It reads the library as vtape 8 left it.

## What was tested

- **On a unit:** the author's own OP-1 Field, with base 53 (a local build of it), `8 tracks` 14 and about 33 other packs. vtape 8 runs there, and the author uses it. Earlier versions ran there before it: vtape 1 from 2026-11-30, vtape 3 and 4 from 2026-12-01, where the author used the library and named tapes with the keybed. That is everyday use, not a measured test: the full tests ran in the emulator. The picture below is that unit's screen with vtape 3 on it (its library empty at the time).

  ![TE's tape list on the author's unit, with vtape 3 loaded](shots/vtape-on-a-unit.png)
- **In an emulator** of the unit (the author's [op1emu](https://github.com/atticusmas/op1emu), running the unit's own firmware), with `vtape.pack` itself or a build of the same source with test log lines added, on base 53 with the author's 34 packs (`8 tracks` 14 among them). [QA.md](QA.md) has the details. In short:
  - **copies:** every kind of copy (from TE's slots, library rows, the library tape in the slot, the slot's own tape), into TE's slots, the library's rows, holes left by deletes and the slot's own row; every chunk compared byte for byte with the original's, up to 3,785 chunks with `8 tracks`; the original's tempo, metronome and mixer kept in each (TE's own copy fails that test); LIBRARY FULL and NO ROOM refused with nothing changed;
  - **power cuts** at five steps of a copy and six of a delete: after each, the next start leaves either no copy or a whole one, never a half tape;
  - **the rows:** two long matrices of NEW, LOAD and DELETE, every build of the list held to TE's own rules over 24 rows (TE's rules taken from a stock run of the same gestures);
  - **an active soak of 31.3 minutes** on the emulator's model of the card at the unit's timing: takes on tracks 5 to 8, NEW, LOAD, DELETE, CLONE and a naming soak, ended twice by a power cut (once in the middle of a copy) and started again. No fault, no assert, every start clean; the cut copy was taken away at the next start;
  - the naming and `8 tracks` tests of earlier versions, run again on vtape 7 (vtape 8 changes only the copy).
- **Not tested:** the computer's side of disk mode with a library tape loaded; a power cut on the unit itself (power cuts were tested in the emulator only).

## Known limits

- 16 library tapes at most, 24 tapes in all, as far as the disk goes. With tapes of about 126 MB each, about 15 fit beside TE's eight.
- A copy is the only way to move a tape between TE's slots and the library: CLONE it into the first free row, then delete the original.
- A copy of a long tape takes a while (about 128 KiB per chunk the tape uses), and the keys wait meanwhile, as with TE's own copy.
- A delete that leaves no tape of the type shown keeps that type shown. TE would load a tape of another type and change the TYPE panel.
- With `8 tracks`, a library tape that has anything on tracks 5 to 8 is a sparse file 1 GB long. It costs only what is recorded. But a tool that copies it byte for byte would move 1 GB.
- vtape changes thirteen places of the firmware. Another pack that changes one of the same places cannot load beside it: the loader leaves one of them out. No listed pack is known to clash, but not every pack was tried.

## Size

| | |
| --- | --- |
| `vtape.pack` | 59,681 bytes, version 8 (13.8 KB of it is the keys' map's picture instructions) |
| SHA-256 | `b6a04a97cea879ce7b36195a0cc10a7b5b25c8a472974ba4292ba1e3a2e8f070` |
| Pack room on the unit | 45,292 bytes (body 29,688 + lists 15,604) |
| Working memory | 73,728 bytes, asked of the base at the start. During a copy, one block of 128 KiB of TE's own heap, as TE's own copy takes |
| Places of the firmware changed | 13 |

## For pack authors

**Where the tapes are.** One of the eight slots is the library's. Its own tape stays on its own storage, as in stock. Every other library tape is in the hidden folder `user/pf/vtape/`:

| File | What |
| --- | --- |
| `tNN.raw` | The tape's audio. Chunk c of the tape is at c × 128 KiB, as on a slot's storage. A chunk never written is a hole and costs nothing |
| `tNN.json`, `tNN.map`, `tNN.ext` | The tape's document, its map and `8 tracks`' map (`.ext`, when there is one), kept here while the tape is not loaded |
| `t00.json`, `t00.map`, `t00.ext` | The slot's own tape's three files, kept here while a library tape is loaded |
| `lib.bin` | The library's list: for each of its 16 places, whether it is used, its type, its length in seconds, the order it was made in and its name (15 signs). The list's rows follow the places, so a tape's row is its place |
| `cur.bin` | Which slot is the library's and which tape is in it |
| `sw.bin`, `fb.bin`, `arm.bin` | A switch that has begun, and the start's guard. They are there only for a moment |
| `cp.bin`, `c.json`, `c.map`, `c.ext`, `copy.tmp` | A copy that has begun, and the spare files it is made in. They are there only while a copy runs. A start that finds `cp.bin` takes away what an unfinished copy left |

`lib.bin` and `cur.bin` end with a sum. [`qa/vtlib.py`](qa/vtlib.py) reads and writes them on a computer.

**How a tape is loaded.** vtape answers the firmware's reads and writes of the library slot's storage from the loaded tape's file, at the same offsets. A switch is TE's own eject, then the slot's three small files (`user/tapeNN.json`, `user/tapeNN_map.bin`, `user/tapeNN_ext.bin`) traded for the other tape's, then TE's own load. So to TE, and to every other pack, the loaded library tape is the slot's tape.

**How a copy is made.** vtape copies the document, the map, every chunk the map names and `8 tracks`' file, 128 KiB at a time through one block of TE's heap, with TE's own progress bar. The copy has no row until it is whole. Then it is loaded as a plain tape, so it reads the copied document whole (TE's own copy loads it fresh, which resets the tempo, the metronome and the mixer).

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
