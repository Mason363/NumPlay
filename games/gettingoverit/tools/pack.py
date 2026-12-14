#!/usr/bin/env python3
"""Pack all 162 Getting Over It mountain tiles (RLE + 1-bit collision), backgrounds, character, hammer, and icon."""
import json
import os
import re
import struct
import subprocess
import sys
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC_DIR = os.path.expanduser("~/Documents/Assets/gamesrc/gettingoverit")
ASSETS = os.path.join(SRC_DIR, "assets")
PREV = os.path.join(SRC_DIR, "preview")

TILE_W = 116
TILE_H = 86
GRID_X0 = -1
GRID_X1 = 12
GRID_Y0 = 0
GRID_Y1 = 43
GRID_W = GRID_X1 - GRID_X0 + 1  # 14
GRID_H = GRID_Y1 - GRID_Y0 + 1  # 44


def rgb565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def pack_pal_sprite(im, ox, oy, max_colors=15, opaque=False):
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
    pal_bytes = struct.pack(f"<{len(pal565)}H", *pal565)
    blob = hdr + pal_bytes + packed
    if len(blob) & 3:
        blob += b"\x00" * (4 - (len(blob) & 3))
    return blob


def pack_rle_tile(im):
    """Pack a 116x86 RGBA mountain tile into:
      - 16-entry RGB565 palette (idx 0 = transparent)
      - Row offset table (86 uint16 offsets into RLE byte stream)
      - Compact RLE stream: each byte = (count-1 << 4) | color_idx (1..16 px per run!)
      - 1-bit solid collision mask (15 bytes/row * 86 rows = 1290 bytes, 1 = solid)
    """
    im = im.convert("RGBA")
    assert im.size == (TILE_W, TILE_H)
    px = list(im.getdata())
    pts = [(r, g, b) for (r, g, b, a) in px if a >= 96]
    if not pts:
        pal565 = [0] * 16
        idx_grid = [0] * (TILE_W * TILE_H)
    else:
        tmp = Image.new("RGB", (len(pts), 1))
        tmp.putdata(pts)
        q = tmp.quantize(colors=15, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
        qpal = q.getpalette()
        used = sorted(set(q.getdata()))
        pal_rgb = [(qpal[i * 3], qpal[i * 3 + 1], qpal[i * 3 + 2]) for i in used]
        pal565 = [0] + [rgb565(r, g, b) for (r, g, b) in pal_rgb]
        while len(pal565) < 16:
            pal565.append(0)
        cache = {}
        idx_grid = []
        for r, g, b, a in px:
            if a < 96:
                idx_grid.append(0)
                continue
            key = (r, g, b)
            v = cache.get(key)
            if v is None:
                best_k, best_d = 1, 1 << 30
                for k, (pr, pg, pb) in enumerate(pal_rgb, start=1):
                    d = (r - pr) ** 2 + (g - pg) ** 2 + (b - pb) ** 2
                    if d < best_d:
                        best_d = d
                        best_k = k
                cache[key] = best_k
                v = best_k
            idx_grid.append(v)

    bpr = (TILE_W + 7) // 8  # 15 bytes per row
    mask = bytearray(bpr * TILE_H)
    row_offs = []
    rle = bytearray()
    for y in range(TILE_H):
        row_offs.append(len(rle))
        row = idx_grid[y * TILE_W:(y + 1) * TILE_W]
        for x, v in enumerate(row):
            if v:
                mask[y * bpr + (x >> 3)] |= 1 << (x & 7)
        x = 0
        while x < TILE_W:
            v = row[x]
            run = 1
            while x + run < TILE_W and row[x + run] == v and run < 16:
                run += 1
            rle.append(((run - 1) << 4) | (v & 15))
            x += run

    pal_bytes = struct.pack("<16H", *pal565)
    off_bytes = struct.pack(f"<{TILE_H}H", *row_offs)
    blob = pal_bytes + bytes(mask) + off_bytes + bytes(rle)
    if len(blob) & 3:
        blob += b"\x00" * (4 - (len(blob) & 3))
    return blob


def strip_white_bg_and_crop(im):
    """Flood-fill opaque white exterior from qlmanage SVG render to alpha=0, preserving interior whites (eyes/muzzle)."""
    im = im.convert("RGBA")
    w, h = im.size
    px = im.load()
    vis = bytearray(w * h)
    stack = []
    for x in range(w):
        for y in (0, h - 1):
            r, g, b, a = px[x, y]
            if a < 128 or (r >= 242 and g >= 242 and b >= 242):
                vis[y * w + x] = 1
                stack.append((x, y))
    for y in range(h):
        for x in (0, w - 1):
            if not vis[y * w + x]:
                r, g, b, a = px[x, y]
                if a < 128 or (r >= 242 and g >= 242 and b >= 242):
                    vis[y * w + x] = 1
                    stack.append((x, y))
    while stack:
        x, y = stack.pop()
        px[x, y] = (0, 0, 0, 0)
        for nx, ny in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
            if 0 <= nx < w and 0 <= ny < h and not vis[ny * w + nx]:
                r, g, b, a = px[nx, ny]
                if a < 128 or (r >= 235 and g >= 235 and b >= 235):
                    vis[ny * w + nx] = 1
                    stack.append((nx, ny))
    bb = im.getbbox()
    return im.crop(bb) if bb else im


def make_icon(pot_im, head_im, ham_im):
    # Compose clean 55x56 icon using official Scratch stage backdrop + pot, cat head, and hammer
    bg = Image.open(os.path.join(ASSETS, "d90fd854dccfbf64464a55cba66fd6e7.png")).convert("RGBA")
    im = bg.resize((55, 56), Image.LANCZOS)
    ham_s = ham_im.resize((28, 14), Image.LANCZOS).rotate(32, expand=True)
    pot_s = pot_im.resize((22, 26), Image.LANCZOS)
    hd_s = head_im.resize((24, 20), Image.LANCZOS)
    im.alpha_composite(ham_s, (18, 12))
    im.alpha_composite(pot_s, (8, 26))
    im.alpha_composite(hd_s, (7, 10))
    out = os.path.join(ROOT, "src", "icon.png")
    im.save(out, optimize=True)
    round_script = os.path.join(os.path.dirname(os.path.dirname(ROOT)), "tools", "round_icons.py")
    if os.path.exists(round_script):
        subprocess.check_call([sys.executable, round_script, out])


def main():
    os.makedirs(PREV, exist_ok=True)
    os.makedirs(os.path.join(ROOT, "src"), exist_ok=True)
    proj = json.load(open(os.path.join(SRC_DIR, "project.json")))

    # Ensure character SVGs are rasterized via qlmanage
    svgs = [
        "da987a59a8be86f9ca2460ecd0be30ce.svg",  # pot + cat body
        "33119a6a4f566772371d81217ca7d68e.svg",  # hammer
        "50be8ee3a861ef5d112e06909c3544ad.svg",  # head right
        "be3f83bcba6702e70803d175b91ee5cc.svg",  # head right strain
        "7c1d421f4270c6f4cbf5e385231a3e32.svg",  # head left
    ]
    need = [os.path.join(ASSETS, s) for s in svgs if not os.path.exists(os.path.join(PREV, s + ".png"))]
    if need:
        subprocess.check_call(["qlmanage", "-t", "-s", "256", "-o", PREV] + need,
                              stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    # 1. Pack sprites (Pot, Heads, Hammer, Title Splash, Sky Backdrops)
    spr_blobs = []
    spr_enums = []

    def add_spr(ename, im, ox=None, oy=None, max_colors=15, opaque=False):
        if ox is None: ox = -im.width // 2
        if oy is None: oy = -im.height // 2
        spr_enums.append(ename)
        spr_blobs.append(pack_pal_sprite(im, ox, oy, max_colors=max_colors, opaque=opaque))

    pot = strip_white_bg_and_crop(Image.open(os.path.join(PREV, "da987a59a8be86f9ca2460ecd0be30ce.svg.png")))
    pot_s = pot.resize((22, 26), Image.LANCZOS)
    add_spr("SPR_POT", pot_s, -11, -14, 15)

    hd_r_raw = strip_white_bg_and_crop(Image.open(os.path.join(PREV, "50be8ee3a861ef5d112e06909c3544ad.svg.png")))
    hd_r = hd_r_raw.resize((24, 20), Image.LANCZOS)
    hd_r2 = strip_white_bg_and_crop(Image.open(os.path.join(PREV, "be3f83bcba6702e70803d175b91ee5cc.svg.png"))).resize((24, 20), Image.LANCZOS)
    # Scratch's left costume is stored upside-down for 180-deg sprite rotation; mirror hd_r horizontally for upright left-facing head.
    hd_l = hd_r.transpose(Image.FLIP_LEFT_RIGHT)
    add_spr("SPR_HEAD_R", hd_r, -12, -17, 15)
    add_spr("SPR_HEAD_R2", hd_r2, -12, -17, 15)
    add_spr("SPR_HEAD_L", hd_l, -12, -17, 15)

    # Hammer head sprite (isolated crisp grey steel head for crisp rotation at any angle!)
    ham = strip_white_bg_and_crop(Image.open(os.path.join(PREV, "33119a6a4f566772371d81217ca7d68e.svg.png")))
    hhead = strip_white_bg_and_crop(ham.crop((int(ham.width * 0.72), 0, ham.width, ham.height))).resize((11, 16), Image.LANCZOS)
    add_spr("SPR_HAMMER_HEAD", hhead, -5, -8, 15)

    # Title splash (original 960x720 -> crisp 320x206 so "Getting Over It" sits unobstructed above buttons!)
    splash = Image.open(os.path.join(ASSETS, "9f07f0e5794276d476b32f0f0c0ed646.png")).convert("RGBA")
    splash_s = splash.resize((320, 206), Image.LANCZOS)
    add_spr("SPR_SPLASH", splash_s, 0, 0, max_colors=96, opaque=True)

    # Original Scratch Sky/Space Backdrops (BG_2/BG_3 preserve transparency for parallax overlay)
    bg_files = [
        ("SPR_BG_0", "d90fd854dccfbf64464a55cba66fd6e7.png", True),
        ("SPR_BG_1", "ea6218f13788c6672aecce16fbdf2d8c.png", True),
        ("SPR_BG_2", "1c1c4406b49369a654fedf1c9d555d69.png", False),
        ("SPR_BG_3", "76756e2ca8004e71638194ebf55a39fb.png", False),
    ]
    for bname, bfn, is_op in bg_files:
        bim = Image.open(os.path.join(ASSETS, bfn)).convert("RGBA").resize((160, 120), Image.LANCZOS)
        add_spr(bname, bim, 0, 0, max_colors=31 if not is_op else 32, opaque=is_op)

    # 2. Pack ALL 162 Mountain Level Tiles (seamless 928x688 crop -> 116x86 RLE + 1-bit collision!)
    lvl = [t for t in proj["targets"] if t["name"] == "Level"][0]
    tile_map = [-1] * (GRID_W * GRID_H)
    tile_blobs = []
    # Also save a stitched preview of starting region (x=0..3, y=0..2) to verify seamless tiling!
    stitch = Image.new("RGBA", (TILE_W * 4, TILE_H * 3), (180, 210, 235, 255))

    for c in lvl["costumes"]:
        m = re.match(r"^(-?\d+)x(-?\d+)x$", c["name"])
        if not m:
            continue
        cx, cy = int(m.group(1)), int(m.group(2))
        if not (GRID_X0 <= cx <= GRID_X1 and GRID_Y0 <= cy <= GRID_Y1):
            continue
        im = Image.open(os.path.join(ASSETS, c["md5ext"])).convert("RGBA")
        # Exact seamless center crop: 960x720 -> 928x688 (removes 16px overlap per edge!) -> 116x86
        im = im.crop((16, 16, 944, 704)).resize((TILE_W, TILE_H), Image.LANCZOS)
        if 0 <= cx <= 3 and 0 <= cy <= 2:
            stitch.alpha_composite(im, (cx * TILE_W, (2 - cy) * TILE_H))
        tid = len(tile_blobs)
        tile_blobs.append(pack_rle_tile(im))
        tile_map[(cy - GRID_Y0) * GRID_W + (cx - GRID_X0)] = tid

    stitch.save(os.path.join(PREV, "stitched_start.png"))

    # Assemble data.bin:
    # Header: magic "GOID", n_spr(u32), n_tiles(u32), grid_off(u32), spr_tbl_off(u32), tile_tbl_off(u32)
    nspr = len(spr_blobs)
    ntiles = len(tile_blobs)
    grid_bytes = struct.pack(f"<{GRID_W * GRID_H}h", *tile_map)
    if len(grid_bytes) & 3:
        grid_bytes += b"\x00" * (4 - (len(grid_bytes) & 3))

    hdr_sz = 24
    grid_off = hdr_sz
    spr_tbl_off = grid_off + len(grid_bytes)
    tile_tbl_off = spr_tbl_off + 4 * nspr
    cur = tile_tbl_off + 4 * ntiles

    spr_offs = []
    for b in spr_blobs:
        spr_offs.append(cur)
        cur += len(b)
    tile_offs = []
    for b in tile_blobs:
        tile_offs.append(cur)
        cur += len(b)

    out = bytearray()
    out += struct.pack("<4sIIIII", b"GOID", nspr, ntiles, grid_off, spr_tbl_off, tile_tbl_off)
    out += grid_bytes
    out += struct.pack(f"<{nspr}I", *spr_offs)
    out += struct.pack(f"<{ntiles}I", *tile_offs)
    for b in spr_blobs:
        out += b
    for b in tile_blobs:
        out += b

    bin_path = os.path.join(ROOT, "src", "data.bin")
    with open(bin_path, "wb") as f:
        f.write(out)

    # Emit src/data.h
    h = [
        "/* Generated by tools/pack.py from Griffpatch's Scratch Getting Over It assets. */",
        "#ifndef GOI_DATA_H",
        "#define GOI_DATA_H",
        "#include <stdint.h>",
        "",
        f"#define GOI_TILE_W  {TILE_W}",
        f"#define GOI_TILE_H  {TILE_H}",
        f"#define GOI_MASK_BPR {(TILE_W + 7) // 8}",
        f"#define GOI_GRID_X0 {GRID_X0}",
        f"#define GOI_GRID_Y0 {GRID_Y0}",
        f"#define GOI_GRID_W  {GRID_W}",
        f"#define GOI_GRID_H  {GRID_H}",
        "",
        "enum {",
    ]
    for i, nm in enumerate(spr_enums):
        h.append(f"  {nm} = {i},")
    h += [
        f"  SPR_COUNT = {nspr},",
        f"  TILE_COUNT = {ntiles},",
        "};",
        "#endif",
        "",
    ]
    with open(os.path.join(ROOT, "src", "data.h"), "w") as f:
        f.write("\n".join(h))

    make_icon(pot, hd_r_raw, ham)
    print(f"Packed {nspr} sprites + ALL {ntiles} mountain tiles -> {bin_path} ({len(out)} bytes, {len(out)/1024:.1f} KB)")


if __name__ == "__main__":
    main()
