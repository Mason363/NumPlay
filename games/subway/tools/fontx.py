#!/usr/bin/env python3
"""The French letters of the three fonts (Lilita One, as src/assets.c has them) -> src/fontx.h, for the language
builds only (tools/lang.py): each letter and its outlines (grown by 1, and 2 but in the small font, pixels all round
and one more below).

    python3 -I tools/fontx.py LilitaOne-Regular.ttf

Before writing, the font's ASCII letters are made again and checked against src/assets.c's. An accented letter
moves the pen as its letter without the accent does."""
import re
import sys
import unicodedata
from pathlib import Path

import numpy as np
from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFont

LETTERS = "ÀÂÄÇÉÈÊËÎÏÔÖÙÛÜŸŒàâäçéèêëîïôöùûüÿœ«»…’"
UP = 4
FONTS = (("big", 19, 2), ("mid", 12, 2), ("small", 8, 1))     # their cap heights in pixels, their thickest outline
ROOT = Path(__file__).resolve().parent.parent


def load(path, cap):
    for size in range(6, 400):
        f = ImageFont.truetype(path, size * UP)
        if -f.getbbox("H", anchor="ls")[1] >= cap * UP - UP // 2:
            return f
    raise SystemExit("size")


def glyph(f, ch, outline=0):
    """a letter's 4-bit coverage and its offset from the pen (None if blank)"""
    bb = f.getbbox(ch, anchor="ls")
    if bb[2] <= bb[0] or bb[3] <= bb[1]:
        return None
    pad = (2 + outline + 1) * UP
    x0, y0 = pad - bb[0], pad - bb[1]
    x0 += (-x0) % UP
    y0 += (-y0) % UP
    w, h = x0 + bb[2] + pad, y0 + bb[3] + pad
    w += (-w) % UP
    h += (-h) % UP
    im = Image.new("L", (w, h), 0)
    ImageDraw.Draw(im).text((x0, y0), ch, font=f, fill=255, anchor="ls")
    a = np.asarray(im).astype(np.float32) / 255
    if outline:
        r = outline * UP
        g = np.zeros_like(a)
        for dy in range(-r, r + 1):
            for dx in range(-r, r + 1):
                if dx * dx + dy * dy <= r * r + r:
                    g = np.maximum(g, np.roll(np.roll(a, dy, 0), dx, 1))
        a = np.maximum(g, np.roll(g, UP, 0))
    a = a.reshape(h // UP, UP, w // UP, UP).mean(axis=(1, 3))
    q = np.clip(np.round(a * 15), 0, 15).astype(np.uint8)
    ys, xs = np.nonzero(q)
    if not len(ys):
        return None
    return q[ys.min():ys.max() + 1, xs.min():xs.max() + 1], xs.min() - x0 // UP, ys.min() - y0 // UP


def packed(q):
    flat = q.flatten().tolist()
    if len(flat) % 2:
        flat.append(0)
    return bytes(flat[i] | flat[i + 1] << 4 for i in range(0, len(flat), 2))


def table(src, name):
    rows = re.search(r"%s\[\d+\] = \{(.*?)\};" % name, src, re.S).group(1)
    return [[int(v) for v in r.split(",")] for r in re.findall(r"\{([^{}]*)\}", rows)]


def main(ttf):
    src = (ROOT / "src" / "assets.c").read_text()
    cmap = TTFont(ttf).getBestCmap()
    out = ["/* Made by tools/fontx.py: the fonts' French letters (Lilita One by Juan Montoreano, SIL Open Font",
           " * License 1.1), for the language builds. */",
           f"#define FX_N {len(LETTERS)}",
           "static const uint16_t fx_codes[FX_N] = {" + ", ".join("0x%X" % ord(c) for c in LETTERS) + "};"]
    for font, cap, most in FONTS:
        f = load(ttf, cap)
        adv = {chr(32 + i): g[4] for i, g in enumerate(table(src, f"font_{font}_glyphs"))}
        # (the ASCII letters as assets.c has them)
        for name, t in [(f"font_{font}", 0)] + [(f"font_{font}_o{k}", k) for k in range(1, most + 1)]:
            data = bytes(int(v) for v in re.search(r"%s_data\[\d+\] = \{(.*?)\};" % name, src, re.S).group(1).split(",") if v.strip())
            for i, (w, h, x, y, _, off) in enumerate(table(src, name + "_glyphs")):
                g = glyph(f, chr(32 + i), t)
                if g is None:
                    assert w == 0, chr(32 + i)
                    continue
                q, ox, oy = g
                assert (q.shape[1], q.shape[0], ox, oy) == (w, h, x, y) and packed(q) == data[off:off + len(packed(q))], (name, chr(32 + i))
        for name, t in [(f"fx_{font}", 0)] + [(f"fx_{font}_o{k}", k) for k in range(1, most + 1)]:
            data, glyphs = bytearray(), []
            for c in LETTERS:
                base = unicodedata.normalize("NFD", c)[0]
                a = adv[base] if base in adv else max(1, round(f.getlength(c) / UP))
                g = glyph(f, c, t)
                assert ord(c) in cmap and g is not None, c
                q, ox, oy = g
                glyphs.append((q.shape[1], q.shape[0], ox, oy, a, len(data)))
                data += packed(q)
            out.append(f"static const uint8_t {name}_data[{len(data)}] = {{")
            out += ["  " + ",".join(str(b) for b in data[i:i + 24]) + "," for i in range(0, len(data), 24)]
            out.append("};")
            out.append(f"static const Glyph {name}_glyphs[FX_N] = {{")
            out += ["  {%d, %d, %d, %d, %d, %d}," % g for g in glyphs]
            out.append("};")
    (ROOT / "src" / "fontx.h").write_text("\n".join(out) + "\n")
    print("src/fontx.h:", len(LETTERS), "letters")


if __name__ == "__main__":
    main(sys.argv[1])
