#!/usr/bin/env python3
"""The French letters of Riffic (the game's font, as tools/art.py makes it) -> src/fontx.h, for the language
builds only (tools/lang.py). Riffic has no apostrophe and no hyphen: its comma, raised to the top of the capitals,
is one, its plus's bar the other.

    python3 -I tools/fontx.py WEB

WEB is data.py's: before writing, the fonts' ASCII letters are made again and checked against src/art.c's."""
import json
import re
import sys
from pathlib import Path

from PIL import Image

LETTERS = "'-ÀÂÄÇÉÈÊËÎÏÔÖÙÛÜŸŒàâäçéèêëîïôöùûüÿœ…"
FONTS = (("small", 8), ("big", 12))
ROOT = Path(__file__).resolve().parent.parent


def letter(web, info, cap, c, off, bar=False):
    """as art.font makes each letter: (off, w, h, x, y, adv), its 4-bit pixels (bar: only its rows inked across)"""
    scale = cap / 17.0
    g = info["glyphs"].get(str(c))
    if not g or "w" not in g:
        return (off, 0, 0, 0, 0, max(1, round((g or {}).get("advance", 6) * scale))), b""
    face = Image.open(web / "font" / ("g%03d.png" % c)).getchannel("B")
    w, h = max(1, round(face.width * scale)), max(1, round(face.height * scale))
    sm = face.resize((w, h), Image.Resampling.LANCZOS)
    box = sm.getbbox()
    top = round((17 - g["ascent"] - 1) * scale)
    if not box:
        return (off, 0, 0, 0, 0, max(1, round(g["advance"] * scale))), b""
    sm = sm.crop(box)
    if bar:
        rows = [j for j in range(sm.height) if 2 * sum(sm.getpixel((i, j)) >= 128 for i in range(sm.width)) >= sm.width]
        sm = sm.crop((0, rows[0], sm.width, rows[-1] + 1))
        x0, _, x1, _ = sm.getbbox()
        sm, box = sm.crop((x0, 0, x1, sm.height)), (box[0] + x0, box[1] + rows[0])
    px = [min(15, (v + 8) // 17) for v in sm.tobytes()]
    data = bytes((px[i] << 4) | (px[i + 1] if i + 1 < len(px) else 0) for i in range(0, len(px), 2))
    return (off, sm.width, sm.height, box[0] + round(g["bearing"] * scale), top + box[1],
            max(1, round(g["advance"] * scale))), data


def main():
    web = Path(sys.argv[1]).expanduser()
    info = json.loads((web / "font" / "font.json").read_text())
    art = (ROOT / "src" / "art.c").read_text()
    out = ["/* Riffic's French letters, for the language builds (tools/fontx.py: do not edit). */",
           "#define FX_N %d" % len(LETTERS),
           "static const uint16_t fx_codes[FX_N] = {%s};" % ",".join(str(ord(ch)) for ch in LETTERS)]
    for name, cap in FONTS:
        # the check: ASCII as art.c has it
        gl, data = [], bytearray()
        for c in range(32, 127):
            g, d = letter(web, info, cap, c, len(data))
            gl.append(g)
            data += d
        want = re.search(r"font_%s_g\[95\] = \{(.*?)\};" % name, art).group(1)
        assert want == ",".join("{%d,%d,%d,%d,%d,%d}" % g for g in gl), name + ": not art.c's letters"
        px = re.search(r"font_%s_px\[\d*\] = \{(.*?)\};" % name, art, re.S).group(1)
        assert [int(v) for v in px.replace("\n", "").split(",") if v.strip()] == list(data), name + ": not art.c's"
        gl, data = [], bytearray()
        for ch in LETTERS:
            g, d = letter(web, info, cap, ord({"'": ",", "-": "+"}.get(ch, ch)), len(data), ch == "-")
            assert g[1], ch + " is not in Riffic"
            if ch == "'":
                g = g[:4] + (letter(web, info, cap, ord("I"), 0)[0][4],) + g[5:]
            gl.append(g)
            data += d
        out.append("static const mm_glyph fx_%s_g[FX_N] = {%s};" % (name, ",".join("{%d,%d,%d,%d,%d,%d}" % g for g in gl)))
        out.append("static const uint8_t fx_%s_px[%d] = {%s};" % (name, len(data), ",".join(map(str, data))))
    (ROOT / "src" / "fontx.h").write_text("\n".join(out) + "\n")
    print("src/fontx.h: %d letters, %d bytes" % (len(LETTERS), (ROOT / "src" / "fontx.h").stat().st_size))


main()
