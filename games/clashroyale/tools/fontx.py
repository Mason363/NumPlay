#!/usr/bin/env python3
"""The French letters of src/data.bin's fonts (the game's own, from the package) -> src/fontx.h, for the language
builds only (tools/lang.py).

    python3 -I tools/fontx.py [APK]

Before writing, the fonts are made again as pack.py makes them and checked against data.bin's, byte for byte."""
import io
import os
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pack as P  # noqa: E402

LETTERS = "ÀÂÄÇÉÈÊËÎÏÔÖÙÛÜŸŒàâäçéèêëîïôöùûüÿœ«»’…"
# as pack.font_section: FONT_SMALL, FONT_MID, FONT_BIG, FONT_NUM
FONTS = (('sc_ccbackbeatregular.ttf', 11), ('supercell-magic_0.ttf', 13), ('supercell-magic_0.ttf', 20),
         ('supercell-magic_0.ttf', 9))
OUT = os.path.join(HERE, '..', 'src', 'fontx.h')


def letter(f, s):
    """as pack.font_section makes each letter: adv, w, h, x, y, its 4-bit rows"""
    adv = int(round(f.getlength(s)))
    bb = f.getbbox(s)
    if bb[2] <= bb[0]:
        return (adv, 0, 0, 0, 0), b''
    im = Image.new('L', (bb[2] - bb[0], bb[3] - bb[1]))
    ImageDraw.Draw(im).text((-bb[0], -bb[1]), s, font=f, fill=255)
    a = np.asarray(im)
    w, h = a.shape[1], a.shape[0]
    q = (a.astype(int) * 15 + 127) // 255
    rows = b''
    for y in range(h):
        row = list(q[y]) + ([0] if w & 1 else [])
        rows += bytes(row[i] | row[i + 1] << 4 for i in range(0, len(row), 2))
    return (adv, w, h, bb[0], bb[1]), rows


def main():
    apk = P.Apk(sys.argv[1] if len(sys.argv) > 1 else P.APK)
    data = open(os.path.join(HERE, '..', 'src', 'data.bin'), 'rb').read()
    n = struct.unpack_from('<I', data, 4)[0]
    offs = list(struct.unpack_from('<%dI' % n, data, 8)) + [len(data)]
    k = P.SECTIONS.index('FONTS')
    if data[offs[k]:offs[k + 1]].rstrip(b'\0') != P.font_section(apk).rstrip(b'\0'):
        sys.exit("fontx: the fonts differ from data.bin's (pack.py changed?)")
    rows, bits = [], b''
    for file, size in FONTS:
        f = ImageFont.truetype(io.BytesIO(apk.read('font/' + file)), size)
        gl = []
        for ch in LETTERS:
            g, r = letter(f, ch)
            assert g[1], ch + ' is not in ' + file
            gl.append('{%d,%d,%d,%d,%d,%d}' % (g + (len(bits),)))
            bits += r
        rows.append('  {' + ','.join(gl) + '},')
    assert len(bits) < 65536
    out = ['/* The French letters of src/data.bin\'s fonts, for the language builds (tools/fontx.py: do not edit). */',
           'typedef struct {',
           '  uint8_t adv, w, h;',
           '  int8_t x, y;',
           '  uint16_t off;',
           '} FxGlyph;',
           '#define FX_N %d' % len(LETTERS),
           'static const uint16_t fx_codes[FX_N] = {%s};' % ','.join(str(ord(c)) for c in LETTERS),
           'static const FxGlyph fx_glyphs[%d][FX_N] = {' % len(FONTS), *rows, '};',
           'static const uint8_t fx_bits[%d] = {' % len(bits)]
    for i in range(0, len(bits), 32):
        out.append('  ' + ','.join(str(b) for b in bits[i:i + 32]) + ',')
    out.append('};')
    open(OUT, 'w').write('\n'.join(out) + '\n')
    print('src/fontx.h: %d letters, %d fonts, %d bytes' % (len(LETTERS), len(FONTS), len(bits)))


if __name__ == '__main__':
    main()
