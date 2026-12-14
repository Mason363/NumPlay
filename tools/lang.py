#!/usr/bin/env python3
"""NumPlay in other languages: NumPlay-French.nwa, NumPlay-Chinese.nwa.

Texts players read are marked in the sources: T("...") in C, T!("...") in Rust
(games/common/np_text.h). Each part has its translations, one per line, the
English text as it is written in the source, a tab, then the translation (the
same escapes: \\n, \\"; UTF-8):

    launcher/lang/<code>.txt      the launcher, and the games' names, taglines and credits (games/games.json)
    games/<game>/lang/<code>.txt  a game

NumPlay's games are in NumPlay-<Language>.nwa. The others, once every text has its translations in a language, are
in that language's kit for NumPlay Studio, and a big game also on its own, <App>-<Language>.nwa (make lang), with
only its own texts' letters (built with NP_XFONT, games/<game>/lang/xfont.h: see launcher/src/xfont.c).

  lang.py strings [PART]        every marked text of a part (or all), for translating
  lang.py check CODE            the texts still missing a translation, part by part
  lang.py tree CODE OUT         copies what builds NumPlay to OUT with the translations in place
                                (a missing one stays English), NP_TEXT_EXTRA on, the launcher's
                                accented letters (tools/fontgen.py) and the 12-pixel font's letters
                                (tools/xfont.py) for the texts there: NumPlay's in launcher/src/np_xfont.h,
                                each big game's in games/<game>/lang/xfont.h; and OUT/lang.mk, the
                                language and its big games for the Makefile; a game's own data in that
                                language too (games/<game>/lang/<code>.dat: its tools/langdata.py apply)
"""
import json
import os
import re
import shutil
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
LANGS = {"fr": "French", "zh": "Chinese"}
MARK = re.compile(r'\bT(!?)\(\s*"((?:[^"\\\n]|\\.)*)"\s*\)')
CODE_EXT = (".c", ".h", ".rs")
# not part of a build
SKIP = re.compile(r"\.(gif|mp4|mov)$")


_parts = {}


def parts(code=None):
    """NumPlay's games, and the others whose marked texts all have their translations in that language
    (games/<game>/lang), or in one at least: one left half done stays English"""
    if code not in _parts:
        p = {"launcher": [os.path.join(ROOT, "launcher")]}
        for g in json.load(open(os.path.join(ROOT, "games", "games.json"))):
            d = os.path.join(ROOT, "games", g["id"])
            if not g.get("default", True):
                texts = {t for f in code_files([d]) for t in marked(f)}
                if not texts or not any(texts <= set(load_table(g["id"], c)) for c in ([code] if code else LANGS)):
                    continue
            p[g["id"]] = [d]
        _parts[code] = p
    return _parts[code]


def big():
    """the big games ("xl": true): each its own app, with its own letters"""
    return {g["id"] for g in json.load(open(os.path.join(ROOT, "games", "games.json"))) if g.get("xl")}


def code_files(dirs):
    for d in dirs:
        for base, subdirs, files in os.walk(d):
            subdirs[:] = [s for s in subdirs if s not in ("node_modules", "target", "output", "build", "lang")]
            for f in files:
                if f.endswith(CODE_EXT):
                    yield os.path.join(base, f)


def marked(path):
    try:
        text = open(path, encoding="utf-8").read()
    except UnicodeDecodeError:
        return []
    return [m.group(2) for m in MARK.finditer(text)]


def strings(part, code=None):
    found = []
    for f in code_files(parts(code).get(part) or [os.path.join(ROOT, "games", part)]):
        for s in marked(f):
            if s not in found:
                found.append(s)
    if part == "launcher":
        for g in json.load(open(os.path.join(ROOT, "games", "games.json"))):
            if g["id"] not in parts(code):
                continue
            for k in ("title", "tagline", "credit"):
                if not g.get(k):
                    continue
                v = json.dumps(g[k], ensure_ascii=False)[1:-1]
                if v not in found:
                    found.append(v)
    return found


def table_path(part, code):
    base = os.path.join(ROOT, "launcher") if part == "launcher" else os.path.join(ROOT, "games", part)
    return os.path.join(base, "lang", f"{code}.txt")


def load_table(part, code):
    p = table_path(part, code)
    table = {}
    if not os.path.exists(p):
        return table
    for n, line in enumerate(open(p, encoding="utf-8"), 1):
        line = line.rstrip("\n")
        if not line or line.startswith("#") and "\t" not in line:   # (a comment; "# Impostors<TAB>..." is a text)
            continue
        if "\t" not in line:
            raise SystemExit(f"{p}:{n}: no tab between the English and the translation")
        en, tr = line.split("\t", 1)
        table[en] = tr
    return table


def check(code):
    missing = 0
    # (and the other games begun, which stay English until done)
    begun = [g for g in sorted(os.listdir(os.path.join(ROOT, "games")))
             if g not in parts(code) and os.path.exists(table_path(g, code))]
    for part in list(parts(code)) + begun:
        t = load_table(part, code)
        todo = [s for s in strings(part, code) if s not in t]
        if todo:
            print(f"{part}: {len(todo)} missing" + ("" if part in parts(code) else ", English until done"))
            for s in todo:
                print(f"    {s}")
        missing += len(todo)
    print(f"{LANGS.get(code, code)}: {missing} texts missing")
    return missing


def shorts(keep, owner, tables, xl):
    """NumPlay's own texts (not a big game's, which has its own letters, nor Rust's) take their commonest letters
    of three UTF-8 bytes in two (np_utf8() in games/common/np_text.h reads them): a letter's index here in 64s, from
    0xF5 on (never in UTF-8), then 0x80 + the rest. 704 at most; those used twice or less stay as they are."""
    count = {}
    for f in keep:
        part = next((p for d, p in owner.items() if f == d or f.startswith(d + "/")), None)
        if not (f.endswith(CODE_EXT) and part) or part in xl:
            continue
        src = os.path.join(ROOT, f)
        if not os.path.exists(src):
            continue
        for m in MARK.finditer(open(src, encoding="utf-8", errors="surrogateescape").read()):
            tr = tables[part].get(m.group(2))
            if tr is not None and not m.group(1):
                for c in tr:
                    if ord(c) >= 0x800:
                        count[c] = count.get(c, 0) + 1
    best = sorted((c for c in count if count[c] > 2), key=lambda c: (-count[c], ord(c)))[:11 * 64]
    return {c: i for i, c in enumerate(best)}


def tree(code, out):
    """A copy of what builds NumPlay, translated."""
    files = subprocess.run(["git", "ls-files", "--cached", "--others", "--exclude-standard"], cwd=ROOT,
                           capture_output=True, text=True, check=True).stdout.split("\n")
    keep = [f for f in files if f and (f in ("Makefile", "VERSION") or f.startswith(("launcher/", "games/", "tools/", "assets/fonts/", "platform/")))
            and not SKIP.search(f) and not f.startswith("games/numdance/")]
    if os.path.exists(out):
        shutil.rmtree(out)
    tables = {part: load_table(part, code) for part in parts(code)}
    owner = {}
    for part, dirs in parts(code).items():
        for d in dirs:
            owner[os.path.relpath(d, ROOT)] = part
    used = []  # every translated text of NumPlay, for its fonts
    xl = {p: [] for p in parts(code) if p in big()}  # ...and of each big game, which has its own letters
    short = shorts(keep, owner, tables, xl)
    for f in keep:
        src, dst = os.path.join(ROOT, f), os.path.join(out, f)
        if not os.path.exists(src):
            continue
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        part = next((p for d, p in owner.items() if f == d or f.startswith(d + "/")), None)
        if f.endswith(CODE_EXT) and part:
            t = tables[part]
            text = open(src, encoding="utf-8", errors="surrogateescape").read()

            def put(m):
                tr = t.get(m.group(2))
                if tr is None:
                    return m.group(0)
                (xl[part] if part in xl else used).append(tr)
                if short and part not in xl and not m.group(1):
                    tr = "".join("\\%03o\\%03o" % (0xF5 + short[c] // 64, 0x80 + short[c] % 64) if c in short else c
                                 for c in tr)
                return f'T{m.group(1)}("{tr}")'
            text = MARK.sub(put, text)
            open(dst, "w", encoding="utf-8", errors="surrogateescape").write(text)
        else:
            shutil.copy2(src, dst)
    # a game's own data in that language (Celeste's: games/<game>/lang/<code>.dat, by its tools/langdata.py)
    for part in parts(code):
        dat = os.path.join(ROOT, "games", part, "lang", code + ".dat")
        if part != "launcher" and os.path.exists(dat):
            subprocess.run([sys.executable, "tools/langdata.py", "apply", dat], cwd=os.path.join(out, "games", part),
                           check=True)
    # the common header turns NP_TEXT_EXTRA on, and names the language (NP_TEXT_FR...)
    h = os.path.join(out, "games/common/np_text.h")
    text = open(h).read().replace("#define NP_TEXT_EXTRA 0", "#define NP_TEXT_EXTRA 1\n#define NP_TEXT_%s 1" % code.upper())
    if short:
        text = text.replace("#define NP_TEXT_SHORTS 0", "#define NP_TEXT_SHORTS 1")
    open(h, "w").write(text)
    # the games' names, taglines and credits
    gj = os.path.join(out, "games/games.json")
    games = json.load(open(gj))
    lt = tables["launcher"]
    for g in games:
        for k in ("title", "tagline", "credit"):
            if not g.get(k):
                continue
            key = json.dumps(g[k], ensure_ascii=False)[1:-1]
            if key in lt:
                g[k] = json.loads(f'"{lt[key]}"')
                used.append(lt[key])
    # (NumPlay.nwa's pictures in 12 colours, not 16: room for the translations and their letters; at the
    # carousel's size they look the same. The big games keep the English kit's, which their kit objects must match)
    for g in games:
        if not g.get("xl"):
            g["colors"] = min(g.get("colors", 16), 12)
    json.dump(games, open(gj, "w"), indent=2, ensure_ascii=False)
    # node packages some games build with
    for nm in ("games/numdash/node_modules",):
        if os.path.isdir(os.path.join(ROOT, nm)):
            os.symlink(os.path.join(ROOT, nm), os.path.join(out, nm))
    # fonts: the launcher's accented letters (for the big games that write with its font too), and the 12-pixel
    # font for the rest: NumPlay's, and each big game's own
    ascii_ = "".join(chr(c) for c in range(0x21, 0x7F))
    text = "\n".join(used) + "\n" + ascii_
    latin = sorted({ord(c) for c in text + "".join(t for v in xl.values() for t in v) if 0x80 <= ord(c) < 0x180})
    # the launcher's own texts get Nunito's letters; the games draw theirs with accents (np_latin)
    if os.path.isdir(os.path.join(ROOT, "tools/.fonts")):
        shutil.copytree(os.path.join(ROOT, "tools/.fonts"), os.path.join(out, "tools/.fonts"), dirs_exist_ok=True)
    subprocess.run([sys.executable, os.path.join(out, "tools/fontgen.py"), os.path.join(out, "launcher/src/font_data.c"),
                    "--extra", ",".join(str(c) for c in latin)], check=True, cwd=ROOT)
    tables_ = [(text, "launcher/src/np_xfont.h", "build-lang-texts.txt")]
    tables_ += [("\n".join(xl[g]) + "\n" + ascii_, f"games/{g}/lang/xfont.h", f"games/{g}/lang/texts.txt")
                for g in sorted(xl) if xl[g]]
    for t, h, f in tables_:
        open(os.path.join(out, f), "w", encoding="utf-8").write(t)
        subprocess.run([sys.executable, os.path.join(ROOT, "tools/xfont.py"), "table",
                        os.path.join(ROOT, "assets/fonts/fusion-pixel-12px.bin"), os.path.join(out, h),
                        os.path.join(out, f)], check=True)
    if short:
        codes = sorted(short, key=short.get)
        with open(os.path.join(out, "launcher/src/np_xfont.h"), "a") as fh:
            fh.write(f"/* NumPlay's texts' commonest letters, in two bytes there (tools/lang.py, np_utf8()) */\n"
                     f"const uint16_t np_xshort[{len(codes)}] = {{\n")
            for i in range(0, len(codes), 16):
                fh.write("  " + ", ".join(str(ord(c)) for c in codes[i:i + 16]) + ",\n")
            fh.write("};\n")
    # the Makefile's: this language, and its big games (make lang builds each on its own, make kit-langs puts it in
    # the kit)
    open(os.path.join(out, "lang.mk"), "w").write(
        f"# Made by tools/lang.py: NumPlay in {LANGS.get(code, code)}\nLANG_CODE = {code}\n"
        f"LANG_NAME = {LANGS.get(code, code)}\nLANG_GAMES = {' '.join(g for g in sorted(xl) if xl[g])}\n")
    missing = sum(1 for part in parts(code) for s in strings(part, code) if s not in tables[part])
    n = len(used) + sum(len(v) for v in xl.values())
    print(f"{out}: {LANGS.get(code, code)}, {n} texts translated, {missing} still English")


def main():
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    cmd = sys.argv[1]
    if cmd == "strings":
        for part in ([sys.argv[2]] if len(sys.argv) > 2 else parts()):
            print(f"== {part}")
            for s in strings(part):
                print(s)
    elif cmd == "check":
        sys.exit(1 if check(sys.argv[2]) else 0)
    elif cmd == "tree":
        tree(sys.argv[2], sys.argv[3])
    else:
        raise SystemExit(__doc__)


if __name__ == "__main__":
    main()
