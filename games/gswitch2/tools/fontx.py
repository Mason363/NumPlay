#!/usr/bin/env python3
"""The French letters of the game's fonts (Verdana, as tools/convert_assets.py makes them) -> src/assets/gs_fontx.h,
for the language builds only (tools/lang.py).

    python3 -I tools/fontx.py ASSETS

ASSETS is convert_assets.py's (the web build's assets/): before writing, the fonts' ASCII letters are made again
and checked against src/assets/gs_font_data.c's (their advances to a pixel)."""
import os
import re
import sys

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
LETTERS = "ÀÂÄÇÉÈÊËÎÏÔÖÙÛÜŸŒàâäçéèêëîïôöùûüÿœ«»’…"
# as convert_assets.build_fonts: tiny, small, medium, large
FONTS = (("verdanab", 8, 10, 90), ("verdanab", 9, 12, 105), ("verdanai", 13, 17, 100), ("verdanab", 14, 17, 110))
OUT = os.path.join(HERE, "..", "src", "assets", "gs_fontx.h")


def letter(font, line_h, thr, ch, pad=1):
    """as build_fonts makes each letter: (xoff, yoff, w, h, adv), its 1-bit rows (pad: room round it)"""
    adv = max(2, int(round(font.getlength(ch))))
    canvas = Image.new("L", (adv + 4 + 2 * pad, line_h + 2 + 2 * pad), 0)
    ImageDraw.Draw(canvas).text((pad, pad), ch, fill=255, font=font)
    bbox = canvas.getbbox()
    if bbox is None:
        return (0, 0, 0, 0, adv), b""
    x0, y0, x1, y1 = bbox
    assert pad == 1 or (x0 > 0 and y0 > 0 and x1 < canvas.width and y1 < canvas.height), ch + ": cut"
    gw, gh = x1 - x0, y1 - y0
    bits = bytearray()
    for yy in range(gh):
        for bx in range((gw + 7) // 8):
            byte = 0
            for bit in range(8):
                xx = bx * 8 + bit
                if xx < gw and canvas.getpixel((x0 + xx, y0 + yy)) >= thr:
                    byte |= 1 << (7 - bit)
            bits.append(byte)
    return (x0 - pad, y0 - pad, gw, gh, adv), bytes(bits)


def main():
    fdir = os.path.join(os.path.abspath(sys.argv[1]), "data")
    data = open(os.path.join(HERE, "..", "src", "assets", "gs_font_data.c")).read()
    bitmap = bytes(int(v, 16) for v in re.findall(r"0x([0-9A-F]{2})u", data.split("};")[0]))
    tables = re.findall(r"s_glyphs_\w+\[95\] = \{(.*?)\};", data, re.S)
    rows, out_bits = [], bytearray()
    for k, (name, size, line_h, thr) in enumerate(FONTS):
        path = os.path.join(fdir, name + ".ttf")
        font = ImageFont.truetype(path if os.path.exists(path) else path[:-4] + ".woff", size)
        want = [tuple(int(v) for v in g.split(",")) for g in re.findall(r"\{([^{}]*)\}", tables[k])]
        for code in range(32, 127):
            g, b = letter(font, line_h, thr, chr(code))
            w = want[code - 32]   # (the advance may round a pixel apart with another FreeType)
            if g[2] and (w[:4] != g[:4] or abs(w[4] - g[4]) > 1 or bitmap[w[5]:w[5] + len(b)] != b):
                sys.exit("fontx: font %d's %r is not gs_font_data.c's (convert_assets.py changed?)" % (k, chr(code)))
        gl = []
        for ch in LETTERS:
            g, b = letter(font, line_h, thr, ch, 4)
            assert g[2], ch + " is not in " + name
            gl.append("{%d,%d,%d,%d,%d,%d}" % (g + (len(out_bits),)))
            out_bits += b
        rows.append("  {" + ",".join(gl) + "},")
    out = ["/* The French letters of the game's fonts, for the language builds (tools/fontx.py: do not edit). */",
           "#define FX_N %d" % len(LETTERS),
           "static const uint16_t fx_codes[FX_N] = {%s};" % ",".join(str(ord(c)) for c in LETTERS),
           "static const GsGlyph fx_glyphs[%d][FX_N] = {" % len(FONTS), *rows, "};",
           "static const uint8_t fx_bits[%d] = {" % len(out_bits)]
    for i in range(0, len(out_bits), 32):
        out.append("  " + ",".join(str(b) for b in out_bits[i:i + 32]) + ",")
    out.append("};")
    open(OUT, "w").write("\n".join(out) + "\n")
    print("src/assets/gs_fontx.h: %d letters, %d fonts, %d bytes" % (len(LETTERS), len(FONTS), len(out_bits)))


if __name__ == "__main__":
    main()
