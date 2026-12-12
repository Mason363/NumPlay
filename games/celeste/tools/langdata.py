#!/usr/bin/env python3
"""Celeste in French, its official translation: data.bin is English's but for a few sections, French's (the fonts,
the dialog and its packs, the menus' words). lang/fr.dat holds them; tools/lang.py puts them in the French build.
(Chinese does not fit: its letters need about 190 KB, English leaves 16 KB of the calculator's app space.)

    CELESTE=<the game's Content folder> python3 tools/langdata.py make fr
        packs the game in that language (tools/pack.py, a few minutes) and writes lang/<code>.dat
    python3 tools/langdata.py apply lang/<code>.dat
        turns src/data.bin into that language's

lang/<code>.dat: "CLLD", u32 count, u32 the CRC-32 of the English data.bin it goes with, then for each section that
differs: u32 its index, u32 the bytes of English's it starts with, u32 n, then its n bytes that follow (sections as
data.bin has them, to 4 bytes)."""
import os
import struct
import subprocess
import sys
import tempfile
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
GAME = os.path.dirname(HERE)
LANGS = {"fr": "French"}


def sections(d):
    assert d[:4] == b"CLST"
    first = struct.unpack_from("<I", d, 4)[0]
    offs = [struct.unpack_from("<I", d, 4 + 4 * i)[0] for i in range((first - 4) // 4)] + [len(d)]
    return d[4:first], [d[offs[i]:offs[i + 1]] for i in range(len(offs) - 1)]


def build(secs):
    n = len(secs)
    head = 4 + 4 * n
    head += -head & 3
    out = bytearray(b"CLST" + bytes(head - 4))
    for i, s in enumerate(secs):
        struct.pack_into("<I", out, 4 + 4 * i, len(out))
        out += s
    return bytes(out)


def make(code):
    en = open(os.path.join(GAME, "src", "data.bin"), "rb").read()
    with tempfile.TemporaryDirectory() as tmp:
        env = dict(os.environ, CELESTE_LANG=LANGS[code], CELESTE_OUT=tmp)
        subprocess.run([sys.executable, os.path.join(HERE, "pack.py")], env=env, check=True, cwd=GAME)
        lang = open(os.path.join(tmp, "data.bin"), "rb").read()
        same_h = open(os.path.join(tmp, "data.h")).read() == open(os.path.join(GAME, "src", "data.h")).read()
    assert same_h, "the language's data.h differs from English's"
    _, a = sections(en)
    _, b = sections(lang)
    assert len(a) == len(b)
    out = bytearray()
    n = 0
    for i, (x, y) in enumerate(zip(a, b)):
        if x == y:
            continue
        keep = 0
        while keep < min(len(x), len(y)) and x[keep] == y[keep]:
            keep += 1
        keep &= ~3
        tail = y[keep:]
        out += struct.pack("<III", i, keep, len(tail)) + tail
        n += 1
    dat = b"CLLD" + struct.pack("<II", n, zlib.crc32(en)) + bytes(out)
    assert apply_to(en, dat) == lang
    path = os.path.join(GAME, "lang", code + ".dat")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    open(path, "wb").write(dat)
    print(f"{path}: {n} sections, {len(dat)} bytes (data.bin {len(lang)}, English's {len(en)})")


def apply_to(en, dat):
    assert dat[:4] == b"CLLD"
    n, crc = struct.unpack_from("<II", dat, 4)
    if crc != zlib.crc32(en):
        sys.exit("src/data.bin is not the one lang/*.dat was made from: make data-fr")
    _, secs = sections(en)
    p = 12
    for _ in range(n):
        i, keep, size = struct.unpack_from("<III", dat, p)
        p += 12
        secs[i] = secs[i][:keep] + dat[p:p + size]
        p += size
    return build(secs)


def apply(path):
    bin_ = os.path.join(GAME, "src", "data.bin")
    out = apply_to(open(bin_, "rb").read(), open(os.path.join(GAME, path) if not os.path.isabs(path) else path, "rb").read())
    open(bin_, "wb").write(out)


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "make" and sys.argv[2] in LANGS:
        make(sys.argv[2])
    elif len(sys.argv) == 3 and sys.argv[1] == "apply":
        apply(sys.argv[2])
    else:
        sys.exit(__doc__)
