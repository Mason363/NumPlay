#!/usr/bin/env node
/* customize/roms.js: Game Boy games for the TI calculators.
 * - TI-Boy CE's AppVars are what its tiboyce-romgen makes, to the byte (its files' sha256 for made-up games, from
 *   romgen.c of v0.3.1a built and run on them), and read back as TI-Boy CE reads them they give the game's bytes;
 * - what isn't a Game Boy game, or is too big for TI-Boy CE, is refused;
 * - the TI-Nspire's files: the game's bytes, named as Retro-Go reads them, two games never the same name.
 * Usage: node check.js */
'use strict';
const crypto = require('crypto');
const R = require('../../customize/roms.js');
const { made, CASES } = require('./games.js');

// romgen's files for CASES: [size, seed, files, sha256 of their names and bytes, by name]
const ROMGEN = [[32768, 1, 2, 'c266e82d6ebae976a017fd420b146cbf874d746729e21ab4669be17db7a1fd8b'],
  [32768, 2, 2, '0cbfd25e4d71af77477aeb18ee44499c228de946b85ece49255eb6581275b33a'],
  [65536, 3, 2, 'e4a7040c3bf2e95ac791f96d41a28dccff160df6c2f715a05e7acaa6a05e6d5f'],
  [262144, 4, 3, 'cb51ee490df1ea6a15ec8b453e0cb04cf976ad3f0bce807035aaca8bdf387eb7'],
  [524288, 5, 5, '129fe138249739378577446a608abfd66e4b343feeff82d2cd72afad7f0a3fb3'],
  [1048576, 6, 10, '2154976c5caf30f4dbe2da442c99ecb41cc839467356db17685e4b15564235c7'],
  [1048576, 7, 10, '3159cd838b171feda24a016a345f5d15fd5fa4477c7c774c8224c8984e41dc74'],
  [2097152, 8, 18, '67d74da5cb90d44b052362a95e8235540d52551af2aa19ca3dfdfe200e039d8b'],
  [4194304, 9, 31, '9ec42112ec8330cab4dd6e773418f7b59320ec955176bd8e74d3edacc16304de']];

let failures = 0;
const bad = (m) => { failures++; console.log('  FAIL ' + m); };
const rd16 = (b, p) => b[p] | b[p + 1] << 8;
const refused = (f) => { try { f(); return null; } catch (e) { return e.code; } };

// an .8xv file read as TI Connect CE reads it: its checksum right, an archived AppVar; { name, data }
function readVar(f, label) {
  const sig = '**TI83F*\x1A\x0A';
  for (let i = 0; i < sig.length; i++) if (f[i] !== sig.charCodeAt(i)) bad(label + ': not an .8xv file');
  const len = rd16(f, 53);
  if (f.length !== 55 + len + 2) bad(label + ': its length');
  let sum = 0;
  for (let i = 55; i < 55 + len; i++) sum = (sum + f[i]) & 0xFFFF;
  if (sum !== rd16(f, 55 + len)) bad(label + ': its checksum');
  if (rd16(f, 55) !== 13 || f[59] !== 0x15 || f[69] !== 0x80) bad(label + ': not an archived AppVar');
  const n = rd16(f, 72);
  if (rd16(f, 57) !== n + 2 || rd16(f, 70) !== n + 2 || n > R.MAX_VAR) bad(label + ': its size');
  let name = '';
  for (let i = 60; i < 68 && f[i]; i++) name += String.fromCharCode(f[i]);
  return { name, data: f.subarray(74, 74 + n) };
}
// the game back from its AppVars, as TI-Boy CE has it: each page's bytes, the rest of it its last byte (zeros for none)
function readBack(files, p, label) {
  const vars = files.map((f) => readVar(f.bytes, label + ' ' + f.name));
  const meta = vars.find((v) => v.name === p);
  if (!meta || String.fromCharCode(...meta.data.subarray(0, 8)) !== 'TIBOYCE\0') { bad(label + ': no title AppVar'); return null; }
  const n = meta.data[8] || 256, out = new Uint8Array(n * R.PAGE), seen = new Set();
  for (const v of vars.filter((x) => x !== meta)) {
    if (!/^R\d\d$/.test(v.name.slice(p.length)) || !v.name.startsWith(p)) bad(label + ': an AppVar named ' + v.name);
    for (let i = 0; i < v.data.length;) {
      const page = v.data[i], len = rd16(v.data, i + 1), b = v.data.subarray(i + 3, i + 3 + len);
      if (seen.has(page) || page >= n || len > R.PAGE) bad(label + ': page ' + page + ' twice or out of the game');
      seen.add(page);
      out.set(b, page * R.PAGE);
      out.fill(len ? b[len - 1] : 0, page * R.PAGE + len, (page + 1) * R.PAGE);
      i += 3 + len;
    }
  }
  if (seen.size !== n) bad(label + ': ' + (n - seen.size) + ' pages missing');
  return out;
}

console.log('roms.js');
// TI-Boy CE
CASES.forEach((c, k) => {
  const rom = made(c.size, c.seed), label = 'made-up game ' + c.seed + ' (' + c.size / 1024 + ' KB)';
  const g = R.game('Made up.gb', rom);
  const files = R.tiboy(g, c.prefix, c.title);
  const h = crypto.createHash('sha256');
  for (const f of files.slice().sort((a, b) => (a.name < b.name ? -1 : 1))) { h.update(f.name); h.update(f.bytes); }
  if (files.length !== ROMGEN[k][2] || h.digest('hex') !== ROMGEN[k][3]) bad(label + ": not romgen's files");
  const back = readBack(files, c.prefix, label);
  if (back && !Buffer.from(back).equals(Buffer.from(rom))) bad(label + ": read back, not the game's bytes");
  if (R.size('ti84ce', g) !== R.files('ti84ce', [g])[0].files.reduce((a, f) => a + f.bytes.length, 0)) bad(label + ': its size');
});
console.log('  TI-Boy CE: ' + CASES.length + " made-up games, 32 KB to 4 MB, made as romgen makes them and read back whole");

// what isn't a game, or is too big
let refusals = 0;
const no = (label, f) => { refusals++; if (refused(f) !== 'rom') bad(label + ': not refused'); };
const good = made(0x8000, 1);
no('a file too short', () => R.game('a.gb', good.subarray(0, 0x14F)));
no('a header checksum wrong', () => { const b = good.slice(); b[0x14D] ^= 1; R.game('a.gb', b); });
no('a picture', () => R.game('a.gb', new Uint8Array(4096).fill(0x89)));
no('bigger than 8 MB', () => { const b = new Uint8Array((8 << 20) + 0x4000); b.set(good.subarray(0, 0x150)); R.game('a.gb', b); });
no('8 MB, for TI-Boy CE', () => { const b = new Uint8Array(8 << 20); b.set(good.subarray(0, 0x150)); R.tiboy(R.game('a.gb', b), 'BIG'); });
no('a prefix too long', () => R.tiboy(R.game('a.gb', good), 'ABCDEF'));
no('a prefix not starting with a letter', () => R.tiboy(R.game('a.gb', good), '1ABC'));
console.log('  ' + refusals + ' refused: files that are no Game Boy game, games too big, bad names');

// what each emulator won't start, from the header
const kind = (c, r) => {
  const b = good.slice();
  b[0x147] = c; b[0x149] = r; b[0x14D] = 0;
  for (let i = 0x134; i <= 0x14C; i++) b[0x14D] = (b[0x14D] - b[i] - 1) & 255;
  return R.game('a.gb', b);
};
const says = [['ti84ce', 0x00, 0, ''], ['ti84ce', 0x1B, 3, ''], ['ti84ce', 0x13, 4, ''], ['ti84ce', 0x08, 2, 'cart'], ['ti84ce', 0x20, 0, 'cart'],
  ['ti84ce', 0xFF, 0, 'cart'], ['nspire', 0x08, 2, ''], ['nspire', 0x1E, 3, ''], ['nspire', 0xFE, 0, ''], ['nspire', 0x06, 4, ''],
  ['nspire', 0x1B, 4, 'memory'], ['nspire', 0x03, 5, 'memory'], ['nspire', 0x04, 0, 'cart'], ['nspire', 0xFC, 0, 'cart']];
for (const [t, c, r, want] of says) if (R.refuses(t, kind(c, r)) !== want) bad(t + ', cartridge ' + c.toString(16) + ' with RAM ' + r + ': ' + (R.refuses(t, kind(c, r)) || 'plays') + ', not ' + (want || 'plays'));
console.log('  ' + says.length + ' headers: the cartridges and RAM each emulator plays');

// names
const g1 = R.game('Super Game (World).gbc', made(0x8000, 3)), g2 = R.game('Super Game (World).gbc', made(0x8000, 3));
if (g1.system !== 'gbc' || R.game('x.gb', made(0x8000, 2)).system !== 'gb') bad('the system, from the header');
if (g1.name !== 'Super Game (World)') bad('the name: ' + g1.name);
const taken = new Set();
const n1 = R.nspire(g1, taken)[0], n2 = R.nspire(g2, taken)[0];
if (n1.name !== 'retrogo/Super Game (World).gbc.tns' || n2.name === n1.name || n1.bytes !== g1.bytes) bad('the TI-Nspire names: ' + n1.name + ', ' + n2.name);
if (R.nspireName('Pokémon: Gelbe Edition!') !== 'Pokemon Gelbe Edition' || R.nspireName('...') !== 'Game...') bad('a TI-Nspire name: ' + R.nspireName('Pokémon: Gelbe Edition!'));
const ps = new Set(['SUPER']);
const p1 = R.prefix('Super Game', ps), p2 = R.prefix('Super Mario', ps), p3 = R.prefix('2048', ps), p4 = R.prefix('TI-Boy', ps);
if (p1 !== 'SUPE2' || p2 !== 'SUPE3' || p3 !== 'GAME' || p4 !== 'GAME2') bad('the prefixes: ' + [p1, p2, p3, p4].join(' '));
const both = R.files('ti84ce', [g1, g2], ['SUPER']);
const names = both.flatMap((x) => x.files.map((f) => f.name));
if (new Set(names).size !== names.length) bad('two games, the same AppVar names');
console.log('  names: the TI-Nspire\'s and AppVars\', two games never the same');

if (failures) { console.log(failures + ' failures'); process.exit(1); }
