#!/usr/bin/env python3
"""Pack official slither.io assets (bg45 hex tile, logo, icon, cosmetics, official palette orbs) into src/data.bin."""
import math
import os
import struct
import subprocess
import sys
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RAW = os.path.expanduser("~/Documents/Assets/gamesrc/slitherio/raw")
PREV = os.path.expanduser("~/Documents/Assets/gamesrc/slitherio/preview")

# Exact official slither.io segment RGB table (rrs, ggs, bbs[0..15] from game.js)
OFFICIAL_COLORS = [
    (192, 128, 255), # 0 lavender
    (144, 153, 255), # 1 periwinkle
    (128, 208, 208), # 2 mint
    (128, 255, 128), # 3 lime
    (238, 238, 112), # 4 gold
    (255, 160,  96), # 5 orange
    (255, 144, 144), # 6 coral
    (255,  64,  64), # 7 red
    (224,  48, 224), # 8 magenta
    (255, 255, 255), # 9 pearl white
    (144, 153, 255), # 10 USA blue (rrs/ggs/bbs[10])
    ( 80,  80,  80), # 11 dark charcoal (rrs/ggs/bbs[11])
    (255, 192,  80), # 12 fire amber (rrs/ggs/bbs[12])
    ( 40, 136,  96), # 13 Italy green (rrs/ggs/bbs[13])
    (100, 117, 255), # 14 royal blue (rrs/ggs/bbs[14])
    (120, 134, 255), # 15 Sweden blue (rrs/ggs/bbs[15])
]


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


def trim_alpha(im, thresh=96):
    im = im.convert("RGBA")
    px = im.load()
    w, h = im.size
    x0, y0, x1, y1 = w, h, -1, -1
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            if a < thresh:
                px[x, y] = (0, 0, 0, 0)
            else:
                if x < x0: x0 = x
                if x > x1: x1 = x
                if y < y0: y0 = y
                if y > y1: y1 = y
    return im.crop((x0, y0, x1 + 1, y1 + 1)) if x1 >= x0 else im


def extract_logo_from_fbthumb():
    """Cut out the official slither.io logo + orange snake from fbthumb5.jpg by flood-filling blue hex backdrop."""
    im = Image.open(os.path.join(RAW, "fbthumb5.jpg")).convert("RGBA")
    # Crop central artwork region around logo + snake
    w, h = im.size
    im = im.crop((int(w * 0.21), int(h * 0.14), int(w * 0.79), int(h * 0.84)))
    w, h = im.size
    px = im.load()
    vis = bytearray(w * h)
    stack = []

    def is_blue_bg(r, g, b):
        return b > r + 40 and b > g + 22 and r < 140

    for x in range(w):
        for y in (0, h - 1):
            r, g, b, a = px[x, y]
            if is_blue_bg(r, g, b):
                vis[y * w + x] = 1
                stack.append((x, y))
    for y in range(h):
        for x in (0, w - 1):
            if not vis[y * w + x]:
                r, g, b, a = px[x, y]
                if is_blue_bg(r, g, b):
                    vis[y * w + x] = 1
                    stack.append((x, y))
    while stack:
        x, y = stack.pop()
        px[x, y] = (0, 0, 0, 0)
        for nx, ny in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
            if 0 <= nx < w and 0 <= ny < h and not vis[ny * w + nx]:
                r, g, b, a = px[nx, ny]
                if is_blue_bg(r, g, b):
                    vis[ny * w + nx] = 1
                    stack.append((nx, ny))
    # Also remove small enclosed blue pockets (inside 'o', 'e', loop of snake)
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            if a > 0 and b > r + 55 and b > g + 35 and r < 120:
                px[x, y] = (0, 0, 0, 0)
    return fit_box(im, 200, 108)


def make_slither_orb(rgb_col, size, glow=False):
    """Build authentic slither.io radial-shaded segment disc or glowing food orb from official RGB."""
    im = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    px = im.load()
    cr, cg, cb = rgb_col
    cx = (size - 1) / 2.0
    rad = size / 2.0
    for y in range(size):
        for x in range(size):
            dx = (x - cx) / rad
            dy = (y - cx) / rad
            d = math.hypot(dx, dy)
            if d > 0.98:
                continue
            if glow:
                # Luminous slither.io food orb: hot bright core fading to saturated glow!
                t = max(0.0, 1.0 - d)
                r = min(255, int(cr + (255 - cr) * (t ** 1.4)))
                g = min(255, int(cg + (255 - cg) * (t ** 1.4)))
                b = min(255, int(cb + (255 - cb) * (t ** 1.4)))
                a = 255 if d < 0.78 else int(255 * (1.0 - (d - 0.78) / 0.22))
                px[x, y] = (r, g, b, max(0, min(255, a)))
            else:
                # Authentic slither.io glossy shaded tube sphere (soft top-left highlight + dark rim)
                hd = math.hypot(dx + 0.24, dy + 0.24)
                shade = 1.08 - 0.48 * (d ** 1.7)
                spec = max(0.0, 1.0 - hd / 0.55) ** 2 * 0.35
                r = min(255, max(0, int(cr * shade + 255 * spec)))
                g = min(255, max(0, int(cg * shade + 255 * spec)))
                b = min(255, max(0, int(cb * shade + 255 * spec)))
                px[x, y] = (r, g, b, 255)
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
    src = os.path.join(RAW, "favicon.png")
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

    def add(name, im, ox=None, oy=None, colors=15, opaque=False, preview=False):
        if ox is None:
            ox = -im.width // 2
        if oy is None:
            oy = -im.height // 2
        enums.append(name)
        blobs.append(pack_sprite(im, ox, oy, max_colors=colors, opaque=opaque))
        if preview:
            thumbs.append((name, im.copy()))

    # 1. Official slither.io logo + snake banner from fbthumb5.jpg & official UI buttons
    logo = extract_logo_from_fbthumb()
    add("SPR_LOGO", logo, -logo.width // 2, -logo.height // 2, colors=64, preview=True)

    btn_skin = fit_box(trim_alpha(Image.open(os.path.join(RAW, "changeskin2.png")), thresh=80), 68, 66)
    add("SPR_BTN_SKIN", btn_skin, -btn_skin.width // 2, -btn_skin.height // 2, colors=32, preview=True)

    btn_cos = fit_box(trim_alpha(Image.open(os.path.join(RAW, "selectcosmetic2.png")), thresh=80), 74, 62)
    add("SPR_BTN_COS", btn_cos, -btn_cos.width // 2, -btn_cos.height // 2, colors=32, preview=True)

    prev_a = fit_box(trim_alpha(Image.open(os.path.join(RAW, "prev3.png")), thresh=80), 22, 22)
    next_a = fit_box(trim_alpha(Image.open(os.path.join(RAW, "next3.png")), thresh=80), 22, 22)
    add("SPR_PREV", prev_a, -prev_a.width // 2, -prev_a.height // 2, colors=15, preview=True)
    add("SPR_NEXT", next_a, -next_a.width // 2, -next_a.height // 2, colors=15, preview=True)

    # 2. Official bg45.jpg hexagonal honeycomb tile -> 64x64 seamless tile!
    hex_raw = Image.open(os.path.join(RAW, "bg45.jpg")).convert("RGBA")
    # bg45.jpg is 599x519 seamless hex grid; resizing to 64x64 preserves the iconic honeycomb pattern!
    hex_tile = hex_raw.resize((64, 64), Image.LANCZOS)
    add("SPR_HEX_TILE", hex_tile, 0, 0, colors=15, opaque=True, preview=True)

    # 3. Official palette segment spheres (standard 14x14 + giant 20x20) + glowing food orbs (8x8 + 13x13)
    for i, col in enumerate(OFFICIAL_COLORS):
        seg_m = make_slither_orb(col, 14, glow=False)
        seg_l = make_slither_orb(col, 20, glow=False)
        add("SPR_SEG_M_%d" % i, seg_m, -7, -7, colors=15, preview=(i < 10))
        add("SPR_SEG_L_%d" % i, seg_l, -10, -10, colors=15, preview=(i < 5))

    for i in range(9):
        col = OFFICIAL_COLORS[i]
        orb_s = make_slither_orb(col, 7, glow=True)
        orb_l = make_slither_orb(col, 12, glow=True)
        add("SPR_ORB_S_%d" % i, orb_s, -3, -3, colors=15, preview=(i < 6))
        add("SPR_ORB_L_%d" % i, orb_l, -6, -6, colors=15, preview=(i < 5))

    # 4. 7 Official slither.io Cosmetic Accessories (pre-rotated into 8 directions! 0=right..7=UR)
    # In slither.io, accessories in a_*.png face RIGHT (+X) by default (e.g., crown/oakley/dragon) except unicorn points left!
    cosmetics = [
        ("CROWN",      "a_crown.png",      0,   20),
        ("SHADES",     "a_oakley.png",     0,   18),
        ("HEADPHONES", "a_headphones.png", 0,   20),
        ("UNICORN",    "a_unicorn.png",    180, 22),
        ("ANTLERS",    "a_antlers.png",    0,   24),
        ("ANGEL",      "a_angel.png",      0,   22),
        ("DRAGON",     "a_dragon.png",     0,   26),
    ]
    rot_degs = [0, -45, -90, -135, 180, 135, 90, 45]
    for ci, (cname, fn, rot0, sz) in enumerate(cosmetics):
        raw_c = trim_alpha(Image.open(os.path.join(RAW, fn)), thresh=90)
        if rot0:
            raw_c = raw_c.rotate(rot0, expand=True)
        sq = Image.new("RGBA", (72, 72), (0, 0, 0, 0))
        fc = fit_box(raw_c, 60, 60)
        sq.alpha_composite(fc, ((72 - fc.width) // 2, (72 - fc.height) // 2))
        for d, deg in enumerate(rot_degs):
            r = sq.rotate(deg, resample=Image.BICUBIC).resize((sz, sz), Image.LANCZOS)
            add("SPR_COS_%d_%d" % (ci, d), r, -sz // 2, -sz // 2, colors=15, preview=(d == 0))

    # Save visual preview contact sheet
    sheet = Image.new("RGBA", (320, 240), (20, 24, 34, 255))
    cx, cy, rh = 4, 4, 0
    for nm, im in thumbs:
        if cx + im.width + 4 > 320:
            cx = 4
            cy += rh + 4
            rh = 0
        if cy + im.height <= 240:
            sheet.alpha_composite(im, (cx, cy))
        cx += im.width + 4
        rh = max(rh, im.height)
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
    out += struct.pack("<4sII", b"SLTH", nspr, tbl_off)
    out += struct.pack("<%dI" % nspr, *offs)
    for b in blobs:
        out += b

    bin_path = os.path.join(ROOT, "src", "data.bin")
    with open(bin_path, "wb") as f:
        f.write(out)

    lines = [
        "/* Generated by tools/pack.py from official slither.io assets. */",
        "#ifndef SLITHER_DATA_H",
        "#define SLITHER_DATA_H",
        "#include <stdint.h>",
        "",
        "#define SLTH_COLOR_COUNT %d" % len(OFFICIAL_COLORS),
        "#define SLTH_COS_COUNT   %d" % (len(cosmetics) + 1),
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
    print("Packed %d slither.io sprites -> %s (%d bytes, %.1f KB)" % (nspr, bin_path, len(out), len(out) / 1024.0))


if __name__ == "__main__":
    main()
