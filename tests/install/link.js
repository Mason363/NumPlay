#!/usr/bin/env node
/* An .nwa linked as customize/install.js links it, with the start code given (for tests/test_install.py).
 * Usage: link.js app.nwa out.bin eadk.o FLASH FLASH_END RAM RAM_END TRAMPOLINE */
'use strict';
const fs = require('fs');
const I = require('../../customize/install.js');
const T = require('./tools.js');
const [nwa, out, eadk, ...n] = process.argv.slice(2);
const [at, end, ram, ramEnd, trampoline] = n.map(Number);
I.link(fs.readFileSync(nwa), { ram: { start: ram, end: ramEnd }, trampoline }, at, end, T.run, fs.readFileSync(eadk))
  .then((bin) => fs.writeFileSync(out, bin))
  .catch((e) => { console.error(e.message); process.exit(1); });
