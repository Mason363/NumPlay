#!/usr/bin/env python3
"""The French letters of src/data.bin's fonts -> src/fontx.h, for the language builds only (tools/lang.py).

    python3 -I tools/fontx.py REF

REF is pack.py's (its fonts/): before writing, the fonts' ASCII letters are made again and checked against
data.bin's, byte for byte. Each letter as pack.py's Glyph, its 4-bit rows from where fx_bits starts."""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pack as P  # noqa: E402
from PIL import Image, ImageDraw, ImageFont  # noqa: E402

LETTERS = "ÀÂÄÇÉÈÊËÎÏÔÖÙÛÜŸŒàâäçéèêëîïôöùûüÿœ«»’…"
FONTS = [("LiberationSans-Regular.ttf", 10), ("LiberationSans-Bold.ttf", 11), ("LiberationSans-Bold.ttf", 14),
         ("LiberationSans-Bold.ttf", 24)]
OUT = os.path.join(HERE, "..", "src", "fontx.h")


def letter(path, size, ch):
    """as pack.make_font makes each letter"""
    f = ImageFont.truetype(path, size)
    asc, _ = f.getmetrics()
    bb = f.getbbox(ch)
    adv = round(f.getlength(ch))
    w, h = bb[2] - bb[0], bb[3] - bb[1]
    im = Image.new("L", (w, h), 0)
    ImageDraw.Draw(im).text((-bb[0], -bb[1]), ch, font=f, fill=255)
    data = bytes(v * 15 // 255 for v in im.tobytes())
    packed = bytes((data[i] << 4) | (data[i + 1] if i + 1 < len(data) else 0) for i in range(0, len(data), 2))
    return w, h, bb[0], bb[1] - asc, adv, packed


def main():
    fdir = os.path.join(sys.argv[1] if len(sys.argv) > 1 else ".", "fonts")
    data = open(os.path.join(HERE, "..", "src", "data.bin"), "rb").read()
    npics, nfonts = struct.unpack_from("<II", data, 4)
    offs = [struct.unpack_from("<I", data, 16 + 4 * (npics + k))[0] for k in range(nfonts)]
    bits, rows = bytearray(), []
    for k, (name, size) in enumerate(FONTS):
        path = os.path.join(fdir, name)
        ascii_ = P.make_font(path, size)
        if data[offs[k]:offs[k] + len(ascii_)] != ascii_:
            sys.exit("fontx: font %d differs from data.bin's (pack.py changed?)" % k)
        g = []
        for ch in LETTERS:
            w, h, x, y, adv, r = letter(path, size, ch)
            g.append("{%d,%d,%d,%d,%d,0,0,%d}" % (w, h, x, y, adv, len(bits)))
            bits += r
        rows.append("  {" + ",".join(g) + "},")
    out = ["/* The French letters of src/data.bin's fonts, for the language builds (tools/fontx.py: do not edit). */",
           "#define FX_N %d" % len(LETTERS),
           "static const uint16_t fx_codes[FX_N] = {%s};" % ",".join(str(ord(c)) for c in LETTERS),
           "static const Glyph fx_glyphs[%d][FX_N] = {" % len(FONTS), *rows, "};",
           "static const uint8_t fx_bits[%d] = {" % len(bits)]
    for i in range(0, len(bits), 32):
        out.append("  " + ",".join(str(b) for b in bits[i:i + 32]) + ",")
    out.append("};")
    open(OUT, "w").write("\n".join(out) + "\n")
    print("src/fontx.h: %d letters, %d fonts, %d bytes" % (len(LETTERS), len(FONTS), len(bits)))


if __name__ == "__main__":
    main()
