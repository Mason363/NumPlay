#!/usr/bin/env python3
"""NumPlay on the other calculators: its games in one file.

  python3 tools/bundle.py nspire [game...] [-o build/ports/NumPlay.tns]
  python3 tools/bundle.py casio-cg [game...] [-o build/ports/NumPlay.g3a]
  python3 tools/bundle.py ti84ce [game...] [-o build/ports/NumPlay.b84]

The TI-Nspire and the Casio fx-CG50 get the NumWorks's home screen. The TI-84 Plus CE gets a bundle (.b84, and .b83
for the TI-83 Premium CE: what TI Connect CE sends in one go; a group is 64 KB at most) of its games' programs and
NUMPLAY, a menu that starts them (launcher/ce): a CE program can't hold more than one game.

Without games named, the target's list below. Each game is built as on its own (`make port`), then its objects
become a module: linked together (`ld -r`), its main renamed np_<game>_main, its data and bss gathered between
np_<game>_data... symbols, its calls to malloc and free sent to platform/common/np_bundle.c (which frees what's
left), and every symbol but those made its own. The platform layer, the C library and the font are in the file once.
The home screen is the NumWorks's (launcher/src/home.c), with each game's screenshots.

On the Casio every game's RAM is one place (an overlay, beside the home screen's), its data's image in the add-in."""
import argparse
import concurrent.futures as cf
import json
import os
import re
import shlex
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HOME = os.path.expanduser("~")
NDLESS = os.environ.get("NDLESS_SDK", os.path.join(HOME, "Documents/Assets/toolchains/ndless-src/ndless-sdk"))
FXCG = os.environ.get("FXCG", os.path.join(HOME, "Documents/Assets/toolchains/casio"))

# the games each NumPlay holds: NumPlay.nwa's (games.json "default") that are on the target, and big ones that fit with
# room to spare (the Casio's add-in is 2 MB at most; the Nspire loads its whole file into RAM: about 8 MB of its 64);
# in games.json's order
GAMES = {
    "nspire": "numdash crossyroad numblocks numdrive balatro buckshot blockblast suika portal dinorun doodlejump chess "
              "flappybird flappydunk towerblock coreball pacman snake connectfour solitaire g2048 minesweeper breakout "
              "twoplayer invaders sudoku uttt sokoban meowdoku celeste hollowknight stickmanhook tombofthemask uno "
              "mahjong numpico",
    "casio-cg": "numdash crossyroad numdrive balatro buckshot blockblast suika portal dinorun chess flappybird towerblock "
                "coreball pacman snake connectfour solitaire g2048 minesweeper breakout twoplayer invaders sudoku uttt "
                "sokoban",
    "ti84ce": "balatro blockblast chess pacman connectfour solitaire minesweeper breakout twoplayer invaders sudoku "
              "uttt sokoban fnaf imposter",
}
LIMIT = {"casio-cg": 0x1F8FFC + 0x7000}  # (the add-in's largest size: its code and header)
ARENA = {"nspire": 384 * 1024, "casio-cg": 224 * 1024}  # the home screen's RAM: its strips, screenshots, backgrounds
TRACK = {"nspire": 16384, "casio-cg": 1024}  # the allocations of a game kept track of
PLATFORM = {"nspire": ["platform/nspire/np_nspire.c"],
            "casio-cg": ["platform/casio-cg/np_casio_cg.c", "platform/casio-cg/np_float.c"]}
LAUNCHER = ["launcher/src/" + f for f in ("home.c", "ui.c", "gfx.c", "icons.c", "inflate.c", "live.c", "platform.c",
                                          "font_data.c", "xfont.c")] + \
    ["platform/common/np_bundle.c", "platform/common/eadk_text.c"]
DEFAULT_FONT = os.path.join(ROOT, "launcher/src/font_data.c")
COMMON = {os.path.join(ROOT, "platform/common/eadk_text.c"), DEFAULT_FONT}
ALLOC = ("malloc", "calloc", "realloc", "free")


def run(cmd, cwd=ROOT, env=None):
    r = subprocess.run(cmd, cwd=cwd, env=env, capture_output=True, text=True, shell=isinstance(cmd, str))
    if r.returncode:
        raise SystemExit(f"bundle: {cmd if isinstance(cmd, str) else shlex.join(cmd)}\n{r.stdout}{r.stderr}")
    return r.stdout


class Target:
    def __init__(self, t):
        self.t = t
        if t == "nspire":
            b = os.path.join(NDLESS, "toolchain/install/bin")
            self.path = os.path.join(NDLESS, "bin") + ":" + b + ":" + os.environ["PATH"]
            self.ld, self.objcopy, self.nm = (os.path.join(b, "arm-none-eabi-" + x) for x in ("ld", "objcopy", "nm"))
            self.cc = ["nspire-gcc", "-O2", "-marm", "-ffunction-sections", "-fdata-sections"]
            self.prefix = ""
        else:
            b = os.path.join(FXCG, "sh3eb/bin")
            self.path = b + ":" + os.environ["PATH"]
            self.ld, self.objcopy, self.nm = (os.path.join(b, "sh3eb-elf-" + x) for x in ("ld", "objcopy", "nm"))
            libc = os.path.join(FXCG, "newlib/sh-elf")
            self.cc = ["sh3eb-elf-gcc", "-O2", "-mb", "-m4a-nofpu", "-mhitachi", "-nostdlib", "-ffunction-sections",
                       "-fdata-sections", "-isystem", libc + "/include", "-idirafter", FXCG + "/libfxcg/include"]
            self.prefix = "_"
        self.env = dict(os.environ, PATH=self.path)


def game_vars(g, target, printer):
    """The game's port.mk variables (its sources in the order its objects f1.o, f2.o... were made)."""
    names = ["PORT_SRC", "PORT_ASM", "PORT_CXX_OBJ", "PORT_FONT", "PORT_FLAGS", "PORT_COMMON", "NS_SRC", "CG_SRC",
             "CG_CXX", "PORT_NAME"]
    out = run(["make", "-s", "--no-print-directory", "-f", "Makefile", "-f", printer, f"TARGET={target}"] +
              [f"np-print-{n}" for n in names], cwd=os.path.join(ROOT, "games", g))
    v = {}
    for line in out.splitlines():
        k, _, val = line.partition("=")
        v[k] = val.split() if k != "PORT_NAME" else val
    return v


def module(g, T, out, printer):
    """The game's module: its objects as one, its symbols its own but np_<g>_*."""
    gd = os.path.join(ROOT, "games", g)
    run(["make", "--no-print-directory", "port", f"TARGET={T.t}"], cwd=gd)
    v = game_vars(g, T.t, printer)
    srcs = (v["NS_SRC"] if T.t == "nspire" else v["CG_SRC"]) + v["PORT_ASM"] + ([] if T.t == "nspire" else v["CG_CXX"])
    objdir = os.path.join(gd, "build", T.t, g)
    platform = {os.path.join(ROOT, p) for p in PLATFORM[T.t]} | {os.path.join(ROOT, "platform/casio-cg/np_cxx.cpp")}
    own_font = os.path.abspath(os.path.join(gd, v["PORT_FONT"][0])) != DEFAULT_FONT
    objs = []
    for n, s in enumerate(srcs, 1):
        a = os.path.abspath(os.path.join(gd, s))
        if a in platform or (a in COMMON and not own_font):
            continue
        objs.append(os.path.join(objdir, f"f{n}.o"))
    objs += [os.path.join(gd, o) for o in v["PORT_CXX_OBJ"]]
    files = g
    m = re.search(r"-DNP_FILES_ID='\"(\w+)\"'", " ".join(v["PORT_FLAGS"]))
    if m:
        files = m.group(1)
    p, i = T.prefix, g
    data, bss = sections(T.t, g)
    script = os.path.join(out, f"{g}.ld")
    open(script, "w").write("\n".join([
        "SECTIONS {",
        f"  {data} : {{ {p}np_{i}_data = .; *(.data .data.*) {p}np_{i}_data_end = .; }}",
        f"  {bss} (NOLOAD) : {{ {p}np_{i}_bss = .; *(.bss .bss.* COMMON) . = ALIGN(4); {p}np_{i}_bss_end = .; }}",
        f"  .npctors.{i} : {{ {p}np_{i}_ctors = .; KEEP(*(.init_array .init_array.* .ctors .ctors.*)) "
        f"{p}np_{i}_ctors_end = .; }}",
        "}", ""]))
    raw, mod = os.path.join(out, f"{g}.raw.o"), os.path.join(out, f"{g}.o")
    run([T.ld, "-r", "-d", "--gc-sections", "-e", p + "main", "-T", script, "-o", raw] + objs, env=T.env)
    ren = [f"--redefine-sym={p}main={p}np_{g}_main"] + [f"--redefine-sym={p}{f}={p}np_game_{f}" for f in ALLOC]
    run([T.objcopy] + ren + [raw, mod], env=T.env)
    keep = [f"np_{g}_main"] + [f"np_{g}_{s}" for s in ("data", "data_end", "bss", "bss_end", "ctors", "ctors_end")]
    run([T.objcopy] + [f"--keep-global-symbol={p}{k}" for k in keep] + [mod], env=T.env)
    sizes = {}
    for line in run([T.objcopy.replace("objcopy", "size"), "-A", mod], env=T.env).splitlines():
        f = line.split()
        if len(f) >= 2 and f[1].isdigit():
            sizes[f[0]] = int(f[1])
    text = run([T.objcopy.replace("objcopy", "size"), mod], env=T.env).splitlines()[1].split()
    code = int(text[0]) + int(text[1])  # (what goes in the file: code, read-only data, data)
    data, bss = sizes.get(data, 0), sizes.get(bss, 0)
    ctors = sizes.get(f".npctors.{g}", 0)
    if ctors and T.t == "casio-cg":
        raise SystemExit(f"bundle: {g} has C++ constructors: not in a Casio NumPlay")
    return {"id": g, "files": files, "mod": mod, "code": code, "data": data, "bss": bss, "ctors": ctors}


def sections(t, g):
    """The game's data and bss sections: on the Nspire in its .data and .bss (genzehn fills the room between two
    NOBITS sections with zeros in the file), on the Casio apart (bundle.ld's overlays)."""
    return (f".data.np.{g}", f".bss.np.{g}") if t == "nspire" else (f".npdata.{g}", f".npbss.{g}")


def shots(g, out):
    """The game's screenshots for the home screen, as NumPlay.nwa has them (tools/shots.py)."""
    mk = open(os.path.join(ROOT, "build/data/games.mk")).read() if os.path.exists(
        os.path.join(ROOT, "build/data/games.mk")) else run(["python3", "tools/games_mk.py", "games/games.json"])
    var = lambda n: (re.search(rf"^{n}_{g} := (.*)$", mk, re.M) or [None, ""])[1].split()
    c = os.path.join(out, f"shots_{g}.c")
    run(["python3", "../../tools/shots.py", "--id", g, "--index", var("INDEX")[0]] + var("COLORS") + [c] +
        var("SHOTS_REL"), cwd=os.path.join(ROOT, "games", g))
    return c


def table(T, games, mods, out):
    """np_games (the home screen's cards) and np_bundle_games (each game's RAM)."""
    info = {g["id"]: g for g in json.load(open(os.path.join(ROOT, "games/games.json")))}
    c = lambda s: "NULL" if s is None else json.dumps(s)
    L = ["/* Generated by tools/bundle.py. */", '#include "np.h"', "", "typedef struct {", "  const char *files;",
         "  uint8_t *data, *data_end, *bss, *bss_end;", "  const uint8_t *init;",
         "  void (*const *ctors)(void), (*const *ctors_end)(void);", "} np_bundle_game_t;", ""]
    for g in games:
        L += [f"int np_{g}_main(void);", f"extern uint8_t np_{g}_data[], np_{g}_data_end[], np_{g}_bss[], np_{g}_bss_end[];",
              f"extern void (*const np_{g}_ctors[])(void), (*const np_{g}_ctors_end[])(void);",
              f"extern const np_shot_t np_{g}_shots[];"]
        if T.t == "casio-cg":
            L.append(f"extern const uint8_t np_{g}_init[];")
        recs = "".join(json.dumps(r) + ", " for r in info[g]["records"])
        L.append(f"static const char *const {g}_records[] = {{{recs}NULL}};")
    L += ["", "const np_game_t np_games[] = {"]
    for g in games:
        e, m = info[g], mods[g]
        L.append(f"  {{{c(g)}, {c(e['title'])}, {c(e['tagline'])}, {c(e.get('credit'))}, {e['top']}, {e['bottom']}, "
                 f"{e['accent']}, NULL, NULL, np_{g}_main, NULL, NULL, 0, NULL, 0, np_{g}_shots, "
                 f"{1 if e.get('classic') else len(e['shots'])}, {int(bool(e.get('classic')))}, "
                 f"{g}_records, {g}_records, {m['code'] + m['data']}}},")
    L += ["};", f"const int np_game_count = {len(games)};", "", "const np_bundle_game_t np_bundle_games[] = {"]
    for g in games:
        init = f"np_{g}_init" if T.t == "casio-cg" else "NULL"
        ctors = f"np_{g}_ctors, np_{g}_ctors_end" if T.t == "nspire" else "NULL, NULL"  # (none on the Casio: module)
        L.append(f"  {{{c(mods[g]['files'])}, np_{g}_data, np_{g}_data_end, np_{g}_bss, np_{g}_bss_end, {init}, "
                 f"{ctors}}},")
    L += ["};", f"const uint32_t np_arena_size = {ARENA[T.t]};"]
    if T.t == "nspire":
        L.append(f"uint8_t np_arena[{ARENA[T.t]}] __attribute__((aligned(8)));")
    else:  # (in the overlay with the games' bss: bundle.ld)
        L.append(f'__asm__(".section .np_arena,\\"aw\\",@nobits\\n.balign 8\\n.global _np_arena\\n_np_arena:\\n'
                 f'.space {ARENA[T.t]}\\n.previous\\n");')
    p = os.path.join(out, "table.c")
    open(p, "w").write("\n".join(L) + "\n")
    return p


def casio_script(games, mods, out):
    """addin.ld, with every game's data at one address (its image in the add-in, one after the other), then every
    game's bss and the home screen's arena at one address after it."""
    base = open(os.path.join(ROOT, "platform/casio-cg/addin.ld")).read()
    head, _, _ = base.rpartition("  /DISCARD/")
    with_data = [g for g in games if mods[g]["data"]]  # (an empty section has no load address)
    over = ["  _np_games_ram = ALIGN(8);",
            "  OVERLAY _np_games_ram : NOCROSSREFS AT(LOADADDR(.data) + SIZEOF(.data)) {"] + \
           [f"    .npdata.{g} {{ *(.npdata.{g}) }}" for g in with_data] + ["  }"] + \
           [f"  _np_{g}_init = {f'LOADADDR(.npdata.{g})' if g in with_data else 0};" for g in games] + \
           [f"  _np_images_end = LOADADDR(.npdata.{with_data[-1]}) + SIZEOF(.npdata.{with_data[-1]});",
            "  _np_games_bss = ALIGN(8);",
            "  OVERLAY _np_games_bss : NOCROSSREFS {", "    .np_arena { *(.np_arena) }"] + \
           [f"    .npbss.{g} {{ *(.npbss.{g}) }}" for g in games] + ["  }", "  _np_ram_end = .;",
            "  ASSERT(_np_ram_end <= 0x08100004 + 384K, \"NumPlay: more RAM than the add-in has\")",
            "  ASSERT(_np_images_end <= 0x00300000 + 0x1F8FFC, \"NumPlay: bigger than an add-in can be\")"]
    s = head + "\n".join(over) + "\n  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) *(.npctors.*) }\n}\n"
    p = os.path.join(out, "bundle.ld")
    open(p, "w").write(s)
    return p


def ce(games, dest):
    """NumPlay.b84 and .b83: NUMPLAY, the menu, and each game's program and appvars, as tools/ports.py builds them."""
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import ports
    info = {g["id"]: g for g in json.load(open(os.path.join(ROOT, "games/games.json")))}
    with cf.ThreadPoolExecutor(4) as ex:
        list(ex.map(lambda g: run(["make", "--no-print-directory", "port", "TARGET=ti84ce"],
                                  cwd=os.path.join(ROOT, "games", g)), games))
    files, L = [], ["/* Generated by tools/bundle.py: NumPlay.8xg's games. */", "#include <stdint.h>",
                    "typedef struct {", "  const char *program, *title, *tagline;", "  uint32_t top, bottom, accent;",
                    "} game_ce_t;", "static const game_ce_t GAMES[] = {"]
    for g in games:
        fs = ports.outputs("ti84ce", g)
        prgm = open(fs[0][0], "rb").read()[60:68].rstrip(b"\0").decode()  # (the .8xp's variable name)
        e = info[g]
        L.append(f"  {{{json.dumps(prgm)}, {json.dumps(e['title'])}, {json.dumps(e['tagline'])}, {e['top']}, "
                 f"{e['bottom']}, {e['accent']}}},")
        files += [p for p, _ in fs]
    gen = os.path.join(ROOT, "launcher/ce/build/gen")
    os.makedirs(gen, exist_ok=True)
    h = os.path.join(gen, "games_ce.h")
    text = "\n".join(L + ["};", ""])
    if not os.path.exists(h) or open(h).read() != text:
        open(h, "w").write(text)
    run(["make", "--no-print-directory", "port", "TARGET=ti84ce"], cwd=os.path.join(ROOT, "launcher/ce"))
    menu = os.path.join(ROOT, "launcher/ce/build/ti84ce/numplay/bin/NUMPLAY.8xp")
    cedev = os.environ.get("CEDEV", os.path.join(HOME, "Documents/Assets/toolchains/CEdev"))
    args = [x for f in [menu] + files for x in ("-j", "8x", "-i", f)]
    os.makedirs(os.path.dirname(dest), exist_ok=True)
    for kind in ("b84", "b83"):
        out = os.path.splitext(dest)[0] + "." + kind
        run([os.path.join(cedev, "bin/convbin"), "-k", kind, "-o", out] + args)
        print(f"{os.path.relpath(out, ROOT)}: {len(games)} games, {os.path.getsize(out) // 1024} KB "
              f"(NUMPLAY {os.path.getsize(menu) // 1024} KB)")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("target", choices=sorted(GAMES))
    ap.add_argument("games", nargs="*")
    ap.add_argument("-o", "--out")
    ap.add_argument("-j", type=int, default=4)
    a = ap.parse_args()
    games = a.games or GAMES[a.target].split()
    if a.target == "ti84ce":
        return ce(games, a.out or os.path.join(ROOT, "build/ports/NumPlay.b84"))
    T = Target(a.target)
    out = os.path.join(ROOT, "build/bundle", a.target)
    os.makedirs(out, exist_ok=True)
    printer = os.path.join(out, "print.mk")
    open(printer, "w").write("np-print-%:\n\t@echo '$*=$($*)'\n")

    with cf.ThreadPoolExecutor(a.j) as ex:
        mods = dict(zip(games, ex.map(lambda g: module(g, T, out, printer), games)))
        shot_c = list(ex.map(lambda g: shots(g, out), games))

    # the home screen, the platform layer and the table, compiled for NumPlay
    flags = ["-std=gnu11", "-g", "-Wall", "-Wno-unused-parameter", "-Wno-unused-function", "-DNP_PORT=1",
             "-DNP_BUNDLE=1", "-DNP_SOFT_FLOAT=1", '-DNP_APP_ID="numplay"', '-DNP_APP_NAME="NumPlay"',
             f"-DNP_TRACK={TRACK[a.target]}", "-I" + os.path.join(ROOT, "platform/include"),
             "-I" + os.path.join(ROOT, "launcher/src")]
    srcs = [os.path.join(ROOT, s) for s in LAUNCHER + PLATFORM[a.target]] + shot_c + [table(T, games, mods, out)]
    objs = []
    for n, s in enumerate(srcs):
        o = os.path.join(out, f"n{n}.o")
        run(T.cc + flags + ["-c", s, "-o", o], env=T.env)
        objs.append(o)
    objs += [mods[g]["mod"] for g in games]
    elf = os.path.join(out, "NumPlay.elf")
    if a.target == "nspire":
        run(["nspire-ld"] + objs + ["-Wl,--gc-sections", "-lm", "-o", elf], env=T.env)
        z = os.path.join(out, "NumPlay.zehn")
        run(["genzehn", "--input", elf, "--output", z, "--name", "NumPlay", "--240x320-support", "true",
             "--uses-lcd-blit", "true"], env=T.env)
        dest = a.out or os.path.join(ROOT, "build/ports/NumPlay.tns")
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        run(["make-prg", z, dest], env=T.env)
    else:
        libc = os.path.join(FXCG, "newlib/sh-elf")
        run(["sh3eb-elf-gcc", "-mb", "-m4a-nofpu", "-mhitachi", "-nostdlib", "-T", casio_script(games, mods, out)] + objs +
            ["-Wl,--gc-sections", "-Wl,-u,initialize", "-L" + libc + "/lib", "-L" + FXCG + "/sdk/lib", "-lc", "-lm",
             "-lgcc", "-lfxcg", "-lc", "-lgcc", "-o", elf], env=T.env)
        b = os.path.join(out, "NumPlay.bin")
        run(["sh3eb-elf-objcopy", "-O", "binary", "-R", ".ilram", elf, b], env=T.env)
        dest = a.out or os.path.join(ROOT, "build/ports/NumPlay.g3a")
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        run(["python3", "platform/casio-cg/g3a.py", b, dest, "--name", "NumPlay", "--icon", "launcher/assets/icon.png"])
    size = os.path.getsize(dest)
    print(f"{os.path.relpath(dest, ROOT)}: {len(games)} games, {size // 1024} KB")
    for g in games:
        m = mods[g]
        print(f"  {g:<16}{m['code'] // 1024:>6} KB  data {m['data']:>7}  bss {m['bss']:>8}")
    if size > LIMIT.get(a.target, 1 << 62):
        raise SystemExit(f"bundle: {size} bytes, the calculator takes {LIMIT[a.target]} at most")


if __name__ == "__main__":
    main()
