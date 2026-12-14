#!/usr/bin/env python3
"""Packs Basketball Stars' pictures and fonts from its web release into src/data.bin and src/data.h."""
import json
import os
import struct
import subprocess
import sys
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.expanduser("~/Documents/Assets/gamesrc/basketballstars/web/assets")
PREV = os.path.expanduser("~/Documents/Assets/gamesrc/basketballstars/preview")

S = 0.4  # the game's 800 x 480 court on the 320-pixel screen

FONTS = [("FONT_SMALL", "impact", 11), ("FONT_MID", "impact", 15), ("FONT_BIG", "impact", 26),
         ("FONT_CLOCK", "crack", 13), ("FONT_SCORE", "crack", 20)]

HEAD_NAMES = [
    "dbanims/leBron", "dbanims/Lonzo", "dbanims/Durant", "dbanims/CuRRy",
    "dbanims/Antetokounmpo", "dbanims/Middleton", "dbanims/Tatum", "dbanims/Irving",
    "dbanims/Harden", "dbanims/Pol", "dbanims/Embiid", "dbanims/Boban Marjanovic",
    "dbanims/Adams", "dbanims/Westbrook", "dbanims/DeAndre", "dbanims/kanter",
    "dbanims/Doncic", "dbanims/Porzingis", "dbanims/Kawhi", "dbanims/KyleLowry",
    "dbanims/Davis", "dbanims/Holiday", "dbanims/Wade", "dbanims/Richardson",
    "dbanims/Lillard", "dbanims/McCollum", "dbanims/Oladipo", "dbanims/Sabonis",
    "dbanims/Derozan", "dbanims/aldridge", "dbanims/rodman", "dbanims/jordan",
    "dbanims/Shaquille", "dbanims/Braynt",
]


def rgb565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def crop_atlas_frame(sheet, frames_dict, name):
    fr = frames_dict[name]["frame"]
    im = sheet.crop((fr["x"], fr["y"], fr["x"] + fr["w"], fr["y"] + fr["h"]))
    if frames_dict[name].get("rotated"):
        im = im.transpose(Image.ROTATE_90)
    return im


def crop_subtex(sheet, subs_map, name):
    s = subs_map[name]
    x, y, w, h = int(s["x"]), int(s["y"]), int(s["width"]), int(s["height"])
    return sheet.crop((x, y, x + w, y + h))


def trim_and_fit(im, max_w, max_h):
    im = im.convert("RGBA")
    bb = im.getbbox()
    if bb:
        im = im.crop(bb)
    w, h = im.size
    sc = min(max_w / float(w), max_h / float(h))
    nw = max(2, int(round(w * sc)))
    nh = max(2, int(round(h * sc)))
    return im.resize((nw, nh), Image.LANCZOS)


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


def make_font(path, size, first=32, last=126):
    """A font's ASCII letters with 4-bit coverage: first, count, line height, ascent, then per letter w, h, x, y
    (from the baseline), advance, two pad bytes and the offset of its packed pixels."""
    from PIL import ImageDraw, ImageFont
    f = ImageFont.truetype(path, size)
    asc, desc = f.getmetrics()
    glyphs, bits = [], b""
    for c in range(first, last + 1):
        ch = chr(c)
        bb = f.getbbox(ch)
        adv = round(f.getlength(ch))
        if bb[2] <= bb[0] or bb[3] <= bb[1]:
            glyphs.append((0, 0, 0, 0, adv, len(bits)))
            continue
        w, h = bb[2] - bb[0], bb[3] - bb[1]
        im = Image.new("L", (w, h), 0)
        ImageDraw.Draw(im).text((-bb[0], -bb[1]), ch, font=f, fill=255)
        data = bytes(v * 15 // 255 for v in im.tobytes())
        bits += bytes((data[i] << 4) | (data[i + 1] if i + 1 < len(data) else 0) for i in range(0, len(data), 2))
        glyphs.append((w, h, bb[0], bb[1] - asc, adv, len(bits) - (len(data) + 1) // 2))
    out = struct.pack("<BBBB", first, last - first + 1, asc + desc, asc)
    for g in glyphs:
        out += struct.pack("<BBbbBBHI", g[0], g[1], g[2], g[3], g[4], 0, 0, g[5])
    out += bits
    out += b"\0" * (-len(out) % 4)
    return out


def make_icon():
    src = os.path.join(SRC, "images", "basketball-stars.png")
    im = Image.open(src).convert("RGBA")
    im = im.resize((55, 56), Image.LANCZOS)
    out = os.path.join(ROOT, "src", "icon.png")
    im.save(out, optimize=True)
    round_script = os.path.join(os.path.dirname(os.path.dirname(ROOT)), "tools", "round_icons.py")
    if os.path.exists(round_script):
        subprocess.check_call([sys.executable, round_script, out])


def main():
    os.makedirs(PREV, exist_ok=True)
    os.makedirs(os.path.join(ROOT, "src"), exist_ok=True)

    gp_img = Image.open(os.path.join(SRC, "atlases", "x1", "gameplay.png")).convert("RGBA")
    gp_j = json.load(open(os.path.join(SRC, "atlases", "x1", "gameplay.json"), encoding="utf-8-sig"))["frames"]

    ui_img = Image.open(os.path.join(SRC, "atlases", "x1", "interface.png")).convert("RGBA")
    ui_j = json.load(open(os.path.join(SRC, "atlases", "x1", "interface.json"), encoding="utf-8-sig"))["frames"]

    pre_img = Image.open(os.path.join(SRC, "atlases", "x1", "preloader.png")).convert("RGBA")
    pre_j = json.load(open(os.path.join(SRC, "atlases", "x1", "preloader.json"), encoding="utf-8-sig"))["frames"]

    d1_img = Image.open(os.path.join(SRC, "images", "x1", "data.png")).convert("RGBA")
    d1_subs = {s["name"]: s for s in json.load(open(os.path.join(SRC, "data", "texture.json"), encoding="utf-8-sig"))["SubTexture"]}

    d2_img = Image.open(os.path.join(SRC, "images", "x1", "data2.png")).convert("RGBA")
    d2_subs = {s["name"]: s for s in json.load(open(os.path.join(SRC, "data", "texture2.json"), encoding="utf-8-sig"))["SubTexture"]}

    blobs = []
    enums = []
    font_blobs = []
    font_enums = []
    prev_thumbs = []

    def add(name, im, ox=None, oy=None, colors=15, opaque=False, preview=False):
        if ox is None:
            ox = -im.width // 2
        if oy is None:
            oy = -im.height // 2
        enums.append(name)
        blobs.append(pack_sprite(im, ox, oy, max_colors=colors, opaque=opaque))
        if preview:
            prev_thumbs.append((name, im.copy()))

    # 1. Title background & official logo
    tbg = crop_atlas_frame(pre_img, pre_j, "bg2blue0000").resize((320, 240), Image.LANCZOS)
    add("SPR_TITLE_BG", tbg, 0, 0, colors=48, opaque=True)

    logo = trim_and_fit(crop_atlas_frame(pre_img, pre_j, "logo0000"), 240, 62)
    add("SPR_LOGO", logo, -logo.width // 2, -logo.height // 2, colors=48, preview=True)

    # 2. The arena as the game shows it: the court's 800 x 480 at 0.4 (world x 0..800 is the picture's 299..1099),
    #    under a 48-pixel band for the score panel.
    court_raw = crop_atlas_frame(gp_img, gp_j, "0bg_gameplay0000")
    court = court_raw.crop((299, 0, 1099, 480)).resize((320, 192), Image.LANCZOS)
    add("SPR_COURT_BG", court, 0, 0, colors=96, opaque=True)

    btn_on = crop_atlas_frame(ui_img, ui_j, "btnRect0000").resize((142, 22), Image.LANCZOS)
    btn_off = crop_atlas_frame(ui_img, ui_j, "btn_bg0000").resize((142, 22), Image.LANCZOS)
    add("SPR_BTN_ON", btn_on, -btn_on.width // 2, -btn_on.height // 2, colors=15, preview=True)
    add("SPR_BTN_OFF", btn_off, -btn_off.width // 2, -btn_off.height // 2, colors=15, preview=True)

    def at(name, scale, ax=0.5, ay=0.5, colors=15, sheet=(gp_img, gp_j)):
        im = crop_atlas_frame(sheet[0], sheet[1], name)
        w, h = max(1, round(im.width * scale)), max(1, round(im.height * scale))
        return im.resize((w, h), Image.LANCZOS), -round(ax * w), -round(ay * h)

    # 3. Baskets: the stand with the glass (anchor 0.64, 0.75 at the rim), the front of the rim with its net
    im, ox, oy = at("BasketGraphic0000", S, 0.64, 0.75)
    add("SPR_BASKET", im, ox, oy, colors=15, preview=True)
    ear = crop_atlas_frame(gp_img, gp_j, "FrontEar0000")
    big = Image.new("RGBA", (120, 80), (0, 0, 0, 0))
    from PIL import ImageDraw
    dr = ImageDraw.Draw(big)
    C, H = 60, 20  # the rim's centre, in the picture
    pts = {"s": (C - 28, H + 3), "a": (C, H + 3), "r": (C + 28, H + 3), "h": (C - 20, H + 16), "u": (C, H + 15),
           "d": (C + 20, H + 16), "p": (C - 14, H + 32), "f": (C, H + 31), "g": (C + 14, H + 32)}
    for u, v in ("sh", "hp", "rd", "dg", "au", "uf", "hu", "du", "pf", "fg"):
        dr.line([pts[u], pts[v]], fill=(255, 255, 255, 255), width=3)
    for k in "pfg":
        dr.line([pts[k], (pts[k][0], pts[k][1] + 6)], fill=(255, 255, 255, 255), width=3)
    big.alpha_composite(ear, (C - ear.width // 2, H - ear.height // 2))
    front = big.resize((48, 32), Image.LANCZOS)
    add("SPR_RIM_FRONT", front, -24, -8, colors=15, preview=True)

    # Rim shield (super 1), anchored like the game's (graphic at the rim minus 13, 40 up)
    im, ox, oy = at("ShieldMC0000", S)
    add("SPR_SHIELD", im, ox, oy, colors=15, preview=True)

    # The ball in 8 turns, its 36 pixels at 0.4
    ball = crop_atlas_frame(gp_img, gp_j, "BallMC0000")
    for i in range(8):
        r = ball.rotate(-45 * i, resample=Image.BICUBIC).resize((14, 14), Image.LANCZOS)
        add("SPR_BALL_%d" % i, r, -7, -7, colors=15, preview=(i == 0))

    # Rings under the players (1st player green, 2nd cyan)
    for i in range(2):
        im, ox, oy = at("ShadowMC000%d" % i, S)
        add("SPR_RING_%d" % i, im, ox, oy, colors=15, preview=True)

    # Score panel, energy icons (full and empty), their ring, the teleport
    im, ox, oy = at("infoPanel0000", S)
    add("SPR_PANEL", im, ox, oy, colors=48, preview=True)
    for i in range(4):
        im, ox, oy = at("icon_ball000%d" % i, S)
        add("SPR_SUPER_%d" % i, im, ox, oy, colors=15, preview=True)
    for i in range(4):
        im, ox, oy = at("icon_ball2000%d" % i, S)
        add("SPR_SUPER_EMPTY_%d" % i, im, ox, oy, colors=15)
    im, ox, oy = at("btn_bg20000", S * 1.1)
    add("SPR_SUPER_BG", im, ox, oy, colors=15)
    im, ox, oy = at("teleport10000", S)
    add("SPR_TELEPORT", im, ox, oy, colors=15, preview=True)
    im, ox, oy = at("BallClipMsg0000", S)
    add("SPR_MSG_BALL", im, ox, oy, colors=15)

    # Trophies (Gold, Silver, Bronze)
    for ename, sub in [("SPR_CUP_GOLD", "cup_cont"), ("SPR_CUP_SILVER", "dbanims/cup_02"), ("SPR_CUP_BRONZE", "dbanims/cup_03")]:
        cp = trim_and_fit(crop_subtex(d1_img, d1_subs, sub), 32, 36)
        add(ename, cp, -cp.width // 2, -cp.height // 2, colors=15, preview=True)

    # 6 shoes & 3 hands
    for i in range(6):
        sh = trim_and_fit(crop_subtex(d1_img, d1_subs, "leg%d" % i), 15, 10)
        add("SPR_SHOE_%d" % i, sh, -sh.width // 2, -sh.height // 2, colors=15, preview=(i < 2))

    for i in range(3):
        ha = trim_and_fit(crop_subtex(d1_img, d1_subs, "arm%d" % i), 9, 9)
        add("SPR_HAND_%d" % i, ha, -ha.width // 2, -ha.height // 2, colors=15)

    # 4. The 34 heads
    for i, hname in enumerate(HEAD_NAMES):
        hd = trim_and_fit(crop_subtex(d1_img, d1_subs, hname), 26, 30)
        add("SPR_HEAD_%d" % i, hd, -hd.width // 2, -hd.height // 2, colors=15, preview=(i < 12 or i >= 30))

    # 5. The 34 jerseys (b0..b33)
    for i in range(34):
        bd = trim_and_fit(crop_subtex(d1_img, d1_subs, "b%d" % i), 16, 22)
        add("SPR_BODY_%d" % i, bd, -bd.width // 2, -bd.height // 2, colors=15, preview=(i < 6))

    # 6. The 17 emblems: big (team pick), middle (bracket), small (score panel)
    for size, tag in ((46, "EMB"), (22, "EMB_M"), (14, "EMB_S")):
        for i in range(17):
            em = trim_and_fit(crop_atlas_frame(ui_img, ui_j, "Emblems%04d" % i), size, size)
            add("SPR_%s_%d" % (tag, i), em, -em.width // 2, -em.height // 2, colors=15, preview=(size == 22 and i < 8))

    # 7. Fonts: Impact for words, CF Crack and Bold for the score and the clock
    impact = os.path.join(SRC, "fonts", "Impact", "impact.woff")
    crack = os.path.join(SRC, "fonts", "CfCrackBold", "cfcrackandbold.woff")
    for name, path, size in FONTS:
        font_enums.append(name)
        font_blobs.append(make_font(impact if path == "impact" else crack, size))

    # Save visual preview contact sheet
    sheet = Image.new("RGBA", (320, 240), (24, 20, 42, 255))
    cx, cy, rh = 4, 4, 0
    for nm, im in prev_thumbs:
        if cx + im.width + 4 > 320:
            cx = 4
            cy += rh + 4
            rh = 0
        if cy + im.height <= 240:
            sheet.alpha_composite(im, (cx, cy))
        cx += im.width + 4
        rh = max(rh, im.height)
    sheet.save(os.path.join(PREV, "sheet_preview.png"))

    # Write src/data.bin: "BSTD", sprite count, sprite table, font count, font table
    nspr, nfont = len(blobs), len(font_blobs)
    tbl_off = 20
    font_tbl = tbl_off + 4 * nspr
    cur = font_tbl + 4 * nfont
    offs, foffs = [], []
    for b in blobs:
        offs.append(cur)
        cur += len(b)
    for b in font_blobs:
        foffs.append(cur)
        cur += len(b)
    out = bytearray(struct.pack("<4sIIII", b"BSTD", nspr, tbl_off, nfont, font_tbl))
    out += struct.pack("<%dI" % nspr, *offs)
    out += struct.pack("<%dI" % nfont, *foffs)
    for b in blobs + font_blobs:
        out += b

    bin_path = os.path.join(ROOT, "src", "data.bin")
    with open(bin_path, "wb") as f:
        f.write(out)

    # Emit src/data.h
    lines = [
        "/* Generated by tools/pack.py from official MadPuffers Basketball Stars assets. */",
        "#ifndef BSTAR_DATA_H",
        "#define BSTAR_DATA_H",
        "#include <stdint.h>",
        "",
        "enum {",
    ]
    for i, nm in enumerate(enums):
        lines.append("  %s = %d," % (nm, i))
    lines += [
        "  SPR_COUNT = %d," % nspr,
        "};",
        "",
        "enum {",
    ] + ["  %s = %d," % (nm, i) for i, nm in enumerate(font_enums)] + [
        "  FONT_COUNT = %d," % nfont,
        "};",
        "#endif",
        "",
    ]
    with open(os.path.join(ROOT, "src", "data.h"), "w") as f:
        f.write("\n".join(lines))

    make_icon()
    print("Packed %d Basketball Stars sprites -> %s (%d bytes, %.1f KB)" % (nspr, bin_path, len(out), len(out) / 1024.0))


if __name__ == "__main__":
    main()
