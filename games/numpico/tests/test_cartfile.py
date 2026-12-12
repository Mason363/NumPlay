#!/usr/bin/env python3
"""src/cartfile.c, which reads the carts from their files on the other targets, against tools/p8cart.py: the same
table byte for byte, for each cart alone and for all of them together. Also the same carts saved as other PNGs
(each filter, RGB, DEFLATE's stored blocks between packed ones), .p8 files with Windows line ends, and damaged
files: never a crash.

usage: test_cartfile.py HOST [CART|DIR...] (the host program of the tests, build/host; femto8's carts/ too)"""
import os
import random
import struct
import subprocess
import sys
import tempfile
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tools"))
import p8cart  # noqa: E402

FEMTO8 = os.path.expanduser("~/Documents/Assets/gamesrc/numpico/femto8/carts")


def carts(args):
    for a in args:
        if os.path.isdir(a):
            yield from sorted(os.path.join(a, f) for f in os.listdir(a) if f.lower().endswith((".p8", ".p8.png")))
        elif os.path.exists(a):
            yield a


def c_table(host, files, tmp):
    out = os.path.join(tmp, "c.bin")
    r = subprocess.run([host, "--table", out] + files, capture_output=True, text=True, timeout=300)
    if r.returncode < 0 or "ERROR: AddressSanitizer" in r.stderr or "runtime error" in r.stderr:
        sys.exit(f"test_cartfile: {' '.join(os.path.basename(f) for f in files)}: crashed\n{r.stderr[-2000:]}")
    return open(out, "rb").read() if r.returncode == 0 else None


def py_table(files):
    try:
        return p8cart.table([(p8cart.cart_name(f),) + p8cart.read_cart(f) for f in files])
    except (p8cart.CartError, zlib.error, IndexError, ValueError, struct.error):
        return None


def png(w, h, rows, ctype, rng):
    """a PNG of these rows (bytes, RGB or RGBA), each with a filter picked at random, its DEFLATE flushed now and
    then after a few bytes (small packed blocks, then stored ones)"""
    bpp = 4 if ctype == 6 else 3
    raw = []
    prev = bytes(w * bpp)
    for y, line in enumerate(rows):
        f = rng.randrange(5)
        out = bytearray([f])
        for x in range(w * bpp):
            a = line[x - bpp] if x >= bpp else 0
            b = prev[x]
            c = prev[x - bpp] if x >= bpp else 0
            if f == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pred = a if pa <= pb and pa <= pc else b if pb <= pc else c
            else:
                pred = (0, a, b, (a + b) >> 1)[f]
            out.append((line[x] - pred) & 0xFF)
        raw.append(bytes(out))
        prev = line
    z = zlib.compressobj(9)
    data, rest = b"", b"".join(raw)
    while rest:
        k = rng.choice((1, 2, 3, 50, 2000))
        data += z.compress(rest[:k]) + z.flush(rng.choice((zlib.Z_SYNC_FLUSH, zlib.Z_FULL_FLUSH, zlib.Z_NO_FLUSH)))
        rest = rest[k:]
    data += z.flush()

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, ctype, 0, 0, 0)) +
            chunk(b"IDAT", data[:len(data) // 2]) + chunk(b"IDAT", data[len(data) // 2:]) + chunk(b"IEND", b""))


def main():
    host = sys.argv[1]
    found = list(carts(sys.argv[2:] + [FEMTO8]))
    if not found:
        print("test_cartfile: no carts")
        return
    rng = random.Random(8)
    with tempfile.TemporaryDirectory() as tmp:
        same = 0
        for f in found:
            want = py_table([f])
            got = c_table(host, [f], tmp)
            assert got == want, f"{f}: the table differs" + ("" if want and got else f" (C {bool(got)}, p8cart {bool(want)})")
            same += 1
        ok = [f for f in found if py_table([f])]
        assert c_table(host, ok, tmp) == py_table(ok), "all the carts: the table differs"
        # the .p8.png carts saved as other PNGs
        pngs = [f for f in ok if f.lower().endswith(".png")][:6]
        for i, f in enumerate(pngs):
            w, h, px = p8cart.png_rgba(open(f, "rb").read())
            ctype = 2 if i % 2 else 6
            rows = [bytes(px[(y * w + x) * 4 + k] for x in range(w) for k in range(4 if ctype == 6 else 3))
                    for y in range(h)]
            path = os.path.join(tmp, f"re{i}.p8.png")
            open(path, "wb").write(png(w, h, rows, ctype, rng))
            assert c_table(host, [path], tmp) == py_table([path]), f"{f} saved again: the table differs"
        # .p8 with Windows line ends
        p8s = [f for f in ok if f.lower().endswith(".p8")][:6]
        for i, f in enumerate(p8s):
            path = os.path.join(tmp, f"crlf{i}.p8")
            open(path, "wb").write(open(f, "rb").read().replace(b"\n", b"\r\n"))
            assert c_table(host, [path], tmp) == py_table([path]), f"{f} with \\r\\n: the table differs"
        # damaged files: bytes changed, cut short; a .p8 the same as p8cart reads it
        damaged = 0
        for i in range(160):
            f = rng.choice(ok)
            d = bytearray(open(f, "rb").read())
            if i % 3 == 0:
                d = d[:rng.randrange(len(d))]
            for _ in range(rng.choice((1, 4, 40))):
                d[rng.randrange(len(d))] = rng.randrange(256)
            path = os.path.join(tmp, "bad.p8" + (".png" if f.endswith(".png") else ""))
            open(path, "wb").write(bytes(d))
            got = c_table(host, [path], tmp)
            if not f.endswith(".png"):
                assert got == py_table([path]), f"{f} damaged ({i}): the table differs"
            damaged += 1
    print(f"test_cartfile: {same} carts read as p8cart.py reads them, {len(pngs)} saved as other PNGs, "
          f"{len(p8s)} with \\r\\n, {damaged} damaged files without a crash")


if __name__ == "__main__":
    main()
