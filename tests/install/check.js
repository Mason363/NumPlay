/* NumPlay Studio's install straight to the calculator (customize/install.js), on fake calculators
 * (tests/saves/fake_calculator.js with a real flash): on each kind of calculator and software, with other apps before
 * and after NumPlay's place, the cable pulled at every moment of an install (then plugged back in and the install
 * done again), and what can't be done safely refused with nothing written.
 * Usage: node check.js DIR   (DIR: the test apps tests/test_install.py makes: small.nwa, big.nwa, Matrices.nwa) */
'use strict';
const fs = require('fs');
const path = require('path');
const U = require('../../customize/usb.js');
const I = require('../../customize/install.js');
const T = require('./tools.js');
const { FakeCalculator } = require('../saves/fake_calculator.js');

const DIR = process.argv[2];
const NWA = (n) => fs.readFileSync(path.join(DIR, n + '.nwa'));
const EADK = T.eadk();
let failures = 0;
const bad = (what) => { failures++; console.log('  FAIL ' + what); };
const hex = (n) => '0x' + (n >>> 0).toString(16);
const same = (a, b) => a.length === b.length && a.every((x, i) => x === b[i]);

// ld and objcopy, each answer kept (the cable loop links the same app at the same place each time)
const memo = new Map();
const digest = (b) => { let h = 2166136261; for (let i = 0; i < b.length; i++) h = Math.imul(h ^ b[i], 16777619); return (h >>> 0) + ':' + b.length; };
async function run(tool, args, files) {
  const key = tool + args.join(' ') + Object.entries(files).map(([n, d]) => n + digest(typeof d === 'string' ? Buffer.from(d) : d)).join();
  if (!memo.has(key)) {
    const r = await T.run(tool, args, files), out = {};
    for (const a of args) if (/\.(elf|bin)$/.test(a) && !files[a]) try { out[a] = r.file(a); } catch (e) { /* (not made) */ }
    memo.set(key, { code: r.code, log: r.log, files: out });
  }
  const m = memo.get(key);
  return { code: m.code, log: m.log, file: (n) => m.files[n] };
}

const FILES = [{ name: 'numdash.sav', data: new Uint8Array(300).map((_, i) => i * 7) }, { name: 'notes.py', data: new TextEncoder().encode('print("hello")\n') },
  { name: 'numplay.set', data: Uint8Array.of(1, 2, 3, 4) }];
const fileNames = (fake) => (fake.files() || []).map((f) => f.name).sort().join();
const SAVED = FILES.map((f) => f.name).sort().join();

// The app as it should be in the flash at `at` (size: its header's), linked the way install.js does
async function expected(fake, nwa, at, limit, size) {
  const fw = { ram: { start: (fake.model === 'N0120' ? 0x24000000 : 0x20000000) + 0x10000, end: (fake.model === 'N0120' ? 0x24000000 : 0x20000000) + 0x30000 }, trampoline: fake.trampoline };
  const bin = (await I.link(nwa, fw, at, limit, run, EADK)).slice();
  new DataView(bin.buffer).setUint32(24, size || bin.length, true);  // (its .data in its size)
  return bin;
}

async function install(fake, nwa, more) {
  const calc = await U.ask(fake.usb);
  try {
    return await I.install(calc, nwa, Object.assign({ run, eadk: EADK, usb: fake.usb, wait: 3000, upsilon: true, replace: I.NAMES }, more));
  } catch (e) {
    await calc.close().catch(() => {});
    throw e;
  }
}

// the apps the software lists, each whole: { address: bytes, or a list of the bytes it may be }
function whole(fake, want, label) {
  for (const a of fake.apps()) {
    const ws = want[a.at] ? [].concat(want[a.at]) : [];
    if (!ws.length) { bad(label + ': an app at ' + hex(a.at) + ' (' + a.name + ') that should not be there'); continue; }
    if (!ws.some((w) => same(fake.flashAt(a.at, w.length), w))) bad(label + ': ' + a.name + ' at ' + hex(a.at) + " isn't whole");
  }
}

// One install, and what is there after. o: the fake's options; then nwa (default small), more (install's options),
// apps: the names the software should list after, in order, and where NumPlay goes (at), its size in its header
async function check(label, o, t) {
  const fake = new FakeCalculator(Object.assign({ flash: true, files: FILES }, o));
  if (t.prepare) t.prepare(fake);
  const nwa = NWA(t.nwa || 'small');
  const before = {};
  for (const a of fake.apps()) before[a.at] = fake.flashAt(a.at, a.size + (((o.apps || []).find((x) => x.name === a.name) || {}).extra || 0));
  const area = fake.flashAt(fake.appsStart, fake.appsEnd - fake.appsStart);
  let res;
  try { res = await install(fake, nwa, t.more); } catch (e) {
    if (t.refused) {
      if (e.code !== t.refused) bad(label + ': refused with ' + e.code + ' (' + e.message + '), not ' + t.refused);
      if (fake.crashed) bad(label + ': ' + fake.crashed);
      if (!same(fake.flashAt(fake.appsStart, area.length), area)) bad(label + ': the app area changed');
      if (fake.left) bad(label + ': left DFU');
      return { code: e.code, message: e.message };
    }
    bad(label + ': ' + (e.code || '') + ' ' + e.message + (fake.crashed ? ' (' + fake.crashed + ')' : ''));
    return null;
  }
  if (t.refused) { bad(label + ': not refused'); return null; }
  if (fake.crashed) bad(label + ': ' + fake.crashed);
  const listed = fake.apps().map((a) => a.name);
  if (listed.join('|') !== t.apps.join('|')) bad(label + ': the apps are ' + JSON.stringify(listed) + ', not ' + JSON.stringify(t.apps));
  if (t.at && res.at !== t.at) bad(label + ': NumPlay at ' + hex(res.at) + ', not ' + hex(t.at));
  const want = Object.assign({}, before);
  want[res.at] = await expected(fake, nwa, res.at, t.limit || fake.appsEnd, t.size);
  for (const a of fake.apps()) if (a.at !== res.at && !before[a.at]) bad(label + ': ' + a.name + ' appeared');
  whole(fake, want, label);
  if (!fake.left || fake.left.at !== fake.appsStart) bad(label + ': DFU not left at the app area');
  const back = await res.back;
  const saves = t.saves || 'put back';
  if (back.saves !== saves) bad(label + ': saves ' + back.saves + ', not ' + saves);
  if (saves !== 'unknown' && fileNames(fake) !== SAVED) bad(label + ': files ' + fileNames(fake));
  return { fake, res, back };
}

// The cable pulled at every request of an install and of the files put back after: what the software lists is
// whole each time, the files are as they were until DFU is left, and the install done again (with what the page
// keeps: the note of an install cut short, the files not put back) goes through, keeping the apps it should and
// putting back every file
async function cable(label, o, t) {
  const nwa = NWA(t.nwa || 'small');
  let moments = 0;
  for (let n = 0; n < 6000; n++) {
    const fake = new FakeCalculator(Object.assign({ flash: true, files: FILES }, o));
    const want = {};
    for (const a of fake.apps()) want[a.at] = fake.flashAt(a.at, a.size);
    want[t.at] = [await expected(fake, nwa, t.at, t.limit || fake.appsEnd, t.size)].concat(want[t.at] || []);  // (or its copy, still there)
    let noted = null, also = null, res = null, err = null;
    const keep = { note: (r) => { noted = r; }, wait: 300 };
    fake.unplugAfter(n);
    try {
      res = await install(fake, nwa, keep);
      const b = await res.back;
      if (b.saves !== 'put back') also = res.files;
    } catch (e) { err = e; }
    if (!fake.pulled) break;  // (it all went through before the cable was pulled: every moment done)
    moments++;
    const at = label + ' cut at ' + n;
    if (fake.crashed) { bad(at + ': ' + fake.crashed); break; }
    if (err && err.code !== 'gone') { bad(at + ': ' + err.code + ' ' + err.message); break; }
    whole(fake, want, at);
    if (!fake.left && fileNames(fake) !== SAVED) bad(at + ': files changed before DFU was left');
    if (fake.left) await new Promise((r) => setTimeout(r, 35));  // (it restarts meanwhile)
    fake.plug();
    await new Promise((r) => setTimeout(r, 0));
    let again;
    try {
      again = await install(fake, nwa, Object.assign({}, keep, { noted, also }));
      await again.back;
    } catch (e) { bad(at + ', then again: ' + e.code + ' ' + e.message); break; }
    const listed = fake.apps().map((a) => a.name).join('|');
    if (listed !== t.apps.join('|')) { bad(at + ', then again: the apps are ' + listed); break; }
    if (again.at !== t.at) bad(at + ', then again: NumPlay at ' + hex(again.at));
    whole(fake, want, at + ', then again');
    if (!same(fake.flashAt(t.at, want[t.at][0].length), want[t.at][0])) bad(at + ', then again: not the new NumPlay');
    if (fileNames(fake) !== SAVED) bad(at + ', then again: files ' + fileNames(fake));
    if (n === 5999) bad(label + ': never went through');
  }
  return moments;
}

(async () => {
  const small = (await I.link(NWA('small'), { ram: { start: 0x24010000, end: 0x24030000 }, trampoline: 0x90010400 }, 0x90200000, 0x903F0000, run, EADK)).length;
  const big = (await I.link(NWA('big'), { ram: { start: 0x24010000, end: 0x24030000 }, trampoline: 0x90010400 }, 0x90200000, 0x903F0000, run, EADK)).length;
  const up = (n) => Math.ceil(n / 0x10000) * 0x10000;
  console.log('install.js (apps of ' + small + ' and ' + big + ' bytes)');
  let kinds = 0;
  const kind = async (label, o, t) => { kinds++; return check(label, o, t); };

  // on each calculator and software: nothing there, its copy replaced, an app kept before it
  await kind('N0120 26.3, nothing installed', { model: 'N0120', version: '26.3.0', appsStart: 0x90180000, appsEnd: 0x903F0000 }, { apps: ['NumPlay'], at: 0x90180000 });
  await kind('N0110 25, its copy replaced', { model: 'N0110', apps: [{ name: 'NumPlay', size: 300000 }] }, { apps: ['NumPlay'], at: 0x90200000 });
  await kind('N0115 26.4.1 in slot B', { model: 'N0115', version: '26.4.1', running: 'B', slots: 2, appsStart: 0x90580000, appsEnd: 0x907F0000, apps: [{ name: 'NumPlay', size: 90000 }] }, { apps: ['NumPlay'], at: 0x90580000 });
  await kind('N0120 slot B, NumWorks-signed', { model: 'N0120', running: 'B', slots: 2, flashName: '@Flash/0x90000000/08*004Kg,01*032Kg,63*064Kg/0x90430000/61*064Kg' }, { apps: ['NumPlay'], at: 0x90600000 });
  await kind('N0110, older header (no device name)', { model: 'N0110', header: 'short', version: '19.3.0' }, { apps: ['NumPlay'], at: 0x90200000 });
  await kind('no slot info', { model: 'N0110', slot: false }, { apps: ['NumPlay'], at: 0x90200000 });
  await kind('an app before its copy', { apps: [{ name: 'KhiCAS', size: 200000 }, { name: 'NumPlay', size: 400000 }] }, { apps: ['KhiCAS', 'NumPlay'], at: 0x90240000 });
  await kind('an app after its copy, room enough', { apps: [{ name: 'NumPlay', size: 300000 }, { name: 'Pong', size: 30000 }] }, { apps: ['NumPlay', 'Pong'], at: 0x90200000, size: 0x50000, limit: 0x90250000 });
  await kind('its copy with .data past its size, an app after it unlisted', { apps: [{ name: 'NumPlay', size: 300000, extra: 70000 }, { name: 'Pong', size: 30000 }] }, { apps: ['NumPlay'], at: 0x90200000 });
  await kind('the discreet version replaced', { apps: [{ name: 'Pong', size: 30000 }, { name: 'Matrices', size: 500000 }] }, { apps: ['Pong', 'NumPlay'], at: 0x90210000 });
  await kind('as Matrices', { apps: [{ name: 'NumPlay', size: 500000 }] }, { nwa: 'Matrices', apps: ['Matrices'], at: 0x90200000 });
  await kind('two copies, the last one goes', { apps: [{ name: 'NumPlay', size: 300000 }, { name: 'Matrices', size: 300000 }] }, { apps: ['NumPlay'], at: 0x90200000 });
  await kind('an old app past the last one', { apps: [{ name: 'NumPlay', size: 600000 }], raw: [{ at: 0x90200000 + up(small), bytes: Uint8Array.of(0xBA, 0xBE, 0xC0, 0xDE, 0, 0, 0, 0, 32, 0, 0, 0) }] }, { apps: ['NumPlay'], at: 0x90200000 });
  await kind('Upsilon in slot A, its archive of apps', { model: 'N0110', software: 'upsilon', appsStart: 0x90160000, archive: true }, { apps: ['NumPlay'], at: 0x90160000, saves: 'kept' });
  await kind('Upsilon in slot B', { model: 'N0115', software: 'upsilon', running: 'B', slots: 2, appsStart: 0x90560000 }, { apps: ['NumPlay'], at: 0x90560000, saves: 'kept' });
  await kind('back with its files', { leave: 'keep' }, { apps: ['NumPlay'], saves: 'kept' });
  await kind("not back", { leave: 'stay' }, { apps: ['NumPlay'], saves: 'unknown', more: { wait: 300 } });
  console.log('  installed on ' + kinds + ' kinds of calculator, software and apps: the apps before kept untouched, those after when it fits, the files put back');

  // refused, nothing written
  let refusals = 0;
  const no = async (label, o, t) => { refusals++; return check(label, o, t); };
  await no('an N0100', { model: 'N0100' }, { refused: 'software' });
  await no('Omega', { software: 'omega' }, { refused: 'software' });
  await no('a software too old', { header: 'old' }, { refused: 'software' });
  await no('Upsilon, the games too big for its RAM', { software: 'upsilon' }, { refused: 'upsilon', more: { upsilon: false } });
  await no('exam mode', { hidden: 4000 }, { refused: 'exam' });
  await no("files that aren't a list", {}, { refused: 'files', prepare: (fake) => fake.setList(new Uint8Array(42 * 1024).fill(7)) });
  await no('the flash not writable', { flashName: '@Flash/0x90030000/61*064Ka' }, { refused: 'locked' });
  await no('too big', { appsEnd: 0x90200000 + up(big) - 0x10000 }, { nwa: 'big', refused: 'room' });
  await no('an app after its copy, no room', { apps: [{ name: 'NumPlay', size: 30000 }, { name: 'Pong', size: 30000 }] }, { nwa: 'big', refused: 'apps' });
  await no('another app filling the area', { appsEnd: 0x90300000, apps: [{ name: 'KhiCAS', size: 0xF0000 }] }, { nwa: 'big', refused: 'apps' });
  await no("an app's .data past its size, where NumPlay would go", { apps: [{ name: 'Pong', size: 0x10000 - 100, extra: 5000 }] }, { refused: 'apps' });
  await no('a copy between two apps', { apps: [{ name: 'NumPlay', size: 30000 }, { name: 'Pong', size: 30000 }, { name: 'Matrices', size: 30000 }, { name: 'Tetris', size: 30000 }] }, { refused: 'apps' });
  {
    // writes the calculator says it did but didn't: no app, refused
    const fake = new FakeCalculator({ flash: true, files: FILES, apps: [{ name: 'Pong', size: 30000 }] });
    const calc = await U.ask(fake.usb);
    fake.dropWrites = true;
    let e = null;
    try { await I.install(calc, NWA('small'), { run, eadk: EADK, upsilon: true }); } catch (x) { e = x; }
    if (!e || e.code !== 'changed') bad("writes that don't happen: " + (e ? e.code : 'installed'));
    if (fake.apps().map((a) => a.name).join() !== 'Pong') bad("writes that don't happen: the apps are " + fake.apps().map((a) => a.name).join());
    if (fake.left) bad("writes that don't happen: left DFU");
    refusals++;
  }
  console.log('  ' + refusals + " things that can't be done safely refused, nothing written");

  // the cable pulled at every moment
  let moments = 0;
  moments += await cable('nothing installed', {}, { apps: ['NumPlay'], at: 0x90200000 });
  moments += await cable('an app before and after its copy', { apps: [{ name: 'Pong', size: 30000 }, { name: 'NumPlay', size: 200000 }, { name: 'Tetris', size: 20000 }] },
    { apps: ['Pong', 'NumPlay', 'Tetris'], at: 0x90210000, size: up(200000), limit: 0x90210000 + up(200000) });
  console.log('  the cable pulled at ' + moments + ' moments: every app listed is whole, the files stay, and the install again keeps the other apps');

  // tests/install/calculator.js, the check on a real calculator, on fake ones
  {
    const C = require('./calculator.js'), os = require('os'), tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'npcalc-'));
    const o = { dir: tmp, wait: 3000, say: () => {} }, app = path.join(DIR, 'small.nwa'), note = path.join(tmp, 'install note.json');
    const three = { apps: [{ name: 'Pong', size: 30000 }, { name: 'NumPlay', size: 200000 }, { name: 'Tetris', size: 20000 }] };
    const fresh = (more) => { const f = new FakeCalculator(Object.assign({ flash: true, files: FILES }, three, more)); f.authorise(); return f; };
    const names = (fake) => fake.apps().map((a) => a.name).join();
    try {
      let fake = new FakeCalculator(Object.assign({ flash: true, files: FILES }, three)), e = null;
      try { await C.main(fake.usb, [app], o); } catch (x) { e = x; }
      if (!e || e.exit !== 2) bad("calculator.js: a calculator that isn't on its connected screen not refused");
      fake = fresh();
      const area = fake.flashAt(fake.appsStart, fake.appsEnd - fake.appsStart);
      const r = await C.main(fake.usb, [app], o);
      if (!r.plan || r.plan.at !== 0x90210000 || r.plan.keep.map((a) => a.name).join() !== 'Pong,Tetris') bad('calculator.js: the plan read');
      if (!same(fake.flashAt(fake.appsStart, area.length), area) || fs.readdirSync(tmp).length) bad('calculator.js: reads only, but something was written');
      const w = await C.main(fake.usb, [app, '--write'], o);
      if (fake.crashed || names(fake) !== 'Pong,NumPlay,Tetris' || fileNames(fake) !== SAVED || w.back.saves !== 'put back') bad('calculator.js --write: ' + (fake.crashed || names(fake) + ', ' + fileNames(fake)));
      if (fs.readdirSync(tmp).filter((f) => /^(app area|files|NumPlay saves) /.test(f)).length !== 3 || fs.existsSync(note)) bad('calculator.js --write: what it keeps');
      fake = fresh();
      e = null;
      try { await C.main(fake.usb, [app, '--write'], Object.assign({}, o, { say: (l) => { if (/write 50%/.test(l)) fake.unplug(); } })); } catch (x) { e = x; }
      if (!e || e.code !== 'gone' || !fs.existsSync(note)) bad('calculator.js --write, the cable pulled: ' + (e ? e.code : 'not stopped'));
      fake.plug();
      await C.main(fake.usb, [app, '--write'], o);
      if (fake.crashed || names(fake) !== 'Pong,NumPlay,Tetris' || fileNames(fake) !== SAVED || fs.existsSync(note)) bad('calculator.js --write again: ' + (fake.crashed || names(fake)));
    } catch (x) { bad('calculator.js: ' + x.message); } finally { fs.rmSync(tmp, { recursive: true, force: true }); }
    console.log('  tests/install/calculator.js on fake calculators: reads only, installs and reads back, stops when the cable is pulled');
  }

  if (failures) { console.log(failures + ' failures'); process.exit(1); }
})().catch((e) => { console.error(e); process.exit(1); });
