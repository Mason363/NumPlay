/* Game Boy games made up for tests/roms/check.js: each 16 KB page of a kind (all one byte, full, or bytes then one
 * byte repeated to its end, that byte 0, 0xFF or any), a header with its checksum right. The same bytes each time. */
'use strict';
function made(size, seed) {
  let s = seed >>> 0;
  const rnd = () => (s = (Math.imul(s, 1664525) + 1013904223) >>> 0) >>> 24;
  const b = new Uint8Array(size);
  for (let p = 0; p < size; p += 0x4000) {
    const kind = rnd() % 6, fill = [0, 0xFF, rnd()][rnd() % 3];
    const keep = kind === 0 ? 0 : kind === 1 ? 0x4000 : ((rnd() << 6) | (rnd() >> 2)) % 0x4000;
    for (let i = 0; i < 0x4000 && p + i < size; i++) b[p + i] = i < keep ? rnd() : fill;
  }
  for (let i = 0x134; i < 0x14D; i++) b[i] = 0x41 + (i % 26);
  b[0x143] = seed & 1 ? 0x80 : 0;
  let x = 0;
  for (let i = 0x134; i <= 0x14C; i++) x = (x - b[i] - 1) & 255;
  b[0x14D] = x;
  return b;
}
// sizes from 32 KB to 4 MB, TI-Boy CE's most
const CASES = [[0x8000, 1], [0x8000, 2], [0x10000, 3], [0x40000, 4], [0x80000, 5], [0x100000, 6], [0x100000, 7],
  [0x200000, 8], [0x400000, 9]].map(([size, seed]) => ({ size, seed, prefix: 'MADE' + (seed % 10), title: 'Made up ' + seed }));
module.exports = { made, CASES };
