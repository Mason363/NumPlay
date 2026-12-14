#!/usr/bin/env python3
"""Renders the 22 Brawlers' own 3D models (sc3d/*.scw, ETC1 .ktx textures, the game's matcap lightmaps)
into battle sprites: 8 facings x (idle + 4 walk frames), seen from the battle camera.
Writes PNGs to gamesrc/brawlstars/extracted/models (outside the repository)."""
import csv
import math
import os
import struct
import sys
import zipfile

import numpy as np
from PIL import Image

SRC_DIR = os.path.expanduser("~/Documents/Assets/gamesrc/brawlstars")
APK = os.path.join(SRC_DIR, "dl", "bs14_45.apk")
OUT_DIR = os.path.join(SRC_DIR, "extracted", "models")

CHARS = ["ShotgunGirl", "Gunslinger", "BullDude", "RocketGirl", "TrickshotDude", "Cactus", "Barkeep", "Mechanic",
         "Shaman", "TntDude", "Luchador", "Undertaker", "Crow", "DeadMariachi", "BowDude", "Sniper", "MinigunDude",
         "BlackHole", "BarrelBot", "ArtilleryDude", "HammerDude", "Ninja"]
DIRS = 8
WALK_FRAMES = 4
PX_PER_UNIT = 2.3    # Shelly (Scale 116) about 25 px tall
PITCH = 50.0         # battle camera tilt
CANVAS = (72, 84)
ORIGIN = (36, 58)    # where the brawler's feet land on the canvas
SS = 4

MATS = {
    "character_mat": ("diffuse_lightmap.png", "specular_lightmap.png"),
    "character_hair_mat": ("hair_diffuse_lightmap.png", "hair_specular_lightmap.png"),
    "character_metal_mat": ("metal_diffuse_lightmap.png", "metal_specular_lightmap.png"),
    "character_skin_mat": ("skin_lightmap.png", "skin_specular_lightmap.png"),
    "character_emit_mat": ("diffuse_lightmap.png", "specular_lightmap.png"),
}


# ---- SC3D (.scw) ----

class Rd:
    def __init__(self, d):
        self.d, self.o = d, 0

    def take(self, fmt):
        v = struct.unpack_from(">" + fmt, self.d, self.o)
        self.o += struct.calcsize(">" + fmt)
        return v if len(v) > 1 else v[0]

    def s(self):
        n = self.take("H")
        v = self.d[self.o:self.o + n].decode("latin1")
        self.o += n
        return v

    def mat(self):
        return np.array(self.take("16f")).reshape(4, 4)


def load_scw(d):
    assert d[:4] == b"SC3D"
    out = {"geoms": {}, "nodes": [], "first": 0, "last": 0}
    o = 4
    while o < len(d):
        ln = struct.unpack_from(">I", d, o)[0]
        tag, b = d[o + 4:o + 8], d[o + 8:o + 8 + ln]
        o += 12 + ln
        r = Rd(b)
        if tag == b"HEAD":
            _, _, out["first"], out["last"] = r.take("4H")
        elif tag == b"GEOM":
            g = {"name": r.s()}
            r.s()
            g["matrix"] = r.mat()
            st = {}
            for _ in range(r.take("B")):
                name = r.s()
                off, _, stride = r.take("3B")
                scale, n = r.take("fI")
                v = np.array(r.take(f"{n * stride}h"), float).reshape(n, stride) * scale / 32512.0
                st[name] = (off, v)
            g["streams"] = st
            g["skin"] = None
            if r.take("B"):
                bind = r.mat()
                joints = [(r.s(), r.mat()) for _ in range(r.take("B"))]
                nw = r.take("I")
                raw = np.frombuffer(b, dtype=np.uint8, count=nw * 12, offset=r.o).reshape(nw, 12)
                r.o += nw * 12
                jidx = raw[:, :4].astype(int)
                wts = raw[:, 4:].copy().view(">u2").astype(float) / 65535.0
                g["skin"] = (bind, joints, jidx, wts)
            mats = []
            for _ in range(r.take("B")):
                mname = r.s()
                ntri = r.take("I")
                ninp, isz = r.take("2B")
                fmt = {1: "B", 2: "H", 4: "I"}[isz]
                idx = np.array(r.take(f"{ntri * 3 * ninp}{fmt}")).reshape(ntri * 3, ninp)
                mats.append((mname, idx))
            g["mats"] = mats
            out["geoms"][g["name"]] = g
        elif tag == b"NODE":
            for _ in range(r.take("H")):
                n = {"name": r.s(), "parent": r.s(), "inst": [], "frames": []}
                for _ in range(r.take("H")):
                    typ = r.d[r.o:r.o + 4]
                    r.o += 4
                    gname = r.s()
                    for _ in range(r.take("H")):
                        r.s(), r.s()
                    n["inst"].append((typ, gname))
                nf = r.take("H")
                if nf:
                    flags = r.take("B")
                    rot, t, s = None, [0.0] * 3, [1.0] * 3
                    for k in range(nf):
                        fid = r.take("H")
                        if k == 0 or flags & 1:
                            rot = [q / 32512.0 for q in r.take("4h")]
                        for a in range(3):
                            if k == 0 or flags & (2 << a):
                                t[a] = r.take("f")
                        for a in range(3):
                            if k == 0 or flags & (16 << a):
                                s[a] = r.take("f")
                        n["frames"].append((fid, rot, list(t), list(s)))
                out["nodes"].append(n)
        elif tag == b"WEND":
            break
    return out


# ---- ETC1 (.ktx) ----

ETC_MOD = np.array([[2, 8], [5, 17], [9, 29], [13, 42], [18, 60], [24, 80], [33, 106], [47, 183]])


def load_ktx(d):
    v = struct.unpack_from("<13I", d, 12)
    assert v[4] == 0x8D64, "ETC1 only"
    w, h, kv = v[6], v[7], v[12]
    o = 64 + kv
    size = struct.unpack_from("<I", d, o)[0]
    blk = np.frombuffer(d[o + 4:o + 4 + size], dtype=">u8")[:((w + 3) // 4) * ((h + 3) // 4)].astype(np.uint64)
    hi = (blk >> np.uint64(32)).astype(np.int64)
    lo = (blk & np.uint64(0xFFFFFFFF)).astype(np.int64)
    diff, flip = (hi >> 1) & 1, hi & 1
    cws = ((hi >> 5) & 7, (hi >> 2) & 7)
    base = np.zeros((len(blk), 2, 3), dtype=np.int64)
    for c, sh in enumerate((24, 16, 8)):
        a5 = (hi >> (sh + 3)) & 31
        d3 = (hi >> sh) & 7
        b5 = (a5 + np.where(d3 >= 4, d3 - 8, d3)) & 31
        a4, b4 = (hi >> (sh + 4)) & 15, (hi >> sh) & 15
        base[:, 0, c] = np.where(diff == 1, (a5 << 3) | (a5 >> 2), a4 * 17)
        base[:, 1, c] = np.where(diff == 1, (b5 << 3) | (b5 >> 2), b4 * 17)
    px = np.zeros((len(blk), 4, 4, 3), dtype=np.int64)
    rows = np.arange(len(blk))
    for x in range(4):
        for y in range(4):
            i = x * 4 + y
            msb, lsb = (lo >> (16 + i)) & 1, (lo >> i) & 1
            sub = np.where(flip == 1, int(y >= 2), int(x >= 2))
            cw = np.where(sub == 1, cws[1], cws[0])
            m = np.where(lsb == 0, ETC_MOD[cw, 0], ETC_MOD[cw, 1]) * np.where(msb == 0, 1, -1)
            px[:, y, x] = np.clip(base[rows, sub] + m[:, None], 0, 255)
    bw, bh = (w + 3) // 4, (h + 3) // 4
    return px.reshape(bh, bw, 4, 4, 3).transpose(0, 2, 1, 3, 4).reshape(bh * 4, bw * 4, 3)[:h, :w].astype(np.uint8)


# ---- posing and drawing ----

def quat_mat(q):
    x, y, z, w = np.array(q) / (np.linalg.norm(q) or 1.0)
    return np.array([
        [1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
        [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
        [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def slerp(a, b, t):
    a, b = np.array(a, float), np.array(b, float)
    d = float(np.dot(a, b))
    if d < 0:
        b, d = -b, -d
    if d > 0.9995:
        r = a + (b - a) * t
    else:
        th = math.acos(d)
        r = (math.sin((1 - t) * th) * a + math.sin(t * th) * b) / math.sin(th)
    return r / np.linalg.norm(r)


def trs(rot, t, s):
    m = np.eye(4)
    m[:3, :3] = quat_mat(rot) * np.array(s)[None, :]
    m[:3, 3] = t
    return m


def sample(frames, f):
    if len(frames) == 1 or f <= frames[0][0]:
        return trs(*frames[0][1:])
    for a, b in zip(frames, frames[1:]):
        if a[0] <= f <= b[0]:
            t = 0.0 if b[0] == a[0] else (f - a[0]) / (b[0] - a[0])
            return trs(slerp(a[1], b[1], t), np.array(a[2]) * (1 - t) + np.array(b[2]) * t,
                       np.array(a[3]) * (1 - t) + np.array(b[3]) * t)
    return trs(*frames[-1][1:])


def posed_mesh(model, parts, anim, frame):
    nodes = {n["name"]: n for n in model["nodes"]}
    track = {n["name"]: n["frames"] for n in anim["nodes"] if n["frames"]} if anim else {}
    world = {}

    def get(name):
        if name not in world:
            fr = track.get(name) or nodes[name]["frames"]
            m = sample(fr, frame) if fr else np.eye(4)
            par = nodes[name]["parent"]
            world[name] = (get(par) @ m) if par else m
        return world[name]

    P_, N_, UV_, M_ = [], [], [], []
    for n in model["nodes"]:
        for typ, gname in n["inst"]:
            if parts and n["name"] not in parts and gname not in parts:
                continue
            g = model["geoms"].get(gname)
            if g is None:
                continue
            P, N = g["streams"]["POSITION"][1], g["streams"]["NORMAL"][1]
            UV = g["streams"]["TEXCOORD"][1] if "TEXCOORD" in g["streams"] else np.zeros((1, 2))
            if g["skin"] and typ == b"CONT":
                bind, joints, jidx, wts = g["skin"]
                jm = np.array([get(jn) @ ib @ bind for jn, ib in joints])
                wts = wts / np.maximum(wts.sum(1, keepdims=True), 1e-6)
                M = (jm[jidx] * wts[:, :, None, None]).sum(1)
            else:
                M = np.broadcast_to(get(n["name"]) @ g["matrix"], (len(P), 4, 4))
            Pw = np.einsum("vij,vj->vi", M, np.c_[P, np.ones(len(P))])[:, :3]
            for mname, C in g["mats"]:
                pi = C[:, g["streams"]["POSITION"][0]]
                nrm = np.einsum("cij,cj->ci", M[pi, :3, :3], N[C[:, g["streams"]["NORMAL"][0]]])
                nrm /= np.maximum(np.linalg.norm(nrm, axis=1, keepdims=True), 1e-6)
                ui = C[:, g["streams"]["TEXCOORD"][0]] if "TEXCOORD" in g["streams"] else np.zeros(len(C), int)
                P_.append(Pw[pi].reshape(-1, 3, 3))
                N_.append(nrm.reshape(-1, 3, 3))
                UV_.append(UV[ui].reshape(-1, 3, 2))
                M_ += [mname] * (len(C) // 3)
    return np.concatenate(P_), np.concatenate(N_), np.concatenate(UV_), M_


def view(yaw_deg, pitch_deg):
    y, p = math.radians(yaw_deg), math.radians(pitch_deg)
    ry = np.array([[math.cos(y), 0, math.sin(y)], [0, 1, 0], [-math.sin(y), 0, math.cos(y)]])
    rx = np.array([[1, 0, 0], [0, math.cos(p), -math.sin(p)], [0, math.sin(p), math.cos(p)]])
    return rx @ ry


def rasterize(mesh, rot, scale, tex, lightmaps):
    P, N, UV, mats = mesh
    W, H = CANVAS[0] * SS, CANVAS[1] * SS
    V, Nv = P @ rot.T, N @ rot.T
    sx = V[:, :, 0] * scale * SS + ORIGIN[0] * SS
    sy = -V[:, :, 1] * scale * SS + ORIGIN[1] * SS
    z = V[:, :, 2]
    zbuf = np.full((H, W), -1e9)
    col = np.zeros((H, W, 3))
    th, tw = tex.shape[:2]
    for t in range(len(P)):
        (x0, x1, x2), (y0, y1, y2) = sx[t], sy[t]
        minx, maxx = max(int(min(x0, x1, x2)), 0), min(int(math.ceil(max(x0, x1, x2))), W - 1)
        miny, maxy = max(int(min(y0, y1, y2)), 0), min(int(math.ceil(max(y0, y1, y2))), H - 1)
        area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0)
        if minx > maxx or miny > maxy or abs(area) < 1e-9:
            continue
        xs, ys = np.meshgrid(np.arange(minx, maxx + 1) + 0.5, np.arange(miny, maxy + 1) + 0.5)
        w0 = ((x1 - xs) * (y2 - ys) - (x2 - xs) * (y1 - ys)) / area
        w1 = ((x2 - xs) * (y0 - ys) - (x0 - xs) * (y2 - ys)) / area
        w2 = 1 - w0 - w1
        zz = w0 * z[t, 0] + w1 * z[t, 1] + w2 * z[t, 2]
        sub = zbuf[miny:maxy + 1, minx:maxx + 1]
        m = (w0 >= 0) & (w1 >= 0) & (w2 >= 0) & (zz > sub)
        if not m.any():
            continue
        w0, w1, w2 = w0[m], w1[m], w2[m]
        u = w0 * UV[t, 0, 0] + w1 * UV[t, 1, 0] + w2 * UV[t, 2, 0]
        v = w0 * UV[t, 0, 1] + w1 * UV[t, 1, 1] + w2 * UV[t, 2, 1]
        n = w0[:, None] * Nv[t, 0] + w1[:, None] * Nv[t, 1] + w2[:, None] * Nv[t, 2]
        n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-9
        c = tex[(np.mod(v, 1.0) * th).astype(int).clip(0, th - 1), (np.mod(u, 1.0) * tw).astype(int).clip(0, tw - 1)] / 255.0
        lmd, lms = lightmaps.get(mats[t], lightmaps["character_mat"])
        lh, lw = lmd.shape[:2]
        lu = ((n[:, 0] * 0.5 + 0.5) * (lw - 1)).astype(int).clip(0, lw - 1)
        lv = ((-n[:, 1] * 0.5 + 0.5) * (lh - 1)).astype(int).clip(0, lh - 1)
        sub[m] = zz[m]
        col[miny:maxy + 1, minx:maxx + 1][m] = np.clip(c * lmd[lv, lu] + c * lms[lv, lu], 0, 1)
    a = (zbuf > -1e9).astype(float)
    rgba = np.concatenate([col * a[..., None], a[..., None]], -1)
    rgba = rgba.reshape(CANVAS[1], SS, CANVAS[0], SS, 4).mean((1, 3))
    al = rgba[..., 3:4]
    rgba[..., :3] = np.where(al > 0, rgba[..., :3] / np.maximum(al, 1e-6), 0)
    return Image.fromarray((rgba * 255 + 0.5).clip(0, 255).astype(np.uint8), "RGBA")


def load_csv(z, name):
    rows = list(csv.reader(z.read(name).decode("utf-8", "replace").splitlines()))
    return {r[0]: dict(zip(rows[0], r)) for r in rows[2:] if r and r[0]}


def brawler_table(z):
    skins = load_csv(z, "assets/csv_logic/skins.csv")
    anims = load_csv(z, "assets/csv_client/animations.csv")
    chars = load_csv(z, "assets/csv_logic/characters.csv")
    out = []
    for c in CHARS:
        s = skins[chars[c]["DefaultSkin"]]
        model, _, parts = s["Model"].partition(":")
        walk = anims[s["WalkAnim"]]
        out.append({
            "model": model, "parts": set(parts.split("+")) if parts else None,
            "blue": s["BlueTexture"].replace(".pvr", ".ktx"), "red": s["RedTexture"].replace(".pvr", ".ktx"),
            "idle": anims[s["IdleAnim"]]["FileName"], "walk": walk["FileName"],
            "walk_from": int(walk["StartFrame"] or -1), "walk_to": int(walk["EndFrame"] or -1),
            "walk_speed": int(walk["Speed"] or 100), "scale": int(chars[c]["Scale"] or 100),
        })
    return out


def sprite_name(i, team, d, f):
    return os.path.join(OUT_DIR, f"b{i:02d}_{team}_d{d}_f{f}.png")


def walk_ms(z, b):
    """One walk cycle in milliseconds: the clip's frames at 30 fps, played at Speed percent."""
    a = load_scw(z.read("assets/sc3d/" + b["walk"]))
    lo = b["walk_from"] if b["walk_from"] >= 0 else a["first"]
    hi = b["walk_to"] if b["walk_to"] >= 0 else a["last"]
    return int(round((hi - lo) / 30.0 * 1000.0 * 100.0 / b["walk_speed"]))


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    z = zipfile.ZipFile(APK)
    sc = lambda fn: z.read("assets/sc3d/" + fn)
    lm = lambda fn: np.asarray(Image.open(__import__("io").BytesIO(sc(fn))).convert("RGB"), float) / 255.0
    lights = {k: (lm(a), lm(b)) for k, (a, b) in MATS.items()}
    only = [int(a) for a in sys.argv[1:]]
    for i, b in enumerate(brawler_table(z)):
        if only and i not in only:
            continue
        model = load_scw(sc(b["model"]))
        idle, walk = load_scw(sc(b["idle"])), load_scw(sc(b["walk"]))
        lo = b["walk_from"] if b["walk_from"] >= 0 else walk["first"]
        hi = b["walk_to"] if b["walk_to"] >= 0 else walk["last"]
        poses = [(idle, idle["first"])] + [(walk, lo + (hi - lo) * k / WALK_FRAMES) for k in range(WALK_FRAMES)]
        meshes = [posed_mesh(model, b["parts"], a, f) for a, f in poses]
        teams = ["blue"] + (["red"] if b["red"] != b["blue"] else [])
        scale = PX_PER_UNIT * b["scale"] / 116.0
        for team in teams:
            tex = load_ktx(sc(b[team]))
            for d in range(DIRS):
                for f, mesh in enumerate(meshes):
                    rasterize(mesh, view(90 - d * 360 / DIRS, PITCH), scale, tex, lights).save(sprite_name(i, team, d, f))
        print(f"brawler {i} {CHARS[i]}: {len(teams) * DIRS * len(meshes)} sprites", flush=True)


if __name__ == "__main__":
    main()
