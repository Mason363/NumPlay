#!/usr/bin/env python3
"""Checks of Apotris on a computer (make test): the host build, with AddressSanitizer and UBSan. Every mode played by
Apotris's own bot, the menus and every settings page, a record and its name kept, damaged saves, Home, random keys.

    python3 tests/check.py build/play [--quick]"""
import os
import re
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "common"))
import np_saves  # noqa: E402

PLAY = sys.argv[1] if len(sys.argv) > 1 else "build/play"
QUICK = "--quick" in sys.argv
ENV = dict(os.environ, ASAN_OPTIONS="detect_leaks=0", UBSAN_OPTIONS="halt_on_error=1:print_stacktrace=1")
SC_TITLE, SC_MENU, SC_GAME, SC_END, SC_NAME = 0, 1, 4, 6, 7
failures = []


def run(args, saves, what):
    p = subprocess.run([PLAY, "--saves", saves, "--out", os.path.join(saves, "shots")] + args, capture_output=True,
                       text=True, env=ENV, timeout=900)
    if p.returncode or "runtime error" in p.stderr or "AddressSanitizer" in p.stderr:
        failures.append(f"{what}: crashed or a sanitizer error\n{p.stderr[-2500:]}")
        return None
    m = re.search(r"END scene (\d+) mode (-?\d+) score (\d+) lines (\d+) lost (\d) won (\d) timer (\d+)", p.stdout)
    if not m:
        failures.append(f"{what}: no end state\n{p.stdout[-500:]}")
        return None
    return dict(zip(["scene", "mode", "score", "lines", "lost", "won", "timer"], map(int, m.groups())))


def check(cond, what):
    if not cond:
        failures.append(what)
    return cond


def fresh():
    d = tempfile.mkdtemp(prefix="apotris_check_")
    os.mkdir(os.path.join(d, "shots"))
    return d


def saved(d):
    """apotris.sav: a line of apotris_saves.py, no file"""
    if os.path.exists(os.path.join(d, "apotris.sav")):
        return None
    return np_saves.lines(os.path.join(d, "apotris_saves.py")).get("apotris.sav")


# Apotris's modes (its numbers), with a goal; what the bot must reach in the frames given
MODES = [
    ("Marathon", "1,0,150", 4000, lambda s: s["lines"] >= 30),
    ("Marathon Zone", "1,1,150", 4000, lambda s: s["lines"] >= 30),
    ("Marathon Tower", "1,2,150", 4000, None),
    ("Marathon Cascade", "1,3,150", 4000, lambda s: s["lines"] >= 30),
    ("Sprint 20", "2,0,20", 4000, lambda s: s["won"] and s["lines"] >= 20),
    ("Sprint Attack 20", "2,1,20", 6000, lambda s: s["won"]),
    ("Dig 10", "3,0,10", 4000, None),
    ("Dig Efficiency", "3,1,10", 4000, None),
    ("CPU Battle", "4,0,250", 6000, lambda s: s["won"] or s["lost"]),
    ("Ultra 1 minute", "5,0,3600", 4200, lambda s: s["won"] and s["timer"] >= 3600),
    ("Blitz", "6,0,7200", 4000, None),
    ("Combo", "7,0,0", 4000, None),
    ("Survival", "8,0,1", 4000, None),
    ("Classic", "9,0,0", 4000, None),
    ("Classic B", "9,1,0", 4000, None),
    ("Master", "10,0,0", 4000, lambda s: s["lines"] >= 20),
    ("Master Classic", "10,1,0", 4000, None),
    ("Training", "11,0,0", 4000, lambda s: s["lines"] >= 30),
    ("Zen", "12,0,0", 4000, lambda s: s["lines"] >= 30),
    ("Zen Tower", "12,2,0", 4000, None),
    ("Death", "13,0,0", 4000, None),
    ("Death Classic", "13,1,0", 4000, None),
]


def mode(m):
    name, args, frames, want = m
    d = fresh()
    s = run(["--mode", args, "--bot", "--frames", str(frames), "--draw"], d, name)
    shutil.rmtree(d, ignore_errors=True)
    if s:
        check(s["mode"] == int(args.split(",")[0]), f"{name}: mode {s['mode']}")
        if want:
            check(want(s), f"{name}: {s}")


def keys(seq, start=20, gap=10):
    """ "ok down ... wait:N": each key held 2 frames, `gap` apart"""
    f, out = start, []
    for k in seq.split():
        if k.startswith("wait:"):
            f += int(k[5:])
            continue
        out.append(f"{f}-{f + 1}:{k}")
        f += gap
    return ",".join(out), f + 2


def main():
    with ThreadPoolExecutor(max_workers=os.cpu_count() or 4) as ex:
        list(ex.map(mode, MODES[:6] if QUICK else MODES))

    # the menus, each walk from the title: every mode's page and board; every settings page with each row turned both
    # ways and pressed; stats, how to play, credits; a game paused, restarted, then quit with OK held
    walks = []
    for m in range(13):
        walks.append((f"mode page {m}", "ok ok" + " down" * m + " ok" + " left right right down" * 3 + " down down",
                      None))
    for page in range(3):
        rows = " right right left ok down" * 16
        if page == 0:  # Graphics: its first row opens Background, its last resets
            rows = " down" + " right right left down" * 13 + " ok up up up up up up up up up up up up up up ok" + \
                " right left right down right left down right left down down down down down ok back up ok"
        walks.append((f"settings page {page}", "ok down ok" + " down" * page + " ok" + rows + " back back", SC_MENU))
    walks.append(("stats", "ok down down ok" + " down" * 18 + " back", SC_MENU))
    walks.append(("how to play, credits", "ok down down down ok ok down ok back", SC_MENU))
    walks.append(("a game", "ok ok ok down down down ok wait:20 ok wait:200 back down ok wait:200 back down down", None))

    def walk(w):
        what, seq, want = w
        d = fresh()
        k, frames = keys(seq)
        if what == "a game":
            k += f",{frames}-{frames + 70}:ok"
            frames += 70
            want = SC_MENU
        s = run(["--keys", k, "--frames", str(frames + 60), "--draw"], d, what)
        if s and want is not None:
            check(s["scene"] == want, f"{what}: ends in scene {s['scene']}, not {want}")
        if what == "a game":
            b = saved(d)
            check(b is not None and b[:4] == b"APO1", "a game: no apotris.sav, a line of apotris_saves.py")
        shutil.rmtree(d, ignore_errors=True)

    with ThreadPoolExecutor(max_workers=os.cpu_count() or 4) as ex:
        list(ex.map(walk, walks))

    # a record: Sprint 20 won by the bot, the name BA typed, then a new start still has it
    d = fresh()
    k, frames = keys("down down ok down ok ok ok ok ok ok ok ok", start=2600)
    s = run(["--mode", "2,0,20", "--bot", "--keys", k, "--frames", str(frames + 20)], d, "a record")
    if s and check(s["won"] and s["scene"] == SC_END, f"a record: no results screen after the name ({s})"):
        b = saved(d) or b""
        check(b"BA      \0" in b, "a record: the name BA is not in apotris.sav")
        s2 = run(["--frames", "30"], d, "a record, opened again")
        check(s2 is not None and (saved(d) or b"").find(b"BA      \0") >= 0, "a record: lost on opening again")
    shutil.rmtree(d, ignore_errors=True)

    # Home in a game: the game leaves and apotris.sav is written
    d = fresh()
    s = run(["--mode", "1,0,150", "--keys", "300:home", "--frames", "400"], d, "Home")
    check(saved(d) is not None, "Home: apotris.sav not written")
    shutil.rmtree(d, ignore_errors=True)

    # damaged saves: a file of junk, a line cut short, a file of the right size with wrong numbers; each starts anew
    good = None
    d = fresh()
    run(["--mode", "2,0,20", "--keys", "100:home", "--frames", "200"], d, "a save to damage")
    good = saved(d)
    shutil.rmtree(d, ignore_errors=True)
    if check(good is not None, "no save to damage"):
        bads = {"junk": os.urandom(997), "short": good[:100], "settings": good[:12] + b"\x7f" * 40 + good[52:]}
        for what, data in bads.items():
            d = fresh()
            open(os.path.join(d, "apotris.sav"), "wb").write(data)
            s = run(["--frames", "200", "--keys", "50:ok,80:ok,110:ok,150:back"], d, f"a damaged save ({what})")
            check(s is not None, f"a damaged save ({what})")
            shutil.rmtree(d, ignore_errors=True)

    # leaderboards, stats and mode options of random bytes (the settings kept): every board and the stats drawn
    if good is not None:
        import random
        for seed in range(6):
            rnd = random.Random(seed)
            junk = bytes(rnd.randrange(256) for _ in range(3676 - 48))
            d = fresh()
            open(os.path.join(d, "apotris.sav"), "wb").write(good[:48] + junk + good[3676:])
            seq = "ok ok" + "".join(" ok right right right right back down" for _ in range(13)) + " back down ok"
            seq += " down" * 18 + " back"
            k, frames = keys(seq)
            run(["--keys", k, "--frames", str(frames + 30), "--draw"], d, f"leaderboards of random bytes ({seed})")
            shutil.rmtree(d, ignore_errors=True)

    # random keys everywhere (Home left out): no crash, whatever happens
    n = 6 if QUICK else 40

    def fuzz(seed):
        d = fresh()
        run(["--fuzz", str(seed), "--frames", "30000" if seed % 4 else "8000"] + ([] if seed % 4 else ["--draw"]), d,
            f"random keys, seed {seed}")
        shutil.rmtree(d, ignore_errors=True)

    with ThreadPoolExecutor(max_workers=os.cpu_count() or 4) as ex:
        list(ex.map(fuzz, range(1, n + 1)))

    if failures:
        print("\n".join("FAIL " + f for f in failures))
        sys.exit(1)
    print("apotris: all checks passed")


if __name__ == "__main__":
    main()
