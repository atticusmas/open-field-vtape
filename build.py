#!/usr/bin/env python3
"""Build vtape.pack with open-field's tools and headers, and hold it to the kept file.

  python -I build.py --open-field <your checkout of open-field> [--display <folder>] [--out out] [--update]

Run it from anywhere. It needs a checkout of open-field that has the commit open-field.json names, and the toolchain
in that checkout's folder open-xy/ (open-field's docs/build.md says how to get it), or where --open-xy names it. It
needs no firmware file and reads none.

vtape is built as any pack by someone else is: with open-field's tools/, its linker scripts and the base's card
header, and nothing else of open-field. They are taken out of the commit open-field.json names, never out of the
checkout's working files, so the same sources give the same bytes whatever the checkout stands at. vtape's own
profile of OS 1.7.3 (vtape/profile.json: its thirteen places, each with its checksum) is in this repository.

What it does:

  1. makes a work folder, <out>/work: the tools, the linker scripts and the header of that commit, a link to the
     toolchain, and the folder vtape/ beside them;
  2. makes vtape's table of places again from vtape/profile.json (tools/table_build.py) and its directory of
     pictures from vtape/recipe.json (tools/pack_build.py pictures), and holds each to the file in vtape/;
  3. with --display (a copy of your unit's own content/display, kept outside this repository): makes the card again
     (tools/pack_build.py card), which holds vtape's picture tapebrowser.svg to the unit's own, and holds the card to
     vtape/vtape_card.s. Without it, the card in vtape/ is used as it is;
  4. builds the pack (tools/pack_build.py build3) and checks it (tools/pack_build.py check): a name the pack wants
     that no pack offers (a compiler's helper) would leave it out on a unit, so that stops the build;
  5. holds the result to built.json and to vtape.pack at the top of this repository.

Answers 0 when the file is the kept one, 1 when it is not, 2 when it could not build. It writes only under the folder
--out names, which must be new or empty, and, with --update, built.json and vtape.pack.

Standard library only. Adapted from the build.py of open-field-packs (https://github.com/LaP0573/open-field-packs, MIT,
Copyright (c) 2026 open-field contributors), for one pack, its card, its table and its pictures.
"""

import argparse
import hashlib
import io
import json
import os
import re
import subprocess
import sys
import tarfile

sys.dont_write_bytecode = True
ROOT = os.path.dirname(os.path.abspath(__file__))
KEPT = os.path.join(ROOT, "built.json")
NAMED = os.path.join(ROOT, "open-field.json")
PACK = "vtape"


class Problem(Exception):
    pass


def read(path):
    with open(path, "rb") as f:
        return f.read()


def read_json(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def taken_from_open_field(checkout, named, work):
    """The tools, the linker scripts and the named headers of the named commit, written into work."""
    commit = named["commit"]
    there = subprocess.run(["git", "-C", checkout, "cat-file", "-e", commit + "^{commit}"], capture_output=True)
    if there.returncode:
        raise Problem("%s has no commit %s of open-field: run git fetch there" % (checkout, commit))
    paths = ["tools", "linker"] + named["headers"]
    done = subprocess.run(["git", "-C", checkout, "-c", "core.autocrlf=false", "archive", "--format=tar", commit, "--"] + paths,
                          capture_output=True)
    if done.returncode:
        raise Problem("git archive of open-field: %s" % done.stderr.decode("utf-8", "replace").strip())
    with tarfile.open(fileobj=io.BytesIO(done.stdout)) as archive:
        archive.extractall(work, **({"filter": "data"} if hasattr(tarfile, "data_filter") else {}))      # git's own archive


def put_toolchain(source, work):
    for part in ("tooling", os.path.join("local", "toolchain")):
        if not os.path.isdir(os.path.join(source, part)):
            raise Problem("%s is not there: open-field's docs/build.md says how to get the toolchain" % os.path.join(source, part))
    os.symlink(os.path.abspath(source), os.path.join(work, "open-xy"))


def put_pack(work):
    target = os.path.join(work, PACK)
    os.makedirs(target)
    for name in sorted(os.listdir(os.path.join(ROOT, PACK))):
        if os.path.isfile(os.path.join(ROOT, PACK, name)):
            with open(os.path.join(target, name), "wb") as f:
                f.write(read(os.path.join(ROOT, PACK, name)))


def run(work, words, log):
    log.write("\n$ python -I %s\n" % " ".join(words))
    log.flush()
    done = subprocess.run([sys.executable, "-I", "-B"] + words, cwd=work, stdout=log, stderr=subprocess.STDOUT)
    if done.returncode:
        raise Problem("%s answered %d: %s says why" % (" ".join(words[:2]), done.returncode, log.name))


def held(work, made, kept, how):
    if read(os.path.join(work, made)) != read(os.path.join(ROOT, PACK, kept)):
        raise Problem("%s/%s is not what %s gives: make it again (BUILDING.md)" % (PACK, kept, how))


def build(named, work, log, display):
    """The pack's bytes."""
    recipe = PACK + "/recipe.json"
    profile = PACK + "/profile.json"
    # the table of places: table_build.py writes it beside the profile, so it is made in a copy of the folder
    os.makedirs(os.path.join(work, "made"))
    run(work, ["tools/table_build.py", "--profile", profile, "--all"], log)
    held(work, PACK + "/vtape_table.s", "vtape_table.s", "vtape/profile.json")
    run(work, ["tools/pack_build.py", "pictures", "--recipe", recipe, "--out", "made/pictures.s"], log)
    held(work, "made/pictures.s", "vtape_pictures.s", "vtape/recipe.json")
    if display:
        run(work, ["tools/pack_build.py", "card", "--recipe", recipe, "--out", "made/card.s", "--display", display], log)
        held(work, "made/card.s", "vtape_card.s", "vtape/recipe.json")
    out = os.path.join(work, "built", PACK + ".pack")
    os.makedirs(os.path.dirname(out))
    run(work, ["tools/pack_build.py", "build3", "--recipe", recipe, "--profile", profile, "--out", out], log)
    checked = subprocess.run([sys.executable, "-I", "-B", "tools/pack_build.py", "check", "--pack", out], cwd=work,
                             capture_output=True, text=True)
    log.write("\n$ python -I tools/pack_build.py check --pack %s\n%s%s" % (out, checked.stdout, checked.stderr))
    if checked.returncode:
        raise Problem("tools/pack_build.py check answered %d: %s says why" % (checked.returncode, log.name))
    for line in checked.stdout.splitlines():
        if line.startswith("wants:"):
            unknown = [w.strip() for w in line[len("wants:"):].split(",") if w.strip() and not w.strip().startswith("op1f_")]
            if unknown:
                raise Problem("the pack wants names no pack offers: %s" % ", ".join(unknown))
    return read(out), checked.stdout


def room_of(check):
    """The pack room on a unit: the body and the lists, as the check reports them; None when it says neither."""
    found = {k: int(v) for k, v in re.findall(r'"(body_bytes|lists_bytes)": (\d+)', check)}
    if len(found) != 2:
        return None
    return "room: %d bytes of pack room (body %d + lists %d)" % (found["body_bytes"] + found["lists_bytes"], found["body_bytes"], found["lists_bytes"])


def hold(data, out, update, check):
    record = read_json(KEPT)
    name = PACK + ".pack"
    with open(os.path.join(out, name), "wb") as f:
        f.write(data)
    facts = {"bytes": len(data), "sha256": hashlib.sha256(data).hexdigest()}
    top = os.path.join(ROOT, name)
    before = read(top) if os.path.isfile(top) else None
    if record["files"].get(name) == facts and before == data:
        word = "the same"
    elif update:
        record["files"][name] = facts
        with open(top, "wb") as f:
            f.write(data)
        with open(KEPT, "w", encoding="utf-8", newline="\n") as f:
            f.write(json.dumps(record, indent=1) + "\n")
        word = "updated"
    else:
        word = "DIFFERS"
    print("%-9s %-10s %8d bytes  %s" % (word, name, facts["bytes"], facts["sha256"]))
    room = room_of(check)
    if room:
        print(room)
    return 1 if word == "DIFFERS" else 0


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--open-field", required=True, help="a checkout of open-field that has the commit open-field.json names")
    ap.add_argument("--open-xy", help="the toolchain's folder (default: open-xy in that checkout)")
    ap.add_argument("--display", help="a copy of your unit's content/display, outside this repository: the card is made again and held")
    ap.add_argument("--out", default=os.path.join(ROOT, "out"), help="the folder to build in (new or empty; default: out beside this file)")
    ap.add_argument("--update", action="store_true", help="keep what was built: built.json and vtape.pack written anew")
    args = ap.parse_args(argv)
    args.open_field = os.path.abspath(args.open_field)
    out = os.path.abspath(args.out)
    if os.path.isdir(out) and os.listdir(out):
        print("error: %s is not empty: this tool overwrites nothing there" % out)
        return 2
    try:
        named = read_json(NAMED)
        work = os.path.join(out, "work")
        os.makedirs(work)
        taken_from_open_field(args.open_field, named, work)
        put_toolchain(args.open_xy or os.path.join(args.open_field, "open-xy"), work)
        put_pack(work)
        display = os.path.abspath(args.display) if args.display else None
        if display and not os.path.isdir(display):
            raise Problem("%s is not a folder" % display)
        with open(os.path.join(out, "build.log"), "w", encoding="utf-8") as log:
            data, check = build(named, work, log, display)
        if not display:
            print("note: the card in vtape/ was used as it is (no --display)")
        return hold(data, out, args.update, check)
    except (Problem, OSError, KeyError, ValueError) as problem:
        print("error: %s" % problem)
        return 2


if __name__ == "__main__":
    sys.exit(main())
