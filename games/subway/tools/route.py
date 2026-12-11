#!/usr/bin/env python3
"""Makes src/route.c from Subway Surfers' own Android package: the game's route, the way it lays the track out.

- Chunks: stretches of track (a multiple of 180 units long) with what stands on them (trains, moving trains, ramps,
  barriers, station platforms), coins (lines, jump curves, single coins) and the places pick-ups may go; some
  parts are picked at random (one of a few), mirrored, or put on a track at random, as the game does.
- Sections: one chunk of a few, or a few in a row (a station's start, middle and end).
- The scheduler: which sections may come how far into the run, and how often.
- What each chunk asks of the city beside the tracks: the elevated line, a station, a tunnel.

Units are the game's (src/route.h). Usage: route.py PACKAGE   (the folder the package was unzipped into; nothing
in it is run)"""
import os
import sys
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import unity  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
# the scripts on the chunks' objects (their ids in the package)
RANDOM, MIRROR, LANE = -1170850821261648659, -8690710200821752696, 4715784048439462062
SPAWN, MOVING = 901008728007845792, -6362391908372975206
SEQUENCE = 3552516010707264996   # a section made of sections, one after the other
CELL = 11.25                     # a chunk's length is in cells; 16 to a stretch of the city (180 units)
# src/route.h
R_GROUP, R_RANDOM, R_MIRROR, R_LANE, R_TRAIN, R_MOVING, R_RAMP, R_BLOCK, R_PLATFORM, R_LINE, R_CURVE, R_COIN, R_PICKUP = range(13)
K_NONE, K_PILLARS, K_STATION, K_TUBE = range(4)


def trees(pk, name):
    """{path id: (type name, typetree)} of a bundle"""
    return {o.path_id: (o.type.name, o.read_typetree()) for o in pk.env(name).objects}


def main(package):
    aa = sorted((Path(package) / "assets" / "aa" / "Android").iterdir())[-1]
    pk = unity.Package(str(aa))
    base = "gamemodes-builtin_assets_"
    chunks = trees(pk, base + "core_route_config_chunks")
    sections = trees(pk, base + "core_route_config_sections")
    route = trees(pk, base + "default_route_config")
    bounds = {pid: t["m_Name"] for pid, (k, t) in trees(pk, base + "themes_common_configs_boundaries").items()
              if k == "MonoBehaviour"}
    spawners = {pid: t for pid, (k, t) in trees(pk, base + "core_game_config_spawners_coins").items() if k == "MonoBehaviour"}

    def go(pid):
        return chunks[pid][1]

    def behaviours(g):
        out = {}
        for c in g["m_Component"]:
            k, t = chunks.get(c["component"]["m_PathID"], (None, None))
            if k == "MonoBehaviour" and t.get("m_Enabled", 1):
                out[t["m_Script"]["m_PathID"]] = t
        return out

    def transform(g):
        for c in g["m_Component"]:
            k, t = chunks.get(c["component"]["m_PathID"], (None, None))
            if k == "Transform":
                return t

    def q(v):
        return int(round(v * 4))

    nodes = []

    def leaf(name, sc):
        """what an object stands for: (op, a, b) or None"""
        n = name.split(" (")[0].strip()
        if SPAWN in sc:
            s = sc[SPAWN]
            g = s["_spawnGroup"]
            if g:
                return (R_PICKUP, g, 0)
            sp = spawners.get(s["_spawnerOverride"]["m_PathID"]) if s["_spawnerOverride"]["m_PathID"] else None
            sname = sp["m_Name"] if sp else n
            if "Curve" in sname:
                return (R_CURVE, int(round((sp["_scaleT"] if sp else 0.5) * 10)), 0)
            if "Line" in sname:
                parts = sname.replace("Coin_Line_", "").replace("CoinLineSpawner_", "").replace("_over", "").split("_")
                num = sp["_baseNumItems"] if sp else int(parts[0])
                length = int(parts[1]) if len(parts) > 1 else {2: 30, 3: 60, 4: 90, 5: 120, 6: 150}[num]
                return (R_LINE, num, length // 5)
            return (R_COIN, 0, 0)
        if MOVING in sc:
            return (R_MOVING, int(sc[MOVING]["_wagons"]), int(round(sc[MOVING]["_speed"] * 10)))
        if n.startswith("Train_Static"):
            return (R_TRAIN, int(n.split("_")[2]), 0)
        if n.startswith("Train_Ramp"):
            return (R_RAMP, 0, 0)
        if n in ("Blocker_Jump", "Blocker_Roll", "Blocker_Standard"):
            return (R_BLOCK, {"Jump": 0, "Roll": 1, "Standard": 2}[n.split("_")[1]], 0)
        if n in ("Station_Platform", "Platform"):
            return (R_PLATFORM, 0, 0)
        return None

    plat = []   # where station platforms start (units into their chunk)

    def emit(tpid, z0=0.0):
        """the object at transform tpid and what is under it; False if nothing that matters is there"""
        t = chunks[tpid][1]
        g = go(t["m_GameObject"]["m_PathID"])
        p = t["m_LocalPosition"]
        if not g.get("m_IsActive", 1) or abs(p["z"]) > 4000:   # (switched off, or put far away: not there)
            return False
        sc = behaviours(g)
        at = len(nodes)
        ops = []
        if RANDOM in sc:
            ops.append((R_RANDOM, min(255, int(round(sc[RANDOM]["_activationProbability"] * 255))), 0))
        if MIRROR in sc:
            ops.append((R_MIRROR, min(255, int(round(sc[MIRROR]["_mirrorProbability"] * 255))),
                        int(sc[MIRROR]["_inheritParentMirroring"])))
        if LANE in sc:
            s = sc[LANE]
            ops.append((R_LANE, (1 if s["_left"] else 0) | (2 if s["_middle"] else 0) | (4 if s["_right"] else 0), 0))
        lf = leaf(g["m_Name"], sc)
        chain = ops + ([lf] if lf else []) or [(R_GROUP, 0, 0)]
        for i, (op, a, b) in enumerate(chain):
            pos = (q(p["x"]), q(p["y"]), q(p["z"])) if i == 0 else (0, 0, 0)
            nodes.append([op, a, b, *pos, 0])
        kids = 0
        for ch in t["m_Children"]:
            kids += emit(ch["m_PathID"], z0 + p["z"])
        if lf and lf[0] == R_PLATFORM:
            plat.append(z0 + p["z"])
        if not kids and not lf:
            del nodes[at:]
            return False
        for i in range(at, at + len(chain)):
            nodes[i][6] = len(nodes)
        return True

    # the chunks: their trees, lengths and what they ask of the city beside them
    roots = {}
    for pid, (k, t) in chunks.items():
        if k == "MonoBehaviour" and "_info" in t:
            g = go(t["m_GameObject"]["m_PathID"])
            roots[pid] = roots[t["m_GameObject"]["m_PathID"]] = (g["m_Name"], g, t["_info"])

    def city(info):
        """what each stretch of a chunk asks for beside the tracks (2 bits a stretch)"""
        segs = int(info["ExitAnchorOffset"]["z"]) // 16
        kinds = 0
        for s in range(segs):
            want = K_NONE
            for slot in info["BoundarySlots"]:
                if slot["Side"] != 0 or not (s * 16 <= slot["Offset"]["z"] < s * 16 + 16):
                    continue
                b = bounds.get(slot["Constraint"]["m_PathID"], "")
                if "station" in b:
                    want = K_STATION
                elif "pillars" in b and want != K_STATION:
                    want = K_PILLARS
                elif ("gate" in b or "tube" in b) and want == K_NONE:
                    want = K_TUBE
            kinds |= want << (2 * s)
        return segs, kinds

    chunk_list, chunk_index = [], {}

    def chunk(pid):
        name, g, info = roots[pid]
        if name not in chunk_index:
            first = len(nodes)
            plat.clear()
            tr = transform(g)
            for ch in tr["m_Children"]:
                emit(ch["m_PathID"])
            segs, kinds = city(info)
            # (a station: its platforms' stretches; the boundaries say a little more or less)
            if plat:
                kinds &= ~sum(3 << (2 * s) for s in range(segs) if (kinds >> (2 * s)) & 3 == K_STATION)
                for z in plat:
                    kinds |= K_STATION << (2 * int(z // 180))
            chunk_index[name] = len(chunk_list)
            chunk_list.append((name, first, len(nodes), segs, kinds))
        return chunk_index[name]

    sec_by = {pid: t for pid, (k, t) in sections.items() if k == "MonoBehaviour" and "m_Script" in t}
    slots, alts, sec_list, sec_index = [], [], [], {}

    def section(pid):
        t = sec_by[pid]
        if t["m_Name"] not in sec_index:
            parts = [sec_by[s["m_PathID"]] for s in t["Sections"]] if t["m_Script"]["m_PathID"] == SEQUENCE else [t]
            first = len(slots)
            for part in parts:
                a0 = len(alts)
                for c in part["Chunks"]:
                    alts.append(chunk(c["m_PathID"]))
                slots.append((a0, len(alts) - a0))
            tube = any("tube" in bounds.get(c["Left"]["m_PathID"], "") for c in t.get("_constraints", []))
            sec_index[t["m_Name"]] = len(sec_list)
            sec_list.append((t["m_Name"], first, len(slots) - first, int(tube)))
        return sec_index[t["m_Name"]]

    sched = next(t for k, t in route.values() if k == "MonoBehaviour" and "_entries" in t)
    entries = [(section(e["Section"]["m_PathID"]), e["Weight"], int(e["MinimumZ"]), int(e["MaximumZ"]))
               for e in sched["_entries"]]
    special = [section(sched[k]["m_PathID"]) for k in ("_introSection", "_headstartLandingSection",
                                                       "_jetpackLandingSection", "_fallbackSection")]

    c = ["/* Made by tools/route.py from Subway Surfers' own Android package: the game's route, its chunks of track and",
         " * how they follow one another (by SYBO). */", '#include "route.h"', ""]

    def table(ctype, name, rows, per):
        c.append(f"const {ctype} {name}[{len(rows)}] = {{")
        for i in range(0, len(rows), per):
            c.append("  " + " ".join(rows[i:i + per]))
        c.append("};")

    table("RNode", "route_nodes", ["{%d,%d,%d,%d,%d,%d,%d}," % tuple(n) for n in nodes], 6)
    c.append("/* " + ", ".join(n for n, *_ in chunk_list) + " */")
    table("RChunk", "route_chunks", ["{%d,%d,%d,%du}," % (f, e, s, k) for _, f, e, s, k in chunk_list], 6)
    table("RSlot", "route_slots", ["{%d,%d}," % s for s in slots], 12)
    table("uint8_t", "route_alts", ["%d," % a for a in alts], 24)
    c.append("/* " + ", ".join(n for n, *_ in sec_list) + " */")
    table("RSection", "route_sections", ["{%d,%d,%d}," % (f, n, t) for _, f, n, t in sec_list], 8)
    table("REntry", "route_entries", ["{%d,%d,%d,%d}," % e for e in entries], 6)
    c.append(f"const uint8_t route_special[4] = {{{', '.join(map(str, special))}}};")
    c.append(f"const float route_repeat = {float(sched['_minimumRepeatDistance'])!r}f;")
    c.append(f"const int route_nentries = {len(entries)};")
    (ROOT / "src" / "route.c").write_text("\n".join(c) + "\n")
    print(f"{len(nodes)} nodes, {len(chunk_list)} chunks, {len(sec_list)} sections, {len(entries)} entries")


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else os.path.expanduser("~/Documents/Assets/gamesrc/subway/apk"))
