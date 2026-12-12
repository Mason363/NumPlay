#!/usr/bin/env python3
"""NumPlay Studio's Game Boy games for the TI calculators (customize/roms.js).

- tests/roms/check.js: TI-Boy CE's AppVars made as its tiboyce-romgen makes them, to the byte, and read back whole;
  what isn't a Game Boy game refused; the TI-Nspire's names;
- customize/tiboyce/ is TI-Boy CE's release, unmodified;
- with --games DIR (.gb and .gbc files): each made into AppVars and played in TI-Boy CE in tools/ce_emu.py (its
  list, then the first game, which must draw); with --nspire retrogo.tns too, the first one's file played in
  Retro-Go in tools/nspire_emu.py (slow: minutes).

Usage: test_roms.py [--games DIR] [--nspire retrogo.tns] [--out DIR]
"""
import argparse
import hashlib
import json
import os
import subprocess
import sys
import tempfile

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
TIBOY = os.path.join(ROOT, "customize", "tiboyce")
# TI-Boy CE v0.3.1a's files (github.com/calc84maniac/tiboyce/releases): sha256
RELEASE = {"TIBOYCE.8xp": "4e69b191874f9a82f26e2252bb095d8382844a40a5e5cdd17fb28531fb7dc7ed",
           "TIBoyDat.8xv": "36075a2a9decc5bc2192aa02b40c81f4f82819897300169b5a31a8bb71e3441b",
           "TIBoySkn.8xv": "67838bbdc335ff211be61226b89a3c35833e884fdc1aeeba93e53fcc5dd59003",
           "LICENSE.html": "80bd31eb7122f350b5f6bdd665fda0bf974e81a9c22ded6679e973d9feb3cf95"}
MAKE = """const R = require(process.argv[1]), fs = require('fs'), [t, out, ...games] = process.argv.slice(2);
const list = games.map((f) => R.game(f.split('/').pop(), fs.readFileSync(f)));
for (const x of R.files(t, list)) for (const f of x.files) {
  fs.mkdirSync(require('path').dirname(out + '/' + f.name), { recursive: true });
  fs.writeFileSync(out + '/' + f.name, f.bytes);
}"""


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--games", help="a folder of .gb and .gbc files, played in the emulators")
    ap.add_argument("--nspire", help="Retro-Go's TI-Nspire build (retrogo.tns), for the TI-Nspire's")
    ap.add_argument("--out", help="where the screens go (default: a folder of its own, removed)")
    a = ap.parse_args()
    failed = subprocess.run(["node", os.path.join(ROOT, "tests", "roms", "check.js")]).returncode != 0
    for name, sha in RELEASE.items():
        p = os.path.join(TIBOY, name)
        if not os.path.exists(p) or hashlib.sha256(open(p, "rb").read()).hexdigest() != sha:
            print(f"FAIL customize/tiboyce/{name} isn't TI-Boy CE v0.3.1a's")
            failed = True
    print("customize/tiboyce: TI-Boy CE v0.3.1a's files, unmodified", flush=True)
    if a.games:
        games = sorted(os.path.join(a.games, f) for f in os.listdir(a.games) if f.lower().endswith((".gb", ".gbc")))
        with tempfile.TemporaryDirectory() as tmp:
            out = a.out or tmp
            os.makedirs(out, exist_ok=True)
            failed |= not ce(games, tmp, out)
            if a.nspire:
                failed |= not nspire(games[:1], a.nspire, tmp, out)
    if failed:
        sys.exit(1)


def make(t, games, d):
    os.makedirs(d, exist_ok=True)
    subprocess.run(["node", "-e", MAKE, os.path.join(ROOT, "customize", "roms.js"), t, d] + games, check=True)


def differs(a, b):
    return open(a, "rb").read() != open(b, "rb").read()


def ce(games, tmp, out):
    """TI-Boy CE in ce_emu: its list after 2.5 s, then the first game started; at 7 s the screen isn't the list"""
    d = os.path.join(tmp, "ce")
    make("ti84ce", games, d)
    vars_ = sorted(os.path.join(d, f) for f in os.listdir(d))
    files = [os.path.join(TIBOY, f) for f in ("TIBOYCE.8xp", "TIBoyDat.8xv", "TIBoySkn.8xv")] + vars_
    r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "ce_emu.py")] + files +
                       ["--libs", "none", "--ms", "7500", "--keys", "3000:2nd", "--shots", "2500:ce-list.png,7400:ce-game.png",
                        "--out", out, "--json"], capture_output=True, text=True)
    try:
        rep = json.loads(r.stdout[r.stdout.index("{"):])
    except ValueError:
        print(f"FAIL TI-Boy CE in ce_emu: no report\n{r.stdout}{r.stderr}")
        return False
    ok = rep.get("status") == "ok" and differs(os.path.join(out, "ce-list.png"), os.path.join(out, "ce-game.png"))
    print(("" if ok else "FAIL ") + f"TI-Boy CE in ce_emu, {len(games)} games in {len(vars_)} AppVars: " +
          (f"listed, the first one plays ({out}/ce-game.png)" if ok else f"{rep.get('status')} {rep.get('detail', '')}"), flush=True)
    return ok


def nspire(games, tns, tmp, out):
    """Retro-Go in nspire_emu: past its list and its keys' screen, the game drawn"""
    d = os.path.join(tmp, "nspire", "documents")
    make("nspire", games, d)
    r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "nspire_emu.py"), tns, "--saves", os.path.dirname(d),
                        "--keys", "3000:ok,5000:ok,7000:ok,9000:ok", "--shots", "8500:nspire-keys.png,16000:nspire-game.png",
                        "--ms", "16500", "--no-align", "--out", out], capture_output=True, text=True)
    ok = os.path.exists(os.path.join(out, "nspire-game.png")) and differs(os.path.join(out, "nspire-keys.png"), os.path.join(out, "nspire-game.png")) \
        and "FINDING" not in r.stdout
    print(("" if ok else "FAIL ") + f"Retro-Go on the TI-Nspire in nspire_emu: " + (f"the game plays ({out}/nspire-game.png)" if ok else r.stdout[-400:]), flush=True)
    return ok


if __name__ == "__main__":
    main()
