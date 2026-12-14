#!/usr/bin/env python3
"""Packs Retro Bowl's own pictures, fonts and data files into src/data.bin, src/data.h and src/teams_data.c.

Reads ~/Documents/Assets/gamesrc/retrobowl (web build + spec/gm_assets.json). Run: make data."""
import json
import os
import struct
import subprocess
import sys
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WEB = os.path.expanduser("~/Documents/Assets/gamesrc/retrobowl/web")
SPEC = os.path.expanduser("~/Documents/Assets/gamesrc/retrobowl/spec")


def rgb565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


# sh_ColorReplaceBlend's keys: exact colours swapped for the team's (indices 1..11 in a team sprite)
KEYS = [
    (255, 0, 0),      # 1 helmet
    (128, 0, 0),      # 2 logo
    (128, 128, 255),  # 3 shirt
    (128, 128, 128),  # 4 sleeve
    (255, 0, 255),    # 5 pants
    (128, 0, 128),    # 6 pants shade
    (0, 0, 128),      # 7 stripe
    (0, 255, 0),      # 8 socks
    (0, 128, 0),      # 9 socks shade
    (0, 0, 255),      # 10 skin
    (255, 255, 0),    # 11 cleats
]
KIND_PAL4, KIND_PAL8, KIND_TEAM, KIND_OPAQUE8 = 0, 1, 2, 3


class Atlas:
    def __init__(self, gm):
        self.tex = [Image.open(os.path.join(WEB, f"RetroBowl_texture_{i}.png")).convert("RGBA") for i in range(3)]
        self.sprites = {s["_31"]: s for s in gm["sprites"] if s}
        self.tp = gm["tpages"]

    def frame(self, name, k):
        """Tight crop of frame k and its offset from the sprite's origin."""
        s = self.sprites[name]
        t = self.tp[s["_l1"][k]]
        sub = self.tex[t["_ll"]].crop((t["x"], t["y"], t["x"] + t["_a2"], t["y"] + t["_b2"]))
        if (t["_a2"], t["_b2"]) != (t["_hl"], t["_il"]):
            sub = sub.resize((t["_hl"], t["_il"]), Image.NEAREST)
        return sub, t["_fl"] - s.get("_g1", 0), t["_gl"] - s.get("_h1", 0), (t["_jl"], t["_kl"])

    def full(self, name, k):
        sub, ox, oy, (w, h) = self.frame(name, k)
        s = self.sprites[name]
        im = Image.new("RGBA", (w, h))
        im.paste(sub, (ox + s.get("_g1", 0), oy + s.get("_h1", 0)))
        return im

    def count(self, name):
        return len(self.sprites[name]["_l1"])


def align(b):
    return b + b"\x00" * (-len(b) & 3)


def pack_bits4(idx):
    out = bytearray((len(idx) + 1) // 2)
    for i, v in enumerate(idx):
        out[i >> 1] |= (v & 15) << ((i & 1) * 4)
    return bytes(out)


def sprite_blob(im, ox, oy, kind, max_colors=255):
    """w, h, ox, oy, kind, ncol, palette (RGB565), pixels (4 bits a pixel for KIND_PAL4, else a byte)."""
    im = im.convert("RGBA")
    bb = im.getbbox()
    if bb and kind != KIND_OPAQUE8:
        im = im.crop(bb)
        ox += bb[0]
        oy += bb[1]
    w, h = im.size
    px = list(im.getdata())
    pal, idx, lut = [], [], {}
    base = 13 if kind == KIND_TEAM else (0 if kind == KIND_OPAQUE8 else 1)
    if kind != KIND_TEAM:
        cols = [(r, g, b) for r, g, b, a in px if a >= 128 or kind == KIND_OPAQUE8]
        uniq = sorted(set(cols))
        if len(uniq) > max_colors:
            tmp = Image.new("RGB", (len(cols), 1))
            tmp.putdata(cols)
            q = tmp.quantize(colors=max_colors, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
            qp = q.getpalette()
            uniq = sorted({(qp[i * 3], qp[i * 3 + 1], qp[i * 3 + 2]) for i in set(q.getdata())})
    for r, g, b, a in px:
        if kind == KIND_TEAM:
            if a == 0:
                idx.append(0)
                continue
            if a < 200:
                idx.append(12)  # the soft shadow under a player
                continue
            if (r, g, b) in KEYS:
                idx.append(1 + KEYS.index((r, g, b)))
                continue
            c = (r, g, b)
            if c not in lut:
                lut[c] = base + len(pal)
                pal.append(c)
            idx.append(lut[c])
            continue
        if a < 128 and kind != KIND_OPAQUE8:
            idx.append(0)
            continue
        c = (r, g, b)
        if c not in lut:
            lut[c] = base + min(range(len(uniq)), key=lambda i: sum((c[j] - uniq[i][j]) ** 2 for j in range(3)))
        idx.append(lut[c])
    if kind != KIND_TEAM:
        pal = uniq
    assert base + len(pal) <= 256, (len(pal), kind)
    if kind == KIND_PAL8 and base + len(pal) <= 16:
        kind = KIND_PAL4
    data = pack_bits4(idx) if kind == KIND_PAL4 else bytes(idx)
    head = struct.pack("<HHhhBB", w, h, ox, oy, kind, len(pal))
    return align(head + struct.pack(f"<{len(pal)}H", *[rgb565(*c) for c in pal]) + data)


def banded(im, band=16):
    """A big opaque picture: rows in bands of `band`, each with 16 colours, 4 bits a pixel."""
    im = im.convert("RGB")
    w, h = im.size
    pals, rows, maps = [], [], []
    for y0 in range(0, h, band):
        part = im.crop((0, y0, w, min(h, y0 + band)))
        q = part.quantize(colors=16, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
        qp = q.getpalette()[:48]
        qp += [0] * (48 - len(qp))
        pals.append([rgb565(qp[i * 3], qp[i * 3 + 1], qp[i * 3 + 2]) for i in range(16)])
        d = list(q.getdata())
        maps.append(d)
        for r in range(part.height):
            rows.append(pack_bits4(d[r * w:(r + 1) * w]))
    return pals, rows, maps


def field_blob(atlas):
    """The field (clear, snow) and the rain field (the clear one's pixels with its own colours)."""
    clear = atlas.full("spr_field", 0).convert("RGB")
    snow = atlas.full("spr_field", 1).convert("RGB")
    rain = atlas.full("spr_field", 3).convert("RGB")
    w, h = clear.size
    pc, rc, mc = banded(clear)
    ps, rs, _ = banded(snow)
    # rain: each clear band index gets the mean rain colour of its pixels
    pr = []
    for b, m in enumerate(mc):
        y0 = b * 16
        acc = [[0, 0, 0, 0] for _ in range(16)]
        rp = rain.load()
        for i, k in enumerate(m):
            x, y = i % w, y0 + i // w
            r, g, bb = rp[x, y]
            a = acc[k]
            a[0] += r
            a[1] += g
            a[2] += bb
            a[3] += 1
        pr.append([rgb565(a[0] // a[3], a[1] // a[3], a[2] // a[3]) if a[3] else 0 for a in acc])
    out = struct.pack("<HHH", w, h, 16)
    for pals in (pc, pr, ps):
        for p in pals:
            out += struct.pack("<16H", *p)
    out = align(out)
    for rows in (rc, rs):
        for r in rows:
            out += r
    return align(out)


def crowd_blob(atlas):
    pals, rows, _ = banded(atlas.full("spr_fieldfans", 0), band=33)
    out = struct.pack("<HHH", 1300, 33, 33) + struct.pack("<16H", *pals[0])
    return align(align(out) + b"".join(rows))


def endzone_blob(atlas):
    """Grey end zones (clear, snow) as 16 levels: the game multiplies them by the home team's colour."""
    out = b""
    for k in (0, 1):
        im = atlas.full("spr_endzone", k).convert("RGBA")
        w, h = im.size
        idx = []
        for r, g, b, a in im.getdata():
            idx.append(0 if a < 128 else max(1, min(15, (r + 8) // 17)))
        out += struct.pack("<HH", w, h) + pack_bits4(idx)
    return align(out)


def font_blob(atlas, gm, name, upper=False):
    """A GameMaker pixel font: per glyph w, h, xoff, yoff, advance, offset; 1 bit a pixel."""
    f = {x["_31"]: x for x in gm["fonts"]}[name]
    t = gm["tpages"][f["_62"]]
    tex = atlas.tex[t["_ll"]]
    gl = {g["_82"]: g for g in f["_72"]}
    top = 99
    for code in range(48, 91):
        g = gl.get(code)
        if g and g["_a2"] and g["_b2"]:
            sub = tex.crop((t["x"] + g["x"], t["y"] + g["y"], t["x"] + g["x"] + g["_a2"], t["y"] + g["y"] + g["_b2"]))
            bb = sub.getbbox()
            if bb:
                top = min(top, bb[1])
    entries, bits, line = [], bytearray(), 0
    for code in range(32, 127):
        c = code
        if upper and 97 <= c <= 122 and c not in gl:
            c -= 32
        g = gl.get(c)
        if not g:
            entries.append((0, 0, 0, 0, gl[32]["shift"] if 32 in gl else 4, 0))
            continue
        sub = tex.crop((t["x"] + g["x"], t["y"] + g["y"], t["x"] + g["x"] + g["_a2"], t["y"] + g["y"] + g["_b2"]))
        bb = sub.getbbox() if g["_a2"] and g["_b2"] else None
        if not bb:
            entries.append((0, 0, 0, 0, g["shift"], 0))
            continue
        sub = sub.crop(bb)
        w, h = sub.size
        bpr = (w + 7) // 8
        gb = bytearray(bpr * h)
        p = sub.load()
        for yy in range(h):
            for xx in range(w):
                if p[xx, yy][3] >= 128:
                    gb[yy * bpr + (xx >> 3)] |= 1 << (xx & 7)
        entries.append((w, h, g.get("offset", 0) + bb[0], bb[1] - top, g["shift"], len(bits)))
        line = max(line, bb[1] - top + h)
        bits += gb
    out = struct.pack("<BB", line, len(entries))
    for w, h, xo, yo, adv, off in entries:
        out += struct.pack("<BBbbBxH", w, h, xo, yo, adv, off)
    return align(out + bits)


def parse_teams():
    lines = open(os.path.join(WEB, "Teams.txt")).read().splitlines()
    teams = []
    for ln in lines[1:]:
        p = ln.split("\t")
        if len(p) < 18:
            continue

        def col(s):
            v = int(s.strip().lstrip("$"), 16)
            return rgb565(v >> 16, (v >> 8) & 255, v & 255)
        teams.append(dict(name=p[1], conf=int(p[2]), div=int(p[3]), helm=col(p[4]), shirt=col(p[5]),
                          pants=col(p[6]), tert=col(p[7]), tla=p[8], dfn=int(p[9]), off=int(p[10]),
                          roof=int(p[14]), rain=int(p[15]), snow=int(p[16])))
    return teams


def schedule_blob():
    """12 seasons of 272 games (Schedule17.txt): week 5 bits, away 5, home 5."""
    rows = [l.split("\t") for l in open(os.path.join(WEB, "Schedule17.txt")).read().splitlines()[1:] if l.strip()]
    out = b""
    for r in rows:
        y, w, a, h = int(r[0]), int(r[1]), int(r[2]), int(r[3])
        assert 1 <= y <= 12 and 1 <= w <= 18
        out += struct.pack("<H", (w - 1) | (a << 5) | (h << 10))
    assert len(rows) == 12 * 272
    return align(out)


def names_blob():
    """First names (Names_F1.txt), then last names (Names_L.txt): offsets, then zero-ended strings."""
    def read(n):
        return [x.strip() for x in open(os.path.join(WEB, n), encoding="utf-8", errors="replace").read().splitlines()
                if x.strip() and x.strip().isascii() and len(x.strip()) <= 12]
    f, l = read("Names_F1.txt"), read("Names_L.txt")
    offs, body = [], b""
    for s in f + l:
        offs.append(len(body))
        body += s.encode() + b"\x00"
    assert len(body) < 65536
    return align(struct.pack("<HH", len(f), len(l)) + struct.pack(f"<{len(offs)}H", *offs) + body), len(f), len(l)


def make_icon():
    src = os.path.join(WEB, "icon.jpg")
    im = Image.open(src).convert("RGBA")
    w, h = im.size
    side = min(w, h)
    im = im.crop(((w - side) // 2, (h - side) // 2, (w + side) // 2, (h + side) // 2)).resize((55, 56), Image.LANCZOS)
    out = os.path.join(ROOT, "src", "icon.png")
    im.save(out, optimize=True)
    rs = os.path.join(os.path.dirname(os.path.dirname(ROOT)), "tools", "round_icons.py")
    if os.path.exists(rs):
        subprocess.check_call([sys.executable, rs, out])


# Player and ball frames, by name: (enum, sprite, frames)
TEAM_SPRITES = [
    ("RUN", "spr_run", None), ("RUN_BALL", "spr_run_ball", None), ("STAND", "spr_stand", None),
    ("STAND_BALL", "spr_stand_ball", None), ("QB_AIM", "spr_qb_aim", None), ("QB_THROW", "spr_qb_throw", None),
    ("HANDOFF", "spr_handoff", None), ("DIVE", "spr_dive", None), ("DIVE_BALL", "spr_dive_ball", None),
    ("FALL", "spr_falling", None), ("FALL_BALL", "spr_falling_ball", None), ("GETUP", "spr_getup", None),
    ("JUMP", "spr_jump_catch", None), ("STIFF", "spr_stiffarm", None), ("KICK", "spr_kick2", None),
    ("PLACE", "spr_place", None), ("CELEBRATE", "spr_celebrate", None), ("SPIKE", "spr_spike", None),
    ("HELMET", "spr_helmet", None), ("COACH", "spr_coach", None),
]
PAL_SPRITES = [
    ("BALL", "spr_ball1", None), ("GOALPOST", "spr_goal_post", [0]), ("GOAL_SHADOW", "spr_goal_shadow", None),
    ("SCOREBOARD", "spr_scoreboard", None), ("STARS", "spr_star_rating", None), ("STAR", "spr_star", None),
    ("WEATHER", "spr_weather", None), ("WIND", "spr_wind", None), ("AIM", "spr_aim", None),
    ("RAIN", "spr_rain", [0]), ("SNOW", "spr_snow", None), ("CONDITION", "spr_condition", None),
    ("ATTITUDE", "spr_attitude", None), ("XP", "spr_xp", None), ("TROPHY", "spr_trophy", None),
    ("CREDIT", "spr_credit", [0]), ("ROOKIE", "spr_rookie", None), ("CUP", "spr_cup", None),
    ("ARROW_R", "spr_arrowR2", None), ("ARROW_L", "spr_arrowL2", None), ("BOUNCE", "spr_bouncespot", None),
]


def main():
    gm = json.load(open(os.path.join(SPEC, "gm_assets.json")))
    atlas = Atlas(gm)
    sprites, enums = [], []

    def add(prefix, name, frames, kind):
        fr = frames if frames is not None else range(atlas.count(name))
        enums.append((f"SPR_{prefix}", len(sprites), len(list(fr))))
        for k in fr:
            sub, ox, oy, _ = atlas.frame(name, k)
            sprites.append(sprite_blob(sub, ox, oy, kind))

    for e, n, f in TEAM_SPRITES:
        add(e, n, f, KIND_TEAM)
    for e, n, f in PAL_SPRITES:
        add(e, n, f, KIND_PAL8)
    # the title picture, at 1:1 in the calculator's screen
    title = atlas.full("spr_title", 0).crop((80, 30, 400, 270))
    enums.append(("SPR_TITLE", len(sprites), 1))
    sprites.append(sprite_blob(title, 0, 0, KIND_OPAQUE8))

    fonts = [font_blob(atlas, gm, "fnt_tecmo_small"), font_blob(atlas, gm, "fnt_tecmo", upper=True),
             font_blob(atlas, gm, "fnt_tecmo_big")]
    names, nf, nl = names_blob()
    sections = [field_blob(atlas), crowd_blob(atlas), endzone_blob(atlas), schedule_blob(), names] + fonts
    # data.bin: "RBD2", sprite count, section count, sprite offsets, section offsets, blobs
    head_len = 12 + 4 * (len(sprites) + len(sections))
    offs, pos = [], head_len
    for b in sprites + sections:
        offs.append(pos)
        pos += len(b)
    out = struct.pack("<4sII", b"RBD2", len(sprites), len(sections)) + struct.pack(f"<{len(offs)}I", *offs)
    out += b"".join(sprites + sections)
    open(os.path.join(ROOT, "src", "data.bin"), "wb").write(out)

    teams = parse_teams()
    h = ["/* Generated by tools/pack.py from Retro Bowl's own files. */", "#ifndef RB_DATA_H", "#define RB_DATA_H",
         "#include <stdint.h>", "", "enum {"]
    for e, first, n in enums:
        h.append(f"  {e} = {first},")
        if n > 1:
            h.append(f"  {e}_N = {n},")
    h += [f"  SPR_COUNT = {len(sprites)},", "};", "",
          "enum { SEC_FIELD = 0, SEC_CROWD, SEC_ENDZONE, SEC_SCHEDULE, SEC_NAMES, SEC_FONT_SMALL, SEC_FONT, SEC_FONT_BIG };",
          f"#define NAMES_FIRST {nf}", f"#define NAMES_LAST {nl}", "#define SCHED_YEARS 12", "",
          "#define TEAM_COUNT 32", "typedef struct {", "  const char *name, *tla;",
          "  uint8_t conf, div, off, def, roof, rain, snow;", "  uint16_t helm, shirt, pants, tert;", "} TeamDef;",
          "extern const TeamDef RB_TEAMS[TEAM_COUNT];", "",
          "typedef struct { int16_t x, y; } RoutePt;", "typedef struct { uint8_t n; RoutePt p[4]; } RouteDef;",
          "#define ROUTE_COUNT 16", "extern const RouteDef RB_ROUTES[ROUTE_COUNT];", "#endif", ""]
    open(os.path.join(ROOT, "src", "data.h"), "w").write("\n".join(h))

    routes = {r["_31"]: r["_U1"] for r in gm["routes"]}
    use = ["route_streak", "route_post", "route_corner", "route_slant", "route_slant2", "route_out1", "route_out2",
           "route_dig1", "route_dig2", "route_curl", "route_comeback", "route_hitch", "route_flat", "route_fb_1",
           "route_fb_2", "route_fb_3"]
    c = ["/* Generated by tools/pack.py: the 32 teams (Teams.txt) and 16 routes (RetroBowl.js). */", '#include "data.h"',
         "", "const TeamDef RB_TEAMS[TEAM_COUNT] = {"]
    for t in teams:
        c.append(f'  {{ "{t["name"]}", "{t["tla"]}", {t["conf"]}, {t["div"]}, {t["off"]}, {t["dfn"]}, {t["roof"]}, '
                 f'{t["rain"]}, {t["snow"]}, 0x{t["helm"]:04X}, 0x{t["shirt"]:04X}, 0x{t["pants"]:04X}, '
                 f'0x{t["tert"]:04X} }},')
    c += ["};", "", "const RouteDef RB_ROUTES[ROUTE_COUNT] = {"]
    for n in use:
        p = [(int(q["x"]), int(q["y"])) for q in routes[n]][:4]
        while len(p) < 4:
            p.append(p[-1])
        c.append(f"  {{ {min(4, len(routes[n]))}, {{ " + ", ".join(f"{{ {x}, {y} }}" for x, y in p) + " } },  /* "
                 + n + " */")
    c += ["};", ""]
    open(os.path.join(ROOT, "src", "teams_data.c"), "w").write("\n".join(c))
    make_icon()
    print(f"data.bin {len(out)} bytes: {len(sprites)} sprites, {len(sections)} sections")


if __name__ == "__main__":
    main()
