#!/usr/bin/env python3
"""Pack Ragdoll Archers' original Unity sprites, prefabs and font into src/data.bin, src/data.h, src/icon.png.

Prefabs (helmets, torsos, bow, apples) are composed from their own sprite renderers, at the size the game
draws them. Run with python3 -I: the ripped project is data, never code."""
import glob
import math
import os
import re
import struct
import subprocess
import sys

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REF = os.path.expanduser(
    os.environ.get("REF", "~/Documents/Assets/gamesrc/ragdollarchers/ripped_full/ExportedProject/Assets")
)
WEB = os.path.expanduser("~/Documents/Assets/gamesrc/ragdollarchers/web")

# The game's scale: pixels per meter at the start of a solo game (Scene.unity ortho 3.4786568 on 240 rows),
# and the stickman's own unit (Stickman scale 0.225).
PPM = 240 / (2 * 3.4786568)
UPX = 0.225 * PPM  # pixels per stickman unit


def rgb565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


# ------------------------------------------------------------------ Unity assets
def load_sprites():
    guid_to_tex = {}
    for meta in glob.glob(os.path.join(REF, "Texture2D", "*.meta")):
        m = re.search(r"guid:\s*([0-9a-f]+)", open(meta).read())
        if m:
            guid_to_tex[m.group(1)] = os.path.basename(meta[:-5])
    textures = {}
    sprites = {}
    guid_to_sprite = {}
    for sp in glob.glob(os.path.join(REF, "Sprite", "*.asset")):
        txt = open(sp).read()
        mt = re.search(r"texture:.*guid:\s*([0-9a-f]+)", txt)
        mx = re.search(
            r"m_Rect:\s*\n\s*serializedVersion:[^\n]*\n\s*x:\s*([0-9.\-e]+)\n\s*y:\s*([0-9.\-e]+)\n\s*width:\s*([0-9.\-e]+)"
            r"\n\s*height:\s*([0-9.\-e]+)",
            txt,
        )
        mp = re.search(r"m_Pivot:\s*\{x:\s*([0-9.\-e]+),\s*y:\s*([0-9.\-e]+)\}", txt)
        mppu = re.search(r"m_PixelsToUnits:\s*([0-9.]+)", txt)
        if not (mt and mx):
            continue
        tex = guid_to_tex.get(mt.group(1))
        if tex is None:
            continue
        nm = os.path.basename(sp)[:-6]
        x, y, w, h = map(float, mx.groups())
        px, py = map(float, mp.groups()) if mp else (0.5, 0.5)
        sprites[nm] = (tex, x, y, w, h, px, py, float(mppu.group(1)) if mppu else 100.0)
        meta = open(sp + ".meta").read()
        g = re.search(r"guid:\s*([0-9a-f]+)", meta)
        if g:
            guid_to_sprite[g.group(1)] = nm
    return textures, sprites, guid_to_sprite


TEXTURES, SPRITES, GUID_SPRITE = load_sprites()


def sprite_image(name):
    tex, x, y, w, h, px, py, ppu = SPRITES[name]
    if tex not in TEXTURES:
        TEXTURES[tex] = Image.open(os.path.join(REF, "Texture2D", tex)).convert("RGBA")
    im = TEXTURES[tex]
    th = im.size[1]
    x0, y1 = int(round(x)), int(round(th - y))
    crop = im.crop((x0, int(round(th - y - h)), int(round(x + w)), y1))
    return crop, px, py, ppu


def parse_prefab(path):
    """Unity YAML -> list of nodes (name, active, local TRS, sprite, color, order, children)."""
    txt = open(path).read()
    docs = re.split(r"^--- !u!(\d+) &(-?\d+).*$", txt, flags=re.M)
    objs = {}
    for i in range(1, len(docs), 3):
        objs[docs[i + 1]] = (int(docs[i]), docs[i + 2])

    def fid(s, key):
        m = re.search(key + r":\s*\{fileID:\s*(-?\d+)", s)
        return m.group(1) if m else None

    def vec(s, key):
        m = re.search(key + r":\s*\{([^}]*)\}", s)
        return dict((k.strip(), float(v)) for k, v in (p.split(":") for p in m.group(1).split(",")))

    comps = {}
    for k, (t, body) in objs.items():
        g = fid(body, "m_GameObject")
        if g:
            comps.setdefault(g, []).append((t, body))
    nodes = {}
    for k, (t, body) in objs.items():
        if t != 4:
            continue
        g = fid(body, "m_GameObject")
        gbody = objs[g][1]
        name = re.search(r"m_Name:\s*(.*)", gbody).group(1).strip()
        active = re.search(r"m_IsActive:\s*(\d)", gbody).group(1) == "1"
        p, r, s = vec(body, "m_LocalPosition"), vec(body, "m_LocalRotation"), vec(body, "m_LocalScale")
        ang = 2 * math.atan2(r["z"], r["w"])
        spr = None
        for ct, cb in comps.get(g, []):
            if ct == 212 and re.search(r"m_Enabled:\s*1", cb):
                sg = re.search(r"m_Sprite:\s*\{fileID:[^,]*,\s*guid:\s*([0-9a-f]+)", cb)
                c = vec(cb, "m_Color")
                order = int(re.search(r"m_SortingOrder:\s*(-?\d+)", cb).group(1))
                if sg and sg.group(1) in GUID_SPRITE:
                    spr = (GUID_SPRITE[sg.group(1)], (c["r"], c["g"], c["b"], c["a"]), order)
        kids = re.findall(r"- \{fileID:\s*(-?\d+)\}", re.search(r"m_Children:(.*?)m_Father", body, re.S).group(1))
        nodes[k] = dict(name=name, active=active, x=p["x"], y=p["y"], a=ang, sx=s["x"], sy=s["y"], spr=spr,
                        kids=kids, father=fid(body, "m_Father"))
    return nodes


def find(nodes, path):
    """Node by a '/' path of names from any root."""
    parts = path.split("/")
    for k, n in nodes.items():
        if n["name"] != parts[0]:
            continue
        cur = k
        ok = True
        for p in parts[1:]:
            nxt = [c for c in nodes[cur]["kids"] if c in nodes and nodes[c]["name"] == p]
            if not nxt:
                ok = False
                break
            cur = nxt[0]
        if ok:
            return cur
    raise KeyError(path)


def mat_mul(a, b):
    return (
        a[0] * b[0] + a[1] * b[3], a[0] * b[1] + a[1] * b[4], a[0] * b[2] + a[1] * b[5] + a[2],
        a[3] * b[0] + a[4] * b[3], a[3] * b[1] + a[4] * b[4], a[3] * b[2] + a[4] * b[5] + a[5],
    )


def node_mat(n):
    c, s = math.cos(n["a"]), math.sin(n["a"])
    return (c * n["sx"], -s * n["sy"], n["x"], s * n["sx"], c * n["sy"], n["y"])


def collect(nodes, key, m=(1, 0, 0, 0, 1, 0), skip=(), root=True):
    """Sprites under a node, with their matrices relative to the node (the node's own TRS left out)."""
    n = nodes[key]
    out = []
    if not root:
        if not n["active"] or n["name"] in skip:
            return out
        m = mat_mul(m, node_mat(n))
    if n["spr"]:
        out.append((n["spr"], m))
    for c in n["kids"]:
        if c in nodes:
            out += collect(nodes, c, m, skip, False)
    return out


def compose(items, px_per_unit, extra=(1, 0, 0, 0, 1, 0), ss=4, pad=1):
    """Draw sprites (each (sprite, color, order), matrix) in units into an image; returns image and pivot."""
    items = sorted(items, key=lambda it: it[0][2])
    k = px_per_unit * ss
    corners = []
    prepared = []
    for (name, col, order), m in items:
        m = mat_mul(extra, m)
        im, px, py, ppu = sprite_image(name)
        w, h = im.size
        # sprite pixel (u, v) (v down) -> units: ((u - px*w)/ppu, ((1-py)*h - v)/ppu)
        sm = (1 / ppu, 0, -px * w / ppu, 0, -1 / ppu, (1 - py) * h / ppu)
        full = mat_mul(m, sm)
        for u, v in ((0, 0), (w, 0), (0, h), (w, h)):
            corners.append((full[0] * u + full[1] * v + full[2], full[3] * u + full[4] * v + full[5]))
        prepared.append((im, col, full))
    x0 = min(c[0] for c in corners)
    x1 = max(c[0] for c in corners)
    y0 = min(c[1] for c in corners)
    y1 = max(c[1] for c in corners)
    W = int(math.ceil((x1 - x0) * px_per_unit)) + 2 * pad
    H = int(math.ceil((y1 - y0) * px_per_unit)) + 2 * pad
    canvas = Image.new("RGBA", (W * ss, H * ss), (0, 0, 0, 0))
    for im, col, full in prepared:
        # canvas pixel (X, Y) -> units (x0 - pad/ppu + X/k, y1 + pad/ppu - Y/k) -> sprite pixel via inverse(full)
        a, b, c, d, e, f = full
        det = a * e - b * d
        ia, ib, ic, id_ = e / det, -b / det, -d / det, a / det
        ux, uy = x0 - pad / px_per_unit, y1 + pad / px_per_unit
        # units = (ux + X/k, uy - Y/k); sprite = inv * (units - (c, f))
        A = ia / k
        B = -ib / k
        C = ia * (ux - c) + ib * (uy - f)
        D = ic / k
        E = -id_ / k
        F = ic * (ux - c) + id_ * (uy - f)
        tint = im.copy()
        if col != (1, 1, 1, 1):
            r, g, bb, al = tint.split()
            r = r.point(lambda v: int(v * col[0] + 0.5))
            g = g.point(lambda v: int(v * col[1] + 0.5))
            bb = bb.point(lambda v: int(v * col[2] + 0.5))
            al = al.point(lambda v: int(v * col[3] + 0.5))
            tint = Image.merge("RGBA", (r, g, bb, al))
        layer = tint.transform((W * ss, H * ss), Image.AFFINE, (A, B, C, D, E, F), resample=Image.BICUBIC)
        canvas.alpha_composite(layer)
    out = canvas.resize((W, H), Image.LANCZOS)
    pivx = (-(x0 - pad / px_per_unit)) * px_per_unit
    pivy = (y1 + pad / px_per_unit) * px_per_unit
    return out, pivx, pivy


def plain(name, height=None, width=None, scale=None, tint=None):
    im, px, py, ppu = sprite_image(name)
    w, h = im.size
    if scale is None:
        scale = height / h if height else width / w
    nw, nh = max(2, int(round(w * scale))), max(2, int(round(h * scale)))
    big = im.resize((nw * 4, nh * 4), Image.BICUBIC) if tint is None else im
    if tint is not None:
        r, g, b, a = im.split()
        r = r.point(lambda v: v * tint[0] // 255)
        g = g.point(lambda v: v * tint[1] // 255)
        b = b.point(lambda v: v * tint[2] // 255)
        big = Image.merge("RGBA", (r, g, b, a))
    out = big.resize((nw, nh), Image.LANCZOS)
    return out, px * nw, (1 - py) * nh


# ------------------------------------------------------------------ Packing
def pack_pic(im, piv_x, piv_y, max_colors=15):
    im = im.convert("RGBA")
    w, h = im.size
    px = list(im.get_flattened_data())
    opaque = [(r, g, b) for (r, g, b, a) in px if a >= 110]
    if not opaque:
        pal_rgb = []
        indices = [0] * (w * h)
    else:
        tmp = Image.new("RGB", (len(opaque), 1))
        tmp.putdata(opaque)
        q = tmp.quantize(colors=max_colors, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
        qpal = q.getpalette()
        used = sorted(set(q.get_flattened_data()))
        pal_rgb = [(qpal[i * 3], qpal[i * 3 + 1], qpal[i * 3 + 2]) for i in used]
        indices = []
        cache = {}
        for r, g, b, a in px:
            if a < 110:
                indices.append(0)
                continue
            key = (r, g, b)
            if key not in cache:
                cache[key] = 1 + min(range(len(pal_rgb)),
                                     key=lambda k: (r - pal_rgb[k][0]) ** 2 + (g - pal_rgb[k][1]) ** 2 + (b - pal_rgb[k][2]) ** 2)
            indices.append(cache[key])
    pal565 = [0] + [rgb565(*c) for c in pal_rgb]
    packed = bytearray((w * h + 1) // 2)
    for i, v in enumerate(indices):
        packed[i >> 1] |= (v & 15) << (4 * (i & 1))
    hdr = struct.pack("<HHhhBB", w, h, int(round(piv_x * 4)), int(round(piv_y * 4)), len(pal565), 0)
    blob = hdr + struct.pack(f"<{len(pal565)}H", *pal565) + bytes(packed)
    return blob + b"\x00" * (-len(blob) & 3)


def synth_glyph(ch, px_size, cap_top, cap_h):
    """Glyphs Boncegro lacks, drawn in its weight: + / | ( ) : %."""
    t = max(2, round(px_size / 6.5))
    w = {"+": cap_h, "/": max(4, cap_h * 2 // 3), "|": t, "(": t + 2, ")": t + 2, "%": cap_h}.get(ch, cap_h)
    im = Image.new("L", (w * 4, (cap_h + 2) * 4), 0)
    d = ImageDraw.Draw(im)
    T = t * 4
    W, H = w * 4, cap_h * 4
    if ch == "+":
        d.rectangle([0, (H - T) // 2, W - 1, (H + T) // 2 - 1], fill=255)
        d.rectangle([(W - T) // 2, 0, (W + T) // 2 - 1, H - 1], fill=255)
    elif ch == "/":
        d.polygon([(W - T, 0), (W, 0), (T, H), (0, H)], fill=255)
    elif ch == "|":
        d.rectangle([0, -4, W - 1, H + 3], fill=255)
    elif ch in "()":
        d.arc([0 if ch == "(" else -W, 0, 2 * W if ch == "(" else W, H], 90 if ch == "(" else 270, 270 if ch == "(" else 90,
              fill=255, width=T)
    im = im.resize((w, cap_h + 2), Image.LANCZOS)
    return im.crop((0, 0, w, cap_h)), cap_top


def pack_font(path, px_size):
    """ASCII 32..95 as 2-bit antialiased glyphs (lowercase reads as uppercase). Drawn unhinted at 4x and boxed down:
    FreeType's hinting bends Boncegro's serifs out of shape at these sizes."""
    S = 4
    f4 = ImageFont.truetype(path, px_size * S)
    hb = f4.getbbox("H", anchor="ls")
    cap_h = max(1, round(-hb[1] / S))
    glyphs = []
    for code in range(32, 96):
        ch = chr(code)
        if ch == " ":
            glyphs.append((0, 0, 0, max(3, round(f4.getlength(" ") / S)), b""))
            continue
        if ch in "+/|()%":
            im, y0 = synth_glyph(ch, px_size, 0, cap_h)
            yoff = 0
            adv = im.size[0] + max(1, px_size // 10)
        else:
            x0, y0, x1, y1 = f4.getbbox(ch, anchor="ls")
            if x1 <= x0 or y1 <= y0:
                glyphs.append((0, 0, 0, max(3, px_size // 4), b""))
                continue
            X0, Y0 = (x0 // S) * S, (y0 // S) * S
            X1, Y1 = -(-x1 // S) * S, -(-y1 // S) * S
            big = Image.new("L", (X1 - X0, Y1 - Y0), 0)
            ImageDraw.Draw(big).text((-X0, -Y0), ch, fill=255, font=f4, anchor="ls")
            im = big.resize(((X1 - X0) // S, (Y1 - Y0) // S), Image.BOX)
            im = im.point(lambda v: min(255, v * 5 // 4))
            yoff = Y0 // S + cap_h
            adv = max(im.size[0] + 1, round(f4.getlength(ch) / S))
        gw, gh = im.size
        bpr = (gw + 3) // 4
        bits = bytearray(bpr * gh)
        for yy in range(gh):
            for xx in range(gw):
                v = (im.getpixel((xx, yy)) * 3 + 127) // 255
                bits[yy * bpr + (xx >> 2)] |= v << ((xx & 3) * 2)
        glyphs.append((gw, gh, yoff, adv, bytes(bits)))
    table = bytearray()
    data = bytearray()
    for gw, gh, y0, adv, bits in glyphs:
        table += struct.pack("<BBbBH", gw, gh, y0, adv, len(data))
        data += bits
    blob = struct.pack("<BBBB", cap_h, len(glyphs), px_size, 0) + bytes(table) + bytes(data)
    return blob + b"\x00" * (-len(blob) & 3)


def make_icon():
    src = os.path.join(WEB, "logo.jpeg")
    if not os.path.exists(src):
        print("WARN: logo.jpeg not found")
        return
    im = Image.open(src).convert("RGBA")
    w, h = im.size
    side = min(w, h)
    im = im.crop(((w - side) // 2, (h - side) // 2, (w + side) // 2, (h + side) // 2)).resize((55, 56), Image.LANCZOS)
    out = os.path.join(ROOT, "src", "icon.png")
    im.save(out, optimize=True)
    script = os.path.join(os.path.dirname(os.path.dirname(ROOT)), "tools", "round_icons.py")
    if os.path.exists(script):
        subprocess.check_call([sys.executable, script, out])


# ------------------------------------------------------------------ Manifest
ARROWS = ["Default", "Poison", "Electro", "Fire", "Balloon", "Shot", "Auto", "Shuriken", "Hook", "Chain", "Axe",
          "Telescope", "Chainsaw", "Magnet", "TNT", "SixPaths", "Sai", "Trap", "Vampire", "Rocket", "Sparkler",
          "Cracker", "Corsair", "Firework", "Sliding", "Sword", "Balls", "Colt", "Shotgun", "Lewis", "Circular", "Laser",
          "ArrowRain"]
# The arrow in flight is 1.23 m long (gameplay.png: 145 px at 118 px/m); the menu's cards show it bigger.
ARROW_WORLD = 1.23 * PPM / 293.0
ARROW_CARD = 66.0 / 293.0
FONT_SIZES = (9, 10, 12, 15, 21)  # F8 .. F21 in draw.h
REGULAR_HELMETS = [2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16]  # BotStats.HelmetPrefabs
BOSS_HELMETS = [7, 11, 13, 14, 16, 17, 18, 19]                           # BotStats.Boss.HelmetPrefabs


def main():
    G = os.path.join(REF, "GameObject")
    out = []  # (cname, image, pivx, pivy)
    defines = {}

    def add(cname, im, px, py):
        out.append((cname, im, px, py))

    for i, nm in enumerate(ARROWS):
        add(f"PIC_ARR_{i}", *plain(f"Arrow.{nm}", scale=ARROW_WORLD))
    for i, nm in enumerate(ARROWS):
        im, px, py = plain(f"Arrow.{nm}", scale=ARROW_CARD)
        add(f"PIC_ARC_{i}", im.transpose(Image.FLIP_LEFT_RIGHT), im.width - px, py)  # cards point left

    # The stickman's torso, composed from Bot.1's sprites (Torso.1..4: Breast, Neck, Muscles, Back)
    bot = parse_prefab(os.path.join(G, "Bot.1.prefab"))
    st = find(bot, "Stickman.Bot")
    items_t, items_b = [], []
    for tn, lst in (("Torso.1", items_t), ("Torso.2", items_t), ("Torso.3", items_b), ("Torso.4", items_b)):
        k = find(bot, "Stickman.Bot/Body/" + tn)
        lst += collect(bot, k, node_mat(bot[k]))
    # bodies' centres in stickman units (game.c: TORSO_T at -0.45, TORSO_B at -1.25)
    add("PIC_TORSO_T", *compose(items_t, UPX, (1, 0, 0, 0, 1, 0.45)))
    add("PIC_TORSO_B", *compose(items_b, UPX, (1, 0, 0, 0, 1, 1.25)))

    # The bow around its grip (the Bow node), in stickman units under Hand.2's 0.9
    kb = find(bot, "Stickman.Bot/Hand.2/Arm/Bow")
    bm = list(node_mat(bot[kb]))
    bm[2] = bm[5] = 0.0
    bm = tuple(bm)
    bitems = collect(bot, kb, bm, skip=("BurstShop", "Square", "Rope"))
    add("PIC_BOW", *compose(bitems, UPX * 0.9))
    img = find(bot, "Stickman.Bot/Hand.2/Arm/Bow/Image")
    strn = find(bot, "Stickman.Bot/Hand.2/Arm/Bow/Image/String")
    ms = mat_mul(mat_mul(bm, node_mat(bot[img])), node_mat(bot[strn]))
    for tip in ("Up", "Down"):
        m = mat_mul(ms, node_mat(bot[find(bot, "Stickman.Bot/Hand.2/Arm/Bow/Image/String/" + tip)]))
        # string tips from the grip, in millimetres for a stickman of scale 0.225
        defines[f"BOW_{tip.upper()}_X"] = round(m[2] * 0.9 * 0.225 * 1000)
        defines[f"BOW_{tip.upper()}_Y"] = round(m[5] * 0.9 * 0.225 * 1000)

    # Helmets: each prefab composed in the head's frame
    def helmet(n, scale):
        p = parse_prefab(os.path.join(G, f"Helmet.{n}.prefab"))
        root = [k for k, v in p.items() if v["father"] == "0"][0]
        return compose(collect(p, root, node_mat(p[root])), UPX * scale)

    add("PIC_HELM_PLAYER", *helmet(1, 1.0))
    for n in REGULAR_HELMETS:
        add(f"PIC_HELM_{n}", *helmet(n, 1.0))
    for n in (17, 18, 19):
        add(f"PIC_HELM_{n}", *helmet(n, 1.5))
    p = parse_prefab(os.path.join(G, "Helmet.Bucket.prefab"))
    root = [k for k, v in p.items() if v["father"] == "0"][0]
    add("PIC_HELM_BUCKET", *compose(collect(p, root, node_mat(p[root])), UPX * 1.5))

    # Apples (Apple.prefab: 0.4) and the angel apple with its wings and halo
    ap = parse_prefab(os.path.join(G, "Apple.prefab"))
    aroot = [k for k, v in ap.items() if v["father"] == "0"][0]
    for c in ("Red", "Green", "Yellow"):
        add(f"PIC_APPLE_{c.upper()}", *plain(f"Apple.{c}", scale=0.4 * PPM / 100))
    angel = [((("Apple.Yellow"), (1, 1, 1, 1), 24), (1, 0, 0, 0, 1, 0))]
    angel += collect(ap, find(ap, "Apple/Angel"), node_mat(ap[find(ap, "Apple/Angel")]))
    add("PIC_APPLE_ANGEL", *compose(angel, 0.4 * PPM))
    tip = 24.0 / 96.0
    for c in ("Red", "Yellow", "Green"):
        add(f"PIC_TIP_{c.upper()}", *plain(f"Apple.{c}", scale=tip))
    add("PIC_TIP_ANGEL", *compose(angel, 100 * tip))

    # Body armor (player's armor levels) and boss pieces
    add("PIC_ARMOR_BODY", *plain("Armor.Body", scale=UPX * 0.0095))
    add("PIC_ARMOR_SHLDR", *plain("Armor.Shoulder", scale=UPX * 0.012 * 0.9))
    add("PIC_KNIGHT_BODY", *plain("Armor.1", scale=UPX * 0.01 * 0.7 * 0.9 * 1.25, tint=(128, 128, 128)))
    add("PIC_KNIGHT_SKIRT", *plain("Armor.2", scale=UPX * 0.01 * 0.7 * 0.9 * 1.25, tint=(126, 126, 126)))
    add("PIC_BALISTA_BASE", *plain("Balista.Base", scale=UPX * 0.01 * 0.25 * 1.33 / 0.2 * 0.2, tint=(140, 140, 140)))
    add("PIC_BALISTA_ARMOR", *plain("Balista.Armor", scale=UPX * 0.01 * 0.75 * 1.33, tint=(128, 128, 128)))
    # Bosses' props, around their prefab's origin, for a boss of scale 1.5 (game.c's k)
    for nm, path, cname in (("Bot.Boss.2", "Stickman.Bot/Balista", "PIC_PROP_BALISTA"),
                            ("Bot.Boss.4", "Tower", "PIC_PROP_TOWER"),
                            ("Bot.Boss.5", "Shield", "PIC_PROP_SHIELD")):
        bp = parse_prefab(os.path.join(G, nm + ".prefab"))
        m = (1, 0, 0, 0, 1, 0)
        walk = ""
        for part in path.split("/"):
            walk = walk + "/" + part if walk else nm + "/" + part
            m = mat_mul(m, node_mat(bp[find(bp, walk)]))
        add(cname, *compose(collect(bp, find(bp, nm + "/" + path), m), PPM * 1.5))
    add("PIC_CARROT", *plain("Carrot", scale=UPX * 0.01 * 0.7 * 1.67, tint=(255, 166, 102)))
    add("PIC_CROWN", *plain("Crown", height=11))
    add("PIC_BALLOON", *plain("Balloon", height=16))
    add("PIC_SHURIKEN", *plain("Shuriken", height=10))
    add("PIC_CIRCULAR", *plain("Circular", height=13))

    # Interface
    DARK = (77, 77, 77)
    add("PIC_SKULL", *plain("Skull", height=11))
    add("PIC_SKULL_DARK", *plain("Skull", height=9, tint=DARK))
    add("PIC_LOCK_DARK", *plain("Lock", height=9, tint=DARK))
    add("PIC_CLOSE", *plain("Close", height=13))
    add("PIC_GEAR_DARK", *plain("Settings", height=11, tint=DARK))

    font = os.path.join(REF, "Font", "Boncegro.otf")
    fonts = [pack_font(font, s) for s in FONT_SIZES]
    blobs = [pack_pic(im, px, py) for _, im, px, py in out]

    hdr = 16 + 4 * len(fonts) + 4 * len(blobs)
    offs = []
    off = hdr
    for b in fonts + blobs:
        offs.append(off)
        off += len(b)
    data = struct.pack("<4sIII", b"RAD2", len(blobs), len(fonts), 0) + struct.pack(f"<{len(offs)}I", *offs)
    data += b"".join(fonts) + b"".join(blobs)
    with open(os.path.join(ROOT, "src", "data.bin"), "wb") as f:
        f.write(data)

    lines = ["/* Generated by tools/pack.py from Ragdoll Archers' original Unity assets. */", "#ifndef RA_DATA_H",
             "#define RA_DATA_H", "", "enum {"]
    for i, (cname, *_r) in enumerate(out):
        lines.append(f"  {cname} = {i},")
    lines += [f"  PIC_COUNT = {len(out)},", f"  FONT_COUNT = {len(FONT_SIZES)},", "};", ""]
    lines += [f"#define {k} {v}" for k, v in defines.items()]
    lines += [f"#define PIC_HELM_REGULAR {{ {', '.join(f'PIC_HELM_{n}' for n in REGULAR_HELMETS)} }}",
              f"#define PIC_HELM_BOSS {{ {', '.join(f'PIC_HELM_{n}' for n in BOSS_HELMETS)} }}",
              f"#define HELM_REGULAR_COUNT {len(REGULAR_HELMETS)}", f"#define HELM_BOSS_COUNT {len(BOSS_HELMETS)}",
              "", "#endif", ""]
    with open(os.path.join(ROOT, "src", "data.h"), "w") as f:
        f.write("\n".join(lines))

    # proof sheet next to the spec, for a look
    sheet = Image.new("RGBA", (640, 480), (64, 64, 64, 255))
    x, y, rh = 4, 4, 0
    for _, im, _, _ in out:
        if x + im.width + 4 > 636:
            x, y, rh = 4, y + rh + 4, 0
        if y + im.height < 476:
            sheet.alpha_composite(im, (x, y))
        x += im.width + 4
        rh = max(rh, im.height)
    sheet.save(os.path.expanduser("~/Documents/Assets/gamesrc/ragdollarchers/spec/packed_sprites_proof.png"))
    if os.environ.get("ICON"):
        make_icon()
    print(f"Packed {len(out)} pictures + {len(fonts)} Boncegro sizes -> src/data.bin ({len(data)} bytes)")


if __name__ == "__main__":
    main()
