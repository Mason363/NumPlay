#!/usr/bin/env python3
"""The French letters of src/data.bin's fonts -> src/fontx.h, for the language builds only (tools/lang.py).

    python3 -I tools/fontx.py

The fonts are tools/pack.py's (DejaVu, at the same sizes): before writing, their ASCII letters are drawn again and
checked against data.bin's, byte for byte. Each letter: advance, width, height, x and y from the top of the line,
then where its 4-bit alpha rows start (pack.py's way)."""
import os
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pack as P  # noqa: E402

LETTERS = "ÀÂÄÇÉÈÊËÎÏÔÖÙÛÜŸŒàâäçéèêëîïôöùûüÿœ«»’…"
OUT = os.path.join(HERE, "..", "src", "fontx.h")


def fonts():
    """pack.py's, in FONT_* order"""
    return [P.font(11, bold=True, mono=True), P.font(17, mono=True), P.font(11), P.font(24, bold=True),
            P.font(40, serif=True), P.font(14, serif=True)]


def letter(f, ch):
    adv = int(round(f.getlength(ch)))
    box = f.getbbox(ch)
    im = Image.new("L", (box[2] - box[0], box[3] - box[1]))
    ImageDraw.Draw(im).text((-box[0], -box[1]), ch, font=f, fill=255)
    return adv, im.width, im.height, box[0], box[1], P.nibbles(P.to4(np.asarray(im)))


def main():
    fs = fonts()
    data = open(os.path.join(HERE, "..", "src", "data.bin"), "rb").read()
    sec = struct.unpack_from("<I", data, 8 + 4 * P.SECTIONS.index("FONTS"))[0]
    packed = P.pack_fonts([P.ttf_font(f) for f in fs])
    if data[sec:sec + len(packed)] != packed:
        sys.exit("fontx: the fonts differ from data.bin's (pack.py changed?)")
    rows, glyphs = bytearray(), []
    for f in fs:
        g = []
        for ch in LETTERS:
            adv, w, h, x, y, r = letter(f, ch)
            g.append(f"{{{adv},{w},{h},{x},{y},{len(rows)}}}")
            rows += r
        glyphs.append("  {" + ",".join(g) + "},")
    out = ["/* The French letters of src/data.bin's fonts, for the language builds (tools/fontx.py: do not edit). */",
           "#define FX_N %d" % len(LETTERS),
           "typedef struct { uint8_t adv, w, h; int8_t x, y; uint16_t rows; } fx_glyph;",
           "static const uint16_t fx_codes[FX_N] = {%s};" % ",".join(str(ord(c)) for c in LETTERS),
           "static const fx_glyph fx_glyphs[%d][FX_N] = {" % len(fs), *glyphs, "};",
           "static const uint8_t fx_rows[%d] = {" % len(rows)]
    for i in range(0, len(rows), 32):
        out.append("  " + ",".join(str(b) for b in rows[i:i + 32]) + ",")
    out.append("};")
    open(OUT, "w").write("\n".join(out) + "\n")
    print(f"fontx.h: {len(LETTERS)} letters in {len(fs)} fonts, {len(rows)} bytes")


if __name__ == "__main__":
    main()
