#!/usr/bin/env python3
"""Pack official Kooapps Snake.io v3.0.14 ripped sprites into src/data.bin and src/data.h."""
import os
import struct
import subprocess
import sys
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEX = os.path.expanduser("~/Documents/Assets/gamesrc/snakeio/ripped/Assets/Texture2D")
PREV = os.path.expanduser("~/Documents/Assets/gamesrc/snakeio/preview")


def rgb565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def trim_alpha(im, thresh=110):
    """Trim low-alpha glow halo so sprites have crisp edges on dark arena."""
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
    if x1 < x0:
        return im
    return im.crop((x0, y0, x1 + 1, y1 + 1))


def fit_box(im, max_w, max_h):
    w, h = im.size
    sc = min(max_w / float(w), max_h / float(h))
    nw = max(2, int(round(w * sc)))
    nh = max(2, int(round(h * sc)))
    return im.resize((nw, nh), Image.LANCZOS)


def pack_sprite(im, ox, oy, max_colors=15, opaque=False):
    im = im.convert("RGBA")
    w, h = im.size
    px = list(im.getdata())
    pts = [(r, g, b) for (r, g, b, a) in px if opaque or a >= 100]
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
            if not opaque and a < 100:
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
    src = os.path.join(TEX, "AppIcon.png")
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

    # 1. Official Snake.io logo (logo_no_dot.png + crisp dot from ChargingZoneAtlas center between E and I)
    cz_atlas = Image.open(os.path.join(TEX, "sactx-0-1024x512-Crunch-ChargingZoneAtlas-96b9e8ba.png")).convert("RGBA")
    logo_raw = Image.open(os.path.join(TEX, "logo_no_dot.png")).convert("RGBA")
    left_part = logo_raw.crop((106, 0, 316, logo_raw.height))
    right_part = logo_raw.crop((316, 0, 388, logo_raw.height))
    gap = 24
    logo_full = Image.new("RGBA", (left_part.width + gap + right_part.width, logo_raw.height), (0, 0, 0, 0))
    logo_full.alpha_composite(left_part, (0, 0))
    logo_full.alpha_composite(right_part, (left_part.width + gap, 0))
    dot_src = trim_alpha(cz_atlas.crop((220, 220, 292, 292)), thresh=60).resize((16, 16), Image.LANCZOS)
    # Place dot on baseline between E and I
    logo_full.alpha_composite(dot_src, (left_part.width + (gap - 16) // 2, 76))
    logo = fit_box(trim_alpha(logo_full, thresh=60), 220, 44)
    add("SPR_LOGO", logo, -logo.width // 2, -logo.height // 2, colors=15, preview=True)

    # Official ChargingZone crosshair (tinted cyan) + ReaperHealthBar pill (tinted crimson)
    cz_ring = trim_alpha(cz_atlas.crop((0, 0, 512, 512)), thresh=80).resize((68, 68), Image.LANCZOS)
    cpx = cz_ring.load()
    for yy in range(cz_ring.height):
        for xx in range(cz_ring.width):
            r, g, b, a = cpx[xx, yy]
            if a > 80:
                cpx[xx, yy] = (90, 240, 255, a)
    add("SPR_CHARGE_ZONE", cz_ring, -34, -34, colors=15, preview=False)

    rh_atlas = Image.open(os.path.join(TEX, "sactx-0-1024x128-Crunch-ReaperHealthBarAtlas-82b44c37.png")).convert("RGBA")
    rh_bar = trim_alpha(rh_atlas.crop((0, 0, 592, 128)), thresh=80).resize((82, 14), Image.LANCZOS)
    rpx = rh_bar.load()
    for yy in range(rh_bar.height):
        for xx in range(rh_bar.width):
            r, g, b, a = rpx[xx, yy]
            if a > 80:
                rpx[xx, yy] = (170, 32, 42, a)
    add("SPR_REAPER_BAR", rh_bar, -41, -7, colors=15, preview=False)

    # 2. Official arena tile (background2.png -> 32x32 opaque tile!)
    bgt = Image.open(os.path.join(TEX, "background2.png")).convert("RGBA").resize((32, 32), Image.LANCZOS)
    add("SPR_BG_TILE", bgt, 0, 0, colors=15, opaque=True, preview=True)

    # 3. Official 7 glowing Pellets from PelletsAtlas (3x3 grid starting y=108, cell ~134x134)
    pel_atlas = Image.open(os.path.join(TEX, "sactx-0-512x512-DXT5|BC3-PelletsAtlas-ad905138.png")).convert("RGBA")
    pel_coords = [
        (0, 108, 134, 242),   # orange
        (134, 108, 268, 242), # cyan
        (0, 242, 134, 376),   # red
        (134, 242, 268, 376), # gold
        (0, 376, 134, 510),   # purple
        (134, 376, 268, 510), # pink
        (268, 376, 402, 510), # green
    ]
    for i, box in enumerate(pel_coords):
        p = trim_alpha(pel_atlas.crop(box), thresh=120)
        p_sm = p.resize((7, 7), Image.LANCZOS)
        p_lg = p.resize((12, 12), Image.LANCZOS)
        add("SPR_PEL_SM_%d" % i, p_sm, -3, -3, colors=15, preview=True)
        add("SPR_PEL_LG_%d" % i, p_lg, -6, -6, colors=15, preview=(i < 4))

    # 4. Roaming golden pellet + Warning sign + Flame + Skull + Gold Crown
    roam = fit_box(trim_alpha(Image.open(os.path.join(TEX, "roaming_pellet_default.png")), thresh=80), 16, 16)
    add("SPR_ROAM_PEL", roam, -roam.width // 2, -roam.height // 2, colors=15, preview=True)

    warn = fit_box(trim_alpha(Image.open(os.path.join(TEX, "WarningSign_0.png")), thresh=80), 22, 20)
    add("SPR_WARN", warn, -warn.width // 2, -warn.height // 2, colors=15, preview=True)

    ig = Image.open(os.path.join(TEX, "sactx-0-1024x1024-Crunch-InGameAtlas-1f08f2e4.png")).convert("RGBA")
    flame = fit_box(trim_alpha(ig.crop((352, 120, 448, 224)), thresh=80), 16, 18)
    add("SPR_FLAME", flame, -flame.width // 2, -flame.height // 2, colors=15, preview=True)

    skull = fit_box(trim_alpha(ig.crop((732, 840, 888, 1020)), thresh=80), 16, 18)
    add("SPR_SKULL", skull, -skull.width // 2, -skull.height // 2, colors=15, preview=True)

    sh = Image.open(os.path.join(TEX, "sactx-0-1024x2048-Crunch-SharedAtlas-8dfb7813.png")).convert("RGBA")
    # Gold #1 crown in SharedAtlas around (585, 895, 680, 965)
    crown = fit_box(trim_alpha(sh.crop((585, 895, 680, 965)), thresh=80), 16, 14)
    add("SPR_CROWN", crown, -crown.width // 2, -crown.height // 2, colors=15, preview=True)

    # Official Snake.io glossy trapezoid menu buttons from SharedAtlas!
    btn_g = trim_alpha(sh.crop((10, 774, 470, 945)), thresh=80).resize((156, 22), Image.LANCZOS)
    btn_b = trim_alpha(sh.crop((16, 1210, 610, 1405)), thresh=80).resize((156, 22), Image.LANCZOS)
    add("SPR_BTN_GREEN", btn_g, -btn_g.width // 2, -btn_g.height // 2, colors=15, preview=True)
    add("SPR_BTN_BLUE",  btn_b, -btn_b.width // 2, -btn_b.height // 2, colors=15, preview=True)

    # 5. ALL 10 Classic Base Skins from BaseSkinAtlas (body + head rotated right=0 deg)
    base_a = Image.open(os.path.join(TEX, "sactx-0-2048x1024-Crunch-BaseSkinAtlas-cb3ebb4f.png")).convert("RGBA")
    # Pairs of (name, body_box, head_box) from visual inspection of BaseSkinAtlas
    base_skins = [
        ("YELLOW", (1132, 632, 1288, 772), (  28, 616,  188, 760)),
        ("CYAN",   ( 472, 632,  628, 772), ( 248, 396,  408, 540)),
        ("MINT",   (  32, 192,  188, 332), ( 468, 176,  632, 320)),
        ("RED",    ( 472, 412,  624, 552), ( 684, 616,  852, 760)),
        ("ORANGE", ( 252, 852,  408, 992), ( 252, 176,  408, 320)),
        ("PURPLE", ( 692, 192,  848, 332), ( 472, 836,  628, 980)),
        ("LIME",   (  32, 412,  184, 552), ( 688, 836,  848, 980)),
        ("PINK",   (  32, 852,  184, 992), ( 912, 836, 1068, 980)),
        ("WHITE",  (1132, 852, 1288, 992), ( 252, 616,  408, 760)),
        ("SHADOW", ( 692, 412,  844, 552), ( 912, 616, 1068, 760)),
    ]

    # 6 Special v3.0.14 Character Skins: (name, file, body_box, head_box, head_rot_to_up)
    spec_skins = [
        ("FIRE",  "sactx-0-512x256-Crunch-FireSkinAtlas-d5cf5bf9.png",  (368, 136, 468, 232), ( 20,  76, 176, 248), 0),
        ("ICE",   "sactx-0-512x256-Crunch-IceSkinAtlas-f029880f.png",   (320, 136, 428, 232), (160, 116, 280, 232), 0),
        ("DINO",  "sactx-0-512x256-Crunch-DinoSkinAtlas-db31e389.png",  (348, 156, 440, 240), ( 24, 112, 160, 256), 0),
        ("ROBOT", "sactx-0-512x256-Crunch-RobotSkinAtlas-d0ce5e4b.png", (372, 128, 488, 224), ( 20,  92, 172, 236), 180),
        ("CAT",   "sactx-0-512x256-Crunch-CatSkinAtlas-dc0387ae.png",   (316, 140, 416, 236), (164, 108, 276, 236), 0),
        ("DEMON", "sactx-0-512x256-Crunch-DemonSkinAtlas-f7506980.png", (376, 168, 460, 256), ( 20, 128, 188, 256), 0),
    ]

    # Pack bodies (14x14 normal + 20x20 thick for large snakes/Reaper) and 8-dir heads (18x18) for ALL 16 skins
    all_heads_up = []
    all_bodies_lg = []
    for i, (nm, bbox, hbox) in enumerate(base_skins):
        body_raw = trim_alpha(base_a.crop(bbox), thresh=135)
        body = body_raw.resize((14, 14), Image.LANCZOS)
        add("SPR_BODY_%d" % i, body, -7, -7, colors=15, preview=True)
        all_bodies_lg.append((i, body_raw.resize((20, 20), Image.LANCZOS)))
        hd_up = trim_alpha(base_a.crop(hbox), thresh=125)
        all_heads_up.append((i, nm, hd_up))

    for k, (nm, fn, bbox, hbox, rot0) in enumerate(spec_skins):
        idx = 10 + k
        im = Image.open(os.path.join(TEX, fn)).convert("RGBA")
        body_raw = trim_alpha(im.crop(bbox), thresh=115)
        body = body_raw.resize((14, 14), Image.LANCZOS)
        add("SPR_BODY_%d" % idx, body, -7, -7, colors=15, preview=True)
        all_bodies_lg.append((idx, body_raw.resize((20, 20), Image.LANCZOS)))
        hd_up = trim_alpha(im.crop(hbox), thresh=105)
        if rot0:
            hd_up = hd_up.rotate(rot0, expand=True)
        all_heads_up.append((idx, nm, hd_up))

    for idx, blg in all_bodies_lg:
        add("SPR_BODY_LG_%d" % idx, blg, -10, -10, colors=15, preview=False)

    # Emit 8 pre-rotated head sprites per skin (0=right, 1=DR, 2=down, 3=DL, 4=left, 5=UL, 6=up, 7=UR)
    # PIL rotate(deg) rotates CCW, so UP -> RIGHT is -90, UP -> DOWN is 180, UP -> LEFT is +90
    rot_degs = [-90, -135, 180, 135, 90, 45, 0, -45]
    for idx, nm, hd_up in all_heads_up:
        # Fit into square canvas before rotating for consistent scale
        sq = Image.new("RGBA", (64, 64), (0, 0, 0, 0))
        fh = fit_box(hd_up, 52, 52)
        sq.alpha_composite(fh, ((64 - fh.width) // 2, (64 - fh.height) // 2))
        for d, deg in enumerate(rot_degs):
            r = sq.rotate(deg, resample=Image.BICUBIC)
            r = r.resize((18, 18), Image.LANCZOS)
            add("SPR_HEAD_%d_%d" % (idx, d), r, -9, -9, colors=15, preview=(d == 0))

    # Save visual preview contact sheet
    sheet = Image.new("RGBA", (320, 240), (22, 24, 34, 255))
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
    out += struct.pack("<4sII", b"SNKD", nspr, tbl_off)
    out += struct.pack("<%dI" % nspr, *offs)
    for b in blobs:
        out += b

    bin_path = os.path.join(ROOT, "src", "data.bin")
    with open(bin_path, "wb") as f:
        f.write(out)

    lines = [
        "/* Generated by tools/pack.py from official Snake.io v3.0.14 assets. */",
        "#ifndef SNAKEIO_DATA_H",
        "#define SNAKEIO_DATA_H",
        "#include <stdint.h>",
        "",
        "#define SIO_SKIN_COUNT 16",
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
    print("Packed %d Snake.io v3.0.14 sprites -> %s (%d bytes, %.1f KB)" % (nspr, bin_path, len(out), len(out) / 1024.0))


if __name__ == "__main__":
    main()
