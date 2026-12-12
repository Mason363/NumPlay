/* NumPlay Studio: NumPlay installed straight on the calculator over USB (usb.js), where the browser has WebUSB.
 *
 * What NumWorks' installer does (my.numworks.com/apps and nwlink, read from their code): each app linked where it
 * goes, with its start code (eadk.o) and the addresses the software's header gives (the app area, the RAM apps get,
 * the trampoline); the apps one after the other from the app area's start, each padded to 64 KiB, then 64 KiB of
 * 0xFF; every sector under them erased, all of it written, then DFU left at the app area's start. It replaces every
 * app there was, and the calculator's files go when it restarts after.
 * The same here, with these differences:
 * - the start code is NumPlay's own (ld/eadk.s, GPL), the link script too (SCRIPT), giving the same layout;
 * - the apps before NumPlay's place stay, untouched. NumPlay goes where a copy of it was (an app of its name, or of
 *   the names given), or after the last app. An app after that place stays when NumPlay fits before it (the size in
 *   NumPlay's header then reaches it, so the software's list goes on to it); if not, nothing is done;
 * - the app's first 4 bytes, its magic, are written last, once every other byte reads back right: an install cut
 *   short is no app at all, never half of one that resets the calculator when opened. The rest of its header is
 *   there already and says where the apps after it are, so the next install keeps them;
 * - nothing outside the app area is written (usb.js refuses it too), nor what the flash's setting doesn't let be
 *   erased and written, nor past the slot the software runs from (Upsilon's header says its area goes on over the
 *   other one), nor over Upsilon's archive of other apps;
 * - the files are read first (for the page's backup) and put back when the calculator comes back without them.
 * For Epsilon 16 and up and Upsilon (from June 2026: before, its header doesn't say where apps go); not the N0100,
 * Omega (no .nwa apps), exam mode (apps are hidden), or a calculator whose files can't be read.
 *
 * Errors are Errors with a code: usb.js's, and software (not a software this installs on), upsilon (the games need
 * more RAM than Upsilon gives), exam, files, locked (the software doesn't let the app area be written), room (it
 * doesn't fit), apps (other apps in the way: e.apps their names), link (the app couldn't be linked), changed (what
 * was written isn't what is there). */
'use strict';
(function (root) {
  const node = typeof module === 'object' && module.exports;
  const U = node ? require('./usb.js') : root.npUsb;
  const S = node ? require('./saves.js') : root.npSaves;
  const APP = 0xDEC0BEBA, NONE = 0xFFFFFFFF;  // an app's magic; erased flash
  const SECTOR = 0x10000, BLOCK = 2048;       // the app area's sector, the most one transfer carries
  const FLASH = 0x90000000, SLOT = 0x400000;  // the external flash, two slots of a software each
  const ARCHIVE = 0x90200000;                 // Upsilon's archive of other apps, when there is one
  const NAMES = ['NumPlay', 'Matrices', ' '];  // NumPlay's names, its discreet versions' too: the page replaces them

  // Epsilon's app format (ion/include/ion/external_apps.h): a header of 8 words (magic, API level, name, icon size,
  // icon, entry point, size, magic; offsets from the app's start), then the name, the icon, the code and read-only
  // data; .data's first values after them, copied to RAM by the start code.
  const SCRIPT = `/* an app installed at @FLASH@ (NumPlay Studio's install.js) */
MEMORY {
  FLASH (rx) : ORIGIN = @FLASH@, LENGTH = @FLASH_LENGTH@
  RAM (rwx) : ORIGIN = @RAM@, LENGTH = @RAM_LENGTH@
}
ENTRY(_start);
_userland_trampoline_address = @TRAMPOLINE@;
SECTIONS {
  .eadk_app_info ORIGIN(FLASH) : {
    LONG(0xDEC0BEBA);
    KEEP(*(.rodata.eadk_api_level))
    LONG(ADDR(.rodata.eadk_app_name) - ORIGIN(FLASH));
    LONG(SIZEOF(.rodata.eadk_app_icon));
    LONG(ADDR(.rodata.eadk_app_icon) - ORIGIN(FLASH));
    LONG(_start - ORIGIN(FLASH));
    LONG(_eadk_app_end - ORIGIN(FLASH));
    LONG(0xDEC0BEBA);
  } >FLASH
  .rodata.eadk_app_name : { KEEP(*(.rodata.eadk_app_name)) } >FLASH
  .rodata.eadk_app_icon : { KEEP(*(.rodata.eadk_app_icon)) } >FLASH
  .text : { . = ALIGN(4); *(.text) *(.text.*) } >FLASH
  .rodata : { *(.rodata) *(.rodata.*) _eadk_app_end = .; } >FLASH
  .data : {
    . = ALIGN(4);
    _data_section_start_flash = LOADADDR(.data);
    _data_section_start_ram = .;
    *(.data) *(.data.*)
    _data_section_end_ram = .;
  } >RAM AT>FLASH
  .bss : { . = ALIGN(4); _bss_section_start_ram = .; *(.bss) *(.bss.*) _bss_section_end_ram = .; } >RAM
  .heap : { _heap_start = .; . = ORIGIN(RAM) + LENGTH(RAM); _heap_end = .; } >RAM
}
ASSERT(SIZEOF(.eadk_app_info) == 32, "no API level (.rodata.eadk_api_level)");
ASSERT(SIZEOF(.rodata.eadk_app_name) > 0, "no name (.rodata.eadk_app_name)");
ASSERT(SIZEOF(.rodata.eadk_app_icon) > 0, "no icon (.rodata.eadk_app_icon)");
`;

  const fail = (code, message, extra) => Object.assign(new Error(message), { code }, extra);
  const rd32 = (b, p) => (b[p] | b[p + 1] << 8 | b[p + 2] << 16 | b[p + 3] << 24) >>> 0;
  const wr32 = (b, p, v) => { b[p] = v & 255; b[p + 1] = v >>> 8 & 255; b[p + 2] = v >>> 16 & 255; b[p + 3] = v >>> 24 & 255; };
  const hex = (n) => '0x' + (n >>> 0).toString(16).toUpperCase().padStart(8, '0');
  const up = (a) => Math.ceil(a / SECTOR) * SECTOR;
  const blank = (b) => { for (let i = 0; i < b.length; i++) if (b[i] !== 0xFF) return false; return true; };
  const mb = (n) => (n / 1048576).toFixed(2) + ' MB';
  const named = (names) => names.map((n) => (n.trim() ? n : 'an app with no name')).join(', ');

  // ------------------------------------------------------------------ where apps go
  // The flash's sectors as its setting names them ("@Flash/0x90030000/61*064Kg,64*064Kg": from that address, 61 then
  // 64 sectors of 64 KiB; g: they may be read, erased and written): [{ at, size, writable }]
  function sectors(name) {
    const out = [], parts = String(name || '').trim().split('/');
    if (!/^@/.test(parts[0]) || parts.length < 3 || parts.length % 2 !== 1) return [];
    for (let i = 1; i < parts.length; i += 2) {
      if (!/^0x[0-9a-f]{1,8}$/i.test(parts[i])) return [];
      let at = parseInt(parts[i], 16);
      for (const g of parts[i + 1].split(',')) {
        const x = /^(\d+)\*(\d+)([ KM])([a-g])$/i.exec(g.trim());
        if (!x) return [];
        const n = +x[2] * (x[3] === 'M' ? 1048576 : x[3] === 'K' ? 1024 : 1);
        for (let k = 0; k < +x[1]; k++, at += n) out.push({ at, size: n, writable: /[fg]/i.test(x[4]) });
      }
    }
    return out;
  }
  // The app area this page may write: the header's, as far as the flash's setting lets it be erased and written in
  // sectors of 64 KiB; on Upsilon, in its own slot, and before its archive (archive: whether there is one). null: none.
  function area(fw, layout, archive) {
    let { start, end } = fw.apps;
    if (fw.upsilon) {
      end = Math.min(end, FLASH + Math.floor((fw.at - FLASH) / SLOT) * SLOT + SLOT);
      if (archive && start < ARCHIVE) end = Math.min(end, ARCHIVE);
    }
    const secs = sectors(layout);
    let at = start;
    while (at < end) {
      const s = secs.find((x) => at >= x.at && at < x.at + x.size);
      if (!s || !s.writable || s.at !== at || s.size !== SECTOR) break;
      at += SECTOR;
    }
    return at > start ? { start, end: at } : null;
  }

  // The apps on the calculator, as its software lists them (Epsilon's external_apps.cpp, Upsilon's
  // apps/external/nwa.cpp): from the app area's start, an app where the first word is its magic (on Upsilon, the last
  // of its header's too), the next one at its size rounded up to 64 KiB. Where that stops, an install of this page's
  // that was cut short (its header but the magic) counts too, unfinished, and so do the apps after it.
  // [{ at, size, name, unfinished }]
  async function apps(read, fw, from) {
    const out = [], end = fw.apps.end;
    for (let a = from || fw.apps.start, k = 0; k < 256 && a + 32 <= end; k++) {
      const h = await read(a, 32), w0 = rd32(h, 0), w7 = rd32(h, 28), size = rd32(h, 24), name = rd32(h, 8);
      const app = w0 === APP && (!fw.upsilon || w7 === APP), unfinished = w0 === NONE && w7 === APP;
      if (!app && !unfinished) break;
      if (unfinished && (!size || a + size > end || name < 32 || name >= size)) break;
      let n = '';
      if (name >= 32 && a + name + 1 <= end) {
        const b = await read(a + name, Math.min(64, end - a - name));
        for (let i = 0; i < b.length && b[i]; i++) n += String.fromCharCode(b[i]);
      }
      out.push({ at: a, size, name: n, unfinished });
      const next = up(a + size);
      if (next <= a) break;  // (a size of 0: the software would loop there)
      a = next;
    }
    return out;
  }

  // Where the new app goes (n bytes; size: its header's), and what happens to the apps there are: the first app it
  // replaces (one of names, or unfinished) gives its place, else it goes after the last (free: the first sector past
  // all of that one's bytes). The apps before stay; the ones after stay if it fits before them; copies at the end
  // go. { at, size: its header's (reaching the next app that stays), limit, keep, gone, last }, or an Error.
  function plan(ar, list, n, size, names, free) {
    const copy = (a) => a.unfinished || names.includes(a.name);
    const k = list.findIndex(copy);
    if (k < 0) {
      const at = list.length ? free : ar.start;
      if (at + n > ar.end) {
        if (!list.length) throw fail('room', "NumPlay is " + mb(n) + " and the calculator has room for " + mb(ar.end - ar.start) + '.');
        const others = list.map((a) => a.name);
        throw fail('apps', (others.length === 1 ? (others[0].trim() || 'An app with no name') + ' leaves' : 'Its other apps (' + named(others) + ') leave') + ' no room for NumPlay.', { apps: others });
      }
      return { at, size: Math.max(size, n), limit: ar.end, keep: list.slice(), gone: [], last: true };
    }
    const at = list[k].at, after = list.slice(k + 1);
    let j = after.length;
    while (j > 0 && copy(after[j - 1])) j--;
    const stay = after.slice(0, j), gone = [list[k]].concat(after.slice(j));
    if (stay.some(copy)) {
      const others = stay.filter((a) => !copy(a)).map((a) => a.name);
      throw fail('apps', 'NumPlay is on the calculator twice, with ' + named(others) + ' in between.', { apps: others });
    }
    if (stay.length) {
      const limit = Math.min(stay[0].at, ar.end);
      if (at + n > limit) {
        const others = stay.map((a) => a.name);
        throw fail('apps', (others.length === 1 ? (others[0].trim() || 'An app with no name') + ', after it, leaves' : named(others) + ', after it, leave') + ' no room for this NumPlay.', { apps: others });
      }
      return { at, size: stay[0].at - at, limit, keep: list.slice(0, k).concat(stay), gone, last: false };
    }
    if (at + n > ar.end) throw fail('room', "NumPlay is " + mb(n) + " and the calculator has room for " + mb(ar.end - at) + '.');
    return { at, size: Math.max(size, n), limit: ar.end, keep: list.slice(0, k), gone, last: true };
  }

  // ------------------------------------------------------------------ linking
  // nwa (the .nwa: a relocatable ELF) linked at `at`, the flash up to `end` its own, as NumWorks' installer does:
  // ld --gc-sections --allow-multiple-definition eadk.o app.nwa, then objcopy -O binary. run(tool, args, files) runs
  // ld or objcopy (ld.wasm, objcopy.wasm) and resolves to { code, log, file(name) }.
  async function link(nwa, fw, at, end, run, eadk) {
    const script = SCRIPT.replace(/@FLASH@/g, hex(at)).replace('@FLASH_LENGTH@', hex(end - at)).replace('@RAM@', hex(fw.ram.start))
      .replace('@RAM_LENGTH@', hex(fw.ram.end - fw.ram.start)).replace('@TRAMPOLINE@', hex(fw.trampoline));
    const l = await run('ld', ['--script', 'linker.ld', '--gc-sections', '--allow-multiple-definition', 'eadk.o', 'app.nwa', '--output', 'app.elf'],
      { 'linker.ld': script, 'eadk.o': eadk, 'app.nwa': nwa });
    if (l.code) throw fail(/overflow/.test(l.log) ? 'room' : 'link', /RAM' overflowed/.test(l.log) ? "NumPlay needs more RAM than this calculator's software gives apps." :
      /FLASH' overflowed/.test(l.log) ? "NumPlay doesn't fit the calculator." : "NumPlay couldn't be made for this calculator: " + l.log.trim());
    const o = await run('objcopy', ['--output-target', 'binary', 'app.elf', 'app.bin'], { 'app.elf': l.file('app.elf') });
    if (o.code) throw fail('link', "NumPlay couldn't be made for this calculator: " + o.log.trim());
    const bin = new Uint8Array(o.file('app.bin'));
    if (bin.length < 64 || rd32(bin, 0) !== APP || rd32(bin, 28) !== APP) throw fail('link', "NumPlay couldn't be made for this calculator.");
    return bin;
  }
  // an app's name, from its linked bytes
  function nameOf(bin) {
    let n = '';
    for (let i = rd32(bin, 8); i < bin.length && bin[i] && n.length < 64; i++) n += String.fromCharCode(bin[i]);
    return n;
  }

  // ------------------------------------------------------------------ installing
  // calc: an open calculator (usb.js); nwa: the app. opt: { run, eadk (ld/eadk.o's bytes), replace (more names of
  // copies to replace), upsilon (whether the app runs on Upsilon's RAM), planned(what) (called with what would be
  // written where, { area, at, size, limit, last, keep, gone, clear, name, bytes }, before anything is: throwing stops
  // it there, as tests/install/calculator.js does), files(before) (called with the calculator's files, before
  // anything is written: the page keeps them as a backup), note(record) (called with what an install cut short leaves
  // to know, before anything is written, and null once it is all written: noted gives it back to the next install),
  // also (files an install before didn't get to put back), progress({ phase, done, total }) (phase check: what is
  // there; write and verify: done of total bytes; leave), usb and wait (navigator.usb, and how long to wait for the
  // calculator to come back, in ms: Infinity, the page's; Epsilon comes back with its files back to its defaults, and
  // answers USB only once it is plugged in again or back on its home screen) }.
  // Resolves, once NumPlay is on the calculator and DFU left, to { at, size, name, kept, replaced, files, back }:
  // files, the ones to put back; back resolves when the calculator is back (at once with none to put back), to
  // { saves: 'kept' | 'put back' | 'unknown', put: [names] }.
  async function install(calc, nwa, opt) {
    opt = opt || {};
    const progress = opt.progress || (() => {});
    const fw = calc.firmware;
    if (calc.omega) throw fail('software', "Omega can't run apps like NumPlay. Install Epsilon or Upsilon on it first.");
    if (!fw) throw fail('software', "This calculator's software can't take apps like NumPlay. Update it at numworks.com.");
    if (fw.upsilon && !opt.upsilon) throw fail('upsilon', 'Some of these games need more RAM than Upsilon gives apps.');
    progress({ phase: 'check', done: 0, total: 1 });
    const read = (a, n) => calc.flash.read(a, n);
    const archive = fw.upsilon && fw.apps.start < ARCHIVE && fw.apps.end > ARCHIVE && isArchive(await read(ARCHIVE, 512));
    const ar = area(fw, calc.layout, archive);
    if (!ar) throw fail('locked', "This calculator's software doesn't let apps be written over USB.");

    // its files (an install restarts the calculator, which empties them: they are put back after)
    const st = await calc.files();
    if (!st.files) throw fail('files', "The calculator's files can't be read, so they couldn't be put back after. Nothing was written.");
    if (st.room !== calc.size) throw fail('exam', 'The calculator is in exam mode, which hides apps. Nothing was written.');
    const before = S.keep(st.list);

    // what is there, and where NumPlay goes. An install cut short before its header was written (noted: the page's
    // note of it) still has the apps after its place: they count, if they are where the note says.
    const there = await apps(read, fw);
    const noted = opt.noted;
    if (noted && noted.serial === calc.serial && noted.size > 0) {
      const last = there[there.length - 1], next = last ? up(last.at + last.size) : fw.apps.start;
      const h = await read(noted.at, 32);
      if (next === noted.at && rd32(h, 0) !== APP && !(rd32(h, 0) === NONE && rd32(h, 28) === APP)) {
        const rest = await apps(read, fw, up(noted.at + noted.size));
        if (rest.length && !rest[0].unfinished) there.push({ at: noted.at, size: noted.size, name: noted.name, unfinished: true }, ...rest);
      }
    }
    let bin = await link(nwa, fw, ar.start, ar.end, opt.run, opt.eadk);
    const name = nameOf(bin), names = [name].concat(opt.replace || []);
    let free = ar.start;
    if (there.length && !there.some((a) => a.unfinished || names.includes(a.name))) {
      // after the last app; but past its size there may be more of it (NumWorks' installer puts .data's first values
      // there, and the software's list then ends at it): not written over
      const last = there[there.length - 1];
      free = up(last.at + last.size);
      if (free < ar.end && !blank(await read(free, SECTOR)))
        throw fail('apps', (last.name.trim() || 'An app with no name') + ' leaves no room for NumPlay after it.', { apps: [last.name] });
    }
    let p = plan(ar, there, bin.length, rd32(bin, 24), names, free);
    if (p.at !== ar.start || p.limit !== ar.end) {
      const again = await link(nwa, fw, p.at, p.limit, opt.run, opt.eadk);
      if (again.length !== bin.length) throw fail('link', "NumPlay couldn't be made for this calculator.");
      bin = again;
    }
    bin = bin.slice();
    wr32(bin, 24, p.size);  // (its size reaches the next app that stays)
    // what comes after it, when it is the last, mustn't look like an app (or an unfinished one): its sector erased
    const after = p.last ? up(p.at + p.size) : 0;
    let clear = false;
    if (p.last && after + 32 <= fw.apps.end) {
      const h = await read(after, 32);
      clear = rd32(h, 0) === APP || (rd32(h, 0) === NONE && rd32(h, 28) === APP);
      if (clear && after + SECTOR > ar.end) throw fail('apps', "Something after NumPlay's place on the calculator can't be cleared. Nothing was written.");
    }
    if (opt.planned) await opt.planned({ area: ar, at: p.at, size: p.size, limit: p.limit, last: p.last, keep: p.keep, gone: p.gone, clear: clear ? after : 0, name, bytes: bin });
    if (opt.files) await opt.files(before, calc);
    if (opt.note) opt.note({ serial: calc.serial, at: p.at, size: p.size, name });

    // written: sector by sector, erased then written (blocks of 0xFF are erased already), all but the magic
    const n = bin.length, end = up(p.at + n), body = bin.slice();
    body.fill(0xFF, 0, 4);
    let written = 0;
    const put = async (s) => {
      await calc.flash.erase(s);
      for (let a = s; a < Math.min(s + SECTOR, p.at + n); a += BLOCK) {
        const b = body.subarray(a - p.at, Math.min(a - p.at + BLOCK, n));
        if (!blank(b)) await calc.flash.write(a, b);
        written = Math.min(n, written + b.length);
        progress({ phase: 'write', done: written, total: n });
      }
    };
    for (let s = p.at; s < end; s += SECTOR) await put(s);
    if (clear) await calc.flash.erase(after);
    // read back; a sector that isn't right is written again (twice at most)
    for (let s = p.at, tries = 0; s < end;) {
      const got = await read(s, Math.min(SECTOR, p.at + n - s));
      progress({ phase: 'verify', done: Math.min(n, s + got.length - p.at), total: n });
      if (S.same(got, body.subarray(s - p.at, s - p.at + got.length))) { s += SECTOR; tries = 0; continue; }
      if (++tries > 2) throw fail('changed', "NumPlay didn't write right. Unplug the calculator, plug it back in and try again.");
      await put(s);
    }
    if (clear && !blank(await read(after, 32))) throw fail('changed', "NumPlay didn't write right. Unplug the calculator, plug it back in and try again.");
    // the magic: now it is an app
    await calc.flash.write(p.at, bin.subarray(0, 4));
    if (!S.same(await read(p.at, 32), bin.subarray(0, 32))) throw fail('changed', "NumPlay didn't write right. Unplug the calculator, plug it back in and try again.");
    // and the software lists what it should: the apps that stay, NumPlay in its place, nothing after the last
    const now = await apps(read, fw), want = p.keep.concat([{ at: p.at, name }]).sort((x, y) => x.at - y.at);
    if (now.length !== want.length || now.some((a, i) => a.unfinished || a.at !== want[i].at || a.name !== want[i].name))
      throw fail('changed', "The calculator doesn't list its apps as it should. Unplug it, plug it back in and try again.");

    if (opt.note) opt.note(null);
    progress({ phase: 'leave', done: n, total: n });
    const serial = calc.serial;
    await calc.flash.leave(fw.apps.start).catch((e) => { if (e.code !== 'gone') throw e; });
    await calc.close().catch(() => {});
    // the files to put back: these, and those an install before didn't get to put back (also)
    const back = before.concat((opt.also || []).filter((f) => !before.some((g) => g.name === f.name)));
    return {
      at: p.at, size: n, name, kept: p.keep.map((a) => a.name), replaced: p.gone.map((a) => a.name), files: back,
      back: opt.usb && back.length ? afterwards(opt.usb, serial, back, opt.wait || 120000) : Promise.resolve({ saves: back.length ? 'unknown' : 'kept', put: [] }),
    };
  }
  // Upsilon's archive of other apps (a tar file at 0x90200000, apps/external/archive.cpp's isSane)
  function isArchive(b) {
    const magic = 'ustar  \0';
    for (let i = 0; i < 8; i++) if (b[257 + i] !== magic.charCodeAt(i)) return false;
    return b[0] !== 0 && b[0] !== 0xFF;
  }

  // The calculator back on USB after the install (the same serial number), its files read: the ones it had before
  // and lost put back. { saves: 'kept' | 'put back' | 'unknown', put: [names] }
  async function afterwards(usb, serial, before, wait) {
    const until = Date.now() + wait;
    let wake = () => {};
    const plugged = () => wake();
    if (usb.addEventListener) usb.addEventListener('connect', plugged);
    try {
      while (Date.now() < until) {
        const got = await look(usb, serial, before);
        if (got) return got;
        // (looked for again now and then, and as soon as a calculator is plugged in)
        await new Promise((r) => { const t = setTimeout(r, Math.min(500, Math.max(0, until - Date.now()))); wake = () => { clearTimeout(t); r(); }; });
      }
      return { saves: 'unknown', put: [] };
    } finally {
      if (usb.removeEventListener) usb.removeEventListener('connect', plugged);
    }
  }
  // one look for it: null when it isn't there, or not ready yet
  async function look(usb, serial, before) {
    let device = null, calc = null;
    try { device = (await usb.getDevices()).find((d) => d.vendorId === U.VENDOR && d.productId === U.PRODUCT && (d.serialNumber || '') === serial); } catch (e) { /* (none) */ }
    if (!device) return null;
    try {
      calc = await U.open(device);
      return await putBack(calc, before);
    } catch (e) {
      return e.code === 'gone' || e.code === 'busy' || e.code === 'refused' ? null : { saves: 'unknown', put: [], error: e };
    } finally {
      if (calc) await calc.close().catch(() => {});
    }
  }
  // files (as saves.js keeps them) put back on an open calculator: those it lacks only, never over one it has.
  // { saves: 'kept' (none lacking) | 'put back' | 'unknown' (its files can't be read, or there's no room), put: [names] }
  async function putBack(calc, files) {
    const st = await calc.files();
    if (!st.files) return { saves: 'unknown', put: [] };
    const have = new Set(st.files.map((f) => f.name));
    const lost = files.filter((f) => !have.has(f.name) && S.okName(f.name));
    if (!lost.length) return { saves: 'kept', put: [] };
    const res = S.put(st.list, [{ write: lost }]);
    if (res.failed.length) return { saves: 'unknown', put: [] };
    await calc.change(st.list, res.after);
    return { saves: 'put back', put: lost.map((f) => f.name) };
  }

  const api = { NAMES, SCRIPT, SECTOR, sectors, area, apps, plan, link, nameOf, install, afterwards, putBack };
  if (node) module.exports = api;  // (Node, for the test)
  else root.npInstall = api;
})(this);
