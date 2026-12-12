/* GNU ld and objcopy as NumPlay Studio runs them (customize/ld), in Node: install.js's run(tool, args, files). */
'use strict';
const fs = require('fs');
const path = require('path');
const LD = path.join(__dirname, '../../customize/ld');
const wasm = {};
async function run(tool, args, files) {
  const name = tool === 'ld' ? 'ld' : 'objcopy';
  wasm[name] = wasm[name] || fs.readFileSync(path.join(LD, name + '.wasm'));
  const factory = require(path.join(LD, name + '.js'));
  let log = '';
  const m = await factory({ wasmBinary: wasm[name], print: (s) => { log += s + '\n'; }, printErr: (s) => { log += s + '\n'; } });
  for (const [n, d] of Object.entries(files)) m.FS.writeFile(n, d);
  let code = 0;
  try { code = m.callMain(args); } catch (e) { if (e && typeof e.status === 'number') code = e.status; else throw e; }
  return { code, log, file: (n) => m.FS.readFile(n) };
}
const eadk = () => fs.readFileSync(path.join(LD, 'eadk.o'));
module.exports = { run, eadk };
