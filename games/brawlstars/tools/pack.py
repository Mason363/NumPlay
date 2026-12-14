#!/usr/bin/env python3
"""Packs Brawl Stars v14.45 pictures, the Brawlers' 3D models as battle sprites, Lilita One bitmap fonts,
the 22 Brawlers, 5 maps and the icon."""
import ast
import os
import struct
import subprocess
import sys
import zipfile
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC_DIR = os.path.expanduser("~/Documents/Assets/gamesrc/brawlstars")
SPR_DIR = os.path.join(SRC_DIR, "extracted", "sprites_clean")
RAW_DIR = os.path.join(SRC_DIR, "spec", "raw")
APK_DIR = os.path.join(SRC_DIR, "dl", "apk")
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import models  # noqa: E402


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


def pack_ttf_font(ttf_path, px_size):
    """Rasterize the game's LilitaOne-Regular.ttf into compact 1-bit bitmap font (ASCII 32..95)."""
    font = ImageFont.truetype(ttf_path, px_size)
    entries = []
    bits_all = bytearray()
    max_h = px_size
    # Reference ascent from 'H'
    dummy = Image.new("L", (40, 40), 0)
    dr = ImageDraw.Draw(dummy)
    dr.text((4, 4), "H", fill=255, font=font)
    hbb = dummy.getbbox() or (4, 4, 12, 14)
    ref_top = hbb[1]

    for code in range(32, 96):
        ch = chr(code)
        if code == 32:
            entries.append((0, 0, 0, max(3, px_size // 3 + 1), 0))
            continue
        canvas = Image.new("L", (40, 40), 0)
        ImageDraw.Draw(canvas).text((4, 4), ch, fill=255, font=font)
        bb = canvas.getbbox()
        if not bb:
            entries.append((0, 0, 0, max(3, px_size // 3 + 1), 0))
            continue
        sub = canvas.crop(bb)
        nw, nh = sub.size
        yoff = max(-4, min(20, bb[1] - ref_top))
        adv = nw + (1 if px_size <= 11 else 2)
        bpr = (nw + 7) // 8
        bits = bytearray(bpr * nh)
        for yy in range(nh):
            for xx in range(nw):
                if sub.getpixel((xx, yy)) >= 110:
                    bits[yy * bpr + (xx >> 3)] |= 1 << (xx & 7)
        off = len(bits_all)
        bits_all += bits
        max_h = max(max_h, yoff + nh)
        entries.append((nw, nh, max(-128, min(127, yoff)), min(255, adv), off))

    tbl = bytearray()
    for gw, gh, yoff, adv, off in entries:
        tbl += struct.pack("<BBbBH", gw, gh, yoff, adv, off)
    blob = struct.pack("<BBH", min(255, max_h), len(entries), 0) + bytes(tbl) + bytes(bits_all)
    if len(blob) & 3:
        blob += b"\x00" * (4 - (len(blob) & 3))
    return blob


def make_icon():
    bg = Image.open(os.path.join(APK_DIR, "res", "drawable-xxxhdpi-v26", "layer_background.png")).convert("RGBA")
    fg = Image.open(os.path.join(APK_DIR, "res", "drawable-xxxhdpi-v26", "layer_foreground.png")).convert("RGBA")
    if bg.size != fg.size:
        bg = bg.resize(fg.size, Image.LANCZOS)
    comp = Image.alpha_composite(bg, fg)
    # Tight crop around foreground icon safe zone (adaptive icon has 18% outer margin)
    w, h = comp.size
    m = int(w * 0.16)
    comp = comp.crop((m, m, w - m, h - m)).resize((55, 56), Image.LANCZOS)
    out = os.path.join(ROOT, "src", "icon.png")
    comp.save(out, optimize=True)
    round_script = os.path.join(os.path.dirname(os.path.dirname(ROOT)), "tools", "round_icons.py")
    if os.path.exists(round_script):
        subprocess.check_call([sys.executable, round_script, out])


# All 22 classic Brawl Stars v14.45 Brawlers (order matches characters.txt!)
# The 22 classic Brawlers, numbers from characters.txt, skills.txt and projectiles.txt (spread = Spread / 2 degrees).
BRAWLERS = [
    # (name, icon, rarity, hp, speed, dmg, pellets, burst, spread, range, reload_ms, proj_spd, atk_style, sup_style, sup_dmg, sup_pellets, sup_range, color, UltiChargeMul, UltiChargeUltiMul)
    ('SHELLY', 'shelly', 0, 3600, 720, 300, 5, 1, 30, 22, 1500, 2935, 0, 0, 320, 9, 23, 0x9b4dca, 128, 120),
    ('COLT', 'colt', 0, 2800, 720, 300, 1, 6, 0, 27, 1600, 3804, 1, 1, 300, 12, 33, 0xe53935, 115, 90),
    ('BULL', 'bull', 0, 5200, 770, 400, 5, 1, 45, 16, 1600, 2853, 0, 2, 800, 1, 33, 0x283593, 95, 120),
    ('BROCK', 'brock', 0, 2800, 720, 1100, 1, 1, 0, 30, 2100, 3044, 2, 3, 1040, 6, 25, 0x1e88e5, 120, 80),
    ('RICO', 'rick', 1, 2400, 720, 280, 1, 5, 7, 29, 1200, 3478, 3, 4, 280, 12, 40, 0xacc1, 120, 120),
    ('SPIKE', 'spike', 4, 2400, 720, 480, 1, 1, 0, 23, 2000, 2174, 4, 5, 400, 1, 23, 0x43a047, 120, 120),
    ('BARLEY', 'barley', 1, 2400, 720, 600, 1, 1, 0, 22, 2000, 1750, 5, 6, 480, 5, 28, 0x1565c0, 115, 80),
    ('JESSIE', 'jess', 0, 3200, 720, 820, 1, 1, 0, 27, 1800, 2609, 6, 7, 240, 1, 15, 0xf4511e, 85, 100),
    ('NITA', 'nita', 0, 3800, 720, 740, 1, 1, 0, 18, 1250, 2718, 7, 8, 400, 1, 15, 0xd81b60, 85, 90),
    ('DYNAMIKE', 'mike', 0, 2800, 720, 760, 2, 1, 15, 22, 1700, 1900, 5, 9, 2000, 1, 22, 0xfb8c00, 120, 100),
    ('EL PRIMO', 'primo', 1, 5800, 770, 360, 1, 4, 0, 9, 800, 3261, 7, 10, 800, 1, 27, 0x1976d2, 120, 120),
    ('MORTIS', 'mortis', 3, 3800, 820, 800, 1, 1, 0, 8, 2500, 2700, 8, 11, 800, 1, 30, 0x6a1b9a, 120, 120),
    ('CROW', 'crow', 4, 2400, 820, 280, 3, 1, 22, 26, 1500, 3261, 9, 12, 280, 8, 26, 0x37474f, 97, 85),
    ('POCO', 'poco', 1, 3800, 720, 660, 4, 1, 65, 21, 1600, 2500, 7, 13, 1840, 3, 28, 0xfdd835, 130, 150),
    ('BO', 'bo', 0, 3600, 720, 420, 1, 3, 15, 26, 1700, 2609, 2, 14, 1440, 3, 26, 0xff8f00, 95, 95),
    ('PIPER', 'piper', 2, 2400, 720, 1640, 1, 1, 0, 30, 2300, 4000, 10, 15, 800, 3, 26, 0xec407a, 90, 90),
    ('PAM', 'mj', 2, 4400, 720, 260, 3, 3, 30, 27, 1200, 4130, 0, 16, 320, 1, 15, 0xe91e63, 105, 130),
    ('TARA', 'taro', 3, 3200, 720, 380, 3, 1, 25, 24, 2000, 3152, 7, 17, 800, 1, 20, 0xab47bc, 82, 90),
    ('DARRYL', 'barrelbot', 2, 4000, 770, 260, 4, 2, 40, 18, 1800, 3044, 0, 2, 400, 1, 21, 0x5d4037, 140, 120),
    ('PENNY', 'penny', 2, 3200, 720, 840, 1, 1, 0, 27, 2000, 3000, 11, 18, 1200, 1, 15, 0xad1457, 100, 100),
    ('FRANK', 'frank', 2, 5800, 770, 1200, 4, 1, 65, 18, 800, 5000, 7, 19, 1200, 4, 21, 0x5e35b1, 120, 120),
    ('LEON', 'leon', 4, 3200, 820, 500, 1, 4, 17, 29, 1900, 3500, 12, 20, 0, 1, 20, 0xc853, 100, 100),
]


def load_maps():
    maps = {}
    cur = None
    for ln in open(os.path.join(RAW_DIR, "maps.txt")):
        if ln.startswith("{"):
            d = ast.literal_eval(ln.strip())
            if d.get("Group"):
                cur = d["Group"]
                maps[cur] = []
            if cur and d.get("Data"):
                maps[cur].append(d["Data"])
    return maps


def main():
    blobs = []
    enums = []

    def add_img(enum_name, im, max_colors=15, opaque=False, center=True):
        ox = -im.width // 2 if center else 0
        oy = -im.height // 2 if center else 0
        enums.append(enum_name)
        blobs.append(pack_pal_sprite(im, ox, oy, max_colors=max_colors, opaque=opaque))

    def load_spr(fname):
        return Image.open(os.path.join(SPR_DIR, fname)).convert("RGBA")

    # 1. All 22 Brawler 34x34 card portraits (opaque 15-color)
    for i, b in enumerate(BRAWLERS):
        im = load_spr(f"ui_hero_icon_{b[1]}_small.png")
        card = im.resize((34, 34), Image.LANCZOS)
        add_img(f"SPR_PORTRAIT_{i}", card, max_colors=15, opaque=True, center=False)

    # Battle sprites from each Brawler's own 3D model, feet on the pivot (tools/models.py)
    if not all(os.path.exists(models.sprite_name(i, "blue", models.DIRS - 1, models.WALK_FRAMES))
               for i in range(len(BRAWLERS))):
        models.main()
    nframes = 1 + models.WALK_FRAMES
    zf = zipfile.ZipFile(models.APK)
    btab = models.brawler_table(zf)
    walk_ms = [models.walk_ms(zf, b) for b in btab]
    red_slot = []

    def add_bodies(name, team, which):
        for k, i in enumerate(which):
            for d in range(models.DIRS):
                for f in range(nframes):
                    im = Image.open(models.sprite_name(i, team, d, f)).convert("RGBA")
                    bb = im.split()[3].point(lambda v: 255 if v >= 96 else 0).getbbox()
                    enums.append(name if (k, d, f) == (0, 0, 0) else None)
                    blobs.append(pack_pal_sprite(im.crop(bb), bb[0] - models.ORIGIN[0], bb[1] - models.ORIGIN[1]))

    add_bodies("SPR_BODY_0", "blue", range(len(BRAWLERS)))
    reds = [i for i, b in enumerate(btab) if b["red"] != b["blue"]]
    red_slot = [reds.index(i) if i in reds else -1 for i in range(len(BRAWLERS))]
    add_bodies("SPR_BODY_RED_0", "red", reds)

    # 2. Arena tiles from level.sc (16x22, feet on the 16x16 cell)
    def add_tile(enum_name, fname, w=16, h=22, opaque=False):
        im = load_spr(fname).resize((w, h), Image.LANCZOS)
        enums.append(enum_name)
        # Pivot at top-left of tile footprint (x=0, y=16-h so 2.5D top overhangs cleanly!)
        blobs.append(pack_pal_sprite(im, 0, 16 - h, max_colors=15, opaque=opaque))

    add_tile("SPR_T_WALL",       "lv_blocking1_mid_1.png", 16, 22)
    add_tile("SPR_T_MINE_WALL",  "lv_mine_blocking1_mid_1.png", 16, 22)
    add_tile("SPR_T_STONE",      "lv_indestructible_mid_1.png", 16, 22)
    add_tile("SPR_T_CACTUS",     "lv_cactus_tile_mid_1.png", 16, 22)
    add_tile("SPR_T_BARREL",     "lv_mine_barrel_1_mid_1.png", 16, 21)
    add_tile("SPR_T_FENCE",      "lv_fence_tile_mid_1.png", 16, 20)
    add_tile("SPR_T_BUSH_G",     "lv_forest_mid_1.png", 16, 22)
    add_tile("SPR_T_BUSH_Y",     "lv_oasis_respawningforest_mid_1.png", 16, 22)
    add_tile("SPR_T_BUSH_M",     "lv_mine_respawningforest_mid_1.png", 16, 22)
    add_tile("SPR_T_WATER",      "lv_water_tile_mid_1.png", 16, 16, opaque=True)
    add_tile("SPR_T_POWERBOX",   "lv_powerup_barrel.png", 16, 22)
    add_tile("SPR_T_BONES",      "lv_destructable_mid_1.png", 16, 15)
    add_tile("SPR_T_DECO",       "lv_fragile_mid_1.png", 14, 16)
    add_tile("SPR_T_SAFE",       "lv_heist_safe.png", 26, 30)
    add_tile("SPR_T_GEMMINE",    "lv_spawn_hole.png", 24, 24)
    for enm, fn in [("SPR_GOAL_BLUE", "lv_brawl_ball_goal_blue.png"), ("SPR_GOAL_RED", "lv_brawl_ball_goal_red.png")]:
        add_img(enm, load_spr(fn).resize((72, 28), Image.LANCZOS), 15)

    # 3. Pickups, Mode Icons, Projectiles, Effects from ui.sc & effects.sc
    add_img("SPR_GEM",         load_spr("ef_gem_rotate.png").resize((12, 12), Image.LANCZOS), 15)
    add_img("SPR_BALL",        load_spr("ef_bb_ball.png").resize((14, 14), Image.LANCZOS), 15)
    add_img("SPR_STAR",        load_spr("ef_wanted_star_pickup.png").resize((13, 13), Image.LANCZOS), 15)
    add_img("SPR_POISON",      load_spr("ef_poison_skull.png").resize((14, 14), Image.LANCZOS), 15)
    add_img("SPR_HIT",         load_spr("ef_hit_star.png").resize((14, 12), Image.LANCZOS), 15)
    add_img("SPR_PROJ_BLUE",   load_spr("ef_fireball_blue.png").resize((10, 10), Image.LANCZOS), 15)
    add_img("SPR_PROJ_RED",    load_spr("ef_fireball_red.png").resize((10, 10), Image.LANCZOS), 15)
    add_img("SPR_PROJ_ORB",    load_spr("ef_electricity_ball.png").resize((11, 11), Image.LANCZOS), 15)
    add_img("SPR_PROJ_STAR",   load_spr("ef_leaf_throwingstar_blue.png").resize((11, 11), Image.LANCZOS), 15)
    add_img("SPR_TROPHY",      load_spr("ui_icon_trophy.png").resize((16, 15), Image.LANCZOS), 15)
    add_img("SPR_COIN",        load_spr("ui_gatcha_summary_coins.png").resize((14, 15), Image.LANCZOS), 15)
    add_img("SPR_PP",          load_spr("ui_icon_powerpoints.png").resize((13, 14), Image.LANCZOS), 15)
    # Brawl Box from ui.sc shop_gatcha_box (cropped by tools in gamesrc)
    add_img("SPR_BOX",         load_spr("ui_shop_gatcha_box_crop.png").resize((60, 60), Image.LANCZOS), 15, opaque=True)

    # Mode Icons (22x22 for lobby cards!)
    for enm, fn in [
        ("SPR_MODE_GEMGRAB",   "ui_event_icon_gemgrab.png"),
        ("SPR_MODE_SHOWDOWN",  "ui_event_icon_survival.png"),
        ("SPR_MODE_BRAWLBALL", "ui_event_icon_brawlball.png"),
        ("SPR_MODE_BOUNTY",    "ui_event_icon_wanted.png"),
        ("SPR_MODE_HEIST",     "ui_event_icon_heist.png"),
    ]:
        add_img(enm, load_spr(fn).resize((22, 22), Image.LANCZOS), 15)

    # 4. Loading screen backdrop from loading.sc
    bg_raw = load_spr("ld_loading_bg.png")
    bg_full = bg_raw.resize((320, 192), Image.LANCZOS)
    add_img("SPR_TITLE_BG", bg_full, max_colors=48, opaque=True, center=False)

    # 5. Lilita One (the game's font, SIL OFL 1.1)
    ttf = os.path.join(APK_DIR, "assets", "font", "LilitaOne-Regular.ttf")
    font_sm = pack_ttf_font(ttf, 10)
    font_md = pack_ttf_font(ttf, 14)
    font_lg = pack_ttf_font(ttf, 22)

    # Assemble data.bin
    npics = len(blobs)
    hdr_len = 20 + 4 * npics
    off = hdr_len
    offs = []
    for b in blobs:
        offs.append(off)
        off += len(b)
    f0 = off; off += len(font_sm)
    f1 = off; off += len(font_md)
    f2 = off; off += len(font_lg)

    out = bytearray()
    out += struct.pack("<4sIIII", b"BSDA", npics, f0, f1, f2)
    out += struct.pack(f"<{npics}I", *offs)
    for b in blobs:
        out += b
    out += font_sm + font_md + font_lg

    os.makedirs(os.path.join(ROOT, "src"), exist_ok=True)
    bin_path = os.path.join(ROOT, "src", "data.bin")
    with open(bin_path, "wb") as f:
        f.write(out)

    # Emit src/data.h
    h = [
        "/* Generated by tools/pack.py from Brawl Stars v14.45 assets. */",
        "#ifndef BS_DATA_H",
        "#define BS_DATA_H",
        "#include <stdint.h>",
        "",
        "enum {",
    ]
    for i, nm in enumerate(enums):
        if nm:
            h.append(f"  {nm} = {i},")
    h += [
        f"  SPR_COUNT = {npics},",
        "};",
        "",
        "#define BRAWLER_COUNT 22",
        f"#define BODY_DIRS {models.DIRS}",
        f"#define BODY_FRAMES {nframes} /* idle, then the walk cycle */",
        "typedef struct {",
        "  const char *name;",
        "  uint8_t rarity;",
        "  uint16_t hp;",
        "  uint16_t speed;",
        "  uint16_t atk_dmg;",
        "  uint8_t atk_pellets;",
        "  uint8_t atk_burst;",
        "  uint8_t atk_spread;",
        "  uint8_t atk_range;",
        "  uint16_t reload_ms;",
        "  uint16_t proj_spd;",
        "  uint8_t atk_style;",
        "  uint8_t sup_style;",
        "  uint16_t sup_dmg;",
        "  uint8_t sup_pellets;",
        "  uint8_t sup_range;",
        "  uint16_t col565;",
        "  uint8_t ulti_mul, ulti_ulti_mul;",
        "} BrawlerDef;",
        "",
        "extern const BrawlerDef BS_BRAWLERS[BRAWLER_COUNT];",
        "extern const int8_t BS_BODY_RED[BRAWLER_COUNT];  /* slot in the red team's bodies, -1 = same as blue */",
        "extern const uint16_t BS_WALK_MS[BRAWLER_COUNT]; /* one walk cycle */",
        "",
        "enum { MODE_GEMGRAB = 0, MODE_SHOWDOWN, MODE_BRAWLBALL, MODE_BOUNTY, MODE_HEIST, MODE_COUNT };",
        "typedef struct {",
        "  const char *name;",
        "  const char *map_name;",
        "  uint8_t mode;",
        "  uint8_t theme;",
        "  uint8_t w, h;",
        "  const char *rows;",
        "} MapDef;",
        "",
        "extern const MapDef BS_MAPS[MODE_COUNT];",
        "#endif",
        "",
    ]
    with open(os.path.join(ROOT, "src", "data.h"), "w") as f:
        f.write("\n".join(h))

    # Emit src/brawlers_data.c with all 22 exact Brawlers + all 5 real maps from maps.txt!
    all_maps = load_maps()
    pick_maps = [
        ("GEM GRAB",   "Hard Rock Mine", 0, 0, "Gemgrab_1"),
        ("SHOWDOWN",   "Skull Creek",    1, 1, "Survival_1"),
        ("BRAWL BALL", "Backyard Bowl",  2, 2, "Laserball_1"),
        ("BOUNTY",     "Temple Ruins",   3, 1, "Wanted_1"),
        ("HEIST",      "Bandit Stash",   4, 1, "Bankheist_1"),
    ]
    c = [
        "/* Brawl Stars v14.45 Brawlers and maps. */",
        '#include "data.h"',
        "",
        "const BrawlerDef BS_BRAWLERS[BRAWLER_COUNT] = {",
    ]
    for b in BRAWLERS:
        hex_c = b[17]
        c565 = rgb565((hex_c >> 16) & 255, (hex_c >> 8) & 255, hex_c & 255)
        c.append(
            f'  {{ "{b[0]}", {b[2]}, {b[3]}, {b[4]}, {b[5]}, {b[6]}, {b[7]}, {b[8]}, {b[9]}, '
            f'{b[10]}, {b[11]}, {b[12]}, {b[13]}, {b[14]}, {b[15]}, {b[16]}, 0x{c565:04X}, {b[18]}, {b[19]} }},'
        )
    c.append("};")
    c.append("")
    for idx, (mname, map_disp, mode_id, theme, key) in enumerate(pick_maps):
        rows = all_maps[key]
        w, h_m = len(rows[0]), len(rows)
        # Keep Showdown 36x36 centered slice of Survival_1 OR full 60x60!
        # Full 60x60 is only 3600 bytes in ROM & RAM, fits effortlessly.
        c.append(f'static const char MAP_DATA_{idx}[{w * h_m + 1}] =')
        for r in rows:
            esc = r.replace("\\", "\\\\").replace('"', '\\"')
            c.append(f'  "{esc}"')
        c.append(";")
    c.append("")
    c.append("const int8_t BS_BODY_RED[BRAWLER_COUNT] = { " + ", ".join(map(str, red_slot)) + " };")
    c.append("const uint16_t BS_WALK_MS[BRAWLER_COUNT] = { " + ", ".join(map(str, walk_ms)) + " };")
    c.append("")
    c.append("const MapDef BS_MAPS[MODE_COUNT] = {")
    for idx, (mname, map_disp, mode_id, theme, key) in enumerate(pick_maps):
        rows = all_maps[key]
        w, h_m = len(rows[0]), len(rows)
        c.append(f'  {{ "{mname}", "{map_disp}", {mode_id}, {theme}, {w}, {h_m}, MAP_DATA_{idx} }},')
    c.append("};")
    c.append("")
    with open(os.path.join(ROOT, "src", "brawlers_data.c"), "w") as f:
        f.write("\n".join(c))

    make_icon()
    print(f"Packed {npics} sprites + 3 LilitaOne fonts -> {bin_path} ({len(out)} bytes)")


if __name__ == "__main__":
    main()
