#!/usr/bin/env python3
"""Deltarune played on a computer (build/play, with the sanitizers):

    python3 tests/check.py build/play

- the battle's rules against the original's (spec: FIGHT's points and damage, TP, ACTs, sparing)
- a scripted run from Kris's room into the Dark World, and one from the landing to the castle, Lancer's
  fight and Ralsei; the Field's, the Great Board's and the Forest's cutscenes and battles
- random keys in many places, a few hundred thousand frames: nothing may crash"""
import os
import re
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "common"))
import np_saves  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
PLAY = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "..", "build", "play")
fails = 0


def ids():
    out = {}
    with open(os.path.join(HERE, "..", "src", "data.h")) as f:
        for ln in f:
            m = re.match(r"\s+(room_\w+) = (\d+),", ln)
            if m:
                out[m.group(1)] = int(m.group(2))
    return out


R = ids()


def play(*args, saves=os.path.join(HERE, "..", "build")):
    r = subprocess.run([PLAY, "--saves", saves] + [str(a) for a in args],
                       capture_output=True, text=True)
    if r.returncode:
        print(r.stdout[-2000:], r.stderr[-4000:])
    st = {}
    for ln in r.stdout.splitlines():
        if ln.startswith("STATE") or ln.startswith("BATTLE"):
            w = ln.split()[1:]
            for k in range(0, len(w) - 1, 2):
                st[w[k]] = w[k + 1]
    return r.returncode, st


def check(name, ok):
    global fails
    print(("ok    " if ok else "FAIL  ") + name)
    fails += not ok


# ---------------------------------------------------------------- the rules
# Rudinn: 120 HP, DF 0; Kris AT 10 with the Wood Blade. A perfect FIGHT (its bolt hit on the frame it reaches
# the line) scores 150 points: damage round(AT * 150 / 20 - DF * 3) = 75, TP + 150 / 10
rc, s = play("--battle", 4, "--party", "1,0,0", "--frames", 140, "--keys", "40:z,46:z", "--perfect")
check("FIGHT, a perfect hit: 75 damage, 15 TP", rc == 0 and s.get("enemies", "").startswith("45,") and s.get("tp") == "15")
# DEFEND: 40 TP (16%)
rc, s = play("--battle", 4, "--party", "1,0,0", "--frames", 60, "--keys", "40:right,44:right,48:right,52:right,56:z")
check("DEFEND: 40 TP", rc == 0 and s.get("tp") == "40")
# Rudinn's Convince: mercy 100; then SPARE wins, and the D$ come (30, and the TP's tenth)
rc, s = play("--battle", 4, "--party", "1,0,0", "--frames", 900, "--menukeys", "right,z,z,right,z,right,right,z,z",
             "--mash")
check("ACT Convince, then SPARE: the battle is won", rc == 0 and s.get("alive") == "0" and int(s.get("gold", 0)) >= 30)
# Lancer's first fight: Kris and Susie FIGHT until he's beaten, back to the overworld
rc, s = play("--battle", 2, "--party", "1,2,0", "--frames", 9000, "--mash")
check("Lancer's first fight, won", rc == 0 and s.get("alive") == "0" and s.get("mode") == "1")

# ---------------------------------------------------------------- scripted runs
# the school: Toriel takes Kris to class; he asks Noelle (Yes. Ask.), Susie comes; the chalk, the north hall,
# the closet
cls, lob, clo = R["room_alphysclass"], R["room_schoollobby"], R["room_insidecloset"]
rc, s = play("--room", R["room_krisroom"], "--at", "246,97", "--frames", 16000, "--mash", "--choose", 1, "--path",
             "150,216;420,82r;590,130r;101,106@%d;242,40p3;71,202@%d;430,200@%d;440,70@%d;300,90@%d;470,90@%d;650,90@%d"
             % (cls, lob, lob, lob, clo, clo, clo))
check("Kris's room to the Dark World, awake there", rc == 0 and s.get("plot") == "11" and s.get("room") == str(R["room_dark1"]))
path = ";".join([
    "600,220@%d" % R["room_dark1"], "600,220@%d" % R["room_dark1a"], "3600,290@%d" % R["room_dark2"],
    "1480,880@%d" % R["room_dark3"], "1280,300@%d" % R["room_dark_wobbles"], "1310,300@%d" % R["room_dark_eyepuzzle"],
    "1200,620@%d" % R["room_dark7"], "1270,620w30", "2000,660@%d" % R["room_dark7"], "5360,800@%d" % R["room_dark_chase1"],
    "600,260@%d" % R["room_castle_outskirts"], "300,150@%d" % R["room_castle_town"]])
rc, s = play("--room", R["room_dark1"], "--at", "280,200", "--plot", 10, "--flag", "201=1", "--frames", 16000, "--mash",
             "--path", path)
check("the landing to the castle, Lancer's fight and Ralsei", rc == 0 and s.get("plot") == "30" and s.get("party") == "1,3,0")

# Castle Town, Ralsei with Kris: the tutorial's room, then the Great Door; it opens, and the Field
rc, s = play("--room", R["room_castle_town"], "--at", "300,600", "--plot", 30, "--party", "1,3,0", "--frames", 6000,
             "--mash", "--choose", 1, "--path", "600,940@%d;1380,320@%d;440,300@%d;440,150@%d" % (
                 R["room_castle_town"], R["room_castle_tutorial"], R["room_castle_darkdoor"], R["room_castle_darkdoor"]))
check("the Great Door, to the Field", rc == 0 and s.get("plot") == "33" and s.get("room") == str(R["room_field_start"]))

# the tutorial: Ralsei offers it (Yes), then a lesson a turn: FIGHT, DEFEND, his PACIFY, the Hug, SPARE; the Manual
rc, s = play("--room", R["room_castle_tutorial"], "--at", "90,310", "--plot", 30, "--party", "1,3,0", "--frames", 7000,
             "--keys", "1-170:right,1200-1700:left", "--mash",
             "--menukeys", "z,z,left,z,right,z,z,z,right,right,z,z,right,z,right,right,z,z")
check("the tutorial, FIGHT to SPARE, and the Manual", rc == 0 and s.get("plot") == "31" and s.get("alive") == "0"
      and s.get("mercy", "").startswith("100"))

# the Field: Lancer's Hathys (he looks in on the battle), Susie back, Lancer grabbed and his Jigsawries
rc, s = play("--room", R["room_field_maze"], "--at", "1250,1150", "--plot", 35, "--party", "1,3,0", "--frames", 4000,
             "--keys", "1-20:right", "--mash")
check("the Hathy fight, won", rc == 0 and s.get("plot") == "36" and s.get("alive") == "0" and s.get("mode") == "1")
rc, s = play("--room", R["room_field_getsusie"], "--at", "120,240", "--plot", 36, "--party", "1,3,0", "--frames", 2500,
             "--keys", "1-80:right", "--mash")
check("Susie joins again", rc == 0 and s.get("plot") == "37" and s.get("party") == "1,3,2")
rc, s = play("--room", R["room_field3"], "--at", "10,220", "--plot", 42, "--party", "1,3,2", "--frames", 9000,
             "--keys", "1-200:right", "--mash")
check("Lancer grabbed, the Jigsawries beaten", rc == 0 and s.get("plot") == "45" and s.get("alive") == "0")
# the Great Board: Lancer's team name (the first choice), C. Round crowned K. Round
rc, s = play("--room", R["room_field_checkers3"], "--at", "start", "--plot", 50, "--party", "1,3,2", "--frames", 4000,
             "--mash", "--choose", "1")
check("the team's name", rc == 0 and s.get("plot") == "55")
rc, s = play("--battle", 7, "--party", "1,3,2", "--frames", 3000, "--mash", "--menukeys", "right,z,z,right,z")
check("C. Round: Susie's strike", rc == 0 and s.get("alive") == "0")
# the Forest: Susie in Lancer's gang, the suits with them, a shortcut door, and no way on past the suits room yet
rc, s = play("--room", R["room_forest_area1"], "--at", "300,160", "--plot", 60, "--party", "1,3,0", "--frames", 3000,
             "--keys", "1-30:right", "--mash")
check("Susie with Lancer's gang", rc == 0 and s.get("plot") == "70")
rc, s = play("--room", R["room_forest_puzzle1"], "--at", "start", "--plot", 70, "--party", "1,3,0", "--frames", 2500,
             "--keys", "1-30:right", "--mash")
check("the suits with Susie and Lancer", rc == 0 and s.get("plot") == "71")
rc, s = play("--room", R["room_forest_savepoint1"], "--at", "296,130", "--plot", 61, "--party", "1,3,0", "--frames", 900,
             "--keys", "1-6:up,10:z", "--mash", "--choose", "0")
check("a shortcut door to the Field", rc == 0 and s.get("room") == str(R["room_field3"]))
rc, s = play("--room", R["room_forest_puzzle1"], "--at", "560,220", "--plot", 72, "--party", "1,3,0", "--frames", 200,
             "--keys", "1-120:right")
check("the chapter ends at the suits room for now", rc == 0 and s.get("room") == str(R["room_forest_puzzle1"]))

# ---------------------------------------------------------------- the walls
# where Kris can stand (--walkmap's mask), filled from where he comes in, the doors stopping it: the room's
# black (the void) out of reach, and what a puzzle or someone in the way closes
def reach(room, plot, x, y, *more):
    out = os.path.join(HERE, "..", "build", "walk.ppm")
    play("--room", R[room], "--at", "0,0", "--plot", plot, "--walkmap", out, *more)
    with open(out, "rb") as f:
        head = f.read(32).split(b"\n")
    W, H = int(head[1].split()[0]), int(head[1].split()[1])
    m = open(out + ".mask", "rb").read()
    seen = bytearray(W * H)
    st = [((x + 18) // 2, (y + 64) // 2)]
    while st:
        px, py = st.pop()
        if px < 0 or py < 0 or px >= W or py >= H:
            continue
        i = py * W + px
        if seen[i] or not m[i] & 1:
            continue
        seen[i] = 1
        if not m[i] & 4:
            st += [(px + 1, py), (px - 1, py), (px, py + 1), (px, py - 1)]
    black = sum(1 for i in range(W * H) if seen[i] and m[i] & 2)
    return lambda kx, ky: seen[((ky + 64) // 2) * W + (kx + 18) // 2], black   # (Kris's top-left there)


for room, plot, x, y in [("room_dark1", 11, 280, 200), ("room_dark1a", 11, 10, 180), ("room_dark2", 11, 10, 180),
                         ("room_dark3", 12, 20, 340), ("room_dark3a", 13, 440, 0), ("room_dark_wobbles", 13, 10, 300),
                         ("room_dark7", 13, 10, 220), ("room_field_start", 33, 300, 380), ("room_field1", 33, 450, 310),
                         ("room_field_puzzle2", 37, 0, 300)]:
    at, black = reach(room, plot, x, y)
    check("walls: %s's black out of reach" % room[5:], black < 40)
at, black = reach("room_dark_eyepuzzle", 12, 40, 300)
check("walls: the eye puzzle's gap shut, its black out of reach", black == 0 and not at(1100, 300) and at(900, 300))
at, black = reach("room_castle_town", 17, 24, 940)
check("walls: Susie in Castle Town, the tutorial's way shut before the castle", at(300, 940) and not at(560, 940))

# ---------------------------------------------------------------- the saves
# Home keeps the moment, a line of deltarune_saves.py (installing apps keeps only the scripts); the next start is
# back there, and the line gone; an older version's file is read, then taken into the script
d = tempfile.mkdtemp(prefix="deltarune_check_")
script = os.path.join(d, "deltarune_saves.py")
rc, s = play("--room", R["room_field1"], "--at", "450,310", "--plot", 33, "--party", "1,2,3", "--frames", 90,
             "--keys", "20-50:right,80:home", saves=d)
kept = np_saves.lines(script).get("drresume.sav")
check("Home: a line drresume.sav, no file", rc == 0 and kept and not os.path.exists(os.path.join(d, "drresume.sav")))
rc, s2 = play("--frames", 30, saves=d)
check("back after Home", rc == 0 and s2.get("room") == str(R["room_field1"]) and s2.get("kris") == s.get("kris"))
check("the kept moment read once", "drresume.sav" not in np_saves.lines(script))
if kept:
    if os.path.exists(script):
        os.remove(script)
    open(os.path.join(d, "drresume.sav"), "wb").write(kept)
    rc, s3 = play("--frames", 30, saves=d)
    check("an older version's file: read", rc == 0 and s3.get("room") == str(R["room_field1"]) and s3.get("kris") == s.get("kris"))
    check("and gone", not os.path.exists(os.path.join(d, "drresume.sav")) and "drresume.sav" not in np_saves.lines(script))
shutil.rmtree(d, ignore_errors=True)

# ---------------------------------------------------------------- random keys
starts = [("room_krisroom", "246,97", 0), ("room_schoollobby", "110,200", 3), ("room_dark1", "280,200", 10),
          ("room_dark_eyepuzzle", "200,300", 12), ("room_castle_town", "300,600", 30), ("room_field1", "450,310", 33),
          ("room_field_maze", "start", 35), ("room_field_puzzle2", "start", 37), ("room_field_boxpuzzle", "start", 45),
          ("room_field_checkers4", "start", 50), ("room_field_checkers5", "start", 55), ("room_forest_area1", "start", 60),
          ("room_forest_puzzle1", "start", 71)]
bad = 0
for i in range(78):
    room, at, plot = starts[i % len(starts)]
    party = "1,0,0" if plot < 33 else "1,3,2" if 37 <= plot < 60 else "1,3,0" if plot >= 60 else "1,2,3"
    rc, s = play("--room", R[room], "--at", at, "--plot", plot, "--party", party,
                 "--frames", 4000, "--fuzz", i + 1)
    bad += rc != 0
for i in range(28):
    rc, s = play("--battle", [2, 3, 4, 5, 6, 9, 7, 12, 13, 14, 16, 17, 22, 24][i % 14], "--party", "1,3,2", "--frames", 4000,
                 "--fuzz", 100 + i)
    bad += rc != 0
check("random keys: 106 sessions, nothing crashed", bad == 0)

print("%d failed" % fails if fails else "all passed")
sys.exit(1 if fails else 0)
