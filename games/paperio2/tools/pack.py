#!/usr/bin/env python3
"""Pack official Voodoo Paper.io 2 assets into src/data.bin and src/data.h."""
import os
import struct
import subprocess
import sys
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.expanduser("~/Documents/Assets/gamesrc/paperio2/repo/paperio2/images")
PREV = os.path.expanduser("~/Documents/Assets/gamesrc/paperio2/preview")


def rgb565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def fit_box(im, max_w, max_h):
    im = im.convert("RGBA")
    bb = im.getbbox()
    if bb:
        im = im.crop(bb)
    w, h = im.size
    sc = min(max_w / float(w), max_h / float(h))
    nw = max(2, int(round(w * sc)))
    nh = max(2, int(round(h * sc)))
    return im.resize((nw, nh), Image.LANCZOS)


def strip_bg_flood(im, bg_rgb, tol=42):
    """Flood-fill background color from outer border to alpha=0."""
    im = im.convert("RGBA")
    w, h = im.size
    px = im.load()
    vis = bytearray(w * h)
    stack = []
    br, bg, bb = bg_rgb

    def is_bg(r, g, b, a):
        return a < 96 or (abs(r - br) <= tol and abs(g - bg) <= tol and abs(b - bb) <= tol)

    for x in range(w):
        for y in (0, h - 1):
            if is_bg(*px[x, y]):
                vis[y * w + x] = 1
                stack.append((x, y))
    for y in range(h):
        for x in (0, w - 1):
            if not vis[y * w + x] and is_bg(*px[x, y]):
                vis[y * w + x] = 1
                stack.append((x, y))
    while stack:
        x, y = stack.pop()
        px[x, y] = (0, 0, 0, 0)
        for nx, ny in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
            if 0 <= nx < w and 0 <= ny < h and not vis[ny * w + nx]:
                if is_bg(*px[nx, ny]):
                    vis[ny * w + nx] = 1
                    stack.append((nx, ny))
    return im


def pack_sprite(im, ox, oy, max_colors=15, opaque=False):
    im = im.convert("RGBA")
    w, h = im.size
    px = list(im.getdata())
    pts = [(r, g, b) for (r, g, b, a) in px if opaque or a >= 96]
    wide = max_colors > 15
    if not pts:
        pal565 = [0]
        indices = [0] * (w * h)
    else:
        tmp = Image.new("RGB", (len(pts), 1))
        tmp.putdata(pts)
        q = tmp.quantize(colors=max_colors, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
        qpal = q.getpalette()
        used = sorted(set(q.getdata()))
        pal_rgb = [(qpal[i * 3], qpal[i * 3 + 1], qpal[i * 3 + 2]) for i in used]
        if opaque:
            pal565 = [rgb565(r, g, b) for (r, g, b) in pal_rgb]
            start = 0
        else:
            pal565 = [0] + [rgb565(r, g, b) for (r, g, b) in pal_rgb]
            start = 1
        indices = []
        cache = {}
        for r, g, b, a in px:
            if not opaque and a < 96:
                indices.append(0)
                continue
            key = (r, g, b)
            v = cache.get(key)
            if v is None:
                best_k, best_d = start, 1 << 30
                for k, (pr, pg, pb) in enumerate(pal_rgb, start=start):
                    d = (r - pr) ** 2 + (g - pg) ** 2 + (b - pb) ** 2
                    if d < best_d:
                        best_d = d
                        best_k = k
                cache[key] = best_k
                v = best_k
            indices.append(v)

    if wide:
        packed = bytes(indices)
    else:
        nbytes = (w * h + 1) // 2
        packed = bytearray(nbytes)
        for i, v in enumerate(indices):
            if i & 1:
                packed[i >> 1] |= (v & 15) << 4
            else:
                packed[i >> 1] |= v & 15
        packed = bytes(packed)

    flags = (1 if opaque else 0) | (2 if wide else 0)
    hdr = struct.pack("<HHhhBB", w, h, ox, oy, len(pal565), flags)
    pal_bytes = struct.pack("<%dH" % len(pal565), *pal565)
    blob = hdr + pal_bytes + packed
    if len(blob) & 3:
        blob += b"\x00" * (4 - (len(blob) & 3))
    return blob


def make_icon():
    src = os.path.join(SRC, "icon512.png")
    im = Image.open(src).convert("RGBA").resize((55, 56), Image.LANCZOS)
    out = os.path.join(ROOT, "src", "icon.png")
    im.save(out, optimize=True)
    round_script = os.path.join(os.path.dirname(os.path.dirname(ROOT)), "tools", "round_icons.py")
    if os.path.exists(round_script):
        subprocess.check_call([sys.executable, round_script, out])


def main():
    os.makedirs(PREV, exist_ok=True)
    os.makedirs(os.path.join(ROOT, "src"), exist_ok=True)

    blobs = []
    enums = []
    thumbs = []

    def add(name, im, ox=None, oy=None, colors=15, opaque=False):
        if ox is None:
            ox = -im.width // 2
        if oy is None:
            oy = -im.height // 2
        enums.append(name)
        blobs.append(pack_sprite(im, ox, oy, max_colors=colors, opaque=opaque))
        thumbs.append((name, im.copy()))

    # 1. Official Paper.io 2 logo (logo.png)
    logo = fit_box(Image.open(os.path.join(SRC, "logo.png")), 236, 68)
    add("SPR_LOGO", logo, -logo.width // 2, -logo.height // 2, colors=48)

    # 2. Extract official Paper.io 2 Mascot & Gold Crown directly from icon512.png
    ic = Image.open(os.path.join(SRC, "icon512.png")).convert("RGBA")
    # Flood-fill pale cream/yellow gradient exterior from both top-left and bottom-left
    ic_cut = strip_bg_flood(ic, (254, 249, 190), tol=68)
    ic_cut = strip_bg_flood(ic_cut, (250, 232, 118), tol=48)

    # Mascot cube (cropped cleanly left of rainbow tail -> 50x52)
    mascot = fit_box(ic_cut.crop((40, 32, 424, 480)), 52, 54)
    add("SPR_MASCOT", mascot, -mascot.width // 2, -mascot.height // 2, colors=32)

    # Gold Crown isolated from top of icon512.png (y=36..178, x=120..365)
    crown_raw = ic_cut.crop((125, 36, 360, 178))
    crown = fit_box(crown_raw, 18, 13)
    add("SPR_CROWN", crown, -crown.width // 2, -crown.height // 2, colors=15)

    # 3. 8-direction extruded 3D rotating Paper.io 2 blocks for the 8 official app-new-gm.js color schemes
    from PIL import ImageDraw
    import math
    # Exact hex colors from app-new-gm.js palette list
    SCHEMES = [
        ("GREEN",  (106, 190,  48)), # #6abe30
        ("RED",    (254,  74,  73)), # #fe4a49
        ("BLUE",   (100, 161, 244)), # #64a1f4
        ("YELLOW", (255, 224, 102)), # #ffe066
        ("ORANGE", (247, 127,   0)), # #f77f00
        ("PINK",   (255,  51, 119)), # #ff3377
        ("PURPLE", (132,  59,  98)), # #843b62
        ("TEAL",   (104, 176, 171)), # #68b0ab
    ]

    def rot_square_pts(cx, cy, half, rad):
        c, s = math.cos(rad), math.sin(rad)
        out = []
        for dx, dy in ((-half, -half), (half, -half), (half, half), (-half, half)):
            out.append((cx + dx * c - dy * s, cy + dx * s + dy * c))
        return out

    for si, (sname, (r, g, b)) in enumerate(SCHEMES):
        side = (max(0, int(r * 0.62)), max(0, int(g * 0.62)), max(0, int(b * 0.62)), 255)
        edge = (max(0, int(r * 0.44)), max(0, int(g * 0.44)), max(0, int(b * 0.44)), 255)
        top  = (r, g, b, 255)
        hi   = (min(255, int(r + (255 - r) * 0.35)), min(255, int(g + (255 - g) * 0.35)), min(255, int(b + (255 - b) * 0.35)), 255)
        for d in range(8):
            rad = d * (math.pi / 4.0)
            # 4x supersampled 72x72 canvas -> crisp 18x18 3D extruded Paper.io 2 block
            cv = Image.new("RGBA", (72, 72), (0, 0, 0, 0))
            dr = ImageDraw.Draw(cv)
            # Soft ground drop shadow
            dr.polygon(rot_square_pts(37, 45, 19, rad), fill=(155, 170, 165, 175))
            # 3D extruded vertical thickness (matching app-new-gm.js baseHeight extrusion)
            for z in range(11, 0, -1):
                col = edge if z >= 9 else side
                dr.polygon(rot_square_pts(36, 33 + z, 19, rad), fill=col)
            # Top face + beveled rim + glossy highlight
            dr.polygon(rot_square_pts(36, 33, 19, rad), fill=edge)
            dr.polygon(rot_square_pts(36, 33, 17, rad), fill=top)
            dr.polygon(rot_square_pts(34, 31, 11, rad), fill=hi)
            spr = cv.resize((18, 18), Image.LANCZOS)
            add("SPR_CUBE_%d_%d" % (si, d), spr, -9, -9, colors=15)

    # Save visual preview
    sheet = Image.new("RGBA", (320, 140), (242, 248, 246, 255))
    sheet.alpha_composite(logo, (42, 10))
    sheet.alpha_composite(mascot, (24, 78))
    sheet.alpha_composite(crown, (100, 96))
    sheet.save(os.path.join(PREV, "sheet_preview.png"))

    # Write src/data.bin
    nspr = len(blobs)
    tbl_off = 12
    cur = tbl_off + 4 * nspr
    offs = []
    for b in blobs:
        offs.append(cur)
        cur += len(b)

    out = bytearray()
    out += struct.pack("<4sII", b"PIO2", nspr, tbl_off)
    out += struct.pack("<%dI" % nspr, *offs)
    for b in blobs:
        out += b

    bin_path = os.path.join(ROOT, "src", "data.bin")
    with open(bin_path, "wb") as f:
        f.write(out)

    lines = [
        "/* Generated by tools/pack.py from official Paper.io 2 assets. */",
        "#ifndef PAPERIO2_DATA_H",
        "#define PAPERIO2_DATA_H",
        "#include <stdint.h>",
        "",
        "enum {",
    ]
    for i, nm in enumerate(enums):
        lines.append("  %s = %d," % (nm, i))
    lines += [
        "  SPR_COUNT = %d," % nspr,
        "};",
        "#endif",
        "",
    ]
    with open(os.path.join(ROOT, "src", "data.h"), "w") as f:
        f.write("\n".join(lines))

    make_icon()
    print("Packed %d Paper.io 2 sprites -> %s (%d bytes, %.1f KB)" % (nspr, bin_path, len(out), len(out) / 1024.0))


if __name__ == "__main__":
    main()
