#!/usr/bin/env python3
"""vtape's keyboard map (tapebrowser.svg.make): TE's own tape list, whole, with the map of the keybed's letters in front
of its last tag.

  OPEN_FIELD=<checkout> python3 -I tools/vtape_face.py make DISPLAY           writes vtape/tapebrowser.svg.make
  OPEN_FIELD=<checkout> python3 -I tools/vtape_face.py made OUT.svg DISPLAY   the picture the unit makes (never into a repository)

`display` is a copy of the unit's own content/display (or the folder UNIT_DISPLAY names), kept outside this repository.
The picture is a set of instructions of the second kind (open-field's docs/base.md): the unit copies its own
tapebrowser.svg as it is, so every part the tape list looks for is there, and before the last tag comes one group of
ours, vk_map, hidden at the start. vtape.cpp shows it while TE's name entry takes keys:
  vk_map    a black panel over the reels and the tape's details (x 0..282, y 28..196), and the 24 keys of the keybed
            in one row, white and black, in the unit's palette
  vk_l0     the letters a..x on the keys (pitch order, F3 = a), and the line about shift
  vk_l1     shift's layer: 1..0 on the first ten white keys; y z # - and the space on the first five black keys
  vk_hot    a bar in the cursor's ochre under the first key: vtape.cpp moves it under the key last typed
Every letter is a glyph of the unit's own font (op_font_34.svg), copied by reference into a group of ours that places
and scales it, in a colour of the unit's palette. Nothing of either picture is written anywhere but `made`'s output.
"""
import os, re, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent.parent              # this repository
OPEN_FIELD = os.environ.get('OPEN_FIELD')                  # a checkout of open-field: its tools/picture_map.py, picture_make.py
if not OPEN_FIELD:
    sys.exit('vtape_face: name a checkout of open-field in OPEN_FIELD (its tools/ are read)')
sys.path.insert(0, str(Path(OPEN_FIELD) / 'tools'))
sys.path.insert(0, str(Path(__file__).resolve().parent))  # te_compose.py and tefont.py, beside this file
import te_compose as tc

OUT_MAKE = Path(os.environ.get('VT_FACE_OUT') or (HERE / 'vtape' / 'tapebrowser.svg.make'))
STOCK = [('tapebrowser.svg', 92686, '1469bfab'),           # OS 1.7.3's own tape list: name, bytes, CRC-32
         ('op_font_34.svg', 31151, '060b80b6')]            # and its font
T_, F_ = 0, 1
BG, LIGHT, KEYDARK, OCHRE, GREY, INK = '#000005', '#CDD0C2', '#373D42', '#8A653C', '#A2A4A6', '#000005'
PANEL = (0, 28, 283, 197)                                  # x0, y0, x1, y1: over the reels and the tape's details
X0, Y0 = 6, 46                                             # the first white key's top-left
WW, WH, BW, BH = 19, 110, 13, 62                           # white key pitch and height, black key width and height
HOT_Y, HOT_H = Y0 + WH + 4, 4                              # the ochre bar under a key
HINT_Y = 178                                               # the line about shift
WHITE = [0, 2, 4, 6, 7, 9, 11]                             # F G A B C D E within an octave counted from F
BLACK = {1: 0, 3: 1, 5: 2, 8: 4, 10: 5}                    # a black key -> the white key it stands right of
S_WHITE, S_BLACK = 0.6, 0.5                                # the letters' sizes (the unit's text is 0.75)

# vtape.cpp's tables say the same: keep them together
PLAIN = 'abcdefghijklmnopqrstuvwx'                         # key i of 24 (F3 .. E5) types PLAIN[i]
WHITES = [o * 12 + k for o in range(2) for k in WHITE]     # the 14 white keys, left to right
BLACKS = [o * 12 + k for o in range(2) for k in sorted(BLACK)]
SHIFT = {}
for i, ch in enumerate('1234567890'):
    SHIFT[WHITES[i]] = ch
for i, ch in enumerate('yz#- '):
    SHIFT[BLACKS[i]] = ch

SHAPES = ('path', 'line', 'circle', 'polyline', 'polygon', 'rect', 'ellipse')


def f3(v):
    s = ('%.3f' % v).rstrip('0').rstrip('.')
    return '0' if s in ('-0', '') else s


def key_box(idx):
    """(x0, y0, x1, y1) of key idx (0..23) on the map."""
    octave, k = divmod(idx, 12)
    if k in WHITE:
        x = X0 + (octave * 7 + WHITE.index(k)) * WW
        return (x, Y0, x + WW - 2, Y0 + WH)
    x = X0 + (octave * 7 + BLACK[k] + 1) * WW - BW // 2 - 1
    return (x, Y0 - 1, x + BW - 1, Y0 + BH)


class Maker:
    def __init__(self, display):
        import tefont
        self.stock = tc.read_stock(display, STOCK)
        self.page = tc.Page(self.stock, STOCK)
        self.pic = tc.Pic(self.stock[F_])
        self.font = tefont.Font(svg=Path(display) / 'op_font_34.svg', kern=Path(display) / 'kerntable.json')
        self.nodes = {}
        for n in self.pic.walk():
            ch = tefont.decode_id(n.id) if n.id else None
            if ch is not None and ch not in self.nodes:
                self.nodes[ch] = n
        self.boxes = []

    def width(self, text, s):
        return self.font.width(text, scale=s)

    def word(self, text, x, top, colour, s):
        """The unit's letters, the first glyph's box-left at x and the letters' top at `top`, at size s."""
        c = self.font.cal
        items, width = self.font.layout(text, s)
        k = s / c['scale']
        p = self.page
        chars = [ch for ch in text if ch != ' ']
        for (g, pen), ch in zip(items, chars):
            node = self.nodes[ch]
            ox = x + c['dx'] * k + pen - g.box[0] * s
            oy = top + c['dy'] * k - g.top * s
            p.a('<g transform="matrix(%s,0,0,%s,%s,%s)">' % (f3(s), f3(s), f3(ox), f3(oy)))
            leaves = [n for n in self.pic.walk(node) if not n.children and n.tag in SHAPES]
            leaves = [n for n in leaves if 'FFFF00' not in self.stock[F_][n.start:n.end]]
            for n in leaves:
                A = dict(re.findall(r'([\w:.-]+)\s*=\s*"([^"]*)"', self.stock[F_][n.start:n.end]))
                colours = {kk: colour for kk in ('fill', 'stroke') if A.get(kk, 'none').startswith('#')}
                values = {'stroke-width': f3(c['stroke'])} if 'stroke-width' in A else {}
                p.tag(F_, n.start, n.end, None, colours, values)
            p.a('</g>')
        self.boxes.append((text, (x - 1, top, x + width + 1, top + 20 * s)))
        return width

    def key_letter(self, idx, ch):
        x0, y0, x1, y1 = key_box(idx)
        white = (idx % 12) in WHITE
        if ch == ' ':                                       # the space: a little tray of ours, as a typewriter marks it
            cx, by = (x0 + x1) / 2.0, y1 - 8
            self.page.a(tc.path('M%s %sV%sH%sV%s' % (f3(cx - 4), f3(by - 3), f3(by), f3(cx + 4), f3(by - 3)), LIGHT, w=1.3))
            return
        s = S_WHITE if white else S_BLACK
        w = self.width(ch, s)
        x = x0 + ((x1 - x0) - w) / 2.0
        top = y1 - (20 * s + 6)
        self.word(ch, x, top, INK if white else LIGHT, s)


def build(display):
    m = Maker(display)
    p = m.page
    t = m.stock[T_]
    last = t.rindex('</svg')
    p.stretch(T_, 0, last)
    p.a('<g id="vk_map">')
    p.a('<rect fill="%s" x="%d" y="%d" width="%d" height="%d"/>' % (BG, PANEL[0], PANEL[1], PANEL[2] - PANEL[0], PANEL[3] - PANEL[1]))
    for idx in WHITES:
        x0, y0, x1, y1 = key_box(idx)
        p.a('<path fill="%s" d="%s"/>' % (LIGHT, tc.rounded(x0, y0, x1, y1, 2)))
    for idx in BLACKS:
        x0, y0, x1, y1 = key_box(idx)
        p.a('<path fill="%s" stroke="%s" stroke-width="1.3" d="%s"/>' % (KEYDARK, BG, tc.rounded(x0, y0, x1, y1, 2)))
    p.a('<g id="vk_l0">')
    for idx, ch in enumerate(PLAIN):
        m.key_letter(idx, ch)
    m.word('shift 1-0 y z # - space', X0, HINT_Y, GREY, 0.5)
    p.a('</g>')
    p.a('<g id="vk_l1">')
    for idx, ch in sorted(SHIFT.items()):
        m.key_letter(idx, ch)
    m.word('shift held', X0, HINT_Y, GREY, 0.5)
    p.a('</g>')
    x0, _, x1, _ = key_box(0)
    p.a('<g id="vk_hot"><path fill="%s" d="%s"/></g>' % (OCHRE, tc.rounded(x0, HOT_Y, x1, HOT_Y + HOT_H, 1)))
    p.a('</g>')
    p.stretch(T_, last, len(t))
    for text, box in m.boxes:
        if box[0] < PANEL[0] or box[2] > PANEL[2] or box[1] < PANEL[1] or box[3] > PANEL[3]:
            sys.exit('vtape_face: %r leaves the panel: %s' % (text, box))
    return p.instructions()


def main():
    if len(sys.argv) < 2 or sys.argv[1] not in ('make', 'made'):
        sys.exit(__doc__)
    arg = sys.argv[2] if sys.argv[1] == 'make' and len(sys.argv) > 2 else (sys.argv[3] if len(sys.argv) > 3 else None)
    display = tc.find_display(STOCK[0][0], arg)
    if display is None:
        if sys.argv[1] == 'make' and OUT_MAKE.is_file():
            print('vtape_face: no copy of the unit\'s content/display at hand: tapebrowser.svg.make kept as it is')
            return
        sys.exit('vtape_face: no copy of the unit\'s content/display (UNIT_DISPLAY)')
    ins = build(display)
    made = tc.made_picture(ins, display, 'vtape_face')
    if sys.argv[1] == 'made':
        Path(sys.argv[2]).write_bytes(made)
        print('made', sys.argv[2], len(made), 'bytes')
        return
    OUT_MAKE.write_bytes(ins)
    print('vtape_face: tapebrowser.svg.make %d bytes of instructions, the picture made %d bytes' % (len(ins), len(made)))


if __name__ == '__main__':
    main()
