#!/usr/bin/env python3 -I
"""vtlib.py: vtape 1's small files, read and made on the Mac (for tests only).

  vtlib.py show DISK                       what the library on a disk folder holds
  vtlib.py make DISK --slot S --tapes A,B  a library made offline on a disk folder (the plain emulator's layout): the
                                           library's slot is tape S (1..8); each tape named (1..8) becomes a library
                                           tape, its audio copied from that tape's partition into a file with the
                                           chunks packed from 0 (the map rewritten to match); --cur N puts library
                                           tape N into the slot (its three small files in the slot's place, the unit
                                           tape's kept as t00.*)
  vtlib.py bad DISK KIND                   damages the tape in the slot: type (the document's tape type -1),
                                           noraw (the audio file removed), shortraw (cut to 100,000 bytes),
                                           shortdoc (the document cut to 40 bytes), shortmap (the map cut to 100 bytes),
                                           nodoc (the document removed)
"""
import json, os, struct, sys
LIB_MOST, LABEL = 16, 16
CUR_MAGIC, LIB_MAGIC = 0x43545656, 0x324c5456
def sum_of(b):
    s = 0x9e3779b9
    for i, x in enumerate(b): s = (((s << 5) | (s >> 27)) & 0xffffffff) ^ ((x + 0x7f4a7c15 + i) & 0xffffffff)
    return s
def V(d, *p): return os.path.join(d, 'user', 'pf', 'vtape', *p)
def U(d, *p): return os.path.join(d, 'user', *p)
def rd(p):
    try: return open(p, 'rb').read()
    except OSError: return None
def cur_get(d):
    b = rd(V(d, 'cur.bin'))
    if not b or len(b) != 16: return None
    m, slot, cur, s = struct.unpack('<4I', b)
    return (slot, cur) if m == CUR_MAGIC and s == sum_of(b[:12]) else None
def cur_put(d, slot, cur):
    b = struct.pack('<3I', CUR_MAGIC, slot, cur); open(V(d, 'cur.bin'), 'wb').write(b + struct.pack('<I', sum_of(b)))
def lib_get(d):
    b = rd(V(d, 'lib.bin'))
    if not b or len(b) != 8 + 24 * (LIB_MOST + 1) or struct.unpack('<I', b[:4])[0] != LIB_MAGIC or struct.unpack('<I', b[-4:])[0] != sum_of(b[:-4]): return None
    out = []
    for n in range(LIB_MOST + 1):
        used, typ, strikes, _, secs, _ = struct.unpack('<4B2H', b[4 + 24 * n: 12 + 24 * n])
        out.append(dict(used=used, type=typ, strikes=strikes, secs=secs, label=b[12 + 24 * n: 28 + 24 * n].split(b'\0')[0].decode('latin-1')))
    return out
def lib_put(d, lib):
    b = struct.pack('<I', LIB_MAGIC)
    for e in lib: b += struct.pack('<4B2H', e['used'], e['type'], e['strikes'], 0, e['secs'], 0) + e['label'].encode('latin-1')[:15].ljust(16, b'\0')
    open(V(d, 'lib.bin'), 'wb').write(b + struct.pack('<I', sum_of(b)))
def chunks_of(mapbytes): return sorted(set(c for c in struct.unpack('<3876H', mapbytes[4:7756]) if c != 0xffff))
def secs_of(js):
    try: doc = json.loads(js)
    except Exception: return 0
    stops = [c.get('stop', 0) for k in ('clips', 'op1f_clips') for c in (doc.get(k) or []) if isinstance(c, dict)]
    return min(360, max(stops) // 44100) if stops else 0
def show(d):
    c, lib = cur_get(d), lib_get(d)
    print('cur.bin: %s' % ('slot %d (tape %d), the library\'s tape %d in it' % (c[0], c[0] + 1, c[1]) if c else 'none'))
    for name in ('arm.bin', 'sw.bin', 'sw.bad', 'fb.bin'):
        if os.path.exists(V(d, name)): print('  %s is there (%d bytes)' % (name, os.path.getsize(V(d, name))))
    if not lib: print('lib.bin: none'); return
    for n, e in enumerate(lib):
        if not e['used']: continue
        raw = V(d, 't%02d.raw' % n); size = os.path.getsize(raw) if os.path.exists(raw) else -1
        try: blocks = os.stat(raw).st_blocks * 512 if size >= 0 else -1
        except OSError: blocks = -1
        files = ' '.join('%s:%s' % (t, os.path.getsize(V(d, 't%02d.%s' % (n, t))) if os.path.exists(V(d, 't%02d.%s' % (n, t))) else '-') for t in ('json', 'map', 'ext'))
        print('  tape %2d %-16s type %d, %3d s, strikes %d; audio file %d bytes (%d on the host); %s' % (n, repr(e['label']), e['type'], e['secs'], e['strikes'], size, blocks, files))
def make(d, slot, tapes, cur):
    os.makedirs(V(d), exist_ok=True)
    idx = json.load(open(U(d, 'tape_index.json')))
    rows = idx if isinstance(idx, list) else idx.get('tapes', [])
    lib = [dict(used=0, type=0, strikes=0, secs=0, label='') for _ in range(LIB_MOST + 1)]
    lib[0] = dict(used=1, type=0, strikes=0, secs=secs_of(rd(U(d, 'tape%02d.json' % slot))), label=str(rows[slot - 1].get('label', 'tape %d' % slot))[:15])
    img = open(os.path.join(d, '.emmc.img'), 'rb')
    for n, t in enumerate(tapes, 1):
        m = rd(U(d, 'tape%02d_map.bin' % t)); js = rd(U(d, 'tape%02d.json' % t))
        cs = chunks_of(m); new = {c: i for i, c in enumerate(cs)}
        words = [new.get(c, 0xffff) for c in struct.unpack('<3876H', m[4:7756])]
        open(V(d, 't%02d.map' % n), 'wb').write(m[:4] + struct.pack('<3876H', *words))
        open(V(d, 't%02d.json' % n), 'wb').write(js)
        open(V(d, 't%02d.ext' % n), 'wb').write(b'')
        with open(V(d, 't%02d.raw' % n), 'wb') as f:
            for c in cs:
                img.seek(((4 + t - 1) << 30) + (c << 17)); f.write(img.read(1 << 17))
        lib[n] = dict(used=1, type=0, strikes=0, secs=secs_of(js), label=('copy of %d' % t))
        print('library tape %d: tape %d\'s %d chunks, %d s' % (n, t, len(cs), lib[n]['secs']))
    lib_put(d, lib)
    if cur:
        for tail, lt in (('.json', 'json'), ('_map.bin', 'map')):
            open(V(d, 't00.' + lt), 'wb').write(rd(U(d, 'tape%02d%s' % (slot, tail))))
            open(U(d, 'tape%02d%s' % (slot, tail)), 'wb').write(rd(V(d, 't%02d.%s' % (cur, lt))))
        ext = rd(U(d, 'tape%02d_ext.bin' % slot)); open(V(d, 't00.ext'), 'wb').write(ext or b'')
        if ext is not None: os.remove(U(d, 'tape%02d_ext.bin' % slot))
        rows[slot - 1]['label'] = lib[cur]['label']
        for i, r in enumerate(rows): r['active'] = (i == slot - 1)
        json.dump(idx, open(U(d, 'tape_index.json'), 'w'), separators=(',', ':'))
        import time                      # the files kept aside get a time of their own: a copy of the disk made by size and time
        for n_, back in (('t00.json', 100), ('t00.map', 100), ('t00.ext', 100), ('t%02d.json' % cur, 200), ('t%02d.map' % cur, 200)):   # (rsync -a) must see a rename of one over another
            os.utime(V(d, n_), (time.time() - back, time.time() - back))
    cur_put(d, slot - 1, cur)
def bad(d, kind):
    slot, cur = cur_get(d)
    doc, mp, raw = U(d, 'tape%02d.json' % (slot + 1)), U(d, 'tape%02d_map.bin' % (slot + 1)), V(d, 't%02d.raw' % cur)
    if kind == 'type':
        js = rd(doc).decode('latin-1'); assert '"tape_type":0' in js; open(doc, 'w').write(js.replace('"tape_type":0', '"tape_type":-1'))
    elif kind == 'noraw': os.remove(raw)
    elif kind == 'shortraw': open(raw, 'r+b').truncate(100000)
    elif kind == 'shortdoc': open(doc, 'r+b').truncate(40)
    elif kind == 'nodoc': os.remove(doc)
    elif kind == 'shortmap': open(mp, 'r+b').truncate(100)
    else: raise SystemExit('no such kind')
    print('damaged (%s): slot %d holds the library\'s tape %d' % (kind, slot, cur))
if __name__ == '__main__':
    a = sys.argv[1:]
    if a[:1] == ['show']: show(a[1])
    elif a[:1] == ['make']:
        slot = int(a[a.index('--slot') + 1]); tapes = [int(x) for x in a[a.index('--tapes') + 1].split(',') if x]
        make(a[1], slot, tapes, int(a[a.index('--cur') + 1]) if '--cur' in a else 0)
    elif a[:1] == ['bad']: bad(a[1], a[2])
    elif a[:1] == ['guard']:      # guard KIND DISK: a library on slot 6 with tape 7's copy in the slot, then damaged (KIND none: not)
        make(a[2], 6, [7], 1)
        if a[1] != 'none': bad(a[2], a[1])
    elif a[:1] == ['lib']:        # lib SLOT TAPES CUR DISK
        make(a[4], int(a[1]), [int(x) for x in a[2].split(',') if x], int(a[3]))
    else: print(__doc__)
