#!/usr/bin/env node
/* `nwlink nwa-elf` done as NumPlay Studio installs an app (customize/install.js: its link script, ld/eadk.o, ld.wasm),
 * for tools/emu.py --nwlink: an .nwa linked so, run in the emulator.
 * Usage: nwlink.js nwa-elf app.nwa app.elf --flash-start A --flash-length N --ram-start A --ram-length N --trampoline-start A */
'use strict';
const fs = require('fs');
const I = require('../../customize/install.js');
const T = require('./tools.js');
const [cmd, input, output, ...rest] = process.argv.slice(2);
const opt = {};
for (let i = 0; i < rest.length; i += 2) opt[rest[i].replace(/^--/, '')] = Number(rest[i + 1]);
if (cmd !== 'nwa-elf' || !input || !output || rest.length % 2 || opt['external-data'] !== undefined) {
  console.error('usage: nwlink.js nwa-elf app.nwa app.elf --flash-start A --flash-length N --ram-start A --ram-length N --trampoline-start A');
  process.exit(2);
}
(async () => {
  const at = opt['flash-start'], ram = opt['ram-start'];
  const script = I.SCRIPT.replace(/@FLASH@/g, '0x' + at.toString(16)).replace('@FLASH_LENGTH@', String(opt['flash-length']))
    .replace('@RAM@', '0x' + ram.toString(16)).replace('@RAM_LENGTH@', String(opt['ram-length'])).replace('@TRAMPOLINE@', '0x' + opt['trampoline-start'].toString(16));
  const l = await T.run('ld', ['--script', 'linker.ld', '--gc-sections', '--allow-multiple-definition', 'eadk.o', 'app.nwa', '--output', 'app.elf'],
    { 'linker.ld': script, 'eadk.o': T.eadk(), 'app.nwa': fs.readFileSync(input) });
  if (l.code) { console.error(l.log); process.exit(1); }
  fs.writeFileSync(output, l.file('app.elf'));
})().catch((e) => { console.error(e); process.exit(1); });
