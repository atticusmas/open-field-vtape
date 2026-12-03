# Building vtape

vtape is built the way any pack by anyone is built: with open-field's own tools, linker scripts and the base's card header, and nothing else of open-field. `open-field.json` names the commit of open-field they are taken from. vtape's own profile of OS 1.7.3 (its thirteen places, each with its checksum) is `vtape/profile.json`. The build needs no firmware file and reads none.

## What you need

- A checkout of [open-field](https://github.com/LaP0573/open-field) that has the commit `open-field.json` names (`7462c91db7df3d74d52cc4df7733c20ca2590f05`, on open-field's `main`). It does not have to stand at that commit: the build takes the files out of the checkout's history with `git archive`.
- The toolchain in that checkout's folder `open-xy/`. open-field's [docs/build.md](https://github.com/LaP0573/open-field/blob/main/docs/build.md) says how to get it. Or name another folder with `--open-xy`.
- Python 3.10 or later. The build uses the standard library only.
- Optional: a copy of your own unit's `content/display`, kept outside this repository. With it (`--display`), the build also makes the card again and holds the picture `tapebrowser.svg` to the unit's own.

## Build

From this repository's folder, with open-field cloned beside it:

```bash
python -I build.py --open-field ../open-field
```

It builds into `out/` (the folder must be new or empty; name another with `--out`), and prints:

```
note: the card in vtape/ was used as it is (no --display)
the same  vtape.pack    59681 bytes  b6a04a97cea879ce7b36195a0cc10a7b5b25c8a472974ba4292ba1e3a2e8f070
room: 45292 bytes of pack room (body 29688 + lists 15604)
```

`the same` means the file came out byte for byte as `built.json` keeps it, and as `vtape.pack` at the top of this repository is. It answers 0 then, 1 when the file differs, and 2 when it could not build. The full log of each step is `out/build.log`.

With your unit's pictures:

```bash
python -I build.py --open-field ../open-field --display <your copy of content/display>
```

What it does:

1. Makes `out/work`: open-field's `tools/`, `linker/` and `module/build_r6e_card.h` at the named commit, a link to the toolchain, and a copy of `vtape/`.
2. Makes the table of places again from `vtape/profile.json` (`tools/table_build.py`) and the directory of pictures from `vtape/recipe.json` (`tools/pack_build.py pictures`), and holds each to its file in `vtape/`.
3. With `--display`: makes the card again (`tools/pack_build.py card`) and holds it to `vtape/vtape_card.s`.
4. Builds the pack (`tools/pack_build.py build3`) and checks it (`tools/pack_build.py check`). A name the pack wants that no pack offers would leave it out on a unit, so that stops the build.
5. Holds the result to `built.json` and to `vtape.pack`.

## The sources

| File | What |
| --- | --- |
| `vtape/vtape.cpp` | The pack: the library, the switch, the rows of TE's list, the copy, the names, the keybed's typing, the start's guard |
| `vtape/vtape_hooks.s` | The small pieces of assembly at the places that need them |
| `vtape/shelf_core.h` | Freestanding helpers: the tape's map, its label in TE's index, the sums |
| `vtape/profile.json` | The thirteen places, each with its checksum for OS 1.7.3+0 and what ours does there |
| `vtape/recipe.json` | The pack's recipe: its card (level 6), its folder, its working memory, its option, its pictures |
| `vtape/tapebrowser.svg.make` | The keys' map: instructions the unit follows to make its own `tapebrowser.svg` again, with our group added |
| `vtape/vtape-popup.svg.make` | TE's popup box (DISK FULL, and NOT COPIED, NOT DELETED, NOT LOADED or NO NEW TAPE with the reason), made the same way from the unit's own popups |
| `vtape/vtape_table.s`, `vtape_pictures.s`, `vtape_card.s` | Made by open-field's tools from the profile and the recipe. Never edit them by hand |
| `tools/vtape_face.py` | Makes `tapebrowser.svg.make` from a copy of your unit's pictures. Uses `te_compose.py` and `tefont.py` beside it |

## The keys' map

The map is a set of picture instructions: the unit copies its own `tapebrowser.svg` whole and adds our group of keys, with letters that are glyphs of the unit's own font. To make the instructions again after a change to `tools/vtape_face.py`:

```bash
OPEN_FIELD=../open-field python3 -I tools/vtape_face.py make <your copy of content/display>
```

It writes `vtape/tapebrowser.svg.make`. To see the picture the unit would make, write it outside this repository:

```bash
OPEN_FIELD=../open-field python3 -I tools/vtape_face.py made /tmp/tapebrowser.svg <your copy of content/display>
```

Never put the made picture, or any file of the unit, into this repository.

## Changing vtape

1. Change the source in `vtape/`.
2. Give the pack a higher `version` in `vtape/recipe.json`.
3. Make the card, the table and the pictures' directory again, in a scratch folder outside this repository, and copy them back:

   ```bash
   mkdir -p /tmp/vtape-made && cd /tmp/vtape-made
   git -C <your open-field> archive 7462c91db7df3d74d52cc4df7733c20ca2590f05 tools | tar -x
   cp -R <this repository>/vtape vtape
   python -I tools/table_build.py --profile vtape/profile.json --all
   python -I tools/pack_build.py pictures --recipe vtape/recipe.json --out vtape/vtape_pictures.s
   python -I tools/pack_build.py card --recipe vtape/recipe.json --out vtape/vtape_card.s --display <your copy of content/display>
   cp vtape/vtape_table.s vtape/vtape_pictures.s vtape/vtape_card.s <this repository>/vtape/
   ```

4. Build and keep the result (this writes `built.json` and `vtape.pack` anew):

   ```bash
   python -I build.py --open-field ../open-field --display <your copy of content/display> --out out-new --update
   ```

Never edit `built.json` by hand.

A new place in the firmware takes its checksum from open-field's `tools/place_sum.py`, run on your own copy of OS 1.7.3+0's file. The firmware's bytes never go into the profile or anywhere in this repository.

A build on a computer is not a try on a unit. The README says what was tried where.
