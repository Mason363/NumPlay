#!/usr/bin/env python3
"""Write src/pack.c: NumPlay's NumDash (no ND_EXTRA_LEVELS) with the sprites
and tile programs only one built-in level draws packed, one DEFLATE stream a
level, unpacked into nd_pool when it loads. Reads src/assets.c, assets_lv.c,
objdefs.c and leveldata.c: run after tools/assets*.py and tools/levels.py."""
import re
import sys
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / 'tools'))
from share import share  # noqa: E402

POOL = 11264    # nd_pool's bytes at most (NumPlay's RAM limit)
IN_POOL_SPRITE = 0x80000000
IN_POOL_PROG = 0x8000
GENERATED = {'assets.c', 'assets.h', 'assets_lv.c', 'assets_lv.h', 'objdefs.c', 'objdefs.h', 'leveldata.c', 'pack.c'}


def deflate(data):
    """Raw DEFLATE: zlib's or Zopfli's, the smaller (src/inflate.c reads any)."""
    import zopfli.zlib
    c = zlib.compressobj(9, zlib.DEFLATED, -15, 9)
    z = c.compress(data) + c.flush()
    zz = zopfli.zlib.compress(bytes(data), numiterations=100)[2:-4]
    return zz if len(zz) < len(z) else z


def module_part(src):
    """The source NumPlay's NumDash compiles: without its #if ND_EXTRA_LEVELS parts."""
    out, skip = [], []    # skip: for each #if ND_EXTRA_LEVELS around, whether its lines are left out
    for line in src.split('\n'):
        s = line.strip()
        if s.startswith('#if ND_EXTRA_LEVELS'):
            skip.append(True)
        elif s.startswith('#else') and skip:
            skip[-1] = not skip[-1]
        elif s.startswith('#endif') and skip:
            skip.pop()
        elif not any(skip):
            out.append(line)
    return '\n'.join(out)


def array(src, name):
    m = re.search(r'\b%s\[[^\]]*\] = \{(.*?)\};' % name, src, re.S)
    assert m, name
    return [int(v, 0) for v in re.findall(r'-?(?:0x[0-9a-fA-F]+|\d+)', m.group(1))]


def rows(src, name):
    m = re.search(r'\b%s\[[^\]]*\] = \{\n(.*?)\n\};' % name, src, re.S)
    assert m, name
    return re.findall(r'\{([^{}]*)\}', m.group(1))


def sprite_names():
    """SPR_ names to sprite indices (the level sprites after the first set's SPR_COUNT)."""
    nspr = int(re.search(r'SPR_COUNT = (\d+)', (ROOT / 'src/assets.h').read_text()).group(1))
    names = {n: int(v) for n, v in re.findall(r'(SPR_\w+) = (\d+),', (ROOT / 'src/assets.h').read_text())}
    names.update({n: nspr + int(v) for n, v in re.findall(r'(SPR_\w+) = SPR_COUNT \+ (\d+),', (ROOT / 'src/assets_lv.h').read_text())})
    return names, nspr


def sprites_of(src, table, blob_name):
    blob = bytes(array(src, blob_name))
    out = []
    for r in rows(src, table):
        w, h, ax, ay, fmt, pal, off = (int(v) for v in r.split(','))
        size = (w if fmt == 1 else (w + 1) // 2) * h
        out.append({'row': (w, h, ax, ay, fmt, pal), 'bytes': blob[off:off + size]})
    return out


def prog_bytes(data, off):
    p = off
    while data[p]:
        op = data[p] & 0x7f
        p += 4 + data[p + 1] * 2 if op == 3 else 8 if op == 2 else 7
    return bytes(data[off:p + 1])


def varint(b, i):
    v = s = 0
    while True:
        v |= (b[i] & 127) << s
        i += 1
        if not b[i - 1] & 128 or s >= 21:
            return v, i
        s += 7


def chunk_types(payload, fmt):
    if fmt == 1:
        return {payload[i + 4] for i in range(0, len(payload), 6)}
    n, i = varint(payload, 0)
    t, types = 0, set()
    for _ in range(n):
        v, i = varint(payload, i)
        t += -((v + 1) >> 1) if v & 1 else v >> 1
        types.add(t)
    return types


def level_types(src):
    """Each level's object types, in level_defs order."""
    out = []
    for m in re.finditer(r'\{"[^"]*",level(\d+)_data,level\d+_chunks,', src):
        n = m.group(1)
        data = bytes(array(src, 'level%s_data' % n))
        types = set()
        for r in rows(src, 'level%s_chunks' % n):
            f = r.split(',')
            off, length, fmt = int(f[0]), int(f[7]), int(f[11])
            types |= chunk_types(zlib.decompress(data[off:off + length], -15), fmt)
        out.append(types)
    return out


def c_bytes(name, data, static=False, size=True):
    lines = ['%sconst uint8_t %s[%s] = {' % ('static ' if static else '', name, len(data) if size else '')]
    for i in range(0, len(data), 32):
        lines.append('  ' + ','.join(str(b) for b in data[i:i + 32]) + ',')
    lines.append('};')
    return lines


def main():
    src = ROOT / 'src'
    assets, assets_lv = (src / 'assets.c').read_text(), (src / 'assets_lv.c').read_text()
    objdefs, leveldata = (src / 'objdefs.c').read_text(), (src / 'leveldata.c').read_text()
    names, nspr = sprite_names()
    sprites = sprites_of(assets, 'sprites', 'sprite_blob') + sprites_of(assets_lv, 'sprites_lv', 'sprite_blob_lv')
    prog_data, prog_off = array(objdefs, 'tile_prog_data'), array(objdefs, 'tile_prog_off')
    mod = module_part(objdefs)
    defs = [[int(v) if re.fullmatch(r'-?\d+', v) else v for v in r.split(',')] for r in rows(mod, 'objdefs')]
    parts = re.findall(r'\{([^{}]*)\}', re.search(r'objparts\[\] = \{(.*?)\n\};', mod, re.S).group(1))
    parts = [p.split(',') for p in parts]
    lobj = int(re.search(r'OT_LOBJ = (\d+)', (src / 'objdefs.h').read_text()).group(1))
    levels = level_types(module_part(leveldata))
    nlev = len(levels)
    custom = nlev   # context: custom levels (and the editor), any type below OT_LOBJ

    # who draws what: sprites (index) and tile programs (index) by context
    by_code = set()
    for f in src.iterdir():
        if f.suffix in ('.c', '.h') and f.name not in GENERATED:
            by_code |= {names[n] for n in re.findall(r'SPR_\w+', f.read_text()) if n in names}
    spr_ctx, prog_ctx = {}, {}
    for t, d in enumerate(defs):
        ctx = {k for k in range(nlev) if t in levels[k]} | ({custom} if 0 < t < lobj else set())
        nparts, part0 = d[6], d[7]
        for p in parts[part0:part0 + nparts]:
            flags, prog = int(p[5]), int(p[6])
            if prog:
                prog_ctx.setdefault(prog, set()).update(ctx)
                continue
            s = names[p[0]]
            for j in range(3 if flags & 2 else 4 if flags & 4 else 1):   # PF_RANDOM3, PF_COIN
                spr_ctx.setdefault(s + j, set()).update(ctx)
    nprog = max(prog_ctx) + 1
    progs = [prog_bytes(prog_data, prog_off[i]) if i else b'' for i in range(nprog)]

    # a level's pack: what only it draws, the tile programs first (they pack best), up to POOL bytes
    pack = {}       # ('s', index) or ('p', index) -> level
    used = [0] * nlev
    cands = [('p', i, progs[i]) for i in range(1, nprog)] + [('s', i, sprites[i]['bytes']) for i in range(len(sprites))]
    for kind, i, data in cands:
        ctx = (prog_ctx if kind == 'p' else spr_ctx).get(i, set())
        if len(ctx) != 1 or custom in ctx or (kind == 's' and i in by_code):
            continue
        k = next(iter(ctx))
        if used[k] + len(data) <= POOL:
            pack[(kind, i)] = k
            used[k] += len(data)

    # the pools: each level's strings, shared as the blobs are
    pools, at = [b''] * nlev, {}
    for k in range(nlev):
        keys = [key for key, lv in pack.items() if lv == k]
        if keys:
            blob, offs = share([progs[i] if kind == 'p' else sprites[i]['bytes'] for kind, i in keys])
            pools[k] = bytes(blob)
            at.update(zip(keys, offs))
    pool_size = max(len(p) for p in pools)

    c = ['/* Generated by tools/pack.py. Do not edit. */', '#include "pack.h"', '#if ND_POOL']
    for table, blob_name, rng in (('sprites[SPR_COUNT]', 'sprite_blob', range(nspr)),
                                  ('sprites_lv[%d]' % (len(sprites) - nspr), 'sprite_blob_lv', range(nspr, len(sprites)))):
        flash = [i for i in rng if ('s', i) not in pack]
        blob, offs = share([sprites[i]['bytes'] for i in flash])
        off = dict(zip(flash, offs))
        c.append('const Sprite %s = {' % table)
        for i in rng:
            o = off[i] if i in off else IN_POOL_SPRITE | at[('s', i)]
            c.append('  {%d,%d,%d,%d,%d,%d,%du},' % (sprites[i]['row'] + (o,)))
        c.append('};')
        c += c_bytes(blob_name, bytes(blob), size=False)
    flash = [i for i in range(1, nprog) if ('p', i) not in pack]
    blob, offs = share([progs[i] for i in flash])
    assert len(blob) < IN_POOL_PROG and pool_size < IN_POOL_PROG
    off = dict(zip(flash, offs))
    offs = [off[i] if i in off else IN_POOL_PROG | at[('p', i)] for i in range(1, nprog)]
    c += c_bytes('tile_prog_data', bytes(blob))
    c.append('const uint16_t tile_prog_off[%d] = {%s};' % (nprog, ','.join(str(v) for v in [offs[0]] + offs)))
    c.append('uint8_t nd_pool[%d];' % pool_size)
    table = []
    for k, p in enumerate(pools):
        if p:
            z = deflate(p)
            assert zlib.decompress(z, -15) == p
            c += c_bytes('pack%d' % k, z, static=True)
            table.append('{pack%d,%d,%d}' % (k, len(z), len(p)))
        else:
            table.append('{0,0,0}')
    c.append('const LevelPack level_packs[LEVEL_COUNT] = {%s};' % ','.join(table))
    c.append('#endif')
    (src / 'pack.c').write_text('\n'.join(c) + '\n')
    packed = sum(len(p) for p in pools)
    print('packs: %s bytes (from %d), pool %d bytes' % (
        ', '.join('%d: %d' % (k, len(p)) for k, p in enumerate(pools) if p), packed, pool_size))


if __name__ == '__main__':
    main()
