#!/usr/bin/env python3
"""Moto X3M's checks on a computer (make test): every level loads and runs (the sanitizers on), a level is
finished and its stars and time are kept, a saved game comes back (a line of motox3m_saves.py; an older
version's file taken in), and random keys never crash it.

    python3 tests/check.py build/play"""
import os
import re
import shutil
import subprocess
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "common"))
import np_saves  # noqa: E402

PLAY = sys.argv[1] if len(sys.argv) > 1 else "build/play"
TMP = "build/check"
failed = []


def run(args, saves):
    os.makedirs(saves, exist_ok=True)
    p = subprocess.run([PLAY, "--saves", saves] + args, capture_output=True, text=True, timeout=600)
    out = p.stdout + p.stderr
    if p.returncode != 0 or "runtime error" in out or "Sanitizer" in out:
        failed.append(" ".join(args) + "\n" + out[-2000:])
        return None
    m = re.search(r"END state (\d+) level (\d+) timer ([-\d.]+) dead (\d) finished (\d) x ([-\d.]+) y ([-\d.]+) "
                  r"arena (\d+) overflow (\d)", out)
    return m


def check(cond, what):
    if not cond:
        failed.append(what)


shutil.rmtree(TMP, ignore_errors=True)
# every level: built, played 15 s with the gas held, nothing out of room, nothing through the floor
for n in range(1, 51):
    m = run(["--level", str(n), "--gas", "--frames", "450"], "%s/l%d" % (TMP, n))
    if m:
        check(int(m.group(9)) == 0, "level %d: contacts ran out" % n)
        check(float(m.group(7)) < 5000, "level %d: fell through the world (y %s)" % (n, m.group(7)))
        check(int(m.group(1)) in (3, 5), "level %d: did not start" % n)
# the end of level 2: the TNT under the boat goes off and throws the rider up to the finish (driven from a little
# before the wooden tanks; the blast is chaotic, so one of four runs must finish)
ends = [run(["--level", "2", "--at", "%d,450" % x, "--auto", "--frames", "1200"], "%s/end%d" % (TMP, x))
        for x in (17600, 17720, 17760, 17800)]
check(any(m and m.group(5) == "1" for m in ends), "level 2: the TNT under the boat does not throw the rider to the finish")
# a finished level: stars and best time kept, the next level open (level 3, by the test driver)
m = run(["--level", "3", "--auto", "--frames", "1500"], TMP + "/fin")
check(m is not None and m.group(5) == "1", "level 3 not finished by the test driver")
script = os.path.join(TMP, "fin", "motox3m_saves.py")
d = np_saves.lines(script).get("motox3m.sav") if os.path.exists(script) else None
check(d and not os.path.exists(os.path.join(TMP, "fin", "motox3m.sav")), "no save in motox3m_saves.py after a finish")
if d:
    check(d[:4] == b"MX3S", "the save's magic")
    stars = d[8:58]
    check(stars[0] == 0 and 1 <= stars[2] <= 3 and stars[3] == 0 and stars[4] == 0xFF,
          "stars kept: level 1 open, 3 starred, 4 opened, 5 locked (%s)" % list(stars[:6]))
# an older version's file: taken into motox3m_saves.py
if d:
    shutil.rmtree(TMP + "/copy", ignore_errors=True)
    os.makedirs(TMP + "/copy")
    open(TMP + "/copy/motox3m.sav", "wb").write(d)
    run(["--frames", "20", "--keys", "10:home"], TMP + "/copy")
    check(np_saves.lines(TMP + "/copy/motox3m_saves.py").get("motox3m.sav") == d
          and not os.path.exists(TMP + "/copy/motox3m.sav"), "an older version's file not taken in")
# a broken save resets cleanly
os.makedirs(TMP + "/bad", exist_ok=True)
open(TMP + "/bad/motox3m.sav", "wb").write(b"MX3S\x01\x00\xff\xff" + bytes(range(256)) * 2)
m = run(["--frames", "120", "--keys", "10:ok,30:ok,40-110:up"], TMP + "/bad")
check(m is not None and m.group(1) == "3", "a broken save stops the game")
# random keys through menus and runs
for seed in range(1, 41):
    run(["--fuzz", str(seed), "--frames", "6000"], "%s/fuzz%d" % (TMP, seed))

if failed:
    print("FAILED:\n" + "\n".join(failed))
    sys.exit(1)
print("all checks passed")
