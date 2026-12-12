/* NumPlay Studio's Install on a real calculator, plugged into this computer: customize/install.js and usb.js
 * themselves, over node's USB in place of the browser's, linking with the page's own ld and objcopy (customize/ld).
 *
 *   node tests/install/calculator.js [APP.nwa]           reads only: what it is, its apps and files, and what an
 *                                                         install of APP (build/data/NumPlay.nwa) would write where
 *   node tests/install/calculator.js [APP.nwa] --write   then installs it as the page does: its app area and files
 *                                                         kept in build/calculator/ first, and all of it read back after
 *   --upsilon: APP runs on Upsilon's RAM (the page knows it from the games; without it, Upsilon is refused)
 *
 * The calculator is on, plugged in, on its "connected" screen (it answers USB only there: anything else is refused),
 * and nothing else has it (close NumWorks' website). After --write it restarts and comes back on USB with its files
 * put back; it is read again: the app byte for byte where the plan said, the rest of the app area as it was, the
 * files as they were. It stops at the first thing that isn't right, and says what.
 *
 * Needs the "usb" package, as tests/saves/calculator.js does. Not run by CI: it needs the calculator
 * (tests/install/check.js runs it on a fake one). */
'use strict';
const fs = require('fs'), os = require('os'), path = require('path'), { execSync } = require('child_process');
const ROOT = path.join(__dirname, '..', '..');
const U = require(path.join(ROOT, 'customize', 'usb.js')), S = require(path.join(ROOT, 'customize', 'saves.js'));
const I = require(path.join(ROOT, 'customize', 'install.js')), T = require('./tools.js');

const hex = (n) => '0x' + (n >>> 0).toString(16).toUpperCase().padStart(8, '0');
const kb = (n) => (n / 1024).toFixed(1) + ' KB';
const up = (a) => Math.ceil(a / I.SECTOR) * I.SECTOR;
const stop = (message, exit) => Object.assign(new Error(message), { exit: exit || 1 });
const named = (a) => (a.name.trim() ? a.name : '(no name)');
const shown = (f) => (path.relative(ROOT, f).startsWith('..') ? f : path.relative(ROOT, f));  // (in the repository: from its root)

function usbPackage() {
  const where = [process.env.NUMPLAY_USB, 'usb', path.join(os.homedir(), '.numplay', 'node_modules', 'usb')];
  try { const g = execSync('npm root -g', { stdio: ['ignore', 'pipe', 'ignore'] }).toString().trim(); where.push(path.join(g, 'usb'), path.join(g, 'nwlink', 'node_modules', 'usb')); } catch (e) { /* (no npm) */ }
  for (const w of where) { if (!w) continue; try { return require(w); } catch (e) { /* (not there) */ } }
  throw stop('The "usb" package isn\'t installed: npm install -g nwlink (it brings it), or npm install usb', 2);
}

// What an install does on calc, from install.js itself, stopped before its first write (its flash here can't be
// written anyway): { area, at, size, limit, last, keep, gone, clear, name, bytes }
async function dry(calc, nwa, opt) {
  const no = () => { throw stop('a write in a dry run'); };
  const ro = Object.assign(Object.create(calc), { flash: { read: calc.flash.read, write: no, erase: no, leave: no } });
  let got = null;
  try {
    await I.install(ro, nwa, Object.assign({}, opt, { files: null, note: null, planned: (p) => { got = p; throw Object.assign(new Error('planned'), { code: 'planned' }); } }));
  } catch (e) { if (e.code !== 'planned') throw e; }
  return got;
}

// usb: node's WebUSB (or the test's); args: the command line's; o: { dir (build/calculator/), say, wait }
async function main(usb, args, o = {}) {
  const say = o.say || console.log, dir = o.dir || path.join(ROOT, 'build', 'calculator');
  const write = args.includes('--write');
  const file = args.find((a) => !a.startsWith('--')) || path.join(ROOT, 'build', 'data', 'NumPlay.nwa');
  if (!fs.existsSync(file)) throw stop(`No ${file}: build NumPlay first, or give an .nwa`, 2);
  const nwa = new Uint8Array(fs.readFileSync(file));
  const calc = await U.known(usb, { timeout: 5000 });
  if (!calc) throw stop('No calculator on its "connected" screen: plug it in, turn it on, go to its home screen, and close NumWorks\' website', 2);
  let kept = '';  // (once its app area and files are kept: where)
  try {
    const fw = calc.firmware, read = calc.flash.read;
    say(`${calc.model}, ${calc.upsilon ? 'Upsilon' : 'Epsilon'} ${calc.software}${calc.omega ? ' (Omega)' : ''}; its flash ${calc.layout}`);
    if (fw) say(`  apps from ${hex(fw.apps.start)} to ${hex(fw.apps.end)} (its header at ${hex(fw.at)}), their RAM ${hex(fw.ram.start)} to ${hex(fw.ram.end)}, the trampoline at ${hex(fw.trampoline)}`);
    else say('  no app area in its header');
    const there = fw ? await I.apps(read, fw) : [];
    say(`  ${there.length} app${there.length === 1 ? '' : 's'}`);
    for (const a of there) say(`    ${hex(a.at)}  ${kb(a.size).padStart(9)}  ${named(a)}${a.unfinished ? ' (an install cut short)' : ''}`);
    const st = await calc.files();
    if (!st.files) say("  its files don't make a list");
    else {
      say(`  ${st.files.length} files, ${S.end(st.list) + 2} of ${st.list.length} bytes${st.room !== calc.size ? '; EXAM MODE (its files and apps are hidden)' : ''}`);
      for (const f of st.files) say('    ' + String(f.size).padStart(5) + '  ' + f.name);
    }

    // what an install would write where (the note of an install of this script's cut short, as the page keeps one)
    const noteFile = path.join(dir, 'install note.json');
    let noted = null;
    try { noted = JSON.parse(fs.readFileSync(noteFile, 'utf8')); } catch (e) { /* (none) */ }
    const opt = { run: T.run, eadk: T.eadk(), upsilon: args.includes('--upsilon'), replace: I.NAMES, noted };
    let p;
    try { p = await dry(calc, nwa, opt); } catch (e) {
      if (!e.code || write) throw e;
      say(`An install of ${path.basename(file)} would be refused (${e.code}): ${e.message}`);
      return { refused: e.code };
    }
    const n = p.bytes.length, end = up(p.at + n);
    say(`An install of ${path.basename(file)} (${p.name}, ${kb(n)}): written from ${hex(p.at)} to ${hex(p.at + n)}, ${(end - p.at) / I.SECTOR} sectors of 64 KB erased first` +
      (p.clear ? `, and the one at ${hex(p.clear)} (it looks like an app)` : '') + `; its header's size ${hex(p.size)}`);
    say(`  apps kept: ${p.keep.map((a) => named(a) + ' at ' + hex(a.at)).join(', ') || 'none'}; replaced: ${p.gone.map((a) => named(a) + ' at ' + hex(a.at)).join(', ') || 'none'}` +
      (p.last ? '' : `; it ends where ${named(there.find((a) => a.at === p.at + p.size) || { name: hex(p.at + p.size) })} starts`));
    if (!write) { say('read only: --write to install it'); return { plan: p }; }

    // kept first: the app area and the files
    fs.mkdirSync(dir, { recursive: true });
    const stamp = new Date().toISOString().replace(/[:.]/g, '-'), from = fw.apps.start;
    const area = await read(from, fw.apps.end - from);
    fs.writeFileSync(path.join(dir, `app area ${hex(from)} ${stamp}.bin`), area);
    fs.writeFileSync(path.join(dir, `files ${stamp}.bin`), st.list);
    const savesFile = path.join(dir, `NumPlay saves ${stamp}.json`);
    kept = `${shown(dir)}/ (${stamp})`;
    say(`kept in ${shown(dir)}/: the app area (${kb(area.length)} from ${hex(from)}) and the files`);

    // installed as the page does, with the plan just read
    let before = null, phase = '';
    const res = await I.install(calc, nwa, Object.assign({}, opt, {
      planned: (q) => { if (q.at !== p.at || q.size !== p.size || !S.same(q.bytes, p.bytes)) throw stop('The plan changed since it was read. Nothing was written.'); },
      files: (b) => {
        before = b;
        fs.writeFileSync(savesFile, S.pack({ made: new Date().toISOString(), studio: 'calculator.js', calculator: { model: calc.model, software: calc.software, id: calc.serial.slice(-4) }, files: b }));
      },
      note: (rec) => { if (rec) fs.writeFileSync(noteFile, JSON.stringify(rec)); else fs.rmSync(noteFile, { force: true }); },
      progress: (q) => {
        const line = q.phase + (q.phase === 'write' || q.phase === 'verify' ? ' ' + Math.floor(4 * q.done / q.total) * 25 + '%' : '');
        if (line !== phase) { phase = line; say('  ' + line); }
      },
      usb, wait: o.wait || 120000,
    }));
    say(`ok  ${res.name} written at ${hex(res.at)} and read back; DFU left: the calculator restarts. Leave it plugged in: if it doesn't show "connected" again, go to its home screen`);
    const back = await res.back;
    if (back.saves === 'unknown') throw stop(`It didn't come back with its files: they are in ${shown(savesFile)} (Studio's Saves puts them back)`);
    say(`ok  back on USB, its files ${back.saves === 'kept' ? 'still there' : 'put back: ' + back.put.join(' ')}`);

    // all of it read again
    const c = await U.known(usb, { timeout: 5000 });
    if (!c) throw stop('It is back but no longer answers: go to its home screen, then run this again without --write');
    try {
      if (c.serial !== calc.serial) throw stop('Another calculator answered');
      const now = await c.flash.read(from, area.length);
      for (let i = 0; i < now.length; i++) {
        const a = from + i, ours = a >= p.at && a < end, cleared = p.clear && a >= p.clear && a < p.clear + I.SECTOR;
        const want = ours ? (a < p.at + n ? p.bytes[a - p.at] : 0xFF) : cleared ? 0xFF : area[i];
        if (now[i] !== want) throw stop(`The byte at ${hex(a)} is ${now[i]}, not ${want}: ${ours ? `${p.name} isn't as written` : cleared ? 'the sector after it isn\'t erased' : 'outside its place, the app area changed'}`);
      }
      say(`ok  ${p.name} byte for byte at ${hex(p.at)}; the rest of the app area as it was (${kb(area.length)})`);
      const list = await I.apps(c.flash.read, c.firmware), want = p.keep.concat([{ at: p.at, name: p.name }]).sort((x, y) => x.at - y.at);
      if (list.length !== want.length || list.some((a, i) => a.unfinished || a.at !== want[i].at || a.name !== want[i].name))
        throw stop(`It lists ${list.map(named).join(', ')}, not ${want.map(named).join(', ')}`);
      say(`ok  its apps: ${list.map(named).join(', ')}`);
      const got = await c.files();
      if (!got.files) throw stop("Its files don't make a list");
      for (const f of before) {
        const g = got.files.find((x) => x.name === f.name);
        if (!g || !S.same(g.data, f.data)) throw stop(`${f.name} ${g ? 'changed' : 'is gone'}`);
      }
      const kept = new Set(before.map((f) => f.name)), was = new Set(st.files.map((f) => f.name));
      const extra = got.files.filter((f) => !kept.has(f.name) && S.okName(f.name) && !was.has(f.name));
      if (extra.length) throw stop(`Files that weren't there: ${extra.map((f) => f.name).join(' ')}`);
      const lost = st.files.filter((f) => !kept.has(f.name) && !got.files.some((g) => g.name === f.name)).map((f) => f.name);
      say(`ok  its ${before.length} files as they were` + (lost.length ? `; Epsilon's own records went with the restart, as with NumWorks' installer: ${lost.join(' ')}` : ''));
      const others = p.keep.map(named), py = before.some((f) => /\.py$/.test(f.name));
      say(`\n${calc.model}, ${calc.upsilon ? 'Upsilon' : 'Epsilon'} ${calc.software}: ${p.name} installed and read back. Now on the calculator:`);
      say(`its home lists ${list.map(named).join(', ')} (${p.name} with its icon); open ${p.name}, play a game, leave with Home` +
        (others.length || py ? `; open ${others.concat(py ? ['a script in Python'] : []).join(', ')}` : '') + '.');
      return { plan: p, res, back };
    } finally {
      await c.close().catch(() => {});
    }
  } catch (e) {
    if (kept) e.message = e.message.replace(/\.?$/, `. What it had is kept in ${kept}`);
    throw e;
  } finally {
    await calc.close().catch(() => {});
  }
}

module.exports = { main };
if (require.main === module) {
  (async () => {
    const { WebUSB } = usbPackage();
    return main(new WebUSB({ allowAllDevices: true }), process.argv.slice(2));
  })().then(() => process.exit(0), (e) => {
    console.error((e.exit === 2 ? '' : 'STOPPED: ') + (e.code ? e.code + ': ' : '') + e.message);
    process.exit(e.exit || 1);
  });
}
