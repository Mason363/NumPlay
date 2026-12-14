#!/usr/bin/env python3
"""Pack Zombie Tsunami's official Mobigame assets into src/data.bin, src/data.h, and src/icon.png."""
import gzip
import os
import struct
import subprocess
import sys
import zipfile
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GAMESRC = os.path.expanduser("~/Documents/Assets/gamesrc/zombietsunami")
APK = os.path.join(GAMESRC, "zt_405.apk")
EXT = os.path.join(GAMESRC, "extracted")
CONTACTS = os.path.join(GAMESRC, "contacts")


def rgb565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def parse_spr(d):
    """Mobigame .spr: MODU modules and FRAM frames (v5, v9 and v10 records; type 6 is an anchor)."""
    ver, = struct.unpack_from("<I", d, 8)
    pm = d.find(b"MODU")
    pf = d.find(b"FRAM")
    _, _, nmod = struct.unpack_from("<IIH", d, pm + 4)
    mod_stride = (pf - (pm + 14)) // nmod
    mods = [struct.unpack_from("<HHHHI", d, pm + 14 + i * mod_stride) for i in range(nmod)]
    pos = pf + 4
    nfram, = struct.unpack_from("<H", d, pos)
    pos += 2
    frames = []
    for _ in range(nfram):
        nfm, = struct.unpack_from("<H", d, pos)
        pos += 2
        fms = []
        for _ in range(nfm):
            if ver == 5:
                _, _, rgba, sx, sy, rot, midx, ox, oy = struct.unpack_from("<HIIfffHhh", d, pos)
                fms.append((0, rgba, sx, sy, rot, midx, float(ox), float(oy)))
                pos += 28
                continue
            ftype, = struct.unpack_from("<H", d, pos)
            if ftype == 0 and ver == 9:
                _, rgba, sx, sy, rot, _, _, _, midx, ox, oy = struct.unpack_from("<HIfffffhHhh", d, pos)
                fms.append((0, rgba, sx, sy, rot, midx, float(ox), float(oy)))
                pos += 34
            elif ftype == 0:
                _, rgba, sx, sy, rot, _, _, _, midx, ox, oy = struct.unpack_from("<HIfffffhHff", d, pos)
                fms.append((ftype, rgba, sx, sy, rot, midx, ox, oy))
                pos += 38
            else:
                _, rgba, sx, sy, rot, _, _, _, sub1, _, ox, oy = struct.unpack_from("<HIfffffhHHff", d, pos)
                fms.append((ftype, rgba, sx, sy, rot, sub1, ox, oy))
                pos += 40
        frames.append(fms)
    return mods, frames


def _tree_parts(tex, mods, frames, fi, ts, out, ox0=0.0, oy0=0.0):
    """Every module of frame fi at its place. Type-6 records are anchors the game fills in code: skipped."""
    for ftype, rgba, sx, sy, rot, idx, ox, oy in frames[fi]:
        if ftype != 0 or idx >= len(mods):
            continue
        mx, my, mw, mh, _ = mods[idx]
        x0, y0 = int(round(mx * ts)), int(round(my * ts))
        w0, h0 = max(1, int(round(mw * ts))), max(1, int(round(mh * ts)))
        part = tex.crop((x0, y0, x0 + w0, y0 + h0))
        nw, nh = max(1, int(round(w0 * abs(sx)))), max(1, int(round(h0 * abs(sy))))
        if nw * nh > 4000000:
            continue
        if sx < 0:
            part = part.transpose(Image.FLIP_LEFT_RIGHT)
        if sy < 0:
            part = part.transpose(Image.FLIP_TOP_BOTTOM)
        if (nw, nh) != part.size:
            part = part.resize((nw, nh), Image.LANCZOS)
        a = rgba & 255
        tint = ((rgba >> 8) & 255, (rgba >> 16) & 255, (rgba >> 24) & 255)
        if tint != (255, 255, 255) or a < 255:
            ch = list(part.split())
            for c in range(3):
                if tint[c] != 255:
                    ch[c] = ch[c].point([v * tint[c] // 255 for v in range(256)])
            if a < 255:
                ch[3] = ch[3].point([v * a // 255 for v in range(256)])
            part = Image.merge("RGBA", ch)
        if abs(rot) > 0.5:
            part = part.rotate(-rot, expand=True, resample=Image.BICUBIC)
        out.append((part, int(round((ox0 + ox) * ts)), int(round((oy0 + oy) * ts))))


def compose_frames(tex, mods, frames, layers, ts=0.5):
    """Frames drawn back to front at their own origins. Returns the canvas and its top-left in frame space."""
    parts = []
    for fi in layers:
        _tree_parts(tex, mods, frames, fi, ts, parts)
    minx = min(x for _, x, _ in parts)
    miny = min(y for _, _, y in parts)
    maxx = max(x + p.width for p, x, _ in parts)
    maxy = max(y + p.height for p, _, y in parts)
    canvas = Image.new("RGBA", (maxx - minx, maxy - miny), (0, 0, 0, 0))
    for p, x, y in parts:
        canvas.alpha_composite(p, (x - minx, y - miny))
    return canvas, (minx, miny)


def render_spr_frame(tex, mods, fms, tex_scale=0.5):
    parts = []
    minx = miny = 10**9
    maxx = maxy = -(10**9)
    for ftype, rgba, sx, sy, rot, midx, ox, oy in fms:
        if ftype != 0 or midx >= len(mods):
            continue
        mx, my, mw, mh, _ = mods[midx]
        x0 = int(round(mx * tex_scale))
        y0 = int(round(my * tex_scale))
        w0 = max(1, int(round(mw * tex_scale)))
        h0 = max(1, int(round(mh * tex_scale)))
        part = tex.crop((x0, y0, x0 + w0, y0 + h0))
        nw = max(1, int(round(w0 * abs(sx))))
        nh = max(1, int(round(h0 * abs(sy))))
        if sx < 0:
            part = part.transpose(Image.FLIP_LEFT_RIGHT)
        if sy < 0:
            part = part.transpose(Image.FLIP_TOP_BOTTOM)
        part = part.resize((nw, nh), Image.LANCZOS)
        if abs(rot) > 0.5:
            part = part.rotate(-rot, expand=True, resample=Image.BICUBIC)
        px = int(round(ox * tex_scale))
        py = int(round(oy * tex_scale))
        parts.append((part, px, py))
        minx = min(minx, px)
        miny = min(miny, py)
        maxx = max(maxx, px + part.width)
        maxy = max(maxy, py + part.height)
    if not parts or maxx <= minx or maxy <= miny:
        return Image.new("RGBA", (8, 8), (0, 0, 0, 0))
    w, h = min(800, maxx - minx), min(800, maxy - miny)
    canvas = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    for part, px, py in parts:
        canvas.alpha_composite(part, (px - minx, py - miny))
    bb = canvas.getbbox()
    return canvas.crop(bb) if bb else canvas


def fit_box(im, max_w, max_h):
    im = im.copy()
    bb = im.getbbox()
    if bb:
        im = im.crop(bb)
    scale = min(max_w / max(1, im.width), max_h / max(1, im.height))
    nw = max(2, int(round(im.width * scale)))
    nh = max(2, int(round(im.height * scale)))
    return im.resize((nw, nh), Image.LANCZOS)


def pack_pal_sprite(im, ox, oy, max_colors=15, opaque=False, alpha_thresh=110):
    """Pack RGBA sprite into 4-bit (<=15 colors) or 8-bit (<=254 colors) palettized RGB565."""
    im = im.convert("RGBA")
    w, h = im.size
    px = list(im.getdata())
    pts = [(r, g, b) for (r, g, b, a) in px if opaque or a >= alpha_thresh]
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
            if not opaque and a < alpha_thresh:
                indices.append(0)
                continue
            key = (r >> 2, g >> 2, b >> 2)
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
    """Pack official BerlinSansFBDemi-Bold.ttf ASCII 32..126 into compact 1bpp bitmap font."""
    font = ImageFont.truetype(ttf_path, px_size)
    entries = []
    bits_all = bytearray()
    ascent, descent = font.getmetrics()
    line_h = ascent + descent
    space_adv = max(3, int(round(font.getlength(" "))))
    for code in range(32, 127):
        ch = chr(code)
        if code == 32:
            entries.append((0, 0, 0, space_adv, 0))
            continue
        adv = max(2, int(round(font.getlength(ch))))
        canvas = Image.new("L", (px_size * 2, line_h + 8), 0)
        dr = ImageDraw.Draw(canvas)
        dr.text((2, 2), ch, fill=255, font=font)
        bb = canvas.getbbox()
        if not bb:
            entries.append((0, 0, 0, space_adv, 0))
            continue
        sub = canvas.crop(bb)
        gw, gh = sub.size
        yoff = max(0, bb[1] - 2)
        bpr = (gw + 7) // 8
        bits = bytearray(bpr * gh)
        for yy in range(gh):
            for xx in range(gw):
                if sub.getpixel((xx, yy)) >= 110:
                    bits[yy * bpr + (xx >> 3)] |= 1 << (xx & 7)
        off = len(bits_all)
        bits_all += bits
        entries.append((gw, gh, min(127, yoff), min(255, max(gw + 1, adv)), off))

    tbl = bytearray()
    for gw, gh, yoff, adv, off in entries:
        tbl += struct.pack("<BBbBH", gw, gh, yoff, adv, off)
    blob = struct.pack("<BBH", min(255, line_h), len(entries), 0) + bytes(tbl) + bytes(bits_all)
    if len(blob) & 3:
        blob += b"\x00" * (4 - (len(blob) & 3))
    return blob


ZOMBIE_SCALE = 0.30  # the port's scale for everything that runs on the road


def _slot_parts(tex, mods, frames, fi, slots, out, ox0=0.0, oy0=0.0, depth=0):
    """Frame fi with the frames given for its anchor slots (zombis.spr type-6 records), in record order."""
    for rec in frames[fi]:
        if rec[0] == 6:
            sub = slots.get(rec[5])
            if sub is not None and depth < 4:
                _slot_parts(tex, mods, frames, sub, slots, out, ox0 + rec[6], oy0 + rec[7], depth + 1)
            continue
        _tree_parts(tex, mods, [[rec]], 0, 0.5, out, ox0=ox0, oy0=oy0)


def build_zombie(tex_z, mods_z, frames_z, body_fi, head_fi, arm_fi=1148):
    """A zombie put together as the original does: the head in the body's slot 2, then the eye in the
    head's slot 3 with its pupil in slot 8, and the arm in slot 4. Returns the picture and its feet's offset."""
    slots = {2: head_fi, 3: 734, 8: 1144, 4: arm_fi}
    parts = []
    _slot_parts(tex_z, mods_z, frames_z, body_fi, slots, parts)
    minx = min(x for _, x, _ in parts)
    miny = min(y for _, _, y in parts)
    maxx = max(x + p.width for p, x, _ in parts)
    maxy = max(y + p.height for p, _, y in parts)
    canvas = Image.new("RGBA", (maxx - minx, maxy - miny), (0, 0, 0, 0))
    for p, x, y in parts:
        canvas.alpha_composite(p, (x - minx, y - miny))
    w = int(round(canvas.width * ZOMBIE_SCALE))
    h = int(round(canvas.height * ZOMBIE_SCALE))
    im = canvas.convert("RGBa").resize((w, h), Image.LANCZOS).convert("RGBA")
    return im, (int(round(minx * ZOMBIE_SCALE)), int(round(miny * ZOMBIE_SCALE)))


def build_giantz(tex_ny, mods_ny, frames_ny, head_fi, legs_fi):
    """Assemble GiantZ from official bg_ny.spr multi-eyed head + stomping legs."""
    head = render_spr_frame(tex_ny, mods_ny, frames_ny[head_fi])
    legs = render_spr_frame(tex_ny, mods_ny, frames_ny[legs_fi])
    head = fit_box(head, 48, 42)
    legs = fit_box(legs, 42, 22)
    canvas = Image.new("RGBA", (54, 58), (0, 0, 0, 0))
    canvas.alpha_composite(legs, (4, 34))
    canvas.alpha_composite(head, (4, 2))
    return fit_box(canvas, 48, 54)


def _scale_w(im, w):
    h = max(1, int(round(im.height * (w / float(im.width)))))
    return im.resize((w, h), Image.LANCZOS)


def _scale_h(im, h):
    w = max(1, int(round(im.width * (h / float(im.height)))))
    return im.resize((w, h), Image.LANCZOS)


def _cover_320x104(im, ay=0.5, ax=0.5):
    """Scale uniformly (1:1 aspect ratio, zero stretch/squash) to cover 320x104, then crop."""
    sc = max(320.0 / im.width, 104.0 / im.height)
    nw = max(320, int(round(im.width * sc)))
    nh = max(104, int(round(im.height * sc)))
    r = im.resize((nw, nh), Image.LANCZOS)
    x0 = int(round((nw - 320) * ax))
    y0 = int(round((nh - 104) * ay))
    return r.crop((x0, y0, x0 + 320, y0 + 104))


def _fit_bottom_320x104(im):
    """Scale proportionally to width 320, place at bottom, extend top sky color above."""
    s = _scale_w(im, 320).convert("RGBA")
    if s.height >= 104:
        return s.crop((0, s.height - 104, 320, s.height)).convert("RGB")
    top_strip = s.crop((0, 0, 320, 4)).resize((320, 104 - s.height), Image.BILINEAR)
    bg = Image.new("RGBA", (320, 104))
    bg.paste(top_strip, (0, 0))
    bg.alpha_composite(s, (0, 104 - s.height))
    return bg.convert("RGB")


def _tile_h_320x104(im):
    """Scale proportionally to height 104 (1:1 aspect ratio) and tile seamlessly across 320 px."""
    s = _scale_h(im, 104).convert("RGB")
    bg = Image.new("RGB", (320, 104))
    x = 0
    while x < 320:
        bg.paste(s, (x, 0))
        x += s.width
    return bg


BG_SCALE = 0.42

# Each world's sky, top of the screen then from 40% of its height down, from the original's
# CBackground<World>::AddSkyGradientToRendering. Paris and Los Angeles cover it with sky tiles:
# Los Angeles' night tile covers the whole screen there, so its top colour fills the rest here.
SKY = [
    ((51, 172, 255), (152, 205, 255)),   # Paris
    ((97, 168, 188), (158, 214, 251)),   # Egypt
    ((68, 194, 255), (68, 194, 255)),    # San Francisco
    ((188, 222, 255), (131, 187, 237)),  # New York
    ((51, 172, 255), (152, 205, 255)),   # Beach
    ((55, 85, 171), (55, 85, 171)),      # Canyon
    ((0, 0, 0), (0, 0, 0)),              # Hong Kong
    ((58, 115, 63), (58, 115, 63)),      # Jungle
    ((8, 17, 24), (8, 17, 24)),          # Los Angeles
    ((134, 207, 255), (134, 207, 255)),  # Mexico
    ((116, 172, 236), (116, 172, 236)),  # Easter Island
    ((0, 0, 0), (0, 0, 0)),              # Moon
]

# Each world's backdrop tile: frames of bg_<world>.spr, back to front, and for Hong Kong's long
# street the stretch with its shops that repeats without a visible seam (eight paving slabs).
BG_TILES = [
    ("bg_paris", [6], None),
    ("bg_egypt", [1, 0], None),
    ("bg_sf", [2], None),
    ("bg_ny", [27], None),
    ("bg_beach", [3, 4], None),
    ("bg_canyon", [4, 3], None),
    ("bg_hk", [0, 1], (0, 1476)),
    ("bg_jungle", [18], None),
    ("bg_la", [63], None),
    ("bg_mexico", [1, 0], None),
    ("bg_paques", [3, 2, 1], None),
]


GROUND = 196  # the road's top line on screen


def load_spr(z, name):
    """A .spr with its texture at the frames' own resolution (twice the 1024 atlas), so modules meet exactly."""
    mods, frames = parse_spr(z.read(f"assets/res/zombies/com/gfx/sprites/{name}.spr"))
    tex = Image.open(os.path.join(EXT, f"{name}.png")).convert("RGBA")
    tex = tex.convert("RGBa").resize((tex.width * 2, tex.height * 2), Image.BICUBIC).convert("RGBA")
    return tex, mods, frames


def seamless_scale(im, scale):
    """Scale a tile that repeats left to right without a seam where it meets itself."""
    w = max(1, int(round(im.width * scale)))
    h = max(1, int(round(im.height * scale)))
    row = Image.new("RGBA", (im.width * 3, im.height))
    for k in range(3):
        row.paste(im, (k * im.width, 0))
    row = row.convert("RGBa").resize((w * 3, h), Image.LANCZOS).convert("RGBA")
    return row.crop((w, 0, 2 * w, h))


def bg_tile(spr, layers, window=None):
    """A world's backdrop tile, cut at the ground line, transparent where the original shows the sky."""
    tex, mods, frames = spr
    c, (minx, miny) = compose_frames(tex, mods, frames, layers, ts=1.0)
    x0, w = (0, c.width + minx) if window is None else (window[0] * 2, window[1] * 2)
    c = c.crop((x0 - minx, 0, x0 - minx + w, -miny))
    return seamless_scale(c, BG_SCALE / 2)


def sky_tile(spr, fi, height):
    """A sky tile scaled to fill the given height, as the original's fills its screen."""
    tex, mods, frames = spr
    c = compose_frames(tex, mods, frames, [fi], ts=1.0)[0]
    return seamless_scale(c, height / c.height)


def _circle_mask_crop(tex, box, size):
    im = tex.crop(box).resize((size, size), Image.LANCZOS).convert("RGBA")
    px = im.load()
    c = (size - 1) * 0.5
    r2 = (size * 0.47) ** 2
    for y in range(size):
        for x in range(size):
            if (x - c) ** 2 + (y - c) ** 2 > r2:
                px[x, y] = (0, 0, 0, 0)
    return im


def compose_bg_moon(tex):
    """Compose 1:1-aspect 320x104 Lunar ridge + Earthrise strip from bg_moon.png."""
    bg = Image.new("RGBA", (320, 104), (0, 0, 0, 0))
    earth = _circle_mask_crop(tex, (218, 4, 408, 194), 46)
    bg.alpha_composite(earth, (226, 4))
    ridge = _scale_w(tex.crop((0, 634, 812, 754)), 320)
    bg.alpha_composite(ridge, (0, 104 - ridge.height))
    return bg


def compose_bg_tunnel(tex):
    """Compose 1:1-aspect 320x104 underground stone Tunnel strip from bg_tunnel.png."""
    wall = _tile_h_320x104(tex.crop((584, 4, 956, 240))).convert("RGBA")
    ov = Image.new("RGBA", (320, 104), (10, 10, 18, 75))
    wall = Image.alpha_composite(wall, ov)
    return wall.convert("RGB")


def sample_sky_colors(im_rgb):
    """Sample average RGB along the top 2 rows of a backdrop so sky blends seamlessly above it."""
    px = im_rgb.load()
    w = im_rgb.width
    sr = sg = sb = 0
    cnt = 0
    for y in range(2):
        for x in range(0, w, 4):
            r, g, b = px[x, y]
            sr += r; sg += g; sb += b
            cnt += 1
    hr, hg, hb = sr // cnt, sg // cnt, sb // cnt
    # Zenith slightly deeper/richer than horizon row for natural smooth vertical sky gradient
    zr = max(0, int(hr * 0.78))
    zg = max(0, int(hg * 0.84))
    zb = min(255, int(hb * 0.96 + 8)) if (hr + hg + hb) > 120 else max(0, int(hb * 0.80))
    return (zr, zg, zb), (hr, hg, hb)


def load_jet(z, path):
    """A gzipped PVR v3 RGBA4444 texture (the .jet files)."""
    d = gzip.decompress(z.read(path))
    h, w = struct.unpack("<II", d[24:32])
    meta = struct.unpack("<I", d[48:52])[0]
    px = d[52 + meta:52 + meta + w * h * 2]
    v = [px[i] | (px[i + 1] << 8) for i in range(0, len(px), 2)]
    im = Image.new("RGBA", (w, h))
    im.putdata([(((c >> 12) & 15) * 17, ((c >> 8) & 15) * 17, ((c >> 4) & 15) * 17, (c & 15) * 17) for c in v])
    return im


# The lottery ticket: the 480x320 card at 2/3, its two scratch covers and the prizes' frames in scratch_here.spr
TICKET_W, TICKET_H = 320, 213
PRIZE_FRAMES = [2, 3, 4, 7, 8, 6, 5, 9, 11, 12, 13, 10]  # prizes 0..10 and Try again (CGameLottery's table)


def ticket_parts(z):
    card = load_jet(z, "assets/res/zombies/com/gfx/ticket_320_16bpp_pvrgz.jet").crop((0, 0, 480, 320))
    tex = load_jet(z, "assets/res/zombies/com/gfx/sprites/scratch_here_320_16bpp_pvrgz.jet")
    mods, frames = parse_spr(z.read("assets/res/zombies/com/gfx/sprites/scratch_here.spr"))
    k = TICKET_W / 480

    def at(recs):
        c, (x, y) = compose_frames(tex, mods, [recs], [0], ts=0.5)
        c = c.convert("RGBa").resize((max(1, round(c.width * k)), max(1, round(c.height * k))), Image.LANCZOS)
        return c.convert("RGBA"), (round(x * k), round(y * k))

    f0 = frames[0]
    covers = [at([f0[1], f0[2], f0[4]]), at([f0[0], f0[3], f0[5]])]
    prizes = [at(frames[fv + 1]) for fv in PRIZE_FRAMES]
    return card.resize((TICKET_W, TICKET_H), Image.LANCZOS), covers, prizes


def make_icon():
    src = os.path.join(EXT, "icon.png")
    im = Image.open(src).convert("RGBA")
    im = im.resize((55, 56), Image.LANCZOS)
    out = os.path.join(ROOT, "src", "icon.png")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    im.save(out, optimize=True)
    round_script = os.path.join(os.path.dirname(os.path.dirname(ROOT)), "tools", "round_icons.py")
    if os.path.exists(round_script):
        subprocess.check_call([sys.executable, round_script, out])


def main():
    os.makedirs(CONTACTS, exist_ok=True)
    os.makedirs(os.path.join(ROOT, "src"), exist_ok=True)

    tex_z = Image.open(os.path.join(EXT, "zombis.png")).convert("RGBA")
    tex_c = Image.open(os.path.join(EXT, "cars.png")).convert("RGBA")
    tex_b = Image.open(os.path.join(EXT, "bonus.png")).convert("RGBA")
    tex_ny = Image.open(os.path.join(EXT, "bg_ny.png")).convert("RGBA")
    tex_tn = Image.open(os.path.join(EXT, "bg_tunnel.png")).convert("RGBA")
    tex_u = Image.open(os.path.join(EXT, "ufo.png")).convert("RGBA")
    tex_h = Image.open(os.path.join(EXT, "hud.png")).convert("RGBA")
    tex_m = Image.open(os.path.join(EXT, "menu.png")).convert("RGBA")
    tex_mt = Image.open(os.path.join(EXT, "menu_titles.png")).convert("RGBA")
    tex_pa = Image.open(os.path.join(EXT, "bg_paris.png")).convert("RGBA")
    tex_eg = Image.open(os.path.join(EXT, "bg_egypt.png")).convert("RGBA")
    tex_sf = Image.open(os.path.join(EXT, "bg_sf.png")).convert("RGBA")
    tex_be = Image.open(os.path.join(EXT, "bg_beach.png")).convert("RGBA")
    tex_ca = Image.open(os.path.join(EXT, "bg_canyon.png")).convert("RGBA")
    tex_hk = Image.open(os.path.join(EXT, "bg_hk.png")).convert("RGBA")
    tex_ju = Image.open(os.path.join(EXT, "bg_jungle.png")).convert("RGBA")
    tex_la = Image.open(os.path.join(EXT, "bg_la.png")).convert("RGBA")
    tex_mx = Image.open(os.path.join(EXT, "bg_mexico.png")).convert("RGBA")
    tex_pq = Image.open(os.path.join(EXT, "bg_paques.png")).convert("RGBA")
    tex_mo = Image.open(os.path.join(EXT, "bg_moon.png")).convert("RGBA")

    with zipfile.ZipFile(APK) as z:
        mods_z, frames_z = parse_spr(z.read("assets/res/zombies/com/gfx/sprites/zombis.spr"))
        mods_c, frames_c = parse_spr(z.read("assets/res/zombies/com/gfx/sprites/cars.spr"))
        mods_b, frames_b = parse_spr(z.read("assets/res/zombies/com/gfx/sprites/bonus.spr"))
        mods_ny, frames_ny = parse_spr(z.read("assets/res/zombies/com/gfx/sprites/bg_ny.spr"))
        mods_tn, frames_tn = parse_spr(z.read("assets/res/zombies/com/gfx/sprites/bg_tunnel.spr"))
        mods_u, frames_u = parse_spr(z.read("assets/res/zombies/com/gfx/sprites/ufo.spr"))
        mods_be, frames_be = parse_spr(z.read("assets/res/zombies/com/gfx/sprites/bg_beach.spr"))

    blobs = []
    enums = []
    previews = []

    def add(enum_name, im, max_colors=15, opaque=False, pivot="bot", alpha_thresh=110):
        if isinstance(im, tuple):
            im, pivot = im
        if isinstance(pivot, tuple):
            ox, oy = pivot
        elif pivot == "bot":
            ox, oy = -im.width // 2, -im.height
        elif pivot == "center":
            ox, oy = -im.width // 2, -im.height // 2
        else:
            ox, oy = 0, 0
        enums.append(enum_name)
        blobs.append(pack_pal_sprite(im, ox, oy, max_colors=max_colors, opaque=opaque, alpha_thresh=alpha_thresh))
        previews.append((enum_name, im))

    # 1. Zombies: two pairs of trousers, four running frames each with the arm swinging, a jump and a bite
    for i, bfi in enumerate([382, 388, 394, 400]):
        add(f"SPR_ZOMBIE_RUN_{i}", build_zombie(tex_z, mods_z, frames_z, bfi, 572, 1148 + i * 2), max_colors=31)
    for i, bfi in enumerate([340, 346, 352, 358]):
        add(f"SPR_ZOMBIE2_RUN_{i}", build_zombie(tex_z, mods_z, frames_z, bfi, 590, 1148 + i * 2), max_colors=31)
    add("SPR_ZOMBIE_JUMP", build_zombie(tex_z, mods_z, frames_z, 382, 608), max_colors=31)
    add("SPR_ZOMBIE_BITE", build_zombie(tex_z, mods_z, frames_z, 388, 600), max_colors=31)

    # 2. All 8 Iconic Z-Box Powerup Sprites!
    for i, fi in enumerate([1, 4, 7, 10]):
        add(f"SPR_ZBOX_{i}", fit_box(render_spr_frame(tex_b, mods_b, frames_b[fi]), 22, 22), max_colors=15, pivot="center")

    # Tsunami wave (3 animation frames!)
    for i, fi in enumerate([420, 436, 452]):
        add(f"SPR_TSUNAMI_{i}", fit_box(render_spr_frame(tex_ny, mods_ny, frames_ny[fi]), 84, 72), max_colors=15, pivot="bot")

    # Ninja zombie + katana slash!
    add("SPR_NINJA_0", fit_box(render_spr_frame(tex_tn, mods_tn, frames_tn[400]), 26, 26), max_colors=15, pivot="bot")
    add("SPR_NINJA_1", fit_box(render_spr_frame(tex_tn, mods_tn, frames_tn[408]), 26, 26), max_colors=15, pivot="bot")
    add("SPR_SLASH", fit_box(render_spr_frame(tex_tn, mods_tn, frames_tn[416]), 28, 28), max_colors=7, pivot="center")

    # GiantZ multi-eyed monster + purple laser beam!
    add("SPR_GIANTZ_0", build_giantz(tex_ny, mods_ny, frames_ny, 496, 528), max_colors=31, pivot="bot")
    add("SPR_GIANTZ_1", build_giantz(tex_ny, mods_ny, frames_ny, 508, 532), max_colors=31, pivot="bot")
    laser = tex_tn.crop((834, 740, 922, 766)).resize((48, 16), Image.LANCZOS)
    add("SPR_LASER", laser, max_colors=15, pivot="center", alpha_thresh=80)

    # Quarterback armored football horde!
    add("SPR_QB_0", fit_box(render_spr_frame(tex_tn, mods_tn, frames_tn[424]), 28, 26), max_colors=15, pivot="bot")
    add("SPR_QB_1", fit_box(render_spr_frame(tex_tn, mods_tn, frames_tn[432]), 28, 26), max_colors=15, pivot="bot")

    # Gold Midas zombie!
    add("SPR_GOLD_0", fit_box(render_spr_frame(tex_tn, mods_tn, frames_tn[448]), 24, 26), max_colors=15, pivot="bot")
    add("SPR_GOLD_1", fit_box(render_spr_frame(tex_tn, mods_tn, frames_tn[456]), 24, 26), max_colors=15, pivot="bot")

    # Chinese Dragon head + scaly body segment!
    add("SPR_DRAGON_HEAD", fit_box(render_spr_frame(tex_ny, mods_ny, frames_ny[544]), 34, 30), max_colors=31, pivot="center")
    add("SPR_DRAGON_BODY", fit_box(render_spr_frame(tex_ny, mods_ny, frames_ny[568]), 24, 24), max_colors=15, pivot="center")

    # UFO hovering saucer + beam sprite from ufo.spr
    add("SPR_UFO_0", fit_box(render_spr_frame(tex_u, mods_u, frames_u[0]), 48, 22), max_colors=15, pivot="center")
    add("SPR_UFO_1", fit_box(render_spr_frame(tex_u, mods_u, frames_u[6]), 48, 22), max_colors=15, pivot="center")
    ufo_beam = render_spr_frame(tex_u, mods_u, frames_u[20]).resize((42, 118), Image.LANCZOS)
    add("SPR_UFO_BEAM", ufo_beam, max_colors=15, pivot="center", alpha_thresh=40)

    # Balloon Zombie (official inflated green balloon zombie from menu.png!)
    bal0 = fit_box(tex_m.crop((574, 744, 624, 798)), 24, 28)
    bal1 = bal0.rotate(7, expand=True, resample=Image.BICUBIC)
    add("SPR_BALLOON_0", bal0, max_colors=15, pivot="center")
    add("SPR_BALLOON_1", fit_box(bal1, 24, 28), max_colors=15, pivot="center")

    # 3. Fleeing Civilians (4 distinct official Mobigame pedestrians!) + HELP! callout
    for i, fi in enumerate([176, 192, 224, 352]):
        add(f"SPR_CIV_{i}", fit_box(render_spr_frame(tex_tn, mods_tn, frames_tn[fi]), 22, 24), max_colors=15, pivot="bot")
    add("SPR_HELP", fit_box(render_spr_frame(tex_tn, mods_tn, frames_tn[440]), 24, 16), max_colors=15, pivot="bot")

    # 4. Vehicles & Hazards (100% official cars.spr!)
    add("SPR_CAR_TAXI", fit_box(render_spr_frame(tex_c, mods_c, frames_c[78]), 42, 30), max_colors=15, pivot="bot")
    add("SPR_CAR_WHITE", fit_box(render_spr_frame(tex_c, mods_c, frames_c[630]), 42, 30), max_colors=15, pivot="bot")
    add("SPR_CAR_POLICE", fit_box(render_spr_frame(tex_c, mods_c, frames_c[347]), 44, 32), max_colors=15, pivot="bot")
    add("SPR_BUS", fit_box(render_spr_frame(tex_c, mods_c, frames_c[403]), 74, 42), max_colors=15, pivot="bot")
    add("SPR_TANK", fit_box(render_spr_frame(tex_c, mods_c, frames_c[656]), 64, 36), max_colors=15, pivot="bot")
    add("SPR_PLANE", fit_box(render_spr_frame(tex_c, mods_c, frames_c[12]), 84, 42), max_colors=15, pivot="bot")
    add("SPR_HELI", fit_box(render_spr_frame(tex_c, mods_c, frames_c[42]), 68, 34), max_colors=15, pivot="center")
    add("SPR_BOMB_0", fit_box(render_spr_frame(tex_c, mods_c, frames_c[828]), 24, 22), max_colors=15, pivot="bot")
    add("SPR_BOMB_1", fit_box(render_spr_frame(tex_c, mods_c, frames_c[936]), 24, 22), max_colors=15, pivot="bot")
    add("SPR_PBOMB", fit_box(render_spr_frame(tex_c, mods_c, frames_c[792]), 24, 38), max_colors=15, pivot="center")
    add("SPR_EXPLODE_0", fit_box(render_spr_frame(tex_tn, mods_tn, frames_tn[504]), 34, 34), max_colors=15, pivot="center")
    add("SPR_EXPLODE_1", fit_box(render_spr_frame(tex_tn, mods_tn, frames_tn[480]), 36, 36), max_colors=15, pivot="center")

    # Warning triangle + red '!' composited from hud.png!
    tri = fit_box(tex_h.crop((288, 0, 348, 52)), 22, 20)
    bang = fit_box(tex_h.crop((484, 0, 512, 48)), 7, 13)
    warn = Image.new("RGBA", (22, 20), (0, 0, 0, 0))
    warn.alpha_composite(tri, (0, 0))
    warn.alpha_composite(bang, ((22 - bang.width) // 2, 5))
    add("SPR_WARN", warn, max_colors=15, pivot="center")

    # 5. Coins, Brain, HUD Zombie Head, Treasure Chest, Market Icons!
    coin_boxes = [
        (472, 266, 510, 304),
        (410, 312, 444, 350),
        (352, 312, 384, 350),
        (330, 60, 350, 96),
    ]
    for i, cb in enumerate(coin_boxes):
        add(f"SPR_COIN_{i}", fit_box(tex_h.crop(cb), 12, 12), max_colors=15, pivot="center")
    add("SPR_BRAIN", fit_box(tex_m.crop((784, 356, 864, 418)), 16, 13), max_colors=15, pivot="center")
    add("SPR_ZHEAD_HUD", fit_box(tex_h.crop((68, 8, 118, 54)), 16, 13), max_colors=15, pivot="center")
    add("SPR_CHEST", fit_box(tex_m.crop((108, 518, 174, 574)), 24, 20), max_colors=15, pivot="center")

    # 11 Official Market Upgrade Icons from menu.png!
    mkt_icons = [
        ("SPR_ICON_ZOMBIE",  (628, 650, 712, 702)),
        ("SPR_ICON_BONUS",   (456, 666, 534, 706)),
        ("SPR_ICON_MAGNET",  (184, 852, 254, 894)),
        ("SPR_ICON_TSUNAMI", (516, 794, 594, 836)),
        ("SPR_ICON_NINJA",   (0,   718, 68,  774)),
        ("SPR_ICON_GIANTZ",  (894, 646, 964, 700)),
        ("SPR_ICON_QB",      (730, 746, 790, 794)),
        ("SPR_ICON_GOLD",    (862, 740, 934, 784)),
        ("SPR_ICON_DRAGON",  (434, 748, 510, 796)),
        ("SPR_ICON_UFO",     (314, 806, 380, 850)),
        ("SPR_ICON_BALLOON", (574, 744, 624, 798)),
    ]
    for nm, box in mkt_icons:
        add(nm, fit_box(tex_m.crop(box), 22, 20), max_colors=15, pivot="center")

    # 6. Road Pavement Tile & Elevated Platform Tile (from official bg_tunnel.png!)
    road = tex_tn.crop((320, 0, 572, 252)).resize((64, 44), Image.LANCZOS).convert("RGB")
    add("SPR_ROAD", road, max_colors=15, opaque=True, pivot="tl")
    plat = tex_tn.crop((320, 0, 572, 60)).resize((48, 14), Image.LANCZOS).convert("RGB")
    add("SPR_PLAT", plat, max_colors=15, opaque=True, pivot="tl")

    # 7. Official ZOMBIE TSUNAMI Title Logo (from menu_titles.png!)
    logo = tex_mt.crop((36, 192, 360, 348))
    # Clean soft outer ink shadow so logo pops crisply against Paris sky!
    logo_px = logo.load()
    for yy in range(logo.height):
        for xx in range(logo.width):
            r, g, b, a = logo_px[xx, yy]
            if a < 140:
                logo_px[xx, yy] = (0, 0, 0, 0)
    logo = fit_box(logo, 232, 108)
    add("SPR_LOGO", logo, max_colors=47, opaque=False, pivot="center", alpha_thresh=140)

    # Official Traffic Light from cars.png: keep yellow housing intact, illuminate top red or bottom green lens
    tl_base = fit_box(tex_c.crop((407, 542, 447, 604)), 14, 24)
    tl_red = tl_base.copy()
    tl_grn = tl_base.copy()
    rpx = tl_red.load()
    gpx = tl_grn.load()
    for yy in range(tl_base.height):
        for xx in range(tl_base.width):
            r, g, b, a = rpx[xx, yy]
            if a <= 80 or xx < 9:
                continue
            if 2 <= yy <= 8 and r > g + 20 and b < 90:
                rpx[xx, yy] = (255, min(90, g), min(60, b), a)
            elif 15 <= yy <= 21 and g >= r - 10 and b < 90:
                gpx[xx, yy] = (min(80, r), 245, min(90, b), a)
    add("SPR_TRAFFIC_RED", tl_red, max_colors=15, pivot="bot")
    add("SPR_TRAFFIC_GRN", tl_grn, max_colors=15, pivot="bot")

    # 8. The 12 worlds' backdrop tiles and the tunnel, then the Paris and Los Angeles sky tiles
    with zipfile.ZipFile(APK) as z:
        sprs = {n: load_spr(z, n) for n, _, _ in BG_TILES}
        sprs["bg_la"] = load_spr(z, "bg_la")
        sprs["bg_paris"] = load_spr(z, "bg_paris")
    names = ["PARIS", "EGYPT", "SF", "NY", "BEACH", "CANYON", "HK", "JUNGLE", "LA", "MEXICO", "PAQUES"]
    for nm, (spr_name, layers, window) in zip(names, BG_TILES):
        add(f"SPR_BG_{nm}", bg_tile(sprs[spr_name], layers, window), max_colors=254, pivot="tl")
    add("SPR_BG_MOON", compose_bg_moon(tex_mo), max_colors=254, pivot="tl")
    tunnel = compose_bg_tunnel(tex_tn)
    add("SPR_BG_TUNNEL", tunnel, max_colors=48, opaque=True, pivot="tl")
    t_rgb = sample_sky_colors(tunnel)[1]
    sky_top = [c0 for c0, _ in SKY] + [t_rgb]
    sky_low = [c1 for _, c1 in SKY] + [t_rgb]
    # Paris' cloud tile reaches down to 86 units above the ground, Los Angeles' stars down to its city lights
    add("SPR_SKY_PARIS", sky_tile(sprs["bg_paris"], 1, GROUND - int(round(86 * BG_SCALE))),
        max_colors=254, opaque=True, pivot="tl")
    la_city_h = bg_tile(sprs["bg_la"], [63]).height
    add("SPR_SKY_LA", sky_tile(sprs["bg_la"], 17, GROUND - la_city_h), max_colors=254, opaque=True, pivot="tl")
    tex_l, mods_l, frames_l = sprs["bg_la"]
    moon = compose_frames(tex_l, mods_l, frames_l, [18], ts=1.0)[0]
    moon = moon.convert("RGBa").resize((int(round(moon.width * BG_SCALE / 2)), int(round(moon.height * BG_SCALE / 2))),
                                       Image.LANCZOS).convert("RGBA")
    add("SPR_MOON_LA", moon, max_colors=31, pivot="tl")

    # 9. The lottery ticket
    with zipfile.ZipFile(APK) as z:
        card, covers, prizes = ticket_parts(z)
    add("SPR_TICKET", card, max_colors=254, opaque=True, pivot="tl")
    for side, (im, pos) in zip("LR", covers):
        add(f"SPR_TICKET_COVER_{side}", im, max_colors=63, pivot=pos)
    for i, (im, pos) in enumerate(prizes):
        add(f"SPR_PRIZE_{i}", im, max_colors=31, pivot=pos)
    ticket_zone = [(pos[0], pos[1], im.width, im.height) for im, pos in covers]

    # 10. Official BerlinSansFBDemi-Bold.ttf bitmap fonts (3 sizes!)
    ttf = os.path.join(EXT, "BerlinSansFBDemi-Bold.ttf")
    f_sm = pack_ttf_font(ttf, 10)
    f_md = pack_ttf_font(ttf, 13)
    f_lg = pack_ttf_font(ttf, 18)

    # Assemble data.bin
    npics = len(blobs)
    hdr_len = 20 + 4 * npics
    off = hdr_len
    offs = []
    for b in blobs:
        offs.append(off)
        off += len(b)
    f_sm_off = off; off += len(f_sm)
    f_md_off = off; off += len(f_md)
    f_lg_off = off; off += len(f_lg)

    out = bytearray()
    out += struct.pack("<4sIIII", b"ZTDA", npics, f_sm_off, f_md_off, f_lg_off)
    out += struct.pack(f"<{npics}I", *offs)
    for b in blobs:
        out += b
    out += f_sm + f_md + f_lg

    bin_path = os.path.join(ROOT, "src", "data.bin")
    with open(bin_path, "wb") as f:
        f.write(out)

    # Emit src/data.h
    h = [
        "/* Generated by tools/pack.py from Zombie Tsunami official assets. */",
        "#ifndef ZT_DATA_H",
        "#define ZT_DATA_H",
        "#include <stdint.h>",
        "",
        "enum {",
    ]
    for i, nm in enumerate(enums):
        h.append(f"  {nm} = {i},")
    h += [
        f"  SPR_COUNT = {npics},",
        f"  BG_WORLD_COUNT = 12,",
        f"  BG_TUNNEL_IDX = 12,",
        "};",
        "",
        "/* Scratch zones on the ticket: x, y, w, h */",
        "static const int16_t TICKET_ZONE[2][4] = {",
        *[f"  {{{x}, {y}, {w}, {hh}}}," for x, y, w, hh in ticket_zone],
        "};",
        "",
        "static const uint32_t BG_SKY_TOP[13] = {",
    ]
    for r, g, b in sky_top:
        h.append(f"  0x{(r << 16) | (g << 8) | b:06X}u,")
    h += [
        "};",
        "static const uint32_t BG_SKY_LOW[13] = {",
    ]
    for r, g, b in sky_low:
        h.append(f"  0x{(r << 16) | (g << 8) | b:06X}u,")
    h += [
        "};",
        "#endif",
        "",
    ]
    with open(os.path.join(ROOT, "src", "data.h"), "w") as f:
        f.write("\n".join(h))

    # Build visual preview sheet of all packed sprites + backdrops!
    small_p = [(nm, im) for nm, im in previews if im.width < 200]
    big_p = [(nm, im) for nm, im in previews if im.width >= 200]
    cols = 8
    cell = 92
    rows = (len(small_p) + cols - 1) // cols
    pw = cols * cell
    ph = rows * cell + len(big_p) * 116 + 16
    sheet = Image.new("RGBA", (pw, ph), (32, 36, 48, 255))
    dr = ImageDraw.Draw(sheet)
    for k, (nm, im) in enumerate(small_p):
        gx, gy = (k % cols) * cell, (k // cols) * cell
        im_rgba = im.convert("RGBA")
        sheet.alpha_composite(im_rgba, (gx + (cell - im_rgba.width) // 2, gy + 14 + (cell - 16 - im_rgba.height) // 2))
        dr.text((gx + 2, gy + 2), nm.replace("SPR_", ""), fill=(255, 230, 80, 255))
    by = rows * cell + 8
    for nm, im in big_p:
        im_rgba = im.convert("RGBA")
        sheet.alpha_composite(im_rgba, (8, by + 12))
        dr.text((8, by), nm, fill=(255, 230, 80, 255))
        by += max(116, im_rgba.height + 16)
    sheet.save(os.path.join(CONTACTS, "packed_preview.png"))

    make_icon()
    print(f"Packed {npics} sprites + 3 BerlinSans fonts -> {bin_path} ({len(out)} bytes)")


if __name__ == "__main__":
    main()
