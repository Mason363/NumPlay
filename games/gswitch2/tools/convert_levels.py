#!/usr/bin/env python3
"""
G-Switch 2 Level & Endless Chunk Converter

Reads all 72 levels (Level1..3, M1..M6, E1..E63) and Endless chunk pools
directly from the web build's G-Switch2.js (or from an extracted directory
containing levels/*.json and classes/Endless.js) and writes compact,
naturally aligned const C tables to src/assets/.

Usage:
    python3 tools/convert_levels.py <G-Switch2.js | web_build_dir> [out_dir]

Where [out_dir] defaults to games/gswitch2/src/assets.
"""

import json
import os
import re
import sys

GAME_DIR = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
SRC_PATH = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else os.path.join(GAME_DIR, "raw", "game", "G-Switch2.js")
OUT_DIR = os.path.abspath(sys.argv[2]) if len(sys.argv) > 2 else os.path.join(GAME_DIR, "src", "assets")

# Exact tile image mapping (checkpoint.png == static10.png byte-identical)
TILE_IMAGES = [
    "assets/images/static20.png",     # 0: invisible trigger
    "assets/images/static1.png",      # 1: standard track block
    "assets/images/static2.png",      # 2: speed pad (3 frames)
    "assets/images/static22.png",     # 3: direction inverter (4 frames)
    "assets/images/static7.png",      # 4
    "assets/images/static10.png",     # 5 (also checkpoint.png)
    "assets/images/static30.png",     # 6 (decor)
    "assets/images/static31.png",     # 7 (decor)
    "assets/images/static32.png",     # 8 (decor)
    "assets/images/static34.png",     # 9
    "assets/images/static35.png",     # 10
    "assets/images/static36.png",     # 11
    "assets/images/static37.png",     # 12
    "assets/images/light_beam.png",   # 13: checkpoint beam
    "assets/images/orb.png",          # 14: secret orb (22 frames)
    "assets/images/static15.png",     # 15: round 468x468
    "assets/images/static16.png",     # 16: round 108x108
    "assets/images/static17.png",     # 17: round 216x216
    "assets/images/static18.png",     # 18: round 324x324
]
IMG_TO_ID = {name: i for i, name in enumerate(TILE_IMAGES)}
IMG_TO_ID["assets/images/checkpoint.png"] = IMG_TO_ID["assets/images/static10.png"]

# Exact 31 tile types -> compact uint8 IDs
TYPE_VALUES = [
    1, 2, 3, 4,
    1000, 1005, 1006, 1007, 1008, 1009,
    1011, 1012, 1013, 1014, 1015, 1016, 1017,
    1100, 1101, 1102, 1103, 1104, 1105, 1106, 1107, 1108, 1109,
    1206, 1207, 1208,
    1500, 2015,
]
TYPE_TO_ID = {v: i for i, v in enumerate(TYPE_VALUES)}

# Story checkpoint speeds (from PlayState.js L897-L928)
STORY_START_SPEEDS = {1: 230, 2: 250, 3: 400}
STORY_CP_SPEEDS = {
    1: [245, 230, 520, 220, 300, 215, 340, 200, 600, 290],
    2: [250, 540, -600, 320, 320, 365, 520, 320, 605, 290],
    3: [550, 900, -270, 450, 300, 400, 320, 355, 550, 290],
}
MULTI_START_SPEEDS = {1: 190, 2: 150, 3: 190, 4: 205, 5: 180, 6: 202}


def encode_sides(sides: int) -> int:
    m = 0
    if sides & 1:
        m |= 1
    if sides & 16:
        m |= 2
    if sides & 256:
        m |= 4
    if sides & 4096:
        m |= 8
    assert ((m & 1) * 1 + ((m >> 1) & 1) * 16 + ((m >> 2) & 1) * 256 + ((m >> 3) & 1) * 4096) == sides
    return m


def encode_angle(tile_type: int, angle: int) -> int:
    if tile_type == 2015:
        mapping = {1: 0, 2: 1, 4: 2, 6: 3}
        assert angle in mapping, f"Unexpected 2015 angle {angle}"
        return mapping[angle]
    else:
        mapping = {0: 0, 90: 1, 180: 2, 270: 3}
        assert angle in mapping, f"Unexpected tile angle {angle} for type {tile_type}"
        return mapping[angle]


def decode_angle(tile_type: int, code: int) -> int:
    if tile_type == 2015:
        return [1, 2, 4, 6][code]
    return [0, 90, 180, 270][code]


def pack_attr(t: dict) -> int:
    w_cells = t["w"] // 36
    h_cells = t["h"] // 36
    assert t["w"] == w_cells * 36 and 1 <= w_cells <= 15
    assert t["h"] == h_cells * 36 and 1 <= h_cells <= 15
    type_id = TYPE_TO_ID[t["type"]]
    img_id = IMG_TO_ID[t["imageName"]]
    sides4 = encode_sides(t["collidableSides"])
    ang2 = encode_angle(t["type"], t["angle"])
    attr = (
        (w_cells & 0xF)
        | ((h_cells & 0xF) << 4)
        | ((type_id & 0xFF) << 8)
        | ((img_id & 0xFF) << 16)
        | ((sides4 & 0xF) << 24)
        | ((ang2 & 0x3) << 28)
    )
    # Lossless round-trip check
    assert (attr & 0xF) * 36 == t["w"]
    assert ((attr >> 4) & 0xF) * 36 == t["h"]
    assert TYPE_VALUES[(attr >> 8) & 0xFF] == t["type"]
    assert decode_angle(t["type"], (attr >> 28) & 0x3) == t["angle"]
    return attr


def extract_brace_block(s: str, start_brace: int) -> str:
    """Return the balanced '{...}' block starting at start_brace, skipping string literals."""
    assert s[start_brace] == "{"
    depth = 0
    in_str = None
    esc = False
    for i in range(start_brace, len(s)):
        ch = s[i]
        if in_str:
            if esc:
                esc = False
            elif ch == "\\":
                esc = True
            elif ch == in_str:
                in_str = None
        else:
            if ch in ('"', "'"):
                in_str = ch
            elif ch == "{":
                depth += 1
            elif ch == "}":
                depth -= 1
                if depth == 0:
                    return s[start_brace : i + 1]
    raise ValueError("Unclosed brace block in G-Switch2.js")


def parse_js_int(expr: str) -> int:
    """Parse a JS integer/scientific literal or chunk-relative expression (e.g. 'e+396', 'c+-36', '-1E3')."""
    s = re.sub(r"\s+", "", expr)
    if re.fullmatch(r"[A-Za-z_$][A-Za-z0-9_$]*", s):
        return 0
    m = re.fullmatch(r"[A-Za-z_$][A-Za-z0-9_$]*([+-].+)", s)
    if m:
        s = m.group(1)
    while s[:2] in ("+-", "-+", "--", "++"):
        s = ("-" if s[:2] in ("+-", "-+") else "+") + s[2:]
    return int(float(s))


def parse_endless_pools(text: str, sym_map: dict) -> dict:
    """Parse Endless.createNewSection to get exact 1-to-1 chunk pools."""
    # Split outer switch(d) cases: case 1:, case 2:, case 4:, case 6:
    pools = {}
    outer_re = re.compile(
        r"b\s*=\s*0\s*;\s*switch\s*\(\s*d\s*\)\s*\{\s*case\s+1\s*:(.*?)\}\s*break\s*;\s*"
        r"case\s+2\s*:(.*?)\}\s*break\s*;\s*case\s+4\s*:(.*?)\}\s*break\s*;\s*"
        r"case\s+6\s*:(.*?)\}\s*break\s*;\s*default\s*:",
        re.S,
    )
    om = outer_re.search(text)
    assert om, "Failed to locate outer switch(d) in Endless.createNewSection"

    for pool_dir, body in zip([1, 2, 4, 6], om.groups()):
        entries = []
        # Match each inner case N: ... sym.LoadLevel(a, expr1 | 0, expr2 | 0)
        case_chunks = re.split(r"case\s+(\d+)\s*:", body)[1:]
        for i in range(0, len(case_chunks), 2):
            case_idx = int(case_chunks[i])
            snippet = case_chunks[i + 1]
            # Extract speed bounds: `MIN < n.levelSpeed` and optional `MAX > n.levelSpeed`
            min_m = re.search(r"(\d+(?:\.\d+)?(?:[eE][+-]?\d+)?)\s*<\s*[A-Za-z0-9_$]+\s*\.\s*levelSpeed", snippet)
            max_m = re.search(r"(\d+(?:\.\d+)?(?:[eE][+-]?\d+)?)\s*>\s*[A-Za-z0-9_$]+\s*\.\s*levelSpeed", snippet)
            load_m = re.search(
                r"([A-Za-z0-9_$]+)\s*\.\s*LoadLevel\s*\(\s*a\s*,\s*([me])\s*-\s*(\d+)\s*\|\s*0\s*,\s*([me])\s*-\s*(\d+)\s*\|\s*0\s*\)",
                snippet,
            )
            assert min_m and load_m, f"Failed parsing pool {pool_dir} case {case_idx}: {snippet}"
            min_spd = int(float(min_m.group(1)))
            max_spd = int(float(max_m.group(1))) if max_m else 999999
            sym = load_m.group(1)
            chunk_num = sym_map[sym]
            var1, off1 = load_m.group(2), int(load_m.group(3))
            var2, off2 = load_m.group(4), int(load_m.group(5))
            if pool_dir in (1, 2):
                assert var1 == "m" and var2 == "e"
            else:
                assert var1 == "e" and var2 == "m"
            entries.append((case_idx, chunk_num, min_spd, max_spd, -off1, -off2))
        entries.sort(key=lambda x: x[0])
        assert [e[0] for e in entries] == list(range(len(entries)))
        pools[pool_dir] = entries
    assert len(pools[1]) == 15
    assert len(pools[2]) == 15
    assert len(pools[4]) == 15
    assert len(pools[6]) == 17
    return pools


def load_from_bundle_js(js_path: str, level_names: list):
    """Extract all 72 levels and Endless chunk pools directly from G-Switch2.js."""
    with open(js_path, "r", encoding="utf-8") as f:
        js = f.read()

    # Map Haxe class names ("levels.Level1", "levels.E10", ...) -> minified JS symbols
    lvl_sym = {}
    endless_sym_map = {}
    for m in re.finditer(r'\[\s*"levels\.([^"]+)"\s*\]\s*=\s*([A-Za-z0-9_$]+)\s*;', js):
        name, sym = m.group(1), m.group(2)
        lvl_sym[name] = sym
        if name.startswith("E") and name[1:].isdigit():
            endless_sym_map[sym] = int(name[1:])

    # Parse Endless.createNewSection
    em = re.search(r'(?:\.\s*Endless|\[\s*"Endless"\s*\])\s*=\s*([A-Za-z0-9_$]+)\s*;', js)
    assert em, "Failed to locate Endless class in G-Switch2.js"
    esym = em.group(1)
    ep = re.search(rf'{re.escape(esym)}\s*\.\s*createNewSection\s*=\s*function\s*\([^)]*\)\s*\{{', js)
    assert ep, f"Failed to locate {esym}.createNewSection in G-Switch2.js"
    ebody = extract_brace_block(js, ep.end() - 1)
    endless_pools = parse_endless_pools(ebody, endless_sym_map)

    # Index all <sym>.LoadLevel = function(...) blocks in one fast pass
    load_levels = {}
    for m in re.finditer(r'\.LoadLevel\s*=\s*function\s*\(([^)]*)\)\s*\{', js):
        prefix = js[max(0, m.start() - 32) : m.start()]
        sm = re.search(r'([A-Za-z0-9_$]+)\s*$', prefix)
        if sm:
            load_levels[sm.group(1)] = (m.group(1), m.end() - 1)

    # Parse each level's LoadLevel(...)
    levels = {}
    meta_re = re.compile(
        r'\.\s*(lowestLevelData[XY]|highestLevelData[XY]|sectionHeight|player\d*Start[XY])\s*=\s*(-?\d+(?:\.\d+)?(?:[eE][+-]?\d+)?)'
    )
    for name in level_names:
        assert name in lvl_sym, f"Missing levels.{name} in G-Switch2.js"
        sym = lvl_sym[name]
        assert sym in load_levels, f"Missing {sym}.LoadLevel for levels.{name}"
        raw_params, brace_pos = load_levels[sym]
        params = [p.strip() for p in raw_params.split(",") if p.strip()]
        p_arr = params[0]
        p_cp = params[1] if len(params) == 2 else None
        body = extract_brace_block(js, brace_pos)

        n_pushes = len(re.findall(rf'\b{re.escape(p_arr)}\s*\.\s*push\s*\(\s*\[\s*\]\s*\)', body))
        sections = [[] for _ in range(max(1, n_pushes))]

        # Extract tiles; omit the '7 > h.numPlayers && ...' narrow-corridor tiles in M1/M3/M5/M6
        # so the stored layout supports up to 8 players (matching PlayState with 8 players).
        tile_re = re.compile(
            rf'(?P<guard>7\s*>\s*[A-Za-z0-9_$]+\s*\.\s*numPlayers\s*&&\s*)?'
            rf'\b{re.escape(p_arr)}\s*\[\s*(?P<sec>\d+)\s*\]\s*\.\s*push\s*\(\s*new\s+[A-Za-z0-9_$]+\s*\((?P<args>[^)]*)\)\s*\)'
        )
        for tm in tile_re.finditer(body):
            if tm.group("guard"):
                continue
            sec_idx = int(tm.group("sec"))
            while sec_idx >= len(sections):
                sections.append([])
            args = [a.strip() for a in tm.group("args").split(",")]
            assert len(args) == 10, f"Unexpected tile constructor args in {name}: {args}"
            img_name = args[7].strip().strip('"').strip("'")
            sections[sec_idx].append({
                "x": parse_js_int(args[0]),
                "y": parse_js_int(args[1]),
                "w": parse_js_int(args[2]),
                "h": parse_js_int(args[3]),
                "type": parse_js_int(args[4]),
                "imageName": img_name,
                "collidableSides": parse_js_int(args[8]),
                "angle": parse_js_int(args[9]),
            })

        # Extract metadata and player start positions
        meta = {"checkpoints": [], "extraProps": {}}
        for mm in meta_re.finditer(body):
            key, val = mm.group(1), int(float(mm.group(2)))
            if re.fullmatch(r'player[2-8]Start[XY]', key):
                meta["extraProps"][key] = val
            else:
                meta[key] = val

        # Extract checkpoints (Story and Multiplayer)
        if p_cp:
            cp_re = re.compile(
                rf'\b{re.escape(p_cp)}\s*\.\s*push\s*\(\s*new\s+[A-Za-z0-9_$]+\s*\(([^)]*)\)\s*\)'
            )
            for cm in cp_re.finditer(body):
                cargs = [a.strip() for a in cm.group(1).split(",")]
                assert len(cargs) == 3, f"Unexpected checkpoint args in {name}: {cargs}"
                meta["checkpoints"].append({
                    "x": parse_js_int(cargs[0]),
                    "y": parse_js_int(cargs[1]),
                    "angle": parse_js_int(cargs[2]),
                })

        levels[name] = {"meta": meta, "sections": sections}

    return levels, endless_pools


def load_from_extracted_dir(src_dir: str, level_names: list):
    """Load levels and Endless chunk pools from pre-extracted levels/*.json + classes/Endless.js."""
    endless_js = os.path.join(src_dir, "classes", "Endless.js")
    with open(endless_js, "r", encoding="utf-8") as f:
        text = f.read()
    sym_map = {m.group(1): int(m.group(2)) for m in re.finditer(r"//\s+(\w+)\s+->\s+levels\.E(\d+)", text)}
    endless_pools = parse_endless_pools(text, sym_map)

    levels_dir = os.path.join(src_dir, "levels")
    levels = {}
    for name in level_names:
        with open(os.path.join(levels_dir, f"{name}.json"), "r", encoding="utf-8") as f:
            levels[name] = json.load(f)
    return levels, endless_pools


def resolve_source(src_path: str, level_names: list):
    """Accept G-Switch2.js, a web build directory containing it, or an extracted/ directory."""
    if os.path.isfile(src_path):
        return load_from_bundle_js(src_path, level_names)
    for rel in ("G-Switch2.js", os.path.join("game", "G-Switch2.js")):
        cand = os.path.join(src_path, rel)
        if os.path.isfile(cand):
            return load_from_bundle_js(cand, level_names)
    if os.path.isdir(os.path.join(src_path, "levels")) and os.path.isfile(
        os.path.join(src_path, "classes", "Endless.js")
    ):
        return load_from_extracted_dir(src_path, level_names)
    raise FileNotFoundError(
        f"Could not find G-Switch2.js or extracted levels/ in {src_path}"
    )


def main():
    os.makedirs(OUT_DIR, exist_ok=True)

    # Ordered list of all 72 levels:
    #   0..2   : Level1..Level3 (Story)
    #   3..8   : M1..M6 (Multiplayer)
    #   9..71  : E1..E63 (Endless chunks; E1 is index 9, E_k is index 8 + k)
    level_names = (
        [f"Level{i}" for i in range(1, 4)]
        + [f"M{i}" for i in range(1, 7)]
        + [f"E{i}" for i in range(1, 64)]
    )

    levels, endless_pools = resolve_source(SRC_PATH, level_names)

    tile_x = []
    tile_y = []
    tile_attr = []
    sec_start = []
    sec_count = []
    checkpoints = []
    level_metas = []

    story_tiles = 0
    multi_tiles = 0
    endless_tiles = 0

    for idx, name in enumerate(level_names):
        d = levels[name]
        meta = d["meta"]
        lv_tile_start = len(tile_x)
        lv_sec_start = len(sec_start)
        lv_cp_start = len(checkpoints)

        for sec in d["sections"]:
            s_start = len(tile_x)
            for t in sec:
                x = int(t["x"])
                y = int(t["y"])
                assert -32768 <= y <= 32767, f"Y out of int16 range: {y} in {name}"
                tile_x.append(x)
                tile_y.append(y)
                tile_attr.append(pack_attr(t))
            sec_start.append(s_start)
            sec_count.append(len(tile_x) - s_start)

        lv_tile_count = len(tile_x) - lv_tile_start
        if name.startswith("Level"):
            story_tiles += lv_tile_count
        elif name.startswith("M"):
            multi_tiles += lv_tile_count
        else:
            endless_tiles += lv_tile_count

        cps = meta.get("checkpoints", [])
        for cp in cps:
            checkpoints.append((int(cp["x"]), int(cp["y"]), int(cp["angle"])))

        extra = meta.get("extraProps", {})
        px = int(meta.get("playerStartX") or 0)
        py = int(meta.get("playerStartY") or 0)
        m_sx = [px] + [int(extra.get(f"player{p}StartX", px)) for p in range(2, 9)]
        m_sy = [py] + [int(extra.get(f"player{p}StartY", py)) for p in range(2, 9)]

        if name.startswith("Level"):
            lv_num = int(name[5:])
            start_spd = STORY_START_SPEEDS[lv_num]
            cp_speeds = STORY_CP_SPEEDS[lv_num]
        elif name.startswith("M"):
            m_num = int(name[1:])
            start_spd = MULTI_START_SPEEDS[m_num]
            cp_speeds = [0] * 10
        else:
            start_spd = 225 if name == "E1" else 0
            cp_speeds = [0] * 10

        level_metas.append({
            "name": name,
            "player_start_x": px,
            "player_start_y": py,
            "multi_start_x": m_sx,
            "multi_start_y": m_sy,
            "lowest_x": int(meta.get("lowestLevelDataX") or 0),
            "highest_x": int(meta.get("highestLevelDataX") or 0),
            "lowest_y": int(meta.get("lowestLevelDataY") or 0),
            "highest_y": int(meta.get("highestLevelDataY") or 0),
            "section_height": int(meta.get("sectionHeight") or 500),
            "section_offset": lv_sec_start,
            "section_count": len(d["sections"]),
            "tile_start": lv_tile_start,
            "tile_count": lv_tile_count,
            "cp_offset": lv_cp_start,
            "cp_count": len(cps),
            "start_speed": start_spd,
            "cp_speeds": cp_speeds,
        })

    assert len(tile_x) == 16502, f"Expected 16502 tiles, got {len(tile_x)}"

    # Write header
    h_path = os.path.join(OUT_DIR, "gs_levels_data.h")
    with open(h_path, "w", encoding="utf-8") as f:
        f.write("""/* Auto-generated by tools/convert_levels.py: DO NOT EDIT BY HAND */
#ifndef GS_LEVELS_DATA_H
#define GS_LEVELS_DATA_H

#include <stdint.h>

#define GS_NUM_STORY_LEVELS     3
#define GS_NUM_MULTI_LEVELS     6
#define GS_NUM_ENDLESS_CHUNKS   63
#define GS_NUM_TOTAL_LEVELS     72
#define GS_TOTAL_TILES          16502

#define GS_LEVEL_STORY_BASE     0
#define GS_LEVEL_MULTI_BASE     3
#define GS_LEVEL_ENDLESS_BASE   9

typedef enum {
    GS_TIMG_INVISIBLE = 0,
    GS_TIMG_STATIC1   = 1,
    GS_TIMG_STATIC2   = 2,
    GS_TIMG_STATIC22  = 3,
    GS_TIMG_STATIC7   = 4,
    GS_TIMG_STATIC10  = 5,
    GS_TIMG_STATIC30  = 6,
    GS_TIMG_STATIC31  = 7,
    GS_TIMG_STATIC32  = 8,
    GS_TIMG_STATIC34  = 9,
    GS_TIMG_STATIC35  = 10,
    GS_TIMG_STATIC36  = 11,
    GS_TIMG_STATIC37  = 12,
    GS_TIMG_LIGHTBEAM = 13,
    GS_TIMG_ORB       = 14,
    GS_TIMG_STATIC15  = 15,
    GS_TIMG_STATIC16  = 16,
    GS_TIMG_STATIC17  = 17,
    GS_TIMG_STATIC18  = 18,
    GS_TIMG_COUNT     = 19
} GsTileImgId;

typedef struct {
    int32_t x;
    int16_t y;
    uint16_t angle;
} GsCheckpointDef;

typedef struct {
    int16_t player_start_x;
    int16_t player_start_y;
    int16_t multi_start_x[8];
    int16_t multi_start_y[8];
    int32_t lowest_x;
    int32_t highest_x;
    int32_t lowest_y;
    int32_t highest_y;
    int32_t section_height;
    uint16_t section_offset;
    uint16_t section_count;
    uint16_t tile_start;
    uint16_t tile_count;
    uint16_t cp_offset;
    uint16_t cp_count;
    int16_t start_speed;
    int16_t cp_speeds[10];
} GsLevelMeta;

typedef struct {
    uint8_t chunk_num;   /* 2..63 -> level index (8 + chunk_num) */
    int16_t min_speed;
    int32_t max_speed;
    int16_t off_x;
    int16_t off_y;
} GsEndlessPoolEntry;

extern const uint16_t gs_tile_type_lut[32];
extern const int32_t  gs_tile_x[GS_TOTAL_TILES];
extern const int16_t  gs_tile_y[GS_TOTAL_TILES];
extern const uint32_t gs_tile_attr[GS_TOTAL_TILES];

extern const uint16_t gs_section_start[];
extern const uint16_t gs_section_count[];
extern const GsCheckpointDef gs_checkpoints[];
extern const GsLevelMeta gs_levels[GS_NUM_TOTAL_LEVELS];

extern const GsEndlessPoolEntry gs_endless_pool1[15];
extern const GsEndlessPoolEntry gs_endless_pool2[15];
extern const GsEndlessPoolEntry gs_endless_pool4[15];
extern const GsEndlessPoolEntry gs_endless_pool6[17];

static inline int gs_tile_w(uint32_t attr)    { return (int)(attr & 0xFu) * 36; }
static inline int gs_tile_h(uint32_t attr)    { return (int)((attr >> 4) & 0xFu) * 36; }
static inline int gs_tile_type(uint32_t attr) { return (int)gs_tile_type_lut[(attr >> 8) & 0x1Fu]; }
static inline int gs_tile_img(uint32_t attr)  { return (int)((attr >> 16) & 0xFFu); }
static inline uint16_t gs_tile_sides(uint32_t attr) {
    uint32_t s = (attr >> 24) & 0xFu;
    return (uint16_t)(((s & 1u) ? 1u : 0u) |
                      ((s & 2u) ? 16u : 0u) |
                      ((s & 4u) ? 256u : 0u) |
                      ((s & 8u) ? 4096u : 0u));
}
static inline int gs_tile_angle(uint32_t attr) {
    int ty = gs_tile_type(attr);
    uint32_t c = (attr >> 28) & 0x3u;
    if (ty == 2015) {
        static const uint8_t dmap[4] = {1, 2, 4, 6};
        return dmap[c];
    }
    return (int)(c * 90u);
}

#endif /* GS_LEVELS_DATA_H */
""")

    # Write C file
    c_path = os.path.join(OUT_DIR, "gs_levels_data.c")
    with open(c_path, "w", encoding="utf-8") as f:
        f.write('/* Auto-generated by tools/convert_levels.py: DO NOT EDIT BY HAND */\n')
        f.write('#include "gs_levels_data.h"\n\n')

        f.write("const uint16_t gs_tile_type_lut[32] = {\n    ")
        f.write(", ".join(str(v) for v in TYPE_VALUES))
        f.write("\n};\n\n")

        def write_array(ctype, name, vals, per_line=16, hex_fmt=False):
            f.write(f"const {ctype} {name}[{len(vals)}] = {{\n")
            for i in range(0, len(vals), per_line):
                chunk = vals[i : i + per_line]
                if hex_fmt:
                    s = ", ".join(f"0x{v:08X}u" for v in chunk)
                else:
                    s = ", ".join(str(v) for v in chunk)
                f.write(f"    {s},\n")
            f.write("};\n\n")

        write_array("int32_t", "gs_tile_x", tile_x, 16)
        write_array("int16_t", "gs_tile_y", tile_y, 16)
        write_array("uint32_t", "gs_tile_attr", tile_attr, 8, hex_fmt=True)
        write_array("uint16_t", "gs_section_start", sec_start, 16)
        write_array("uint16_t", "gs_section_count", sec_count, 16)

        f.write(f"const GsCheckpointDef gs_checkpoints[{len(checkpoints)}] = {{\n")
        for x, y, a in checkpoints:
            f.write(f"    {{ {x}, {y}, {a} }},\n")
        f.write("};\n\n")

        f.write("const GsLevelMeta gs_levels[GS_NUM_TOTAL_LEVELS] = {\n")
        for m in level_metas:
            msx = ", ".join(str(v) for v in m["multi_start_x"])
            msy = ", ".join(str(v) for v in m["multi_start_y"])
            cps = ", ".join(str(v) for v in m["cp_speeds"])
            f.write(f"    /* {m['name']} */\n")
            f.write(
                f"    {{ {m['player_start_x']}, {m['player_start_y']}, "
                f"{{ {msx} }}, {{ {msy} }}, "
                f"{m['lowest_x']}, {m['highest_x']}, {m['lowest_y']}, {m['highest_y']}, "
                f"{m['section_height']}, {m['section_offset']}, {m['section_count']}, "
                f"{m['tile_start']}, {m['tile_count']}, {m['cp_offset']}, {m['cp_count']}, "
                f"{m['start_speed']}, {{ {cps} }} }},\n"
            )
        f.write("};\n\n")

        for pool_dir in [1, 2, 4, 6]:
            entries = endless_pools[pool_dir]
            f.write(f"const GsEndlessPoolEntry gs_endless_pool{pool_dir}[{len(entries)}] = {{\n")
            for _, chunk_num, min_spd, max_spd, ox, oy in entries:
                f.write(f"    {{ {chunk_num}, {min_spd}, {max_spd}, {ox}, {oy} }},\n")
            f.write("};\n\n")

    # Size breakdown
    tile_bytes = len(tile_x) * (4 + 2 + 4)
    sec_bytes = len(sec_start) * 4
    cp_bytes = len(checkpoints) * 8
    meta_bytes = len(level_metas) * 80
    pool_bytes = (15 + 15 + 15 + 17) * 12
    total_bytes = tile_bytes + sec_bytes + cp_bytes + meta_bytes + pool_bytes

    print("=== G-Switch 2 Level Conversion Report ===")
    print(f"Story tiles (Level1..3):  {story_tiles:6d} tiles ({story_tiles * 10:7d} B)")
    print(f"Multi tiles (M1..M6):     {multi_tiles:6d} tiles ({multi_tiles * 10:7d} B)")
    print(f"Endless tiles (E1..E63):  {endless_tiles:6d} tiles ({endless_tiles * 10:7d} B)")
    print(f"Total tiles:              {len(tile_x):6d} tiles ({tile_bytes:7d} B)")
    print(f"Sections ({len(sec_start)}):           {sec_bytes:7d} B")
    print(f"Checkpoints ({len(checkpoints)}):         {cp_bytes:7d} B")
    print(f"Level metadata (72):      {meta_bytes:7d} B")
    print(f"Endless pool tables (62): {pool_bytes:7d} B")
    print(f"TOTAL LEVEL FLASH:        {total_bytes:7d} B ({total_bytes / 1024.0:.1f} KB)")
    print(f"Wrote {h_path} and {c_path}")


if __name__ == "__main__":
    main()
