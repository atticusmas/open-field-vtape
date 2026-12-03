"""Draws thumbs/vtape.png, the install page's tile picture for vtape.

Line art on a transparent background, 300 x 240 (5:4), for the light page
(the page inverts lightness in dark mode). Drawn from scratch in the style of
the tape list: the deck's header and the list's header, a reel-to-reel deck,
the list of tapes with one row highlighted and more rows below the slots,
and the four keys' pills under it. Colours are the Field's screen palette.

    python3 make.py            (needs Pillow)
"""

import os
from PIL import Image, ImageDraw

K = 4                      # drawn at 4x, then reduced: smooth lines
W, H = 300, 240
RED = (0xE5, 0x28, 0x17, 255)
OCHRE = (0x8A, 0x65, 0x3C, 255)
BLUE = (0x3C, 0x60, 0x87, 255)
GREY = (0xA2, 0xA4, 0xA6, 255)
INK = (0x00, 0x00, 0x05, 255)
LINE = 3


def s(v):
    return int(round(v * K))


def line(d, pts, col, w=LINE):
    d.line([(s(x), s(y)) for x, y in pts], fill=col, width=s(w), joint="curve")
    for x, y in (pts[0], pts[-1]):
        r = w / 2
        d.ellipse([s(x - r), s(y - r), s(x + r), s(y + r)], fill=col)


def ring(d, cx, cy, r, col, w=LINE):
    d.ellipse([s(cx - r), s(cy - r), s(cx + r), s(cy + r)], outline=col, width=s(w))


def dot(d, cx, cy, r, col):
    d.ellipse([s(cx - r), s(cy - r), s(cx + r), s(cy + r)], fill=col)


def pill(d, x0, y0, x1, y1, col, fill=True, w=LINE):
    box = [s(x0), s(y0), s(x1), s(y1)]
    rad = s((y1 - y0) / 2)
    if fill:
        d.rounded_rectangle(box, rad, fill=col)
    else:
        d.rounded_rectangle(box, rad, outline=col, width=s(w))


def reel(d, cx, cy):
    ring(d, cx, cy, 27, INK)
    ring(d, cx, cy, 8, INK)
    for dx, dy in ((0, -16), (14, 8), (-14, 8)):
        dot(d, cx + dx, cy + dy, 4.5, INK)


def main():
    im = Image.new("RGBA", (W * K, H * K), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)

    # the two headers: the deck's (blue) and the list's (ochre)
    d.rounded_rectangle([s(12), s(12), s(142), s(30)], s(5), fill=BLUE)
    d.rounded_rectangle([s(158), s(12), s(288), s(30)], s(5), fill=OCHRE)

    # the deck: two reels, the tape over the head
    d.rounded_rectangle([s(14), s(44), s(140), s(196)], s(12), outline=INK, width=s(LINE))
    reel(d, 46, 88)
    reel(d, 108, 88)
    line(d, [(19, 92), (34, 150), (60, 162), (94, 162), (120, 150), (135, 92)], INK)
    d.rounded_rectangle([s(62), s(156), s(92), s(176)], s(3), fill=INK)

    # the list: TE's slots, then more rows under them, one highlighted
    xl, y0, step = 170, 50, 17
    lengths = [84, 100, 70, 92, 78, 104, 66, 88, 74]
    sel = 6
    for i, ln in enumerate(lengths):
        y = y0 + i * step
        if i == sel:
            d.rectangle([s(164), s(y - 7), s(288), s(y + 7)], fill=RED)
            continue
        line(d, [(xl, y), (xl + ln, y)], INK if i < 8 else GREY, 4)
    # the scroll bar, as TE's list has
    line(d, [(160, 42), (160, 202)], GREY, 2)
    line(d, [(160, 104), (160, 164)], BLUE, 4)

    # the four keys' pills: name, load, new, delete
    for x, col in ((12, BLUE), (84, OCHRE), (156, GREY), (228, RED)):
        pill(d, x, 214, x + 60, 230, col)

    out = im.resize((W, H), Image.LANCZOS)
    out.save(os.path.join(os.path.dirname(os.path.abspath(__file__)), "vtape.png"), optimize=True)


if __name__ == "__main__":
    main()
