/* NumPlay Studio: Game Boy games made ready for the TI calculators, in the browser.
 *
 * - TI-Nspire CX: Retro-Go's Nspire build (retrogo.tns, in the kit's ports) plays the games in My Documents/retrogo,
 *   each a file named <game>.gb.tns or <game>.gbc.tns (games/retrogo/src/roms_port.c): the game's bytes as they are.
 * - TI-84 Plus CE: TI-Boy CE (calc84maniac/tiboyce, GPL-3.0; its release's TIBOYCE.8xp, TIBoyDat.8xv and
 *   TIBoySkn.8xv, unmodified, in tiboyce/ with its license) plays games that are AppVars in the archive, made as its
 *   tiboyce-romgen makes them, to the byte (tests/test_roms.py checks it on games made up for it): <P>.8xv, the
 *   title and the number of 16 KB pages, then <P>R00.8xv, <P>R01.8xv... holding the pages, each without the bytes
 *   that repeat at its end, packed as full as an AppVar can be.
 * Plain functions of bytes, for the browser and the test in Node. Errors are Errors with code 'rom'. */
'use strict';
(function (root) {
  const PAGE = 0x4000;       // a Game Boy ROM bank
  const MAX_VAR = 65512;     // the most an AppVar holds here (romgen.c's MAX_VAR_SIZE)
  const PAGES = 256;         // TI-Boy CE's most (a 4 MB game)
  const HEAD = 74, END = 2;  // an .8xv file's bytes before an AppVar's own (signature, comment, entry), and its checksum
  const TIBOY = ['TIBOYCE.8xp', 'TIBoyDat.8xv', 'TIBoySkn.8xv'];  // TI-Boy CE's own files, sent with the games
  const TIBOY_SOURCE = 'https://github.com/calc84maniac/tiboyce/tree/v0.3.1a';

  const fail = (message) => Object.assign(new Error(message), { code: 'rom' });
  const wr16 = (b, p, v) => { b[p] = v & 255; b[p + 1] = v >> 8 & 255; };

  // ------------------------------------------------------------------ the game
  // A dropped file as a Game Boy game: { name (the file's, without its extension), system ('gb' or 'gbc', by its
  // header: a game for both is 'gbc'), title (its header's), bytes }. Its header must be one: its checksum right, as
  // a Game Boy checks it before it starts a game.
  function game(file, bytes) {
    if (!(bytes instanceof Uint8Array)) bytes = new Uint8Array(bytes);
    if (bytes.length < 0x150) throw fail(file + " isn't a Game Boy game");
    let x = 0;
    for (let i = 0x134; i <= 0x14C; i++) x = (x - bytes[i] - 1) & 255;
    if (x !== bytes[0x14D]) throw fail(file + " isn't a Game Boy game");
    if (bytes.length > 8 << 20) throw fail(file + ' is bigger than a Game Boy game can be');
    let title = '';
    for (let i = 0x134; i < 0x143 && bytes[i]; i++) title += String.fromCharCode(bytes[i]);
    return { name: String(file).replace(/\.[^.]*$/, ''), system: bytes[0x143] & 0x80 ? 'gbc' : 'gb', title, bytes };
  }

  // ------------------------------------------------------------------ TI-Nspire (Retro-Go)
  // a name the TI-Nspire's files take: letters, digits, spaces, - _ ( ) and dots, 40 bytes at most (Retro-Go's)
  function nspireName(name) {
    let n = String(name).normalize('NFKD').replace(/[̀-ͯ]/g, '').replace(/[^A-Za-z0-9 ()_.-]+/g, ' ')
      .replace(/\s+/g, ' ').trim().slice(0, 40).trim();
    if (!n || n[0] === '.') n = 'Game' + n;
    return n;
  }
  // the game's file for the TI-Nspire, in the folder retrogo: [{ name, bytes }]
  function nspire(g, taken) {
    let base = nspireName(g.name), n = base;
    for (let k = 2; taken && taken.has((n + '.' + g.system).toLowerCase()); k++) n = base.slice(0, 36) + ' ' + k;
    if (taken) taken.add((n + '.' + g.system).toLowerCase());
    return [{ name: 'retrogo/' + n + '.' + g.system + '.tns', bytes: g.bytes }];
  }

  // ------------------------------------------------------------------ TI-84 Plus CE (TI-Boy CE)
  // An .8xv file: an archived AppVar of that name holding data (romgen.c's open_tifile and write_tifile)
  function appvar(name, data) {
    if (data.length > 0xFFFC - 19) throw fail('An AppVar this big');
    const f = new Uint8Array(HEAD + data.length + END);
    const sig = '**TI83F*\x1A\x0A';
    for (let i = 0; i < sig.length; i++) f[i] = sig.charCodeAt(i);
    wr16(f, 53, 19 + data.length);  // the entry's length
    wr16(f, 55, 13);                // its header's
    wr16(f, 57, data.length + 2);   // the variable's (with its own length first)
    f[59] = 0x15;                   // an AppVar
    for (let i = 0; i < 8 && i < name.length; i++) f[60 + i] = name.charCodeAt(i);
    f[68] = 0;                      // version
    f[69] = 0x80;                   // archived
    wr16(f, 70, data.length + 2);
    wr16(f, 72, data.length);
    f.set(data, 74);
    let sum = 0;
    for (let i = 55; i < 74 + data.length; i++) sum = (sum + f[i]) & 0xFFFF;
    wr16(f, 74 + data.length, sum);
    return f;
  }
  // A page's length kept: its last byte's repeats at its end dropped but one, rounded up to 256 bytes (0 for a page
  // of zeros); TI-Boy CE fills the rest of the page with its last byte (romgen.c's get_page_length)
  function pageLength(rom, at) {
    const full = Math.min(rom.length - at, PAGE), last = rom[at + full - 1];
    let n = full;
    do n--; while (n > 0 && rom[at + n - 1] === last);
    if (n === 0 && last === 0) return 0;
    return (n & 0xFF ? n | 0xFF : n) + 1;
  }
  // The pages that fill an AppVar most (romgen.c's best_fit, the same choice): pages sorted by length then number,
  // the largest sum of lengths up to MAX_VAR found, then the pages making it picked from the last one down and moved
  // to the end. Returns how many, at the end of pages.
  function bestFit(pages, n) {
    const part = pages.slice(0, n).sort((a, b) => a.length - b.length || a.index - b.index);
    for (let i = 0; i < n; i++) pages[i] = part[i];
    const W = (MAX_VAR >> 5) + 1;
    const sums = new Uint32Array((n + 1) * W);  // row k: the sums some of the first k pages make (a bit each)
    sums[0] = 1;
    for (let k = 0; k < n; k++) {
      const len = pages[k].length, from = k * W, to = from + W, words = len >> 5, bits = len & 31;
      for (let w = 0; w < W; w++) {
        let v = sums[from + w];
        const s = w - words;
        if (s >= 0) {
          v |= bits ? (sums[from + s] << bits) | (s > 0 ? sums[from + s - 1] >>> (32 - bits) : 0) : sums[from + s];
        }
        sums[to + w] = v;
      }
      sums[to + W - 1] &= (1 << ((MAX_VAR & 31) + 1)) - 1;  // (nothing past MAX_VAR)
    }
    const has = (k, s) => (sums[k * W + (s >> 5)] >>> (s & 31)) & 1;
    let size = MAX_VAR;
    while (!has(n, size)) size--;
    let count = 0;
    for (let k = n - 1; k >= 0; k--) {
      const len = pages[k].length;
      if (size >= len && has(k, size - len)) {
        count++;
        size -= len;
        const t = pages[n - count];
        pages[n - count] = pages[k];
        pages[k] = t;
      }
    }
    return count;
  }
  // a prefix for the game's AppVars: up to 5 capital letters and digits, from its name, not one taken (a Set)
  function prefix(name, taken) {
    let p = String(name).normalize('NFKD').toUpperCase().replace(/[^A-Z0-9]/g, '').replace(/^[0-9]+/, '').slice(0, 5);
    if (!p || p.startsWith('TIBOY')) p = 'GAME';
    for (let k = 2, base = p; taken && taken.has(p); k++) p = base.slice(0, 5 - String(k).length) + k;
    if (taken) taken.add(p);
    return p;
  }
  // The game's AppVars for TI-Boy CE: [{ name, bytes }], the title's first. p: their prefix (prefix()); title: the
  // title its list shows (the game's name: printable ASCII, others as ?)
  function tiboy(g, p, title) {
    if (!/^[A-Z][A-Za-z0-9]{0,4}$/.test(p)) throw fail('A prefix of 1 to 5 letters and digits, a capital first');
    const rom = g.bytes, n = Math.ceil(rom.length / PAGE);
    if (n > PAGES) throw fail(g.name + ' is ' + (rom.length / 1048576).toFixed(2) + ' MB: TI-Boy CE plays games of 4 MB at most');
    // (a game of a size that isn't a whole number of pages: its last page filled with its last byte, which the
    // calculator would show past its end anyway)
    let bytes = rom;
    if (rom.length % PAGE) { bytes = new Uint8Array(n * PAGE).fill(rom[rom.length - 1]); bytes.set(rom); }
    const pages = [];
    for (let i = 0; i < n; i++) pages.push({ length: pageLength(bytes, i * PAGE) + 3, index: i });
    const out = [];
    for (let left = n; left > 0;) {
      const k = bestFit(pages, left);
      if (k <= 0 || out.length >= 100) throw fail(g.name + " couldn't be made into AppVars");
      const parts = [];
      let len = 0;
      for (let j = 0; j < k; j++) {
        const pg = pages[--left], l = pg.length - 3, head = new Uint8Array(3);
        head[0] = pg.index;
        wr16(head, 1, l);
        parts.push(head, bytes.subarray(pg.index * PAGE, pg.index * PAGE + l));
        len += pg.length;
      }
      const data = new Uint8Array(len);
      for (let j = 0, at = 0; j < parts.length; at += parts[j].length, j++) data.set(parts[j], at);
      out.push({ name: p + 'R' + String(out.length).padStart(2, '0'), data });
    }
    let t = String(title == null || title === '' ? g.title : title).replace(/[^\x20-\x7F]/g, '?').slice(0, 64);
    const meta = new Uint8Array(10 + t.length);
    'TIBOYCE'.split('').forEach((c, i) => { meta[i] = c.charCodeAt(0); });
    meta[8] = n & 255;
    meta[9] = t.length;
    for (let i = 0; i < t.length; i++) meta[10 + i] = t.charCodeAt(i);
    return [{ name: p + '.8xv', bytes: appvar(p, meta) }].concat(out.map((v) => ({ name: v.name + '.8xv', bytes: appvar(v.name, v.data) })));
  }

  // ------------------------------------------------------------------ all of it
  // The files of these games for the calculator t ('ti84ce' or 'nspire'), named in a zip's way: [{ name, bytes }],
  // each game's apart (games: [{ key, files }]). taken: names already among its files (TI-84 Plus CE: AppVar names,
  // without .8xv)
  function files(t, list, taken) {
    const seen = new Set(taken || []);
    return list.map((g) => ({ g, files: t === 'nspire' ? nspire(g, seen) : tiboy(g, prefix(g.name, seen), g.name) }));
  }
  // the bytes a game takes on calculator t, as its files are (the space a game of NumPlay takes is its files' too)
  function size(t, g) {
    if (t === 'nspire') return g.bytes.length;
    return tiboy(g, 'GAME', g.name).reduce((a, f) => a + f.bytes.length, 0);
  }
  // why calculator t's emulator won't start a game, from its header, or '' if it would. The cartridge types (0x147)
  // each knows: TI-Boy CE's setup.asm (mbc_valid), Retro-Go's gb.c (mbc_table), which also wants 32 KB of cartridge
  // RAM at most (0x149: 4 is 128 KB, 5 is 64 KB; an MBC2 has its own 512 bytes)
  function refuses(t, g) {
    const c = g.bytes[0x147], r = g.bytes[0x149];
    if (t === 'nspire') {
      if (!(c <= 3 || c === 5 || c === 6 || c === 8 || c === 9 || (c >= 0x0F && c <= 0x13) || (c >= 0x19 && c <= 0x1E) || c >= 0xFE)) return 'cart';
      return c !== 5 && c !== 6 && (r === 4 || r === 5) ? 'memory' : '';
    }
    return c <= 3 || c === 5 || c === 6 || (c >= 0x0F && c <= 0x13) || (c >= 0x19 && c <= 0x1E) ? '' : 'cart';
  }

  const api = { PAGE, MAX_VAR, PAGES, TIBOY, TIBOY_SOURCE, game, nspireName, nspire, appvar, pageLength, bestFit, prefix, tiboy, files, size, refuses };
  if (typeof module === 'object' && module.exports) module.exports = api;  // (Node, for the test)
  else root.npRoms = api;
})(this);
