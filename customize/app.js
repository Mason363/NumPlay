/* NumPlay Studio: pick games, add Retro-Go games and PICO-8 carts, and link a NumPlay.nwa of your own in the
 * browser, or pick the games for another calculator and download them as one zip. The kit (kit/, made by `make kit` and `make kit-langs`, tools/kit.py) holds the objects
 * the Makefile links NumPlay.nwa from; GNU ld and objcopy, built as WebAssembly (ld/), link them
 * here the same way. */
'use strict';
(() => {
  const KIT = 'kit/';
  const MEDIA = '../docs/media/';  // the games' clips (kit.json: previews/ or gallery/)
  const MiB = 1048576;
  // The calculator's space for apps (kit.json "spaces"): from where its software ends, 0x90200000 or, on Epsilon 26,
  // 0x90180000, to 0x903F0000; with Enlarged Extra Apps (nwagyu's Nwagra) on to the end of the flash, 0x90800000
  const SPACES = { std: 'Every NumWorks', e26: 'Epsilon 26', xl: 'Nwagra', xl26: 'Nwagra on Epsilon 26' };
  const XL_SPACE = 6 * MiB;  // (kits from before kit.json had spaces)
  const SYS = {
    1: { tag: 'GB', name: 'Game Boy', color: '#6d8a0c', shell: '#c9c9cf' },
    2: { tag: 'GBC', name: 'Game Boy Color', color: '#6a3fb5', shell: '#b9a6d8' },
    3: { tag: 'NES', name: 'NES', color: '#c43a2f', shell: '#d9d9de' },
    4: { tag: 'SMS', name: 'Master System', color: '#2f62c4', shell: '#cfd6e4' },
    5: { tag: 'GG', name: 'Game Gear', color: '#3b3b3b', shell: '#c8c8cc' },
    6: { tag: 'SG', name: 'SG-1000', color: '#c0392b', shell: '#2b2b2e' },
    7: { tag: 'COL', name: 'ColecoVision', color: '#2c3e50', shell: '#1d1d1f' },
    8: { tag: 'GW', name: 'Game & Watch', color: '#b8932e', shell: '#d8c8a0' },
    9: { tag: 'MD', name: 'Mega Drive', color: '#2d2d2d', shell: '#1a1a1c' },
  };
  const EXT = { gb: 1, gbc: 2, nes: 3, sms: 4, gg: 5, sg: 6, col: 7, gw: 8, md: 9, gen: 9, bin: 9, smd: 9 };
  const MD = 9;  // (Mega Drive games play in Retro-Go on its own: inside NumPlay, the RAM they need isn't there)
  const ROM_ENTRY = 52, ROM_HEAD = 12;
  const PRESETS = { 'NumPlay': ['NumPlay', 'NumPlay'], 'NumPlay-Invisible': ['Invisible', ' '], 'NumPlay-Matrices': ['Matrices', 'Matrices'] };
  const LANGS = { en: ['EN', 'English'], fr: ['FR', 'Français'], zh: ['中文', '中文'] };
  // launcher/src/settings.c's secrets, in order (NP_SECRET_*)
  const SECRETS = ['x,n,t key', 'var key', 'Toolbox key', 'π key', '√ key', 'Menu: Examples', 'Konami code'];
  let W = 320, H = 222;  // the screen below its status bar, in the calculator's pixels (CALCS: each one's)
  // The calculators the games are made for (platform/): the NumWorks, where they go in as one app linked here, and
  // the others, where each game is a file of its own (kit/ports: ports.json, then <target>/<file>) and they come as
  // one zip. Each one's picture (calcs/<id>-full.webp, 2000 pixels tall as calculator.webp is, its LCD cut out: pic, its
  // width and the LCD's left, top, right and bottom in it), its screen (in its pixels: where a game's picture goes) and
  // its space for games (in MB, about: what's free on one). How to install them: steps of text and [link, url] ('@zip':
  // the zip's name; that step isn't in its README)
  const CLIBS = 'https://github.com/CE-Programming/libraries/releases/latest';
  const TICONNECT = 'https://education.ti.com/en/products/computer-software/ti-connect-ce-sw';
  const CALCS = {
    numworks: { name: 'NumWorks' },
    ti84ce: {
      name: 'TI-84 Plus CE', models: 'and TI-83 Premium CE', zip: 'NumPlay-TI84CE.zip',
      pic: [859, 116.7, 148.2, 743, 622.2], screen: [320, 240], space: 3,  // (its archive: games run from there)
      steps: [['Unzip @zip'], ['Send ', ['clibs.8xg', CLIBS], ' and the games with ', ['TI Connect CE', TICONNECT]],
        ['Press prgm, pick a game, press enter']],
      warn: ['On OS 5.5 or newer, the games need ', ['arTIfiCE', 'https://yvantt.github.io/arTIfiCE/'], ' first.'],
    },
    nspire: {
      name: 'TI-Nspire CX', models: 'CX and CX II, with Ndless', zip: 'NumPlay-Nspire.zip',
      pic: [950, 130.6, 173.8, 813.5, 689.5], screen: [320, 240], space: 90,
      steps: [['Install ', ['Ndless', 'https://ndless.me'], ' on the calculator'], ['Unzip @zip'],
        ['Send the games with TI-Nspire Link'], ['Open a game from My Documents']],
    },
    'casio-cg': {
      name: 'Casio fx-CG50', models: 'and Graph 90+E', zip: 'NumPlay-CasioCG.zip',
      pic: [944, 94.5, 257.5, 848.5, 682.2], screen: [384, 216], space: 16,  // (its storage memory)
      steps: [['Unzip @zip'], ['Plug the calculator in and pick USB Flash on it'], ['Copy the games to it, then eject it'],
        ['Press MENU and pick a game']],
    },
  };

  // Game Boy games of your own on the TI-84 Plus CE and the TI-Nspire (roms.js makes them the files each takes): in
  // TI-Boy CE (tiboyce/: its release's files, sent with them, and its license) and in Retro-Go, which reads them all
  // into the calculator's memory as it starts, 8 MB of them at most (a guess: tools/nspire_emu.py lists that much, the
  // calculator's own free memory is unchecked)
  const TIBOY = { files: ['TIBOYCE.8xp', 'TIBoyDat.8xv', 'TIBoySkn.8xv'], bytes: 518 + 44120 + 7153 };
  const GB_RAM = 8 * MiB;

  const $ = (s) => document.querySelector(s);
  const el = (tag, cls, attrs) => {
    const e = document.createElement(tag);
    if (cls) e.className = cls;
    if (attrs) for (const [k, v] of Object.entries(attrs)) e.setAttribute(k, v);
    return e;
  };
  const align4 = (n) => (n + 3) & ~3;
  const hex = (s) => '#' + String(s).replace(/^0x/i, '').padStart(6, '0');
  const mix = (h, t) => {
    const n = parseInt(h.slice(1), 16), c = [n >> 16, (n >> 8) & 255, n & 255];
    return 'rgb(' + c.map((v) => Math.round(t > 0 ? v + (255 - v) * t : v * (1 + t))).join(',') + ')';
  };
  const size = (b) => b >= MiB ? (b / MiB).toFixed(2) + ' MB' : Math.max(1, Math.round(b / 1024)) + ' KB';
  const wait = (ms) => new Promise((r) => setTimeout(r, ms));
  const store = (k, v) => { try { if (v === undefined) return localStorage.getItem(k); localStorage.setItem(k, v); } catch (e) { return null; } return null; };

  let kit = null, rg = null, pk = null;  // (Retro-Go and NumPico: the games that take your files)
  let ports = null;        // kit/ports/ports.json: each other calculator's games, their files and sizes
  const kits = {};         // the kit of each language, loaded when picked
  const byId = {};
  const st = {
    picked: new Set(), order: [], roms: [], apps: [], carts: [], making: [], cap: 'std', lang: 'en',
    app: { icon: 'NumPlay', name: 'NumPlay', open: 'numplay', secret: 0, hint: true },
    calc: 'numworks', port: {},  // (the games picked for each other calculator)
    gb: { ti84ce: [], nspire: [] },  // (and the Game Boy games added there: { key, calc, g, name, sys, bytes, why, on, btn })
  };
  let custom = null;       // an icon of your own: { url, obj }
  let ownAccept = '', ownWhat = '';  // (what "Add game files" takes on the NumWorks, and says it takes)
  let romKey = 0, appKey = 0, cartKey = 0, gbKey = 0;

  // ------------------------------------------------------------------ sizes
  const spaces = () => kit.spaces && kit.spaces.length ? kit.spaces :
    [{ id: 'std', size: kit.appSpace }, { id: 'xl', size: kit.xlAppSpace || XL_SPACE }];
  const space = () => spaces().find((s) => s.id === st.cap) || spaces()[0];
  const nwCap = () => space().size;
  const capacity = () => (other() ? CALCS[st.calc].space * MiB : nwCap());  // (the calculator's, as you picked it)
  const nwagra = () => st.cap.startsWith('xl');
  const mb = (b) => +(b / MiB).toFixed(2) + ' MB';
  const langKit = () => kits[st.lang] || kit;
  const game = (id) => (langKit().byId || {})[id] || byId[id];  // (as the app's language has it)
  const flash = (id) => game(id).flash;
  // (a game's size, told in three: small under 100 KB, middle under 1 MB, big from 1 MB, over half the calculator;
  // from its own size, so it doesn't change with the language)
  const sizeOf = (id) => sizeBy(byId[id].flash);
  const sizeBy = (n) => (n >= MiB ? 'l' : n >= 100 * 1024 ? 'm' : 's');
  const big = (id) => sizeOf(id) === 'l';
  // (the mark under an icon: a line 3px under it, short for a small game, longer for a middle one, and for a big one
  // its whole bottom edge, wrapped part way up its round corners. In the icon button's own coordinates)
  const MARKS = { s: 'M22.5 64.5L32.5 64.5', m: 'M15.5 64.5L39.5 64.5', l: 'M-1.48 57.38A16.7 16.7 0 0 0 12.2 64.5L42.8 64.5A16.7 16.7 0 0 0 56.48 57.38' };
  function sizeMark(id, s = sizeOf(id)) {
    const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg'), path = document.createElementNS('http://www.w3.org/2000/svg', 'path');
    svg.setAttribute('class', 'sz');
    svg.setAttribute('viewBox', '0 0 55 64');
    svg.setAttribute('aria-hidden', 'true');
    path.setAttribute('d', MARKS[s]);
    svg.appendChild(path);
    return svg;
  }
  const romBytes = (r) => ROM_ENTRY + align4(r.bytes.length);
  const iconUrl = () => st.app.icon === 'custom' && custom ? custom.url : KIT + 'variants/' + st.app.icon + '.png';
  const ordered = () => st.order.filter((id) => st.picked.has(id));
  // NumPlay's own bytes: with the library functions NumPlay's games call, or only the launcher when it has big
  // games only (they bring their own)
  const own = (ids, roms) => {
    const k = langKit();
    return ids.some((id) => !byId[id].xl) || (rg && roms.length) ? k.base : k.baseAlone || k.base;
  };
  // what a NumPlay of these games (and Game Boy, NES and Sega games, and your own apps) takes
  // (NumPico's carts: its table's head, then each one, npPico.cartBytes)
  const cartsBytes = (carts) => 12 + carts.reduce((a, c) => a + npPico.cartBytes(c), 0);
  // Retro-Go on its own (with a Mega Drive game): its app and the games, nothing else
  const rgApp = () => (rg && (rg.appFlash || flash(rg.id))) + ROM_HEAD;
  const romsBytes = (roms) => roms.reduce((a, r) => a + romBytes(r), 0);
  function total(ids, roms = st.roms, apps = st.apps, carts = st.carts) {
    if (rg && roms.some((r) => r.sys === MD)) return rgApp() + romsBytes(roms);
    let n = own(ids, roms);
    for (const id of ids) n += flash(id);
    if (rg && roms.length) n += flash(rg.id) + ROM_HEAD + roms.reduce((a, r) => a + romBytes(r), 0);
    if (pk && carts.length) n += flash(pk.id) + cartsBytes(carts);
    return n + apps.reduce((a, x) => a + (x.media ? 0 : x.flash), 0) + filesBytes(apps.filter((x) => x.media));
  }
  // a big game too big to go beside the launcher in this space (kit.json "alone") goes on its own there,
  // as its own app: as if you installed just that game
  const alone = (id) => !!game(id).alone && own([id], []) + flash(id) > nwCap();
  // (one too big for this space even on its own, as FNAF World is but for Nwagra's 6 MB)
  const bigger = (id) => alone(id) && game(id).alone.size > nwCap();
  const solo = () => ordered().find(alone) || null;
  let before = null;  // your games while one of those is picked, back when it's taken out
  // what's on the calculator, each a block: on another one, the games picked for it, each its file's size
  const items = () => (other() ? portPicks().map((id) => ({ key: id, id, name: byId[id].title, bytes: portList()[id].size,
    color: hex(byId[id].top), icon: byId[id].icon ? KIT + 'icons/' + id + '.png' : null })).concat(gbItems()) : nwItems());
  function nwItems() {
    if (rgAlone())
      return [{ key: rg.id, id: rg.id, name: rg.title, bytes: rgApp(), color: hex(rg.top), icon: rg.icon ? KIT + 'icons/' + rg.id + '.png' : null }]
        .concat(st.roms.map((r) => ({ key: 'rom' + r.key, rom: r, name: r.name, bytes: romBytes(r), color: SYS[r.sys].color, tag: SYS[r.sys].tag })));
    const s = solo();
    if (s) {
      const g = byId[s];
      return [{ key: s, id: s, name: g.title, bytes: game(s).alone.size, color: hex(g.top), icon: g.icon ? KIT + 'icons/' + s + '.png' : null }];
    }
    const out = [{ key: '_core', name: st.app.name.trim() || 'NumPlay', bytes: own(ordered(), st.roms), color: '#3a3a3c', icon: iconUrl() }];
    for (const id of ordered()) {
      const g = byId[id];
      out.push({ key: id, id, name: g.title, bytes: flash(id), color: hex(g.top), icon: g.icon ? KIT + 'icons/' + id + '.png' : null });
    }
    if (rg && st.roms.length) {
      out.push({ key: rg.id, id: rg.id, name: rg.title, bytes: flash(rg.id) + ROM_HEAD, color: hex(rg.top), icon: rg.icon ? KIT + 'icons/' + rg.id + '.png' : null });
      for (const r of st.roms)
        out.push({ key: 'rom' + r.key, rom: r, name: r.name, bytes: romBytes(r), color: SYS[r.sys].color, tag: SYS[r.sys].tag });
    }
    if (pk && st.carts.length) {
      out.push({ key: pk.id, id: pk.id, name: pk.title, bytes: flash(pk.id) + 12, color: hex(pk.top), icon: pk.icon ? KIT + 'icons/' + pk.id + '.png' : null });
      for (const c of st.carts)
        out.push({ key: 'cart' + c.key, cart: c, name: c.title, bytes: npPico.cartBytes(c), color: '#ff004d', icon: c.url });
    }
    for (const a of st.apps) out.push({ key: 'app' + a.key, app: a, name: a.title, bytes: a.flash, color: hex(a.accent.toString(16)), icon: a.url });
    const files = st.apps.filter((x) => x.media);  // (and the viewer they're in)
    if (files.length) out.push({ key: '_files', name: 'NumView', bytes: filesBytes(files) - files.reduce((s, a) => s + a.flash, 0), color: '#3b4252' });
    return out;
  }
  const usedBytes = () => items().reduce((s, it) => s + it.bytes, 0);

  // ------------------------------------------------------------------ the squarified treemap
  function treemap(list, total) {
    const scale = W * H / total;
    let rest = list.slice().sort((a, b) => b.bytes - a.bytes).map((it) => ({ ...it, a: it.bytes * scale }));
    const worst = (row, side) => {
      const s = row.reduce((a, r) => a + r.a, 0), mx = Math.max(...row.map((r) => r.a)), mn = Math.min(...row.map((r) => r.a));
      return Math.max(side * side * mx / (s * s), (s * s) / (side * side * mn));
    };
    let rx = 0, ry = 0, rw = W, rh = H;
    const out = [];
    while (rest.length) {
      const side = Math.min(rw, rh);
      let row = [rest[0]], best = worst(row, side), i = 1;
      while (i < rest.length) {
        const next = row.concat([rest[i]]), w = worst(next, side);
        if (w > best) break;
        row = next; best = w; i++;
      }
      const sum = row.reduce((a, r) => a + r.a, 0);
      if (rw >= rh) {
        const cw = rh ? sum / rh : 0; let cy = ry;
        for (const r of row) { const ch = cw ? r.a / cw : 0; out.push({ ...r, x: rx, y: cy, w: cw, h: ch }); cy += ch; }
        rx += cw; rw -= cw;
      } else {
        const ch = rw ? sum / rw : 0; let cx = rx;
        for (const r of row) { const cw = ch ? r.a / ch : 0; out.push({ ...r, x: cx, y: ry, w: cw, h: ch }); cx += cw; }
        ry += ch; rh -= ch;
      }
      rest = rest.slice(row.length);
    }
    return out;
  }

  // ------------------------------------------------------------------ drawing
  const tiles = new Map(), buttons = new Map();
  let shelfOrder = [];  // every game: the small and middle ones first, then the big ones; as the kit ranks them, then as you leave them
  let shownUsed = 0, previewing = null;

  function render() {
    if (st.apps.some((x) => x.media)) filesApp().catch(() => {});  // (your files, linked again when they changed)
    const list = items(), cap = capacity();
    const used = list.reduce((s, it) => s + it.bytes, 0);
    const over = used > cap;

    // the screen
    const free = cap - used;
    const all = free > cap * 0.002 ? list.concat([{ key: '_free', name: 'Free', bytes: free, free: true }]) : list;
    const laid = treemap(all, Math.max(cap, used));
    const map = $('#map'), seen = new Set();
    laid.forEach((t) => {
      let e = tiles.get(t.key);
      const fresh = !e;
      if (fresh) {
        e = el('div', 'tile');
        if (t.icon) e.appendChild(el('img', '', { src: t.icon, alt: '', draggable: 'false' }));
        if (t.tag) e.appendChild(el('b')).textContent = t.tag;
        map.appendChild(e);
        tiles.set(t.key, e);
        if (t.id && buttons.has(t.id)) e.addEventListener('click', () => select(t.id, buttons.get(t.id)));
      }
      e.classList.toggle('free', !!t.free);
      e.style.left = (100 * t.x / W) + '%';
      e.style.top = (100 * t.y / H) + '%';
      e.style.width = (100 * t.w / W) + '%';
      e.style.height = (100 * t.h / H) + '%';
      e.style.cursor = t.id && buttons.has(t.id) ? 'pointer' : '';
      if (!t.free)
        e.style.background = 'radial-gradient(130% 130% at 30% 25%, ' + mix(t.color, 0.45) + ' 0%, ' + t.color + ' 45%, ' + mix(t.color, -0.55) + ' 100%)';
      const s = Math.min(t.w, t.h);
      const img = e.querySelector('img');
      if (img) {
        if (t.key === '_core' && img.getAttribute('src') !== t.icon) img.src = t.icon;
        img.style.width = (100 * Math.min(44, s * 0.62) / Math.max(t.w, 1)) + '%';
        img.style.opacity = s >= 13 ? 1 : 0;
      }
      const b = e.querySelector('b');
      if (b) b.style.opacity = s >= 14 ? 1 : 0;
      e.dataset.tip = (t.free ? 'Free' : t.name) + '|' + size(t.bytes);
      seen.add(t.key);
    });
    for (const [k, e] of tiles) if (!seen.has(k)) { e.remove(); tiles.delete(k); }

    $('#screen').classList.toggle('over', over);
    $('#screen').setAttribute('aria-label', 'Space on the calculator: ' + size(used) + ' of ' + size(cap) + ', each game a block its size');

    // the numbers
    shownUsed = used;
    if (!previewing) $('#status-line').textContent = restLine();
    $('#battery').style.width = 'calc(' + Math.min(100, 100 * used / cap) + '% - 2px)';
    if (other()) return renderPort(used, cap);

    // the icons: under each a mark of its size; gray when there is no room for it
    const s0 = solo(), picks = ordered();
    for (const [id, b] of buttons) {
      const on = st.picked.has(id);
      const no = !on && (alone(id) ? bigger(id) : !!s0 || total(picks.concat([id])) > cap);
      b.classList.toggle('on', on);
      b.setAttribute('aria-label', byId[id].title + (on ? ', in your NumPlay' : no ? ', no room' : ''));
      b.classList.toggle('nofit', no);
    }
    arrange();
    // (a game on its own has its own icon, name and language)
    const file = s0 ? game(s0).alone.file : rgAlone() ? 'RetroGo.nwa' : 'NumPlay.nwa';
    for (const c of [$('#app-link'), $('#lang-link')]) c.disabled = !!s0;
    $('#download').textContent = 'Download ' + file;
    $('#back-key').setAttribute('aria-label', 'Download ' + file);
    $('#back-key').dataset.tip = 'Download ' + file;
    renderOwn();
    words();
    save();
  }
  // The icons in their groups: yours, in the launcher's order, then the games and the big games as the kit ranks
  // them. What a change moves slides to its new place, the groups' names too; the one that changed group flies
  // there (flyToggle), or without that comes up in its place.
  let arranged = false, moving = null;
  function arrange() {
    const o = other(), mine = o ? portPicks() : ordered(), gb = gbs(), on = gb.filter((r) => r.on), n = mine.length + on.length;
    const rest = shelfOrder.filter((id) => !mine.includes(id)), bs = (ids) => ids.map((id) => buttons.get(id));
    // (your Game Boy games on another calculator: after your games, or under Your own when they're out. The other
    // calculators' aren't on the page)
    for (const t of Object.keys(st.gb)) if (t !== st.calc || !gbCalc()) for (const r of st.gb[t]) r.btn.remove();
    const want = [['#in', bs(mine).concat(on.map((r) => r.btn))], ['#small', bs(rest.filter((id) => !big(id)))], ['#big', bs(rest.filter(big))]];
    if (gb.length) want.push(['#in-more', gb.filter((r) => !r.on).map((r) => r.btn)]);
    const kids = (box) => [...$(box).children].filter((k) => box !== '#in-more' || k.classList.contains('gb'));
    const same = ([box, els]) => { const k = kids(box); return k.length === els.length && els.every((e, i) => k[i] === e); };
    // (the groups' names and counts, and what a search hides and shows: before anything is measured to slide)
    const heads = () => {
      $('#in-head').textContent = o ? 'Your games' : 'In your NumPlay';
      $('#n-in').textContent = n;
      $('#in-hint').hidden = o || n < 2;
      if (o) $('#n-own').textContent = gb.length - on.length || '';
      if (cleared && (n || cleared.calc !== st.calc)) { clearTimeout(cleared.timer); cleared = null; }  // (a game added since: no Undo)
      if (!cleared) { $('#clear').textContent = 'Clear'; $('#clear').hidden = !n; }
      searchApply();
    };
    const set = () => { for (const [box, els] of want) for (const e of els) $(box).appendChild(e); heads(); };
    if (want.every(same)) heads();
    else if (!arranged || dragging) set();
    else {
      slide(set);
      const b = moving;  // (it doesn't slide: it flies to its place, or comes up in it)
      if (b && b.animate && !still()) {
        if (b._slide) { b._slide.cancel(); b._slide = null; }
        if (landAt) b.animate([{ opacity: 0 }, { opacity: 0, offset: 0.999 }, { opacity: 1 }], { duration: landAt });
        else b.animate([{ transform: 'scale(0.3)', opacity: 0 }, { transform: 'none', opacity: 1 }], { duration: 300, delay: 120, easing: 'cubic-bezier(0.3, 1.45, 0.45, 1)', fill: 'backwards' });
      }
    }
    arranged = true;
  }

  // Clear: every game out of yours at once (this calculator's, on another), each back to its group. For a few seconds
  // after, the button is Undo, and puts them all back as they were
  let cleared = null;
  function clearAll() {
    const b = $('#clear');
    if (installing) return;
    stopArrival();
    deselect();
    if (cleared) {  // (Undo)
      const was = cleared;
      cleared = null;
      clearTimeout(was.timer);
      if (was.calc !== st.calc) return render();
      if (other()) { st.port[st.calc] = new Set(was.picked); for (const r of was.gb) r.on = true; }
      else { st.picked = new Set(was.picked); before = was.before; }
      return render();
    }
    const picked = other() ? st.port[st.calc] : st.picked, gb = gbs().filter((r) => r.on);
    if (!picked.size && !gb.length) return;
    cleared = { calc: st.calc, picked: [...picked], gb, before, timer: setTimeout(() => { cleared = null; render(); }, 6000) };
    if (other()) { st.port[st.calc] = new Set(); for (const r of gb) r.on = false; }
    else { st.picked = new Set(); before = null; }
    render();
    b.textContent = 'Undo';
    b.hidden = false;
  }

  // Your own games and apps, under "Your own": a Game Boy, NES or Sega game as its cartridge, a PICO-8 cart as its
  // label, an app as its icon. Pressing one shows it on the stage, where a button takes it out.
  function renderOwn() {
    const games = $('#in-more'), mine = $('#in-files'), have = new Set();
    let box = games;
    const add = (key, cls, what, art, remove) => {
      have.add(key);
      if (box.querySelector('[data-k="' + key + '"]')) return;
      const b = el('button', 'app own ' + cls, { type: 'button', 'data-k': key, 'aria-label': what.title, 'data-tip': what.title });
      b.appendChild(art());
      what.remove = remove, what.k = key;
      b.addEventListener('click', () => { if (justDragged) justDragged = false; else select(what, b); });
      const was = key[0] === 'a' && box.querySelector('[data-k="m' + key.slice(1) + '"]');  // (a file made: in its place)
      box.insertBefore(b, was || null);
    };
    const picture = (url) => () => el('img', '', { src: url, alt: '', draggable: 'false', width: 55, height: 56 });
    for (const r of st.roms) {
      const sys = SYS[r.sys];
      add('c' + r.key, 'rom', { title: r.name, tag: sys.name + ' game, in Retro-Go', bytes: romBytes(r), top: sys.color, bottom: '#17171a' }, () => {
        const c = el('span', 'cart'), label = c.appendChild(el('span'));
        c.style.background = sys.shell;
        label.style.background = sys.color;
        label.textContent = sys.tag;
        return c;
      }, () => removeRom(r));
    }
    for (const k of st.carts)
      add('p' + k.key, 'p8', { title: k.title, tag: 'PICO-8 cart, in NumPico', bytes: npPico.cartBytes(k), top: '#1d2b53', bottom: '#0a0f1f' },
        picture(k.url || KIT + 'icons/' + pk.id + '.png'), () => removeCart(k));
    for (const a of st.apps.filter((x) => !x.media))
      add('a' + a.key, 'nwa', { title: a.title, tag: a.file, bytes: a.flash, top: hex(a.accent.toString(16)), bottom: '#17171a' }, picture(a.url), () => removeApp(a));
    const nGames = have.size;
    // Your files: pictures, PDFs, videos and books, each an app; one being made is a blank icon that fills from the
    // bottom as it's made
    box = mine;
    for (const a of st.apps.filter((x) => x.media))
      add('a' + a.key, 'nwa', { title: a.title, tag: a.tag, bytes: a.flash, top: hex(a.accent.toString(16)), bottom: '#17171a', screen: a.screen },
        picture(a.url), () => removeApp(a));
    for (const m of st.making)
      add('m' + m.key, 'making', { title: m.title, tag: 'Being made', bytes: 0, top: '#3a3a3c', bottom: '#17171a' },
        () => el('span', 'mk'), () => { m.gone = true; st.making = st.making.filter((x) => x !== m); render(); });
    for (const c of [...games.querySelectorAll('[data-k]'), ...mine.querySelectorAll('[data-k]')]) if (!have.has(c.dataset.k)) c.remove();
    // (one of your files shown on the stage while it was made, and now made: the stage shows the app it became)
    if (pointed && typeof pointed === 'object' && pointed.k && !have.has(pointed.k)) {
      const made = pointed.k[0] === 'm' && mine.querySelector('[data-k="a' + pointed.k.slice(1) + '"]');
      hidePreview();
      point(null);
      if (made) queueMicrotask(() => made.click());
    }
    $('#n-own').textContent = nGames || '';
    $('#n-files').textContent = have.size - nGames || '';
    for (const b of [games, mine]) b.classList.toggle('out', !!solo());  // (a game that takes the whole calculator leaves them out)
  }

  // ------------------------------------------------------------------ the stage
  // NumPlay's launcher at full size. At rest it is your app: its icon, its name, how many games. Press a game and it
  // is that game: its colors, top to bottom as the launcher paints them, its name, what it is, its size and whether
  // it fits, its clip on the calculator's screen, and a button that adds it or takes it out. The space left is a
  // meter that stays; with a game shown that isn't in, it shows the part that game would take. A game there is no
  // room for is gray on the shelf, and so is its button here: pressing it says why.
  const REST = ['#1f8073', '#0b2a33'];
  let pointed = null;  // a game's id, or one of your own files: { title, tag, bytes, top, bottom, remove }
  const lum = (h) => { const n = parseInt(h.slice(1), 16); return (0.299 * (n >> 16) + 0.587 * ((n >> 8) & 255) + 0.114 * (n & 255)) / 255; };
  const restLine = () => ($('#usb').classList.contains('home') ? 'APPLICATIONS' : other() ? CALCS[st.calc].name : st.app.name.trim() || 'NumPlay').toUpperCase();
  const isIn = (id) => (other() ? st.port[st.calc].has(id) : st.picked.has(id));
  function point(what, b) {
    if (what) stopArrival();  // (its clip goes over the screen)
    const stage = $('#stage'), h = innerWidth <= 860 ? stage.offsetHeight : 0;
    for (const x of document.querySelectorAll('.app.at')) x.classList.remove('at');
    pointed = what || null;
    if (b) b.classList.add('at');
    words();
    // (on a phone the stage is above the shelf: if what it says made it taller or shorter, the shelf stays where it was)
    const d = h ? stage.offsetHeight - h : 0;
    if (d && document.querySelector('.words').getBoundingClientRect().bottom < 0) scrollBy(0, d);
  }
  // pressing an icon shows its game; pressing it again, Escape, or the way back on the stage, shows your NumPlay
  function select(what, b) {
    if (tab !== 'games' || installing) return;  // (a block on the screen pressed from Saves; the screen installing)
    const again = pointed === what;
    hidePreview();
    point(again ? null : what, again ? null : b);
    if (!again && typeof what === 'string') showPreview(what);
    else if (!again && what && what.screen) showScreen(what);
  }
  // (and the focus, when it was on a button that goes with the game, goes back to the game's icon)
  const deselect = () => {
    const b = document.querySelector('.app.at'), a = document.activeElement, back = b && a && (a.id === 'w-act' || a.id === 'w-back');
    hidePreview();
    point(null);
    if (back) b.focus({ preventScroll: true });
  };
  // (what the stage says at rest under your app's name: what NumPlay is)
  function lede() {
    if (!other()) return ['Real games for your NumWorks, in one app.'];
    const name = el('span', 'name'), beta = el('a', 'beta');
    name.textContent = CALCS[st.calc].name;  // (in one piece: "fx-CG50" doesn't break at its hyphen)
    Object.assign(beta, { href: 'https://github.com/Mason363/NumPlay/issues/new?template=beta-tester.yml', target: '_blank', rel: 'noopener', textContent: 'Beta: something wrong? Tell us' });
    return ['Real games for your ', name, '.', beta];
  }
  // a name too long for its place gets smaller, never cut inside a word; three lines at most, and no taller than
  // there is room for
  function fitTitle() {
    const h = $('#w-title');
    h.style.fontSize = '';
    let px = parseFloat(getComputedStyle(h).fontSize);
    for (let i = 0; i < 8 && px > 24; i++) {
      const wide = h.scrollWidth > h.clientWidth + 1, tall = h.offsetHeight > px * 0.96 * 3 + 2;
      if (!wide && !tall) break;
      px = Math.floor(wide ? Math.min(px * 0.92, px * h.clientWidth / h.scrollWidth) : px * 0.9);
      h.style.fontSize = px + 'px';
    }
    // (beside the calculator, in a short window: the words never reach the space and Install under them. A name gets
    // smaller for it; if that is not enough, the line under the name and the settings step aside: `cramped`)
    const stage = $('#stage'), words = h.parentNode, go = document.querySelector('.go');
    stage.classList.remove('cramped');
    if (!go.offsetParent || getComputedStyle(stage).display !== 'grid') return;
    const over = () => words.getBoundingClientRect().bottom > go.getBoundingClientRect().top - 8;
    for (let i = 0; i < 12 && px > 26 && over(); i++) { px = Math.floor(px * 0.92); h.style.fontSize = px + 'px'; }
    if (over()) stage.classList.add('cramped');
  }
  let leftNow = null, leftRun = 0;
  function words() {
    const stage = $('#stage'), o = other(), saving = tab === 'saves';
    const mine = typeof pointed === 'string' ? null : pointed, g = saving ? null : mine || byId[pointed] || null;
    const s = solo(), lone = !o && !g && !saving ? (s ? byId[s] : rgAlone() ? rg : null) : null;
    const top = mine && g ? mine.top : g || lone ? hex((g || lone).top) : REST[0], bottom = mine && g ? mine.bottom : g || lone ? hex((g || lone).bottom) : REST[1];
    for (const e of [stage, $('#dock')]) {
      e.style.setProperty('--top', top);
      e.style.setProperty('--bottom', bottom);
      e.classList.toggle('pale', lum(top) > 0.7);
    }
    stage.classList.toggle('pointing', !!g);
    stage.classList.toggle('saving', saving);
    const used = usedBytes(), cap = capacity(), picks = o ? portPicks() : ordered();
    const files = o || s ? 0 : st.apps.filter((x) => x.media).length, n = o ? picks.length + gbs().filter((r) => r.on).length : s ? 1 : entries() - (files ? 1 : 0);
    const count = n + (n === 1 ? ' game' : ' games') + (files ? ', ' + files + (files === 1 ? ' file' : ' files') : ''), yours = o ? 'your games' : 'NumPlay';
    let title, tag = null, a = count, b = '', no = false, would = 0, act = '';
    if (saving) { title = 'Your saves'; tag = 'Backed up when you plug in. Put back after a reset.'; }
    else if (g && mine && mine.gb) {  // (a Game Boy game of yours on another calculator: in your games or out, as a game is)
      const r = mine.gb, room = r.on ? null : gbRoom(r);
      title = g.title; tag = g.tag; a = size(r.bytes);
      act = r.on ? 'Take out of your games' : 'Add to your games';
      if (r.on) b = 'In your games';
      else { no = !!room.why || room.over > 0; b = room.why || (no ? 'Needs ' + size(room.over) + ' more' : 'Fits'); would = room.why ? 0 : room.adds; }
    } else if (g && mine) { title = g.title; tag = g.tag; a = g.bytes ? size(g.bytes) : ''; act = 'Take out'; }  // (no size yet: being made)
    else if (g) {
      const id = pointed, on = isIn(id);
      const bytes = o ? portList()[id].size : alone(id) ? game(id).alone.size : flash(id);
      title = g.title; tag = g.tagline || ''; a = size(bytes);
      act = on ? 'Take out of ' + yours : 'Add to ' + yours;
      if (on) b = 'In your ' + (o ? 'games' : 'NumPlay');
      else if (!o && alone(id)) { no = bigger(id); b = no ? 'Needs Nwagra' : 'Goes on its own'; }
      else {
        const over = o ? used + bytes - cap : total(picks.concat([id])) - cap;
        no = over > 0 || (!o && !!s);
        b = !no ? 'Fits' : !o && s ? 'No room beside ' + byId[s].title : 'Needs ' + size(over) + ' more';
        would = bytes;
      }
    } else if (o) title = CALCS[st.calc].name;
    else if (lone) { title = lone.title; tag = lone.tagline || ''; }
    else title = st.app.name.trim() || 'NumPlay';
    $('#w-title').textContent = title;
    const t = $('#w-tag');
    if (tag !== null) { t.textContent = tag; t.dataset.rest = ''; }
    else if (t.dataset.rest !== st.calc) { t.textContent = ''; t.append(...lede()); t.dataset.rest = st.calc; }
    $('#w-a').textContent = a;
    $('#w-b').textContent = b;
    $('#w-b').classList.toggle('no', no);
    $('#app-now').textContent = st.app.name.trim() || (PRESETS[st.app.icon] || ['Your icon'])[0];
    $('#lang-now').textContent = LANGS[st.lang][1];
    $('#space-now').textContent = mb(cap);
    $('#w-back').hidden = !g;
    $('#w-back-label').textContent = o ? 'Your games' : 'Your NumPlay';
    $('#w-act').hidden = !g;
    $('#w-act').textContent = act;
    $('#w-act').classList.toggle('no', no);
    $('#w-act').setAttribute('aria-disabled', no);
    const icon = $('#w-icon'), src = lone ? KIT + 'icons/' + lone.id + '.png' : iconUrl();
    if (icon.getAttribute('src') !== src) icon.src = src;
    icon.classList.toggle('custom', !lone && st.app.icon === 'custom');
    fitTitle();
    // the space: what's used, the part the game shown would take, and how much is left (counted to, not jumped to);
    // while NumPlay is installed, what's written (installUsb)
    const left = cap - used, wait = spaceAt;
    if (installing) return;
    $('#m-fill').style.transitionDelay = $('#m-would').style.transitionDelay = wait ? wait + 'ms' : '';
    if (!arriving) $('#m-fill').style.width = Math.min(100, 100 * used / cap) + '%';  // (arriving, the arrival fills it)
    $('#m-would').style.width = Math.max(0, Math.min(100 - 100 * used / cap, 100 * would / cap)) + '%';
    document.querySelector('.meter').classList.toggle('over', would > left);
    $('#m-of').textContent = (left < 0 ? 'too much, of ' : 'left of ') + (o ? 'about ' : '') + mb(cap);
    $('#m-bar').setAttribute('aria-label', size(Math.abs(left)) + (left < 0 ? ' too much' : ' left') + ' of ' + mb(cap));
    const show = (v) => { $('#m-left').textContent = (Math.abs(v) / MiB).toFixed(2) + ' MB'; };
    if (arriving) { /* (the arrival counts it down) */ }
    else if (leftNow === null || still()) show(left);
    else if (leftNow !== left) {
      const from = leftNow, t0 = performance.now() + wait, run = ++leftRun;
      const step = (now) => {
        if (run !== leftRun) return;
        const k = Math.max(0, Math.min(1, (now - t0) / 420));
        show(from + (left - from) * (1 - Math.pow(1 - k, 3)));
        if (k < 1) requestAnimationFrame(step);
      };
      requestAnimationFrame(step);
    }
    leftNow = left;
    // the pager: a tick for each of your games, the one shown marked (at rest the first, where the launcher opens)
    const pager = $('#pager'), at = g ? (mine ? -1 : picks.indexOf(pointed)) : 0;
    if (pager.children.length !== picks.length) { pager.textContent = ''; for (let i = 0; i < picks.length; i++) pager.appendChild(el('i')); }
    [...pager.children].forEach((e, i) => e.classList.toggle('on', i === at));
    // (a phone's bar: the game shown and its button, or your NumPlay and Install)
    const dl = $('#dock-install');
    $('#dock-name').textContent = g ? title : count;
    $('#dock-used').textContent = g ? a + (b ? ', ' + b.charAt(0).toLowerCase() + b.slice(1) : '') : (Math.abs(left) / MiB).toFixed(2) + ' MB ' + (left < 0 ? 'too much' : 'left');
    dl.textContent = g ? (act.startsWith('Add') ? 'Add' : 'Take out') : o ? 'Download' : 'Install';
    dl.classList.toggle('no', !!g && no);
    dl.disabled = !g && o && !n;
  }

  // ------------------------------------------------------------------ what a press does, shown
  // A game added leaves its group on the shelf and flies to its place among yours; as it lands its block opens on
  // the calculator's screen, the space fills and the figure counts down. One taken out flies from among yours back
  // to its group, and its space is free as it leaves. Either way the stage goes back to your NumPlay, where the
  // screen shows the space. One that doesn't fit doesn't move: the space shakes. And as the page arrives the
  // calculator is empty and your games go into it one after the other: that is what the page is for.
  const still = () => matchMedia('(prefers-reduced-motion: reduce)').matches;
  const rectOf = (e) => (e && e.isConnected ? e.getBoundingClientRect() : null);
  const seen = (r) => !!r && r.width > 0 && r.bottom > 8 && r.top < innerHeight - 8;
  const POP = [{ opacity: 0, transform: 'scale(0.6)' }, { opacity: 1, transform: 'none' }], SPRING = 'cubic-bezier(0.3, 1.4, 0.5, 1)';
  // where a game is on the calculator's screen (its block), and where it is on the shelf: its icon, or the edge of
  // the window it is past
  function calcSpot(id) {
    const r = rectOf(tiles.get(id));
    return seen(r) ? { x: r.left + r.width / 2, y: r.top + r.height / 2, k: Math.max(0.2, Math.min(1, Math.min(r.width, r.height) * 0.62 / 55)) } : null;
  }
  function shelfSpot(b) {
    const r = rectOf(b);
    if (!r || !r.width) return null;
    const x = r.left + r.width / 2, y = r.top + r.height / 2 - 4;
    return y < -20 ? { x, y: -50, k: 1, gone: true } : y > innerHeight + 20 ? { x, y: innerHeight + 50, k: 1, gone: true } : { x, y, k: 1 };
  }
  // an icon in the air from a to b, on one arc (it bows up when it goes across, to the side when it goes up or down),
  // a little bigger at the top of it, under the page's top line; it fades at an end that is out of sight
  function fly(src, a, b, ms, o = {}) {
    if (still() || !a || !b) return null;
    const dx = b.x - a.x, dy = b.y - a.y, dist = Math.hypot(dx, dy) || 1, bow = Math.min(70, dist * 0.16);
    const px = Math.abs(dy) / dist * bow, py = -Math.abs(dx) / dist * bow, top = Math.min(a.y, b.y, 104), N = 14, frames = [];
    for (let i = 0; i <= N; i++) {
      const t = i / N, arc = 4 * t * (1 - t), x = a.x + dx * t + px * arc, y = Math.max(top, a.y + dy * t + py * arc);
      const k = (a.k + (b.k - a.k) * t * t * (3 - 2 * t)) * (1 + 0.14 * arc);
      frames.push({ transform: 'translate(' + (x - 27.5).toFixed(1) + 'px,' + (y - 28).toFixed(1) + 'px) scale(' + k.toFixed(3) + ')',
        opacity: a.gone && t < 0.25 ? t * 4 : b.gone && t > 0.7 ? Math.max(0, (1 - t) / 0.3) : 1 });
    }
    const f = el('div', 'flyer');
    f.appendChild(el('img', '', { src, alt: '', width: 55, height: 56 }));
    (o.host || document.body).appendChild(f);
    const run = f.animate(frames, { duration: ms, delay: o.delay || 0, easing: 'cubic-bezier(0.5, 0, 0.3, 1)', fill: 'both' });
    run.onfinish = run.oncancel = () => f.remove();
    return run;
  }
  // (the stage's button, or two presses on an icon: the game goes in or comes out, and is seen to: it flies from its
  // place on the shelf to its new one, among yours or back in its group)
  let landAt = 0, spaceAt = 0;  // while a game is in the air: when its new place on the shelf shows, and when the space does
  function flyToggle(id) {
    const b = buttons.get(id);
    if (b.classList.contains('nofit')) return refuse(id);
    stopArrival();
    const was = isIn(id), src = b.querySelector('img').src, held = document.activeElement === $('#w-act') || document.activeElement === $('#dock-install');
    const from = shelfSpot(b), ms = still() || !from ? 0 : 460;
    landAt = ms;
    spaceAt = was ? 0 : ms;  // (taken out, the space is free as it leaves; added, it is taken as it lands)
    deselect();
    moving = b;
    toggle(id);
    moving = null;
    landAt = spaceAt = 0;
    if (held) b.focus({ preventScroll: true });
    if (!ms || isIn(id) === was) return;
    fly(src, from, shelfSpot(b), ms);
    const t = !was && tiles.get(id);
    if (t && t.animate) t.animate(POP, { duration: 260, delay: ms - 40, easing: SPRING, fill: 'backwards' });
  }
  // (no room for it: it says why, and the space and the button shake)
  function refuse(id) {
    toggle(id);
    for (const e of [document.querySelector('.meter'), $('#w-act'), $('#dock-install')]) bump(e, 'shake');
  }
  function act() {
    const what = pointed;
    if (!what) return;
    if (typeof what === 'string') return flyToggle(what);
    if (what.gb) {  // (in or out of your games, as a game is; one there's no room for says why)
      const r = what.gb, held = document.activeElement === $('#w-act') || document.activeElement === $('#dock-install');
      if (!r.on && gbRoom(r).no) return refuseGb(r);
      deselect();
      toggleGb(r);
      if (held) r.btn.focus({ preventScroll: true });
      return;
    }
    const held = document.activeElement === $('#w-act');
    deselect();
    what.remove();
    const next = held && document.querySelector('#in-more .app, #in-files .app');  // (by keyboard: on to the next of your files)
    if (next) next.focus({ preventScroll: true });
  }
  // (the page arriving: the screen starts with NumPlay alone on it; each game's block and its share of the space
  // show as its icon lands. Anything that needs the screen or the shelf as they are ends it there: stopArrival)
  let arriving = null;
  function stopArrival() {
    if (!arriving) return;
    const all = arriving, fill = $('#m-fill');
    arriving = null;
    for (const a of all) a.cancel();
    leftRun++;
    leftNow = null;
    fill.style.transition = 'none';
    words();
    void fill.offsetWidth;
    fill.style.transition = '';
  }
  function showLoad() {
    if (still() || other() || tab !== 'games' || pointed || !seen(rectOf($('#screen'))) || !document.body.animate) return;
    const sizes = new Map(items().map((it) => [it.key, it.bytes]));
    const ids = ordered().filter((id) => tiles.get(id) && buttons.get(id));
    if (!ids.length) return;
    const fill = $('#m-fill'), cap = capacity(), used = usedBytes(), ms = 480, gap = Math.min(52, 1300 / ids.length);
    const going = [];
    const lands = ids.map((id, i) => {
      const at = 220 + i * gap, land = at + ms - 70;
      going.push(fly(buttons.get(id).querySelector('img').src, shelfSpot(buttons.get(id)), calcSpot(id), ms, { delay: at, host: innerWidth > 860 ? $('#stage') : null }));
      going.push(tiles.get(id).animate(POP, { duration: 240, delay: land, easing: SPRING, fill: 'backwards' }));
      return [land, sizes.get(id) || 0];
    });
    const mine = arriving = going.filter(Boolean);
    const base = used - lands.reduce((s, l) => s + l[1], 0), end = lands[lands.length - 1][0] + 220, t0 = performance.now();
    leftRun++;
    fill.style.transition = 'none';
    const step = (now) => {
      if (arriving !== mine) return;  // (ended early: stopArrival has set the space right)
      const t = now - t0;
      if (t < end) {
        const u = base + lands.reduce((s, l) => s + l[1] * Math.max(0, Math.min(1, (t - l[0]) / 220)), 0);
        fill.style.width = Math.min(100, 100 * u / cap) + '%';
        $('#m-left').textContent = ((cap - u) / MiB).toFixed(2) + ' MB';
        return requestAnimationFrame(step);
      }
      arriving = null;  // (all in: the space as it is now, which another language may have changed a little)
      leftNow = null;
      words();
      void fill.offsetWidth;
      fill.style.transition = '';
    };
    step(t0);
  }

  // ------------------------------------------------------------------ the game on the screen
  function showPreview(id) {
    const g = byId[id];
    if (!g || !g.preview || dragging) return;
    previewing = id;
    const p = $('#preview'), img = p.querySelector('img');
    const src = MEDIA + (g.preview === true ? 'gallery/' + id + '.gif' : g.preview);
    const come = () => { if (previewing === id) p.classList.add('show'); };
    if (img.getAttribute('src') === src && img.complete && img.naturalWidth) come();
    else { p.classList.remove('show'); img.onload = come; img.src = src; }  // (over the screen once it has come)
    $('#status-line').textContent = g.title.toUpperCase();
  }
  // one of your files as its app first shows it
  function showScreen(what) {
    previewing = what;
    const p = $('#preview'), img = p.querySelector('img');
    p.classList.remove('show');
    img.onload = () => { if (previewing === what) p.classList.add('show'); };
    img.src = what.screen;
    $('#status-line').textContent = what.title.toUpperCase();
  }
  function hidePreview() {
    previewing = null;
    $('#preview').classList.remove('show');
    $('#status-line').textContent = restLine();
  }

  // ------------------------------------------------------------------ picking
  // the icon's answer to a press there is no room for: no
  function bump(b, cls) {
    if (!b || cls !== 'shake') return;
    b.classList.remove('shake');
    void b.offsetWidth;  // (restarts it)
    b.classList.add(cls);
    b.addEventListener('animationend', () => b.classList.remove(cls), { once: true });
  }
  function overflow(bytes) {
    toast("That doesn't fit: " + size(bytes) + ' too much' + (!other() && st.cap === 'std' ? '. Epsilon 26 and Nwagra give more space' : '. Take games out first'));
    $('#screen').classList.add('over');
    setTimeout(() => render(), 500);
  }
  function toggle(id, quiet, at) {  // (at: your games in order with this one among them, when it was dropped there)
    if (installing) return;  // (what's going on the calculator stays as it is till it's on)
    if (other()) return togglePort(id);
    const s = solo(), b = quiet ? null : buttons.get(id);
    if (st.picked.has(id)) {
      st.picked.delete(id);
      bump(b, 'pop-off');
      if (alone(id) && before) { st.picked = new Set(before); before = null; }
    } else if (bigger(id)) {
      if (!quiet) {
        bump(b, 'shake'); toast(byId[id].title + ' is ' + mb(game(id).alone.size) + ': it needs Nwagra. Pick it in the space for apps');
        if (popOpen !== $('#space-pop')) { renderSpaces(); openPop($('#space-pop'), $('#space-link'), true); }
      }
      return;
    } else if (alone(id)) {
      if (!s) before = ordered();
      st.picked = new Set([id]);
      bump(b, 'pop-on');
      if (!quiet) {
        toast(byId[id].title + ' fills the whole calculator, so it goes on its own. Pick it again to get your games back');
        loadKit(st.lang).then(() => fetchBytes(KIT + appPath(id) + '.gz')).catch(() => {});
      }
    } else {
      if (s) { if (!quiet) { bump(b, 'shake'); toast(byId[s].title + ' takes the whole calculator. Pick it again to take it out'); } return; }
      const over = total(ordered().concat([id])) - capacity();
      if (over > 0) { if (!quiet) { bump(b, 'shake'); overflow(over); } return; }
      // (it goes where it was dropped, or after the last of your games: where a game just added is looked for)
      const order = at ? at.concat(st.order.filter((x) => !at.includes(x))) : st.order.filter((x) => x !== id);
      if (!at) order.splice(order.reduce((n, x, i) => (st.picked.has(x) ? i + 1 : n), 0), 0, id);
      st.order = order;
      st.picked.add(id);
      bump(b, 'pop-on');
      if (!quiet) fetchObj(objPath(id)).catch(() => {});  // (ready by the time you install)
    }
    render();
  }

  // A ROM without the padding its file has to reach a power of two (16 KB banks at its end, all 0xFF or all 0x00):
  // the cores repeat the banks a game has for those it lacks, as a flash cart does (tools/romtable.py's trim)
  function trimRom(bytes, sys) {
    const B = 16384;
    if (![1, 2, 4, 5, 6].includes(sys) || bytes.length % B) return bytes;
    const keep = sys <= 2 ? 0x8000 : bytes.length <= 0x8000 ? bytes.length : 0xC000, pad = bytes[bytes.length - 1];
    if (pad !== 0x00 && pad !== 0xFF) return bytes;
    let n = bytes.length;
    while (n - B >= keep && bytes.subarray(n - B, n).every((v) => v === pad)) n -= B;
    return n < bytes.length ? bytes.slice(0, n) : bytes;
  }

  // A .gw file packed with LZ4 (an LZ4 frame, as LCD-Game-Shrinker writes them) unpacked: Retro-Go reads them in
  // place (tools/romtable.py's lz4_unpack)
  function lz4Unpack(d) {
    if (d.length < 7 || d[0] !== 0x04 || d[1] !== 0x22 || d[2] !== 0x4d || d[3] !== 0x18) return d;
    const flg = d[4], rd = (i) => (d[i] | d[i + 1] << 8 | d[i + 2] << 16 | d[i + 3] << 24) >>> 0;
    let i = 7 + (flg & 8 ? 8 : 0) + (flg & 1 ? 4 : 0), out = new Uint8Array(1 << 20), o = 0;
    const need = (n) => { if (o + n > out.length) { const b = new Uint8Array(Math.max(out.length * 2, o + n)); b.set(out); out = b; } };
    while (i + 4 <= d.length) {
      const h = rd(i); i += 4;
      if (!h) break;
      const n = h & 0x7fffffff, end = i + n;
      if (end > d.length) throw new Error('a broken LZ4 file');
      if (h & 0x80000000) { need(n); out.set(d.subarray(i, end), o); o += n; i = end + (flg & 0x10 ? 4 : 0); continue; }
      while (i < end) {
        const tok = d[i++];
        let lit = tok >> 4;
        if (lit === 15) for (let b = 255; b === 255 && i < end;) lit += (b = d[i++]);
        need(lit); out.set(d.subarray(i, i + lit), o); o += lit; i += lit;
        if (i >= end) break;
        const off = d[i] | d[i + 1] << 8;
        i += 2;
        let ml = (tok & 15) + 4;
        if ((tok & 15) === 15) for (let b = 255; b === 255 && i < end;) ml += (b = d[i++]);
        if (!off || off > o) throw new Error('a broken LZ4 file');
        need(ml);
        for (let k = 0; k < ml; k++, o++) out[o] = out[o - off];
      }
      i = end + (flg & 0x10 ? 4 : 0);
    }
    return out.slice(0, o);
  }
  // A Mega Drive game as Retro-Go reads it in place: plain (an .smd file's header dropped and its 16 KB blocks put back in
  // order), its bytes swapped in pairs, a zero added to an odd size (tools/romtable.py's mega_drive)
  function megaDrive(d, smd) {
    if ((smd || (d.length > 0x200 && d[1] === 3 && d[8] === 0xaa && d[9] === 0xbb)) && d.length % 0x4000 === 0x200) {
      const body = d.subarray(0x200), plain = new Uint8Array(body.length);
      for (let k = 0; k < body.length; k += 0x4000)
        for (let j = 0; j < 0x2000; j++) { plain[k + 2 * j] = body[k + 0x2000 + j]; plain[k + 2 * j + 1] = body[k + j]; }
      d = plain;
    }
    const out = new Uint8Array(d.length + (d.length & 1));
    for (let k = 0; k + 1 < out.length; k += 2) { out[k] = d[k + 1] || 0; out[k + 1] = d[k]; }
    return out;
  }
  const romBytesOf = (bytes, sys, file) => sys === 8 ? lz4Unpack(bytes) : sys === MD ? megaDrive(bytes, /\.smd$/i.test(file)) : trimRom(bytes, sys);
  // with a Mega Drive game, the download is Retro-Go on its own with all the games, not NumPlay
  const rgAlone = () => !!(rg && st.roms.some((r) => r.sys === MD));

  async function addRoms(files) {
    if (solo()) { bump($('#add'), 'shake'); toast(byId[solo()].title + " takes the whole calculator, so there's no room for Retro-Go"); return; }
    const ok = new Set(rg && rg.systems ? rg.systems : [1, 2, 3]);
    for (const f of files) {
      const ext = (f.name.split('.').pop() || '').toLowerCase(), sys = EXT[ext];
      if (!sys || !ok.has(sys)) {
        toast('Retro-Go plays ' + [...ok].map((s) => SYS[s].name).join(', ').replace(/, ([^,]*)$/, ' and $1') + ' games');
        continue;
      }
      let bytes;
      try { bytes = romBytesOf(new Uint8Array(await f.arrayBuffer()), sys, f.name); } catch (e) { toast(f.name + " isn't a game Retro-Go can read"); continue; }
      if (sys === MD && !rgAlone()) toast('Mega Drive games play in Retro-Go on its own: you get RetroGo.nwa with your games, without NumPlay');
      const r = { key: ++romKey, sys, bytes, name: romName(f.name) };
      const over = total(ordered(), st.roms.concat([r])) - capacity();
      if (over > 0) { bump($('#add'), 'shake'); tooBig(r) || overflow(over); continue; }
      st.roms.push(r);
      fetchObj(objPath(rg.id)).catch(() => {});
    }
    render();
  }
  // a game too big for this space even with nothing else in NumPlay: the space it needs, plainly
  function tooBig(r) {
    const alone = total([], [r]);
    if (alone <= capacity()) return false;
    const fit = (id) => spaces().some((s) => s.id === id && s.size >= alone);
    const needs = st.cap === 'std' && fit('e26') ? 'Epsilon 26 or Nwagra' : !nwagra() && fit(st.cap === 'e26' ? 'xl26' : 'xl') ? 'Nwagra'
      : st.cap === 'xl' && fit('xl26') ? SPACES.xl26 : '';
    toast(r.name + ' is ' + mb(r.bytes.length) + ', more than ' + mb(capacity()) +
      (needs ? '. On ' + needs + '? Pick it in the space for apps' : ': too big for the calculator'));
    if (needs && popOpen !== $('#space-pop')) { renderSpaces(); openPop($('#space-pop'), $('#space-link'), true); }
    $('#screen').classList.add('over');
    setTimeout(() => render(), 500);
    return true;
  }
  function romName(file) {  // (its name without the extension, at most 40 bytes of UTF-8, no letter cut)
    const enc = new TextEncoder();
    let n = '';
    for (const ch of file.replace(/\.[^.]*$/, '')) {
      if (enc.encode(n + ch).length > 40) break;
      n += ch;
    }
    return n;
  }
  function removeRom(r) {
    st.roms = st.roms.filter((x) => x !== r);
    render();
  }

  // ------------------------------------------------------------------ Game Boy games on the TI calculators
  // On the TI-84 Plus CE and the TI-Nspire, a Game Boy game dropped there is one of your games, as its cartridge: in
  // your games when there's room for it, under Your own when it's out, gray there when it can't come in (pressing it
  // says why). In the zip it is the files its emulator takes (roms.js), and the emulator comes with it.
  const gbCalc = (t = st.calc) => t === 'ti84ce' || (t === 'nspire' && !!(rg && portList('nspire') && portList('nspire')[rg.id]));
  const gbs = () => (other() && gbCalc() ? st.gb[st.calc] : []);
  const gbEmu = () => (st.calc === 'ti84ce' ? { key: '_tiboy', name: 'TI-Boy CE', bytes: TIBOY.bytes, color: '#3a3a3c' }
    : { key: '_rg', name: rg.title, bytes: portList('nspire')[rg.id].size, color: hex(rg.top), icon: rg.icon ? KIT + 'icons/' + rg.id + '.png' : null });
  function gbItems() {
    const on = gbs().filter((r) => r.on);
    return on.length ? [gbEmu()].concat(on.map((r) => ({ key: 'gb' + r.key, name: r.name, bytes: r.bytes, color: SYS[r.sys].color, tag: SYS[r.sys].tag }))) : [];
  }
  // (one that's out: what it would add, with its emulator for the first; the bytes past the calculator's space then;
  // and what else keeps it out, said short and in full)
  function gbRoom(r) {
    const others = gbs().filter((x) => x.on && x !== r), adds = r.bytes + (others.length ? 0 : gbEmu().bytes);
    let why = r.why, long = r.long;
    if (!why && st.calc === 'nspire' && others.reduce((a, x) => a + x.g.bytes.length, r.g.bytes.length) > GB_RAM) {
      why = 'Retro-Go holds 8 MB of games';
      long = 'Retro-Go holds 8 MB of games at most. Take one out first';
    }
    const over = usedBytes() + adds - capacity();
    return { adds, over, why, long, no: !!why || over > 0 };
  }
  function refuseGb(r, from) {
    const x = gbRoom(r);
    for (const e of [document.querySelector('.meter'), from || $('#w-act'), from ? null : $('#dock-install')]) bump(e, 'shake');
    if (x.why) toast(x.long); else overflow(x.over);
  }
  function toggleGb(r) {
    if (!r.on && gbRoom(r).no) return refuseGb(r);
    r.on = !r.on;
    render();
  }
  function gbButton(r) {
    const sys = SYS[r.sys], b = r.btn = el('button', 'app own rom gb', { type: 'button', 'data-k': 'g' + r.key, 'data-tip': r.name });
    const c = b.appendChild(el('span', 'cart')), label = c.appendChild(el('span'));
    c.style.background = sys.shell;
    label.style.background = sys.color;
    label.textContent = sys.tag;
    b.dataset.size = sizeBy(r.bytes);
    b.appendChild(sizeMark(null, b.dataset.size));
    r.what = { title: r.name, tag: sys.name + ' game, in ' + (r.calc === 'ti84ce' ? 'TI-Boy CE' : 'Retro-Go'), bytes: r.bytes, top: sys.color, bottom: '#17171a', gb: r };
    b.addEventListener('click', (e) => {
      select(r.what, b);
      // (by keyboard: on to its button, so Enter again adds it or takes it out)
      if (!e.detail && pointed === r.what) ($('#dock').classList.contains('show') ? $('#dock-install') : $('#w-act')).focus({ preventScroll: true });
    });
  }
  async function addGb(files) {
    const t = st.calc, drop = $('#add');
    try { if (!window.npRoms) await script('roms.js'); } catch (e) { toast("That didn't load, try again"); return; }
    const R = window.npRoms;
    for (const f of files) {
      let g;
      try {
        if (!/\.gbc?$/i.test(f.name)) throw Object.assign(new Error(f.name + " isn't a Game Boy game (.gb or .gbc)"), { code: 'rom' });
        g = R.game(f.name, new Uint8Array(await f.arrayBuffer()));
      } catch (e) {
        if (e.code !== 'rom') console.error(e);
        bump(drop, 'shake');
        toast(e.code === 'rom' ? e.message : f.name + " couldn't be read");
        continue;
      }
      const r = { key: ++gbKey, calc: t, g, name: romName(f.name), sys: g.system === 'gbc' ? 2 : 1, why: '', long: '', on: false };
      try { r.bytes = R.size(t, g); } catch (e) { r.bytes = g.bytes.length; r.why = 'TI-Boy CE plays 4 MB at most'; r.long = e.message; }
      const no = !r.why && R.refuses(t, g), emu = t === 'nspire' ? 'Retro-Go' : 'TI-Boy CE';
      if (no === 'memory') { r.why = 'Needs more memory than Retro-Go has'; r.long = r.name + ' needs more memory than Retro-Go has'; }
      if (no === 'cart') { r.why = emu + " can't play this kind of cartridge"; r.long = r.name + ' is a kind of cartridge ' + emu + " can't play"; }
      gbButton(r);
      st.gb[t].push(r);
      if (st.calc !== t) continue;  // (another calculator picked meanwhile: it waits under Your own)
      if (gbRoom(r).no) refuseGb(r, drop); else r.on = true;
    }
    render();
  }

  // ------------------------------------------------------------------ PICO-8 carts (NumPico)
  // a cart's label as a picture, for its chip and its block on the screen
  function labelUrl(label) {
    if (!label) return null;
    const c = document.createElement('canvas');
    c.width = c.height = 128;
    c.getContext('2d').putImageData(new ImageData(npPico.labelRGBA(label), 128, 128), 0, 0);
    return c.toDataURL('image/png');
  }
  async function addCarts(files) {
    const drop = $('#add');
    if (solo()) { bump(drop, 'shake'); toast(byId[solo()].title + " takes the whole calculator, so there's no room for NumPico"); return; }
    for (const f of files) {
      let c;
      try {
        c = await npPico.readCart(new Uint8Array(await f.arrayBuffer()), f.name);
      } catch (e) { console.error(e); bump(drop, 'shake'); toast(f.name + " isn't a PICO-8 cart NumPico can read"); continue; }
      c.key = ++cartKey;
      c.title = new TextDecoder().decode(c.name) || 'cart';
      c.url = labelUrl(c.label);
      if (st.carts.length >= 64) { bump(drop, 'shake'); toast('NumPico holds 64 carts at most'); break; }
      const over = total(ordered(), st.roms, st.apps, st.carts.concat([c])) - capacity();
      if (over > 0) { bump(drop, 'shake'); overflow(over); continue; }
      st.carts.push(c);
      fetchObj(objPath(pk.id)).catch(() => {});
    }
    render();
  }
  function removeCart(c) {
    st.carts = st.carts.filter((x) => x !== c);
    render();
  }

  // ------------------------------------------------------------------ your own apps
  // An app's .nwa becomes a game of NumPlay the way a big game's does (apps.js). It may only leave undefined what
  // the calculator's installer gives an app (tools/kit.py's check) and what the launcher gives a big game (KIT_API)
  const LOOSE = /^(eadk_|_heap_end$|_data_section_|_bss_section_|np_keyboard_scan$|np_event_get$|np_onoff_millis$|np_display_draw_string$|np_sbrk$|numplay_launcher$|__sf$|_printf_float$)/;
  const MAX_GAMES = 96;  // (launcher/src/np.h's NP_MAX_GAMES: games, Retro-Go and apps)
  const entries = () => ordered().length + (rg && st.roms.length ? 1 : 0) + (pk && st.carts.length ? 1 : 0) +
    st.apps.filter((x) => !x.media).length + (st.apps.some((x) => x.media) ? 1 : 0);  // (your files: one app)
  const ascii = (t) => (t || '').replace(/[^\x20-\x7e]/g, '').trim().slice(0, 24);
  const allocBytes = (obj) => npApps.readElf(obj).secs.reduce((n, x) => n + (x.flags & 2 && x.type !== 8 ? align4(x.size) : 0), 0);
  function iconUrlOf(icon) {
    const c = document.createElement('canvas');
    c.width = npApps.ICON_W; c.height = npApps.ICON_H;
    const g = c.getContext('2d'), img = g.createImageData(c.width, c.height);
    icon.forEach((v, p) => img.data.set([(v >> 11) * 255 / 31, (v >> 5 & 63) * 255 / 63, (v & 31) * 255 / 31, 255], 4 * p));
    g.putImageData(img, 0, 0);
    return c.toDataURL('image/png');
  }
  async function appFrom(f, key, about = {}) {
    const A = npApps, bytes = new Uint8Array(await f.arrayBuffer());
    const id = 'app' + key, index = 200 + key, info = A.appInfo(bytes);
    if (!kit.script.module) throw new Error("can't come in until NumPlay Studio's next update");
    const t = await loadTools();
    const l = await run(t.ld, ['-r', '-d', '-z', 'noexecstack', '--force-group-allocation', '-T', 'module.ld', 'app.nwa', '-o', '1.o'],
      { 'module.ld': kit.script.module, 'app.nwa': bytes });
    if (l.code) throw new Error("isn't an app NumPlay can take");
    const o = await run(t.oc, ['--keep-global-symbol=main', '--redefine-sym', 'eadk_keyboard_scan=np_keyboard_scan',
      '--redefine-sym', 'eadk_event_get=np_event_get', '--redefine-sym', 'eadk_timing_millis=np_onoff_millis',
      '--redefine-sym', 'eadk_display_draw_string=np_display_draw_string',
      '--redefine-sym', '_heap_start=np_' + id + '_heap', '--redefine-sym', '_sbrk=np_sbrk', '1.o', '2.o'], { '1.o': l.m.FS.readFile('1.o') });
    if (o.code) throw new Error("isn't an app NumPlay can take");
    const m = A.npmodule(o.m.FS.readFile('2.o'), id, index);
    const loose = m.undefined.filter((u) => u !== 'np_' + id + '_heap' && !LOOSE.test(u));
    if (loose.length) throw new Error("needs " + loose[0] + ", which NumPlay doesn't have");
    if (((m.data + 7) & ~7) + m.bss + kit.launcherRam > kit.ramLimit) throw new Error('needs more RAM than NumPlay can give it');
    const c = A.colors(info.icon), cd = A.card(info.icon, c.bottom);
    const z = new Uint8Array(await new Response(new Blob([cd.indices]).stream().pipeThrough(new CompressionStream('deflate-raw'))).arrayBuffer());
    const file = ascii(f.name) || 'app.nwa', title = ascii(info.name) || ascii(f.name.replace(/\.nwa$/i, '')) || 'App';
    const entry = A.entryObject({ id, index, title, tagline: about.tag || file, ...c, data: m.data, bss: m.bss, palette: cd.palette, z });
    return { key, id, index, title, file, obj: m.obj, entry, data: m.data, bss: m.bss, accent: c.accent, media: !!about.media, tag: about.tag, screen: about.screen,
             flash: allocBytes(m.obj) + allocBytes(entry) + 8, url: info.icon ? iconUrlOf(info.icon) : KIT + 'variants/NumPlay.png' };
  }
  async function addApps(files) {
    const drop = $('#add');
    if (solo()) { bump(drop, 'shake'); toast(byId[solo()].title + " takes the whole calculator, so there's no room for apps"); return; }
    for (const f of files) {
      if (entries() >= MAX_GAMES) { bump(drop, 'shake'); toast('NumPlay holds ' + MAX_GAMES + ' games and apps at most'); break; }
      let a;
      try { a = await appFrom(f, ++appKey); } catch (e) { console.error(e); bump(drop, 'shake'); toast(f.name + ' ' + e.message); continue; }
      const over = total(ordered(), st.roms, st.apps.concat([a])) - capacity();
      if (over > 0) { bump(drop, 'shake'); overflow(over); continue; }
      st.apps.push(a);
    }
    render();
  }
  function removeApp(a) {
    st.apps = st.apps.filter((x) => x !== a);
    render();
  }

  // ------------------------------------------------------------------ your pictures, PDFs, videos and books
  // They go in one app (NumView, games/numview): media.js makes each file into NumView's table; one file is linked as
  // it is, several in a library NumView lists, with the viewer for the kinds they are (kit
  // apps/NumView-<kinds>-app.o.gz), a name and an icon, into an .nwa that comes in as your own apps do. Each file is one
  // of st.apps (media; flash: what it takes in the app, made: what media.js made of it). The app is linked again when
  // they change; until then it takes what the last link did, with the files as they are now.
  const MEDIA_FILES = /\.(jpe?g|png|webp|gif|bmp|avif|pdf|mp4|mov|m4v|webm|epub|txt)$/i;
  const MEDIA_LD = 'SECTIONS {\n  .rodata.np_media : { KEEP(*(.rodata.np_media)) np_numview_end = .; }\n}\n';
  const urlOf = async (c) => (c.convertToBlob ? URL.createObjectURL(await c.convertToBlob()) : c.toDataURL('image/png'));
  const viewerOf = (kinds) => fetchBytes(KIT + 'apps/NumView-' + kinds + '-app.o.gz');
  const kindsOf = (list) => list.reduce((k, a) => k | a.made.kind, 0);
  async function linkFiles(list) {
    const one = list.length === 1, m = list[0].made, name = one ? m.name : 'Your files';
    const [t, app] = await Promise.all([loadTools(), viewerOf(kindsOf(list))]);
    const nz = new Uint8Array(name.length + 1);
    nz.set(new TextEncoder().encode(name));
    const files = {
      'app.o': app, 'media.ld': MEDIA_LD,
      'icon.o': iconObject(one ? m.icon : npMedia.libraryIcon(list.map((a) => a.made.icon))),
      'media.o': elfObject([{ name: '.rodata.np_media', sym: 'np_media', data: one ? m.table : npMedia.library(list.map((a) => a.made)), align: 4 },
                            { name: '.rodata.eadk_app_name', sym: 'eadk_app_name', data: nz }]),
    };
    const l = await run(t.ld, ['-r', '-T', 'media.ld', 'app.o', 'media.o', 'icon.o', '-o', 'out.nwa'], files);
    if (l.code) throw new Error(l.log || 'ld ' + l.code);
    const s = await run(t.oc, ['--strip-unneeded', 'in.nwa', 'out.nwa'], { 'in.nwa': l.m.FS.readFile('out.nwa') });
    if (s.code) throw new Error(s.log || 'objcopy ' + s.code);
    return appFrom(new File([s.m.FS.readFile('out.nwa')], name + '.nwa'), 0, { media: true, tag: one ? m.tag : list.length + ' files' });
  }
  const filesNow = () => st.apps.filter((x) => x.media);
  const sigOf = (list) => list.map((a) => a.key).join(',');
  const linked = new Map();  // (the last few links: their files' keys -> the app)
  const done = new Map();    // (those of them that ended: their files' keys -> { list, app })
  let last = null;           // (the last link that ended)
  function filesApp(list = filesNow()) {
    const sig = sigOf(list);
    if (!linked.has(sig)) {
      const p = linkFiles(list).then((app) => {
        last = { list, app };
        if (linked.get(sig) === p) done.set(sig, last);
        if (sig === sigOf(filesNow())) render();
        return app;
      });
      p.catch(() => linked.delete(sig));
      linked.set(sig, p);
      while (linked.size > 4) { const k = linked.keys().next().value; linked.delete(k); done.delete(k); }
    }
    return linked.get(sig);
  }
  function filesBytes(list) {
    if (!list.length) return 0;
    const own = (l) => l.reduce((n, a) => n + a.flash, 0), d = done.get(sigOf(list)) || last;
    return d ? d.app.flash - own(d.list) + own(list) : own(list) + 64 * 1024;
  }
  const icon565 = (c) => {
    const px = c.getContext('2d').getImageData(0, 0, 55, 56).data, out = new Uint16Array(55 * 56);
    for (let p = 0; p < out.length; p++) out[p] = ((px[4 * p] >> 3) << 11) | ((px[4 * p + 1] >> 2) << 5) | (px[4 * p + 2] >> 3);
    return out;
  };
  async function addMedia(files) {
    const drop = $('#add-files');
    if (solo()) { bump(drop, 'shake'); toast(byId[solo()].title + " takes the whole calculator, so there's no room for your files"); return; }
    // (all of them on the shelf at once, each filling in turn)
    const queue = files.map((f) => ({ f, key: ++appKey, title: f.name.replace(/\.[^.]+$/, ''), p: 0 }));
    st.making.push(...queue);
    render();
    for (const m of queue) {
      const f = m.f;
      if (m.gone) continue;
      const have = kindsOf(filesNow()), kind = npMedia.kindBit(f.name);
      if (!have && entries() + 1 > MAX_GAMES) { bump(drop, 'shake'); toast('NumPlay holds ' + MAX_GAMES + ' games and apps at most'); break; }
      let room = 0, more = 0;
      try {  // (its table may take what's left, less what the viewer for its kind adds, and the app's card, name and icon)
        if (!(have & kind)) more = allocBytes(await viewerOf(have | kind)) - (have ? allocBytes(await viewerOf(have)) : 0);
        more += 16 * 1024;
        room = capacity() - total(ordered()) - more;
      } catch (e) {  // (a kit older than the page has no viewer for several kinds)
        console.error(e);
        bump(drop, 'shake');
        toast(/: 404$/.test(e.message) ? "Your files can come in after NumPlay Studio's next update" : "That didn't load, try again");
        break;
      }
      if (room <= 0) { bump(drop, 'shake'); overflow(-room); break; }
      const fill = (p) => {
        if (m.gone) throw new Error('taken out');  // (stops making it)
        m.p = p;
        const e = document.querySelector('[data-k="m' + m.key + '"] .mk');
        if (e) e.style.setProperty('--p', Math.min(1, p).toFixed(3));
      };
      try {
        const made = await npMedia.pack(f, { room, progress: fill, pdfjs: pdfjs });
        fill(1);
        const icon = icon565(made.icon);
        const a = { key: m.key, title: made.name, tag: made.tag, media: true, made, screen: await urlOf(made.screen),
                    url: iconUrlOf(icon), accent: npApps.colors(icon).accent, flash: npMedia.partBytes(made) };
        await filesApp(filesNow().concat([a]));  // (the app with it: what it takes)
        if (m.gone) continue;  // (taken out while it was made)
        const over = total(ordered(), st.roms, st.apps.concat([a])) - capacity();
        if (over > 0) { bump(drop, 'shake'); overflow(over); } else st.apps.push(a);
      } catch (e) {
        if (m.gone) continue;
        bump(drop, 'shake');
        if (e.over) overflow(e.over + more);
        else {
          console.error(e);
          toast(f.name + ' ' + (/^(isn't|has no|is too)/.test(e.message) ? e.message : "couldn't be made into an app"));
        }
      } finally {
        st.making = st.making.filter((x) => x !== m);
        render();
      }
    }
    st.making = st.making.filter((x) => !queue.includes(x));
    render();
  }
  // pdf.js (pdfjs/), when a PDF comes
  let pdfLib = null;
  const pdfjs = () => pdfLib || (pdfLib = import('./pdfjs/pdf.min.mjs').then((lib) => {
    lib.GlobalWorkerOptions.workerSrc = new URL('pdfjs/pdf.worker.min.mjs', location.href).href;
    return lib;
  }).catch((e) => { pdfLib = null; throw e; }));
  // a PICO-8 cart: a .p8, or a .png the size of a cart's picture (160 x 205); any other .png is a picture
  async function isCart(f) {
    if (/\.p8(\.png)?$/i.test(f.name)) return true;
    if (!/\.png$/i.test(f.name)) return false;
    const h = new DataView(await f.slice(0, 24).arrayBuffer());
    return h.byteLength >= 24 && h.getUint32(16) === 160 && h.getUint32(20) === 205;
  }
  // Files of your own, by their kind: apps (.nwa) to your apps, PICO-8 carts to NumPico, pictures, PDFs, videos and
  // books to Your files, the rest to Retro-Go. What reads them (apps.js, pico.js, media.js) is fetched when one comes,
  // not with the page.
  async function addFiles(all) {
    const nwa = all.filter((f) => /\.nwa$/i.test(f.name)), p8 = [];
    if (pk) for (const f of all) if (await isCart(f)) p8.push(f);
    const media = all.filter((f) => !p8.includes(f) && MEDIA_FILES.test(f.name));
    const rest = all.filter((f) => !nwa.includes(f) && !p8.includes(f) && !media.includes(f));
    try {
      if ((nwa.length || media.length) && !window.npApps) await script('apps.js');
      if (p8.length && !window.npPico) await script('pico.js');
      if (media.length && !window.npMedia) await script('media.js');
    } catch (e) { toast("That didn't load, try again"); return; }
    if (nwa.length) await addApps(nwa);
    if (p8.length) await addCarts(p8);
    if (rest.length && rg) await addRoms(rest);
    if (media.length) await addMedia(media);
  }

  // ------------------------------------------------------------------ moving games around
  // Drag an icon. Among your games it changes where its game sits in the launcher. Out of them, its game is taken
  // out. From the other groups into them, its game is added, where you let go of it. A click still shows the game.
  // On a phone, hold one of yours, then tap where it goes.
  let dragging = null, justDragged = false, holding = null, cancelDrag = () => {};
  function commitOrder() {  // (your games as they now are, then the rest in the order they had)
    const mine = [...$('#in').children].map((b) => b.dataset.id);
    st.order = mine.concat(st.order.filter((id) => !mine.includes(id)));
    render();
  }
  // where something on the shelf is laid out on the page, whatever is sliding it at the moment
  const pagePos = (e) => { let x = 0, y = 0; for (let n = e; n; n = n.offsetParent) { x += n.offsetLeft; y += n.offsetTop; } return [x, y]; };
  // a change to the shelf: what it moves slides from where it is seen to its new place (not with reduced motion)
  function slide(change) {
    if (still()) return change();
    const all = [...buttons.values()].concat([...document.querySelectorAll('#games .sec, #games .foot, #in-more .app, #in .gb, #add, #in-files .app, #add-files')]);
    const before = new Map(all.filter((e) => e.offsetParent).map((e) => { const r = e.getBoundingClientRect(); return [e, [r.left + scrollX, r.top + scrollY]]; }));
    change();
    for (const [e, was] of before) {
      if (e._slide) { e._slide.cancel(); e._slide = null; }
      if (!e.offsetParent || !e.animate) continue;
      const [x, y] = pagePos(e), dx = was[0] - x, dy = was[1] - y;
      if (Math.abs(dx) < 1 && Math.abs(dy) < 1) continue;
      e._slide = e.animate([{ transform: 'translate(' + dx + 'px,' + dy + 'px)' }, { transform: 'none' }], { duration: 220, easing: 'cubic-bezier(0.2, 0.9, 0.25, 1)' });
    }
  }
  // (the groups as they are now seen become the shelf's order: a game stays where you left it)
  function commitShelf() {
    const rest = [...$('#small').children, ...$('#big').children].map((b) => b.dataset.id), there = new Set(rest);
    let i = 0;
    shelfOrder = shelfOrder.map((id) => (there.has(id) ? rest[i++] : id));
    store('numplay-shelf', shelfOrder.join(','));
  }
  // While an icon is dragged, the place it would take if you let go is kept open for it: a slot among yours when the
  // pointer is over your games, and otherwise the slot nearest the pointer in its own group, Games or Big games (the
  // slots are where they were when it came in: they don't move, only which icon sits in them, so an icon sliding
  // away can never send it back). Near the top or the foot of the window the page moves under it. Letting go keeps
  // what is shown, and the icon stays there.
  function draggable() {
    const yours = $('#in'), hint = $('#in-hint');
    $('#games').addEventListener('pointerdown', (e) => {
      const b = e.target.closest('.app[data-id]');
      if (!b || e.button || e.ctrlKey) return;  // (ctrl and a press is the menu, on a Mac)
      if (e.pointerType === 'touch') {
        if (b.parentNode !== yours || other()) return;  // (another calculator's games are files: they have no order)
        if (holding === b) { b.classList.remove('held'); holding = null; justDragged = true; return; }
        if (holding && holding !== b) {  // (a phone: the held icon goes where you tap)
          const from = holding;
          holding.classList.remove('held'); holding = null; justDragged = true;
          if (from.parentNode === yours) slide(() => yours.insertBefore(from, [...yours.children].indexOf(from) < [...yours.children].indexOf(b) ? b.nextSibling : b));
          commitOrder();
          return;
        }
        const t = setTimeout(() => { holding = b; b.classList.add('held'); justDragged = true; toast('Now tap where it goes'); }, 450);
        const stop = () => { clearTimeout(t); removeEventListener('pointerup', stop); removeEventListener('pointercancel', stop); };
        addEventListener('pointerup', stop); addEventListener('pointercancel', stop);
        return;
      }
      dragging = { b, x: e.clientX, y: e.clientY, px: e.clientX, py: e.clientY, on: false };
    });
    const tick = () => {
      const d = dragging;
      if (!d || !d.on) return;
      d.raf = requestAnimationFrame(tick);
      // (the page moves under it at the top and the foot of the window, once the pointer has come there from further in:
      // a drag that starts at an edge doesn't set the page moving)
      const edge = 64;
      if (d.py > edge) d.up = true;
      if (d.py < innerHeight - edge) d.down = true;
      const v = d.py < edge && d.up ? d.py - edge : d.py > innerHeight - edge && d.down ? d.py - (innerHeight - edge) : 0;
      if (v) scrollBy(0, Math.max(-20, Math.min(20, v * 0.4)));
      d.ghost.style.transform = 'translate(' + (d.px - d.dx) + 'px,' + (d.py - d.dy) + 'px) scale(1.1) rotate(-4deg)';
      const top = $('#in-head').parentNode.getBoundingClientRect().top - 12, g = yours.getBoundingClientRect();
      const inside = d.inside = d.px > g.left - 30 && d.px < g.right + 30 && d.py > top && d.py < g.bottom + 20;
      const box = !d.no && inside ? yours : $(big(d.b.dataset.id) ? '#big' : '#small');
      if (d.b.parentNode !== box) {
        slide(() => { box.appendChild(d.b); searchApply(); $('#n-in').textContent = yours.children.length; });
        d.slots = null;
      }
      if (box !== yours || !other()) {  // (into the slot nearest the pointer)
        const kids = [...box.children].filter((k) => k.offsetParent), now = kids.indexOf(d.b);
        if (!d.slots) d.slots = kids.map((k) => { const [x, y] = pagePos(k); return [x + 27.5, y + 28]; });
        const px = d.px + scrollX, py = d.py + scrollY;
        let best = 0, bd = Infinity;
        d.slots.forEach(([x, y], i) => { const dd = (x - px) ** 2 + (y - py) ** 2; if (dd < bd) { bd = dd; best = i; } });
        if (best !== now && kids[best]) slide(() => box.insertBefore(d.b, best > now ? kids[best].nextSibling : kids[best]));
      }
      yours.classList.toggle('over', inside);
      const say = d.no ? 'no room for it' : d.was ? (!inside ? 'let go to take it out' : other() ? '' : 'drag to reorder') : inside ? 'let go to add it' : 'drop it here to add it';
      if (hint.textContent !== say) hint.textContent = say;
    };
    addEventListener('pointermove', (e) => {
      const d = dragging;
      if (!d) return;
      if (!(e.buttons & 1)) { if (d.on) cancelDrag(); else dragging = null; return; }  // (no button held: its release was lost)
      d.px = e.clientX; d.py = e.clientY;
      if (d.on || Math.hypot(e.clientX - d.x, e.clientY - d.y) < 6) return;
      d.on = true;
      d.was = isIn(d.b.dataset.id);
      d.no = !d.was && d.b.classList.contains('nofit');
      d.from = [d.b.parentNode, d.b.nextSibling];  // (where it goes back to if the drag is called off)
      stopArrival();
      deselect();
      $('#tip').classList.remove('show');
      const r = d.b.getBoundingClientRect();
      d.dx = d.x - r.left; d.dy = d.y - r.top;
      d.ghost = el('div', 'drag-ghost' + (d.no ? ' no' : ''));
      d.ghost.appendChild(el('img', '', { src: d.b.querySelector('img').src, alt: '' }));
      d.ghost.style.width = r.width + 'px';
      document.body.appendChild(d.ghost);
      d.b.classList.add('placeholder');
      document.body.classList.add('dragging-icon');
      yours.classList.toggle('aim', !d.was && !d.no);
      hint.hidden = false;
      tick();
    });
    // (the drag over: `keep` what is shown, or put the icon back where it was picked up)
    const end = (keep) => {
      const d = dragging;
      if (!d) return;
      dragging = null;
      if (!d.on) return;
      cancelAnimationFrame(d.raf);
      justDragged = keep;
      setTimeout(() => { justDragged = false; }, 0);
      document.body.classList.remove('dragging-icon');
      yours.classList.remove('aim', 'over');
      hint.textContent = 'drag to reorder';
      const id = d.b.dataset.id, g = d.ghost;
      if (!keep) slide(() => { d.from[0].insertBefore(d.b, d.from[1] && d.from[1].parentNode === d.from[0] ? d.from[1] : null); searchApply(); });
      else {
        const here = d.b.parentNode === yours;
        commitShelf();
        if (d.no) { if (d.inside) refuse(id); }                                                   // no room: it says why
        else if (here && !d.was) toggle(id, false, other() ? null : [...yours.children].map((k) => k.dataset.id));  // in: added, there
        else if (!here && d.was) toggle(id);                                                      // out: taken out
        else if (here && !other()) commitOrder();                                                 // among yours: its new place
      }
      arrange();  // (the shelf as things now are, whatever came of it)
      if (d.b.offsetParent) {  // (into its place)
        const [x, y] = pagePos(d.b);
        g.style.transition = 'transform 180ms cubic-bezier(0.2, 0.9, 0.25, 1)';
        g.style.transform = 'translate(' + (x - scrollX) + 'px,' + (y - scrollY) + 'px) scale(1) rotate(0deg)';
      } else { g.style.transition = 'opacity 150ms linear'; g.style.opacity = 0; }
      // (the icon is seen again once the one that was carried has settled on it, unless it is being carried again)
      setTimeout(() => { g.remove(); if (!(dragging && dragging.on && dragging.b === d.b)) d.b.classList.remove('placeholder'); }, 190);
    };
    cancelDrag = () => end(false);
    addEventListener('pointerup', () => end(true));
    addEventListener('pointercancel', cancelDrag);
    addEventListener('blur', cancelDrag);
    addEventListener('contextmenu', () => { if (dragging && !dragging.on) dragging = null; });
  }

  // Your own apps and files go in the launcher after your games, in the order they have here: drag one among the
  // others of its group to move it (on a phone, hold it, then tap where it goes)
  function ownDraggable() {
    let d = null, held = null;
    const group = (b) => b.parentNode, apps = (b) => [...group(b).children].filter((k) => k.classList.contains('nwa'));
    const movable = (t) => { const b = t.closest && t.closest('.app.own.nwa'); return b && b.parentNode.matches('#in-more, #in-files') ? b : null; };
    const commit = () => {
      const k = [...document.querySelectorAll('#in-more .nwa, #in-files .nwa')].map((b) => b.dataset.k);
      st.apps = [...st.apps].sort((a, b) => k.indexOf('a' + a.key) - k.indexOf('a' + b.key));
      render();
    };
    const put = (b, i) => {  // (b into the i-th place among its group's apps)
      const kids = apps(b), now = kids.indexOf(b);
      if (i !== now && kids[i]) slide(() => group(b).insertBefore(b, i > now ? kids[i].nextSibling : kids[i]));
    };
    $('#games').addEventListener('pointerdown', (e) => {
      const b = movable(e.target);
      if (!b || e.button || e.ctrlKey) return;
      if (e.pointerType === 'touch') {
        if (held === b) { b.classList.remove('held'); held = null; justDragged = true; return; }
        if (held && group(held) === group(b)) {
          put(held, apps(b).indexOf(b));
          held.classList.remove('held'); held = null; justDragged = true;
          commit();
          return;
        }
        const t = setTimeout(() => { if (held) held.classList.remove('held'); held = b; b.classList.add('held'); justDragged = true; toast('Now tap where it goes'); }, 450);
        const stop = () => { clearTimeout(t); removeEventListener('pointerup', stop); removeEventListener('pointercancel', stop); };
        addEventListener('pointerup', stop); addEventListener('pointercancel', stop);
        return;
      }
      d = { b, x: e.clientX, y: e.clientY, on: false };
    });
    const end = (keep) => {
      const x = d;
      d = null;
      if (!x || !x.on) return;
      justDragged = true;
      setTimeout(() => { justDragged = false; }, 0);
      document.body.classList.remove('dragging-icon');
      if (!keep) slide(() => x.from[0].insertBefore(x.b, x.from[1] && x.from[1].parentNode === x.from[0] ? x.from[1] : null));
      const [px, py] = pagePos(x.b);
      x.ghost.style.transition = 'transform 180ms cubic-bezier(0.2, 0.9, 0.25, 1)';
      x.ghost.style.transform = 'translate(' + (px - scrollX) + 'px,' + (py - scrollY) + 'px) scale(1) rotate(0deg)';
      setTimeout(() => { x.ghost.remove(); x.b.classList.remove('placeholder'); }, 190);
      if (keep) commit();
    };
    addEventListener('pointermove', (e) => {
      if (!d) return;
      if (!(e.buttons & 1)) return end(false);
      if (!d.on) {
        if (Math.hypot(e.clientX - d.x, e.clientY - d.y) < 6) return;
        d.on = true;
        d.from = [group(d.b), d.b.nextSibling];
        deselect();
        $('#tip').classList.remove('show');
        const r = d.b.getBoundingClientRect();
        d.dx = d.x - r.left; d.dy = d.y - r.top;
        d.ghost = document.body.appendChild(el('div', 'drag-ghost'));
        d.ghost.appendChild(el('img', '', { src: d.b.querySelector('img').src, alt: '' }));
        d.ghost.style.width = r.width + 'px';
        d.b.classList.add('placeholder');
        document.body.classList.add('dragging-icon');
        // (its group's places as they are now: they stay put while the icons slide between them)
        d.slots = apps(d.b).map((k) => { const [x, y] = pagePos(k); return [x + 27.5, y + 28]; });
      }
      d.ghost.style.transform = 'translate(' + (e.clientX - d.dx) + 'px,' + (e.clientY - d.dy) + 'px) scale(1.1) rotate(-4deg)';
      const px = e.clientX + scrollX, py = e.clientY + scrollY;
      let best = 0, bd = Infinity;
      d.slots.forEach(([x, y], i) => { const dd = (x - px) ** 2 + (y - py) ** 2; if (dd < bd) { bd = dd; best = i; } });
      put(d.b, best);
    });
    addEventListener('pointerup', () => end(true));
    addEventListener('pointercancel', () => end(false));
    addEventListener('blur', () => end(false));
  }

  // ------------------------------------------------------------------ remembering a pick
  function save() {
    const a = st.app, p = new URLSearchParams();
    p.set('games', ordered().join(','));
    if (st.cap !== 'std') p.set('space', st.cap);
    if (st.lang !== 'en') p.set('lang', st.lang);
    if (a.icon !== 'NumPlay') p.set('icon', a.icon);
    if (a.name !== (PRESETS[a.icon] || [0, 'NumPlay'])[1]) p.set('name', a.name);
    if (a.open === 'matrices') p.set('open', 'matrices' + (a.secret ? '-' + a.secret : '') + (a.hint ? '' : '-nohint'));
    const h = p.toString();
    if (h !== location.hash.slice(1)) try { history.replaceState(null, '', '#' + h); } catch (e) { /* (a file:// page) */ }
    store('numplay-studio2', h);  // (2: since the games are ranked)
    store('numplay-order2', st.order.join(','));  // (2: since the games are ranked)
  }
  // (the picks kept here win as the page opens: an old address from the browser's history or a bookmark would
  // bring back old ones. A link's are taken when nothing is kept, or when it is followed with the page open)
  function restore(link) {
    const h = (!link && store('numplay-studio2')) || location.hash.slice(1);
    const p = new URLSearchParams(h);
    const known = kit.games.filter((g) => g !== rg && g !== pk).sort((a, b) => (a.xl - b.xl) || ((a.rank || 99) - (b.rank || 99))).map((g) => g.id);
    const saved = (store('numplay-order2') || '').split(',').filter((id) => known.includes(id));
    const linked = p.has('games') ? p.get('games').split(',').filter((id) => known.includes(id)) : null;
    // the order: the link's picks first, in its order, then the rest as last time, then the kit's
    st.order = [...new Set([...(linked || []), ...saved, ...known])];
    st.picked = new Set(linked || kit.games.filter((g) => g.default).map((g) => g.id));
    st.cap = spaces().some((x) => x.id === p.get('space')) ? p.get('space') : 'std';
    st.lang = LANGS[p.get('lang')] && kit.langs.includes(p.get('lang')) ? p.get('lang') : 'en';
    const icon = p.get('icon');
    st.app.icon = PRESETS[icon] ? icon : icon === 'custom' && custom ? 'custom' : 'NumPlay';
    st.app.name = p.has('name') ? p.get('name').slice(0, 20) : (PRESETS[st.app.icon] || [0, 'NumPlay'])[1];
    const open = (p.get('open') || '').split('-');
    st.app.open = open[0] === 'matrices' ? 'matrices' : 'numplay';
    st.app.secret = Math.min(SECRETS.length - 1, Math.max(0, parseInt(open[1], 10) || 0));
    st.app.hint = !open.includes('nohint');
    if (solo()) st.picked = new Set([solo()]);
    // a pick that no longer fits the calculator (the kit grew): drop the biggest games until it does
    const big = ordered().sort((a, b) => flash(a) - flash(b));
    while (nwItems().reduce((a, it) => a + it.bytes, 0) > nwCap() && big.length) st.picked.delete(big.pop());
  }

  // ------------------------------------------------------------------ the kit
  const cache = new Map();
  function fetchBytes(path) {
    if (!cache.has(path))
      cache.set(path, fetch(path).then((r) => {
        if (!r.ok) throw new Error(path + ': ' + r.status);
        if (!path.endsWith('.gz')) return r.arrayBuffer().then((b) => new Uint8Array(b));
        return new Response(r.body.pipeThrough(new DecompressionStream('gzip'))).arrayBuffer().then((b) => new Uint8Array(b));
      }));
    const p = cache.get(path);
    p.catch(() => cache.delete(path));
    return p;
  }
  const fetchObj = (rel) => fetchBytes(KIT + rel + '.gz');
  // a game's object in the app's language, or English when that language's kit hasn't got it
  // (a big game's is the English one: kit.json "en")
  const objPath = (id) => {
    const g = st.lang !== 'en' && kits[st.lang] && kits[st.lang].byId[id];
    return (g && !g.en ? st.lang + '/' : '') + 'games/' + id + '.o';
  };
  // ...and a big game's own app (kit.json "alone"), the same way
  const appPath = (id) => objPath(id).replace(/games\/[^/]+\.o$/, 'apps/' + id + '.nwa');
  async function loadKit(lang) {
    if (lang === 'en' || kits[lang]) return;
    const k = await fetch(KIT + lang + '/kit.json').then((r) => { if (!r.ok) throw new Error(r.status); return r.json(); });
    k.byId = Object.fromEntries(k.games.map((g) => [g.id, g]));
    kits[lang] = k;
  }

  let tools = null;
  function script(src) {
    return new Promise((ok, no) => {
      const s = document.createElement('script');
      s.src = src; s.onload = ok; s.onerror = () => no(new Error(src));
      document.head.appendChild(s);
    });
  }
  function loadTools() {
    if (!tools) tools = (async () => {
      const wasm = Promise.all([fetchBytes('ld/ld.wasm'), fetchBytes('ld/objcopy.wasm')]);
      await script('ld/ld.js');
      const ld = window.Module;
      await script('ld/objcopy.js');
      const oc = window.Module;
      const [lw, ow] = await wasm;
      return { ld: [ld, lw], oc: [oc, ow] };
    })().catch((e) => { tools = null; throw e; });
    return tools;
  }
  async function run([factory, wasm], args, files) {
    let log = '';
    const m = await factory({ wasmBinary: wasm, print: (s) => { log += s + '\n'; }, printErr: (s) => { log += s + '\n'; } });
    for (const [n, d] of Object.entries(files)) m.FS.writeFile(n, d);
    let code = 0;
    try { code = m.callMain(args); } catch (e) { if (e && typeof e.status === 'number') code = e.status; else throw e; }
    return { m, code, log };
  }

  // A relocatable ARM object (e_flags 0, like nwlink's): one section and one global symbol for
  // each of `secs` ({ name, data, sym, flags, type }).
  function elfObject(secs) {
    const enc = new TextEncoder();
    const shstr = '\0' + secs.map((s) => s.name).join('\0') + '\0.symtab\0.strtab\0.shstrtab\0';
    const str = '\0' + secs.map((s) => s.sym).join('\0') + '\0';
    const shs = enc.encode(shstr), sts = enc.encode(str);
    let at = 52;
    const offs = secs.map((s) => { const o = at; at = align4(at + s.data.length); return o; });
    const symOff = at, nsym = secs.length + 1, strOff = symOff + 16 * nsym;
    const shsOff = strOff + sts.length, shOff = align4(shsOff + shs.length), nsh = secs.length + 4;
    const b = new Uint8Array(shOff + 40 * nsh), v = new DataView(b.buffer);
    b.set([0x7f, 0x45, 0x4c, 0x46, 1, 1, 1], 0);
    v.setUint16(16, 1, true); v.setUint16(18, 40, true); v.setUint32(20, 1, true);
    v.setUint32(32, shOff, true);
    v.setUint16(40, 52, true); v.setUint16(46, 40, true); v.setUint16(48, nsh, true); v.setUint16(50, nsh - 1, true);
    secs.forEach((s, i) => b.set(s.data, offs[i]));
    let sn = 1;
    secs.forEach((s, i) => {
      const o = symOff + 16 * (i + 1);
      v.setUint32(o, sn, true); sn += enc.encode(s.sym).length + 1;
      v.setUint32(o + 8, s.data.length, true); v.setUint8(o + 12, 0x10 | (s.type === undefined ? 1 : s.type)); v.setUint16(o + 14, i + 1, true);
    });
    b.set(sts, strOff); b.set(shs, shsOff);
    const sh = (i, name, type, flags, off, sz, link, info, al, es) => {
      const o = shOff + 40 * i;
      [name, type, flags, 0, off, sz, link, info, al, es].forEach((x, k) => v.setUint32(o + 4 * k, x, true));
    };
    let nameAt = 1;
    secs.forEach((s, i) => { sh(i + 1, nameAt, 1, s.flags || 2, offs[i], s.data.length, 0, 0, s.align || 1, 0); nameAt += enc.encode(s.name).length + 1; });
    const n = secs.length;
    sh(n + 1, shstr.indexOf('.symtab'), 2, 0, symOff, 16 * nsym, n + 2, 1, 4, 16);
    sh(n + 2, shstr.indexOf('.strtab'), 3, 0, strOff, sts.length, 0, 0, 1, 0);
    sh(n + 3, shstr.indexOf('.shstrtab'), 3, 0, shsOff, shs.length, 0, 0, 1, 0);
    return b;
  }

  // The ROM table Retro-Go reads (np_roms, as tools/romtable.py makes it): "NPRM", version 1, the
  // count, then 52 bytes per game (offset, size, system, 3 spare bytes, its name in 40), then the games.
  function romTable(roms) {
    let at = align4(ROM_HEAD + ROM_ENTRY * roms.length);
    const offs = roms.map((r) => { const o = at; at = align4(at + r.bytes.length); return o; });
    const d = new Uint8Array(at), v = new DataView(d.buffer), enc = new TextEncoder();
    v.setUint32(0, 0x4D52504E, true); v.setUint32(4, 1, true); v.setUint32(8, roms.length, true);
    roms.forEach((r, i) => {
      const e = ROM_HEAD + ROM_ENTRY * i;
      v.setUint32(e, offs[i], true); v.setUint32(e + 4, r.bytes.length, true); d[e + 8] = r.sys;
      d.set(enc.encode(r.name).slice(0, 40), e + 12);
      d.set(r.bytes, offs[i]);
    });
    return d;
  }
  const romObject = (table) => elfObject([{ name: '.rodata.np_roms', sym: 'np_roms', data: table, align: 4 }]);
  // The app's name, and how it starts (launcher/app_name.c): 'D', 1, flags (1 Matrices, 2 no hint), the secret
  function appObject() {
    const a = st.app, name = new TextEncoder().encode((a.name || ' ').slice(0, 20));
    const nz = new Uint8Array(name.length + 1); nz.set(name);
    const flags = (a.open === 'matrices' ? 1 : 0) | (a.hint ? 0 : 2);
    return elfObject([{ name: '.rodata.eadk_app_name', sym: 'eadk_app_name', data: nz },
                      { name: '.rodata.np_defaults', sym: 'np_defaults', data: new Uint8Array([0x44, 1, flags, a.secret]) }]);
  }

  // An icon of your own: 55x56 pixels in RGB565, LZ4 compressed, as nwlink's png-icon-o makes them
  function lz4(src) {
    const n = src.length, out = [], hash = new Int32Array(4096).fill(-1);
    const len = (l) => { while (l >= 255) { out.push(255); l -= 255; } out.push(l); };
    let anchor = 0, i = 0;
    while (i + 12 <= n) {  // (a match starts 12 bytes before the end at the latest, and ends 5 before)
      const k = Math.imul(src[i] | src[i + 1] << 8 | src[i + 2] << 16 | src[i + 3] << 24, 2654435761) >>> 20, ref = hash[k];
      hash[k] = i;
      if (ref >= 0 && i - ref < 65536 && src[ref] === src[i] && src[ref + 1] === src[i + 1] && src[ref + 2] === src[i + 2] && src[ref + 3] === src[i + 3]) {
        let m = 4;
        while (i + m < n - 5 && src[ref + m] === src[i + m]) m++;
        const lit = i - anchor;
        out.push((Math.min(lit, 15) << 4) | Math.min(m - 4, 15));
        if (lit >= 15) len(lit - 15);
        for (let j = anchor; j < i; j++) out.push(src[j]);
        out.push((i - ref) & 255, (i - ref) >> 8);
        if (m - 4 >= 15) len(m - 4 - 15);
        i += m; anchor = i;
      } else i++;
    }
    const lit = n - anchor;
    out.push(Math.min(lit, 15) << 4);
    if (lit >= 15) len(lit - 15);
    for (let j = anchor; j < n; j++) out.push(src[j]);
    return new Uint8Array(out);
  }
  async function iconFrom(file) {
    const img = await createImageBitmap(file);
    const c = document.createElement('canvas');
    c.width = 55; c.height = 56;
    const g = c.getContext('2d');
    g.fillStyle = '#ffffff';  // (the calculator's home screen is white: see-through parts become white)
    g.fillRect(0, 0, 55, 56);
    const s = Math.max(55 / img.width, 56 / img.height);
    g.imageSmoothingQuality = 'high';
    g.drawImage(img, (55 - img.width * s) / 2, (56 - img.height * s) / 2, img.width * s, img.height * s);
    const px = g.getImageData(0, 0, 55, 56).data, raw = new Uint8Array(55 * 56 * 2);
    for (let p = 0, q = 0; p < px.length; p += 4, q += 2) {
      const v = ((px[p] >> 3) << 11) | ((px[p + 1] >> 2) << 5) | (px[p + 2] >> 3);
      raw[q] = v & 255; raw[q + 1] = v >> 8;
    }
    const obj = elfObject([{ name: '.rodata.eadk_app_icon', sym: 'eadk_app_icon', data: lz4(raw), flags: 3, type: 0 }]);
    return { url: c.toDataURL('image/png'), obj };
  }
  // the same from a 55 x 56 canvas (one of your files' icons, media.js)
  function iconObject(c) {
    const v = icon565(c), raw = new Uint8Array(2 * v.length);
    v.forEach((x, i) => { raw[2 * i] = x & 255; raw[2 * i + 1] = x >> 8; });
    return elfObject([{ name: '.rodata.eadk_app_icon', sym: 'eadk_app_icon', data: lz4(raw), flags: 3, type: 0 }]);
  }

  // Bytes the installer writes for an .nwa (tools/kit.py's installed_size), less its own start code.
  function installedSize(nwa) {
    const v = new DataView(nwa.buffer, nwa.byteOffset, nwa.byteLength);
    const shoff = v.getUint32(32, true), shnum = v.getUint16(48, true), shstrndx = v.getUint16(50, true);
    const sh = (i) => { const o = shoff + 40 * i; return [0, 1, 2, 3, 4, 5, 6, 7, 8, 9].map((k) => v.getUint32(o + 4 * k, true)); };
    const strs = sh(shstrndx), dec = new TextDecoder();
    const name = (n) => { let e = strs[4] + n; while (nwa[e]) e++; return dec.decode(nwa.subarray(strs[4] + n, e)); };
    const secs = [];
    for (let i = 0; i < shnum; i++) { const h = sh(i); if (h[2] & 2 && h[1] !== 8) secs.push([name(h[0]), h[5], Math.max(h[8], 1)]); }
    const group = (n) => n === '.rodata.eadk_app_name' ? 0 : n === '.rodata.eadk_app_icon' ? 1 :
      n === '.text' || n.startsWith('.text.') ? 2 : n === '.rodata.eadk_api_level' ? -1 :
      n === '.data' || n.startsWith('.data.') ? 4 : 3;
    let at = 32;
    for (let g = 0; g < 5; g++) {
      if (g === 2 || g === 4) at = align4(at);
      for (const [n, sz, al] of secs) if (group(n) === g) at = ((at + al - 1) & ~(al - 1)) + sz;
    }
    return at;
  }

  // Retro-Go on its own (kit apps/RetroGo-app.o.gz, linked without its games) and its table of games, as
  // games/retrogo's Makefile links RetroGo.nwa: ld -r -T roms.ld, then stripped
  async function buildRetroGo() {
    const [t, app] = await Promise.all([loadTools(), fetchBytes(KIT + 'apps/RetroGo-app.o.gz')]);
    const files = { 'app.o': app, 'roms.o': romObject(romTable(st.roms)),
      'roms.ld': 'SECTIONS {\n  .rodata.np_roms : { KEEP(*(.rodata.np_roms)) np_retrogo_end = .; }\n}\n' };
    const l = await run(t.ld, ['-r', '-T', 'roms.ld', 'app.o', 'roms.o', '-o', 'out.nwa'], files);
    if (l.code) throw new Error(l.log || 'ld ' + l.code);
    const s = await run(t.oc, ['--strip-unneeded', 'in.nwa', 'out.nwa'], { 'in.nwa': l.m.FS.readFile('out.nwa') });
    if (s.code) throw new Error(s.log || 'objcopy ' + s.code);
    const nwa = s.m.FS.readFile('out.nwa');
    const n = installedSize(nwa);
    if (n > capacity()) throw new Error("That's " + size(n - capacity()) + ' more than the calculator holds');
    return { bytes: nwa, file: 'RetroGo.nwa' };
  }

  async function build() {
    if (rgAlone()) return buildRetroGo();
    await loadKit(st.lang);
    const one = solo();
    if (one) return { bytes: await fetchBytes(KIT + appPath(one) + '.gz'), file: game(one).alone.file };
    const k = langKit();
    const sel = ordered();
    const roms = rg && st.roms.length, carts = pk && st.carts.length;
    if (roms) sel.push(rg.id);
    if (carts) sel.push(pk.id);
    const lang = st.lang === 'en' ? '' : st.lang + '/';
    const iconObj = st.app.icon === 'custom' && custom ? Promise.resolve(custom.obj) : fetchObj('variants/' + st.app.icon + '-icon.o');
    const [t, base, arena, icon, ...objs] = await Promise.all([loadTools(), fetchObj(lang + 'base.o'), fetchObj(lang + 'arena.o'), iconObj]
      .concat(sel.map((id) => fetchObj(objPath(id)))));
    const files = { 'base.o': base, 'arena.o': arena, 'app.o': appObject(), 'icon.o': icon };
    sel.forEach((id, i) => { files[id + '.o'] = objs[i]; });
    const args = k.link.concat(['-T', 'numplay.ld', 'base.o', 'arena.o', 'app.o', 'icon.o'], sel.map((id) => id + '.o'));
    if (entries() > MAX_GAMES) throw new Error("That's more than the " + MAX_GAMES + ' games and apps NumPlay holds');
    const apps = st.apps.filter((x) => !x.media);
    if (st.apps.some((x) => x.media)) apps.push(await filesApp());
    for (const a of apps) {
      files[a.id + '.o'] = a.obj;
      files[a.id + '-entry.o'] = a.entry;
      args.push(a.id + '.o', a.id + '-entry.o');
    }
    if (roms) {
      files['roms.o'] = romObject(romTable(st.roms));
      args.push('roms.o');
    }
    if (carts) {  // (in NumPico's block: tools/gen_games.py's script)
      files['carts.o'] = elfObject([{ name: '.rodata.np_carts', sym: 'np_carts', data: npPico.cartTable(st.carts), align: 4 }]);
      args.push('carts.o');
    }
    // the launcher shows the games in the order of their entries: yours, not the kit's
    const keep = sel.map((id) => 'KEEP(*(.rodata.np_games.' + String((k.byId[id] || byId[id]).index).padStart(2, '0') + '))')
      .concat(apps.map((a) => 'KEEP(*(.rodata.np_games.' + a.id + '))')).join('\n    ');
    const head = k.script.head.replace('KEEP(*(SORT_BY_NAME(.rodata.np_games.*)))', keep);
    // ...and the games' blocks in the kit's order: NumPlay's own games first, in the app area, then the big ones,
    // which find the calculator's files past it too (Enlarged Extra Apps)
    const block = (id) => k.script.blocks[id] || kit.script.blocks[id];
    const index = (id) => (k.byId[id] || byId[id]).index;
    // (your apps go before the big games, in the app area: they look for the calculator's files there; each one's RAM
    // is at the start of the arena, as a game's is, tools/gen_games.py's arena.s)
    const ids = sel.slice().sort((a, b) => index(a) - index(b)), firstXl = ids.findIndex((id) => byId[id].xl);
    const parts = ids.map(block);
    parts.splice(firstXl < 0 ? parts.length : firstXl, 0, ...apps.map((a) => kit.script.app.replace(/@ID@/g, a.id).replace(/@N@/g, a.index)));
    const ram = apps.map((a) => {
      const bss = (a.data + 7) & ~7, heap = (bss + a.bss + 7) & ~7;
      return '    np_' + a.id + '_data = np_arena;\n    np_' + a.id + '_bss = np_arena + ' + bss + ';\n    np_' + a.id + '_heap = np_arena + ' + heap + ';\n';
    }).join('');
    const tail = k.script.tail.replace('*(.np_arena) }', '*(.np_arena)\n' + ram + '  }');
    if (ram && tail === k.script.tail) throw new Error('no arena in the script');
    files['numplay.ld'] = head + parts.join('') + tail;
    const l = await run(t.ld, args.concat(['-o', 'out.nwa']), files);
    if (l.code) throw new Error(l.log || 'ld ' + l.code);
    const s = await run(t.oc, ['--strip-unneeded', 'in.nwa', 'out.nwa'], { 'in.nwa': l.m.FS.readFile('out.nwa') });
    if (s.code) throw new Error(s.log || 'objcopy ' + s.code);
    const nwa = s.m.FS.readFile('out.nwa');
    const n = installedSize(nwa) + k.runtime;
    if (n > capacity()) throw new Error("That's " + size(n - capacity()) + ' more than the calculator holds');
    return { bytes: nwa, file: 'NumPlay.nwa' };
  }

  function download(bytes, file, type = 'application/octet-stream') {
    const a = el('a', '', { download: file, href: URL.createObjectURL(new Blob([bytes], { type })) });
    document.body.appendChild(a);
    a.click();
    setTimeout(() => { URL.revokeObjectURL(a.href); a.remove(); }, 2000);
  }
  async function go(btn, sheet) {
    if (other()) return portGo(btn);
    if (sheet && usbOk()) return installUsb(btn);
    if (btn.classList.contains('busy')) return;
    btn.classList.add('busy');
    const key = btn.closest('.key3d, .fkey');
    if (key) key.classList.add('down');  // (its key stays in while NumPlay is made)
    try {
      const out = await build();
      download(out.bytes, out.file);
      if (sheet) openSheet(out.file);
    } catch (e) {
      console.error(e);
      toast(/more than/.test(e.message) ? e.message : solo() ? "Couldn't get " + game(solo()).alone.file + ', try again' : "Couldn't make NumPlay.nwa, try again");
    } finally {
      btn.classList.remove('busy');
      if (key) key.classList.remove('down');
    }
  }
  function prefetch() {
    if (other()) return;
    if (usbOk()) loadInstaller().catch(() => {});
    if (solo()) { const one = solo(); loadKit(st.lang).then(() => fetchBytes(KIT + appPath(one) + '.gz')).catch(() => {}); return; }
    loadTools().catch(() => {});
    loadKit(st.lang).then(() => {
      const lang = st.lang === 'en' ? '' : st.lang + '/';
      for (const p of [lang + 'base.o', lang + 'arena.o', 'variants/' + (PRESETS[st.app.icon] ? st.app.icon : 'NumPlay') + '-icon.o']) fetchObj(p).catch(() => {});
      for (const id of st.picked) fetchObj(objPath(id)).catch(() => {});
      if (st.roms.length) fetchObj(objPath(rg.id)).catch(() => {});
      if (st.carts.length) fetchObj(objPath(pk.id)).catch(() => {});
    }).catch(() => {});
  }

  // ------------------------------------------------------------------ installing straight on the calculator
  // Where the browser has WebUSB (Chrome, Edge), Install puts NumPlay on the NumWorks itself, as NumWorks' installer
  // does (install.js, over usb.js). The browser's list of devices opens at once, NumPlay is made meanwhile, and the
  // calculator's screen asks for it; then the space above Install is what's written, and NumPlay's blocks come on the
  // screen one by one as their bytes go; at the end the screen is the calculator's home with NumPlay picked. Its
  // files are backed up first (Saves keeps them) and owed to it (saves.js's owe: kept with the page closed too): the
  // restart empties them, and Epsilon answers USB again only once plugged in again or back on its home screen, which
  // the screen and Install then ask for, with no time limit; they go back as soon as it answers. Elsewhere, Install
  // downloads.
  const usbOk = () => !!(navigator.usb && window.isSecureContext);
  const NOTE = 'numplay-install-cut', NAMED = 'numplay-installed';
  let installing = null;  // the install under way: { blocks: [{ e, at, bg }] the screen's, shown once at of the bytes are written, again: its files wait for it to be plugged in again }
  const waitTill = () => (installing && installing.again ? 'Unplug the calculator and plug it back in first' : 'Wait till NumPlay is on your calculator');
  let installer = null;
  const loadInstaller = () => installer || (installer = Promise.all([saves().then(() => script('install.js')), fetchBytes('ld/eadk.o'), loadTools()])
    .catch((e) => { installer = null; throw e; }));
  const TICK = '<svg class="tick" viewBox="0 0 18 18" aria-hidden="true"><path d="M3.5 9.5l3.6 3.6 7.4-8" fill="none" stroke="currentColor" stroke-width="2.6" stroke-linecap="round" stroke-linejoin="round"/></svg>';
  // busy: Installing, dimmed; again: what gets its files back, dimmed; done: On your calculator (the dock: Installed),
  // with a check
  function instButtons(state) {
    for (const b of [$('#install'), $('#dock-install')]) {
      b.classList.toggle('busy', state === 'busy' || state === 'again');
      if (state === 'busy') b.textContent = 'Installing';
      else if (state === 'again') b.textContent = b.id === 'install' ? 'Unplug it, plug it back in' : 'Plug it back in';
      else if (state === 'done') b.innerHTML = TICK + (b.id === 'install' ? 'On your calculator' : 'Installed');
    }
    if (!state) $('#install').textContent = 'Install on my calculator';
  }
  // the screen: 'plug' (it asks for the calculator), 'fill' (NumPlay's blocks, none in yet), 'again' (it asks for the
  // calculator plugged in again), 'home' (the calculator's home, with the app picked: { name, icon }), or '' (the
  // space, as it is)
  function usbScreen(mode, app) {
    const u = $('#usb'), map = $('#usb-map');
    $('#usb-say').textContent = mode === 'again' ? 'Unplug it, plug it back in' : 'Plug in your calculator';
    $('#usb-sub').textContent = mode === 'again' ? 'or go to its home screen, for your saves' : '';
    u.className = 'usb' + (mode ? ' ' + mode : '');
    if (mode === 'again') return;
    map.textContent = '';
    if (mode === 'fill') {  // (a copy of the space as it is, every block of NumPlay's free, in the order they're written)
      const keyOf = new Map([...tiles].map(([k, e]) => [e, k])), copy = new Map(), all = items();
      for (const e of $('#map').children) map.appendChild(copy.set(keyOf.get(e), e.cloneNode(true)).get(keyOf.get(e)));
      const sum = all.reduce((a, it) => a + it.bytes, 0) || 1;
      let at = 0;
      installing.blocks = all.map((it) => {
        const e = copy.get(it.key);
        at += it.bytes;
        if (!e) return null;
        const b = { e, at: at / sum, bg: e.style.background };
        e.style.background = '';
        e.classList.add('free');
        for (const k of e.children) k.style.visibility = 'hidden';
        return b;
      }).filter(Boolean);
    }
    if (mode === 'home') {
      $('#usb-icon').src = app.icon;
      $('#usb-name').textContent = app.name;
    }
    $('#status-line').textContent = restLine();
  }
  // so much of n written: the space above Install fills with it, and the blocks in by then come on the screen
  function written(done, n) {
    const mbs = (b) => (b / MiB).toFixed(2) + ' MB', meter = document.querySelector('.meter');
    leftRun++;  // (no count of the space left goes on)
    meter.classList.remove('over');
    meter.classList.add('writing');
    $('#m-fill').style.width = (100 * done / n) + '%';
    $('#m-would').style.width = '0%';
    $('#m-left').textContent = mbs(done);
    $('#m-of').textContent = 'of ' + mbs(n) + ' on your calculator';
    const line = $('#m-of').parentElement;
    if (line.scrollWidth > line.clientWidth) $('#m-of').textContent = 'of ' + mbs(n);  // (a narrow stage: one line still)
    $('#m-bar').setAttribute('aria-label', mbs(done) + ' of ' + mbs(n) + ' on your calculator');
    $('#dock-used').textContent = mbs(done) + ' of ' + mbs(n);
    for (const b of (installing && installing.blocks) || []) {
      if (b.in || done < b.at * n - 1) continue;
      b.in = true;
      b.e.classList.remove('free');
      b.e.style.background = b.bg;
      for (const k of b.e.children) k.style.visibility = '';
      if (!still() && b.e.animate) b.e.animate(POP, { duration: 240, easing: SPRING });
    }
  }
  // what an error says, short
  function sayUsb(e) {
    if (e && /more than/.test(e.message)) return e.message;  // (NumPlay doesn't fit what you picked)
    if (e && e.code === 'gone') return 'The calculator was unplugged. Plug it in and try again';
    if (e && e.code === 'busy') return "The browser didn't let this page use USB. Close other tabs using the calculator and try again";
    if (e && e.code && e.message) return e.message.replace(/\.$/, '');
    return "Couldn't install NumPlay, try again";
  }
  // (the games run on Upsilon's RAM: the link says so for NumPlay's own, the kit for each game)
  const upsilonOk = () => (solo() ? !!byId[solo()].upsilon : rgAlone() ? !!rg.upsilon :
    ordered().every((id) => byId[id].upsilon) && (!st.roms.length || !!rg.upsilon) && (!st.carts.length || !!pk.upsilon) && !st.apps.length);
  const named = () => (store(NAMED) || '').split('\n').filter(Boolean);
  async function installUsb(btn) {
    if (installing) { if (installing.again) toast(waitTill()); return; }
    // (the list of devices, in the press: the browser shows it only then)
    let ask;
    try { ask = navigator.usb.requestDevice({ filters: [{ vendorId: 0x0483, productId: 0xA291 }] }); } catch (e) { ask = Promise.reject(e); }
    stopArrival();
    deselect();
    closePops();
    installing = { blocks: [] };
    const key = btn.closest('.key3d, .fkey');
    if (key) key.classList.add('down');
    instButtons('busy');
    usbScreen('plug');
    const one = solo(), made = build(), ready = loadInstaller();
    made.catch(() => {});
    ready.catch(() => {});
    try {
      let device;
      try { device = await ask; } catch (e) {
        if (e && e.name === 'NotFoundError') return;  // (none picked)
        throw Object.assign(e || new Error('USB'), { code: 'busy' });
      }
      const out = await made, [, eadk, t] = await ready;
      usbScreen('fill');
      const calc = await npUsb.open(device);
      let res;
      try {
        // (the files an install before owes it go back first: then they are among its files, kept and owed again)
        const due = npSavesUi.owed(calc.serial);
        if (due.length && (await npInstall.putBack(calc, due)).saves !== 'unknown') npSavesUi.owe(calc.serial, null);
        let noted = null;
        try { noted = JSON.parse(store(NOTE) || 'null'); } catch (e) { /* (none) */ }
        res = await npInstall.install(calc, out.bytes, {
          run: (tool, args, files) => run(tool === 'ld' ? t.ld : t.oc, args, files).then((r) => ({ code: r.code, log: r.log, file: (n) => r.m.FS.readFile(n) })),
          eadk, upsilon: upsilonOk(), replace: one || rgAlone() ? [] : npInstall.NAMES.concat(named()),
          files: (before, c) => { npSavesUi.owe(c.serial, before); return npSavesUi.keep(c, before); },
          note: (rec) => store(NOTE, rec ? JSON.stringify(rec) : ''), noted,
          also: npSavesUi.owed(calc.serial),
          progress: (p) => { if (p.phase === 'write') written(p.done, p.total); },
          usb: navigator.usb, wait: Infinity,
        });
      } catch (e) {
        await calc.close().catch(() => {});
        throw e;
      }
      // on it; its files back once it answers again: at once if it comes back by itself, else once it's plugged in
      // again or back on its home screen, which the screen and Install ask for meanwhile
      written(res.size, res.size);
      if (!one && !rgAlone()) store(NAMED, [res.name].concat(named().filter((n) => n !== res.name)).slice(0, 8).join('\n'));
      let back = await Promise.race([res.back, wait(3000).then(() => null)]);
      if (!back) {
        installing.again = true;
        usbScreen('again');
        instButtons('again');
        back = await res.back;
      }
      if (back.saves !== 'unknown') npSavesUi.owe(calc.serial, null);
      usbScreen('home', { name: res.name, icon: one ? KIT + 'icons/' + one + '.png' : rgAlone() ? KIT + 'icons/' + rg.id + '.png' : iconUrl() });
      instButtons('done');
      if (back.saves === 'put back') toast('Your saves are back on it');
      if (back.saves === 'unknown') toast("Its saves didn't go back on it. Saves puts them back when it's plugged in");
      await wait(2600);
    } catch (e) {
      if (!e || !e.code) console.error(e);  // (not one install.js and usb.js tell)
      toast(sayUsb(e));
    } finally {
      installing = null;
      if (key) key.classList.remove('down');
      document.querySelector('.meter').classList.remove('writing');
      instButtons('');
      usbScreen('');
      leftNow = null;
      render();
    }
  }

  // ------------------------------------------------------------------ the app's own settings
  let popOpen = null, popAt = null;
  function openPop(pop, chip, side) {
    if (popOpen === pop) return closePops();
    closePops();
    pop.hidden = false;
    popOpen = pop;
    popAt = [chip, side];
    chip.setAttribute('aria-expanded', 'true');
    placePop();
  }
  function placePop() {
    const pop = popOpen, [chip, side] = popAt;
    // (what opened it may be out of sight, a setting's row while a game is shown: then it goes by the stage's button)
    const from = chip.offsetParent ? chip : $('#w-act').offsetParent ? $('#w-act') : $('#m-bar');
    const r = from.getBoundingClientRect(), w = pop.offsetWidth, h = pop.offsetHeight;
    if (r.bottom < 0 || r.top > innerHeight) {  // (it is scrolled away, as on a phone far down the shelf)
      pop.style.left = Math.max(12, (innerWidth - w) / 2) + 'px';
      pop.style.top = Math.max(12, (innerHeight - h) / 2) + 'px';
      return;
    }
    if (side && r.right + 14 + w < innerWidth - 12) {  // (beside it, over the calculator, not over what it changes)
      pop.style.left = (r.right + 14) + 'px';
      pop.style.top = Math.max(12, Math.min(innerHeight - h - 12, r.top - 10)) + 'px';
      return;
    }
    pop.style.left = Math.max(12, Math.min(innerWidth - w - 12, r.left)) + 'px';
    pop.style.top = (r.bottom + 10 + h > innerHeight - 12 && r.top - h - 10 > 12 ? r.top - h - 10 : r.bottom + 10) + 'px';
  }
  function closePops() {
    for (const p of document.querySelectorAll('.pop')) p.hidden = true;
    for (const c of document.querySelectorAll('[aria-haspopup]')) c.setAttribute('aria-expanded', 'false');
    popOpen = null;
  }
  function renderApp() {
    const box = $('#icons');
    box.textContent = '';
    for (const v of kit.variants) {
      const b = el('button', '', { type: 'button', role: 'radio', 'aria-checked': st.app.icon === v, 'aria-label': PRESETS[v][0], 'data-tip': PRESETS[v][0] });
      b.appendChild(el('img', '', { src: KIT + 'variants/' + v + '.png', alt: '' }));
      b.addEventListener('click', () => {
        st.app.icon = v;
        st.app.name = PRESETS[v][1];
        if (v === 'NumPlay-Matrices') st.app.open = 'matrices';
        renderApp(); render();
      });
      box.appendChild(b);
    }
    if (custom) {
      const b = el('button', 'custom', { type: 'button', role: 'radio', 'aria-checked': st.app.icon === 'custom', 'aria-label': 'Your icon', 'data-tip': 'Your icon' });
      b.appendChild(el('img', '', { src: custom.url, alt: '' }));
      b.addEventListener('click', () => { st.app.icon = 'custom'; renderApp(); render(); });
      box.appendChild(b);
    }
    const up = el('button', 'upload', { type: 'button', 'aria-label': 'Your own picture', 'data-tip': 'Your own picture' });
    up.innerHTML = '<svg viewBox="0 0 24 24" width="18" height="18" fill="none" stroke="currentColor" stroke-width="2.2" stroke-linecap="round"><path d="M12 5v14"/><path d="M5 12h14"/></svg>';
    up.addEventListener('click', () => $('#icon-file').click());
    box.appendChild(up);
    $('#app-name').value = st.app.name;
    for (const b of document.querySelectorAll('[data-open]')) b.setAttribute('aria-checked', b.dataset.open === st.app.open);
    $('#secret-row').hidden = st.app.open !== 'matrices';
    $('#secret').value = String(st.app.secret);
    $('#hint').checked = st.app.hint;
    const langs = $('#langs');
    langs.textContent = '';
    for (const l of kit.langs) {
      const b = el('button', '', { type: 'button', role: 'radio', 'aria-checked': st.lang === l });
      b.textContent = LANGS[l][1];
      b.addEventListener('click', async () => {
        try { await loadKit(l); } catch (e) { toast("That language didn't load, try again"); return; }
        const was = st.lang;
        st.lang = l;
        const over = usedBytes() - capacity();  // (NumPlay in another language is a little bigger or smaller)
        if (over > 0) { st.lang = was; toast('In ' + LANGS[l][1] + ' that\'s ' + size(over) + ' too much: take a game out first'); return; }
        closePops(); renderApp(); render();
      });
      langs.appendChild(b);
    }
  }

  // ------------------------------------------------------------------ the calculator's space for apps
  // Pick yours: its name and size, the installer's figure on each; with Nwagra, how to get it
  function renderSpaces() {
    const box = $('#spaces');
    box.textContent = '';
    for (const sp of spaces()) {
      const b = el('button', '', { type: 'button', role: 'radio', 'aria-checked': st.cap === sp.id,
        'data-tip': Math.round(sp.size / 1024) + ' KB in NumWorks\' installer' });
      b.appendChild(el('span')).textContent = SPACES[sp.id] || sp.id;
      b.appendChild(el('b')).textContent = mb(sp.size);
      b.addEventListener('click', () => {
        if (!setSpace(sp.id)) return;
        if (nwagra()) { renderSpaces(); placePop(); } else closePops();
      });
      box.appendChild(b);
    }
    $('#nwagra').hidden = !nwagra();
  }
  function setSpace(id) {
    if (id === st.cap) return true;
    const was = st.cap, picked = new Set(st.picked), had = before;
    st.cap = id;
    const one = ordered().find(alone);
    if (one && ordered().length > 1) {  // (it goes on its own here: the rest come back when it's out)
      before = ordered().filter((x) => x !== one);
      st.picked = new Set([one]);
      toast(byId[one].title + ' goes on its own in ' + mb(capacity()) + '. Pick it again to get your other games back');
    } else if (before && !solo()) {  // (room beside it here: your other games come back, as many as fit)
      for (const x of before) if (total(ordered().concat([x])) <= capacity()) st.picked.add(x);
      before = null;
    }
    const over = usedBytes() - capacity();
    if (over > 0) { st.cap = was; st.picked = picked; before = had; toast('Take ' + size(over) + ' of games out first'); return false; }
    render();
    return true;
  }

  // ------------------------------------------------------------------ your calculator
  // The NumWorks, or another calculator the games are made for: there, only its games show, picked as on the
  // NumWorks, and Download makes a zip of their files with how to install them. Without kit/ports/ports.json (an
  // older kit) the others are coming soon.
  const other = () => st.calc !== 'numworks';
  const known = (t) => Object.prototype.hasOwnProperty.call(CALCS, t);
  const portList = (t = st.calc) => (ports && known(t) && ports.targets[t]) || null;
  const SOON = [];  // (calculators built for, but not ready yet)
  const calcReady = (t) => t === 'numworks' ||
    (!SOON.includes(t) && !!portList(t) && Object.keys(portList(t)).some((id) => buttons.has(id)));
  const onCalc = (id) => !other() || !!portList()[id];
  const portPicks = () => st.order.filter((id) => st.port[st.calc].has(id) && buttons.has(id) && onCalc(id));
  const portFiles = (e) => e.files || [e.file];
  function setCalc(id) {
    stopArrival();
    if (holding) { holding.classList.remove('held'); holding = null; }
    st.calc = known(id) && calcReady(id) ? id : 'numworks';
    const c = CALCS[st.calc], o = other();
    if (o && !st.port[st.calc]) {  // (as last time, or the games NumPlay starts with; as many as fit, the biggest out first)
      const list = portList(), saved = store('numplay-port-' + st.calc);
      const picks = st.port[st.calc] = new Set((saved !== null ? saved.split(',') : kit.games.filter((g) => g.default).map((g) => g.id))
        .filter((x) => list[x] && buttons.has(x)));
      let n = [...picks].reduce((a, x) => a + list[x].size, 0);
      for (const x of [...picks].sort((a, b) => list[b].size - list[a].size)) {
        if (n <= c.space * MiB) break;
        picks.delete(x);
        n -= list[x].size;
      }
    }
    document.documentElement.classList.toggle('other', o);
    // (Your own: Game Boy games on the TI-84 Plus CE and the TI-Nspire, the rest nowhere but on the NumWorks)
    const gb = o && gbCalc();
    document.documentElement.classList.toggle('gb', gb);
    $('#add .add-text').textContent = gb ? 'Add Game Boy games' : 'Add game files';
    $('#add-what').textContent = gb ? '.gb or .gbc' : ownWhat;
    $('#own-file').accept = gb ? '.gb,.gbc' : ownAccept;
    $('#veil span').textContent = gb ? 'Drop to add to your games' : 'Drop to add to your NumPlay';
    for (const [gid, b] of buttons) b.classList.toggle('away', !onCalc(gid));
    $('#calc-chip-label').textContent = c.name;
    $('#calc-chip').dataset.tip = c.name + '|your calculator';
    // its picture, as big as the NumWorks's (2000 of its pixels as tall), with Studio's screen under its cut-out LCD (a
    // hair under the bezel all round), and the bar beside it from the top of its screen; the NumWorks's back in its well
    const scr = $('#screen'), dev = document.querySelector('.device');
    if (o) {
      const [w, l, t, r, b] = c.pic, m = 1.5, pc = (v, of) => (100 * v / of).toFixed(3) + '%';
      const img = $('#port-img'), src = 'calcs/' + st.calc + '-full.webp', box = $('#port-calc');
      if (img.getAttribute('src') !== src) {  // (its screen shows with it, not before)
        box.classList.add('loading');
        Object.assign(img, { src, alt: 'A ' + c.name });
        img.decode().catch(() => {}).then(() => { if (img.getAttribute('src') === src) box.classList.remove('loading'); });
      }
      Object.assign(scr.style, { left: pc(l - m, w), top: pc(t - m, 2000), width: pc(r - l + 2 * m, w), height: pc(b - t + 2 * m, 2000) });
      $('#port-calc').prepend(scr);
      dev.style.setProperty('--pw', 'calc(var(--cw) * ' + (w / 1018).toFixed(4) + ')');
      dev.style.setProperty('--pa', w + ' / 2000');
      dev.style.setProperty('--mt', ((t - 47) / 1018).toFixed(4));
      [W, H] = [c.screen[0], Math.round(c.screen[1] * 0.925)];
    } else if (scr.parentNode.id === 'port-calc') {
      scr.removeAttribute('style');
      document.querySelector('.well').appendChild(scr);
      for (const v of ['--pw', '--pa', '--mt']) dev.style.removeProperty(v);
      [W, H] = [320, 222];
    }
    // (the Casio's screen is wider: a game's 320 by 240 picture goes in the middle of it, squeezed to its height)
    scr.classList.toggle('wide', o && c.screen[0] / c.screen[1] > 1.5);
    const main = $('#install');
    main.textContent = o ? 'Download ' + c.zip : 'Install on my calculator';
    main.disabled = false;
    pointed = null;
    for (const x of document.querySelectorAll('.app.at')) x.classList.remove('at');
    if (o && tab === 'saves') showTab('games');
    hidePreview();
    searchApply();
    render();
  }
  // (render's part for another calculator: the icons, as on the NumWorks, and its Download)
  function renderPort(used, cap) {
    const c = CALCS[st.calc], list = portList(), picks = st.port[st.calc];
    for (const [id, b] of buttons) {
      if (!list[id]) continue;
      const on = picks.has(id);
      const no = !on && used + list[id].size > cap;
      b.classList.toggle('on', on);
      b.setAttribute('aria-label', byId[id].title + (on ? ', in your games' : no ? ', no room' : ''));
      b.classList.toggle('nofit', no);
    }
    $('#in-more').classList.remove('out');  // (a NumWorks game on its own leaves nothing out here)
    for (const r of gbs()) {
      const x = gbRoom(r), no = !r.on && x.no;
      r.btn.classList.toggle('nofit', no);
      r.btn.setAttribute('aria-label', r.name + (r.on ? ', in your games' : no ? ', ' + (x.why || 'no room') : ''));
    }
    arrange();
    const ids = portPicks();
    $('#install').disabled = !ids.length && !gbs().some((r) => r.on);
    store('numplay-port-' + st.calc, ids.join(','));
    words();
    save();
  }
  function togglePort(id) {
    const picks = st.port[st.calc], b = buttons.get(id);
    if (picks.has(id)) {
      picks.delete(id);
      bump(b, 'pop-off');
    } else {
      const over = usedBytes() + portList()[id].size - capacity();
      if (over > 0) { bump(b, 'shake'); overflow(over); return; }
      picks.add(id);
      bump(b, 'pop-on');
    }
    render();
  }
  function renderCalcs() {
    const box = $('#calcs');
    box.textContent = '';
    for (const [id, c] of Object.entries(CALCS)) {
      const ok = calcReady(id);
      const b = el('button', '', { type: 'button', role: 'radio', 'aria-checked': st.calc === id });
      b.disabled = !ok;
      b.appendChild(el('img', '', { src: 'calcs/' + id + '.png', alt: '' }));
      const t = b.appendChild(el('span'));
      t.appendChild(el('b')).textContent = c.name;
      if (c.models || !ok) t.appendChild(el('small')).textContent = ok ? c.models : 'Coming soon';
      b.addEventListener('click', () => {
        closePops();
        if (id === st.calc) return;
        if (installing) return toast(waitTill());
        setCalc(id);
        store('numplay-calc', id);
        try {  // (the address names it, so it can be shared)
          const u = new URL(location.href);
          if (other()) u.searchParams.set('calc', id); else u.searchParams.delete('calc');
          history.replaceState(null, '', u.pathname + u.search + u.hash);
        } catch (e) { /* (a file:// page) */ }
      });
      box.appendChild(b);
    }
  }

  // The zip: each file stored as it is, with its CRC-32, then the central directory
  const CRC = new Uint32Array(256).map((_, n) => {
    let c = n;
    for (let k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320 ^ (c >>> 1) : c >>> 1;
    return c;
  });
  function crc32(d) {
    let c = -1;
    for (let i = 0; i < d.length; i++) c = CRC[(c ^ d[i]) & 255] ^ (c >>> 8);
    return (c ^ -1) >>> 0;
  }
  function zip(files) {
    const enc = new TextEncoder(), d = new Date();
    const time = d.getHours() << 11 | d.getMinutes() << 5 | d.getSeconds() >> 1;
    const day = (d.getFullYear() - 1980) << 9 | (d.getMonth() + 1) << 5 | d.getDate();
    const out = [], dir = [];
    let at = 0;
    for (const f of files) {
      const name = enc.encode(f.name), n = f.data.length, crc = crc32(f.data);
      const loc = new Uint8Array(30 + name.length), cen = new Uint8Array(46 + name.length);
      const lv = new DataView(loc.buffer), cv = new DataView(cen.buffer);
      lv.setUint32(0, 0x04034b50, true);
      cv.setUint32(0, 0x02014b50, true);
      cv.setUint16(4, 20, true);  // (made by version 2.0)
      for (const [v, o] of [[lv, 4], [cv, 6]]) {  // (the fields both have, from "version needed")
        v.setUint16(o, 10, true);  // (1.0: stored)
        v.setUint16(o + 2, 0x800, true);  // (names in UTF-8)
        v.setUint16(o + 6, time, true);
        v.setUint16(o + 8, day, true);
        v.setUint32(o + 10, crc, true);
        v.setUint32(o + 14, n, true);
        v.setUint32(o + 18, n, true);
        v.setUint16(o + 22, name.length, true);
      }
      cv.setUint32(42, at, true);
      loc.set(name, 30);
      cen.set(name, 46);
      out.push(loc, f.data);
      dir.push(cen);
      at += loc.length + n;
    }
    const end = new Uint8Array(22), ev = new DataView(end.buffer);
    ev.setUint32(0, 0x06054b50, true);
    ev.setUint16(8, files.length, true);
    ev.setUint16(10, files.length, true);
    ev.setUint32(12, dir.reduce((a, c) => a + c.length, 0), true);
    ev.setUint32(16, at, true);
    return new Blob(out.concat(dir, [end]), { type: 'application/zip' });
  }
  // (with Game Boy games: where they go, and how they're played, before and after the last step)
  const GB_STEPS = {
    ti84ce: [['Game Boy games: run TIBOYCE, then pick one']],
    nspire: [["Make a folder retrogo in My Documents and send the files of the zip's retrogo folder into it"], ['Game Boy games: open retrogo (the document, not the folder), then pick one']],
  };
  // (Game Boy games alone: the emulator is all there is to send and open)
  const GB_ALONE = {
    ti84ce: [['Unzip @zip'], ['Send the files with ', ['TI Connect CE', TICONNECT]], ['Press prgm, pick TIBOYCE, press enter, then pick a game']],
    nspire: [CALCS.nspire.steps[0], ['Unzip @zip'], ['Send retrogo.tns with TI-Nspire Link'], GB_STEPS.nspire[0],
      ['Open retrogo (the document, not the folder), then pick a game']],
  };
  const portSteps = (t, gb, kit) => {
    const s = CALCS[t].steps, more = gb ? GB_STEPS[t] || [] : [];
    if (more.length && !kit) return GB_ALONE[t];
    return more.length ? s.slice(0, -1).concat(more.slice(0, -1), s.slice(-1), more.slice(-1)) : s;
  };
  // its README.txt: how to install them (but unzipping), and which file is which game (gb: your Game Boy games'
  // files, [{ names, title }])
  function readme(t, ids, gb = []) {
    const c = CALCS[t], list = portList(t);
    const line = (segs) => segs.map((s) => (typeof s === 'string' ? s : s[0] + ' (' + s[1] + ')')).join('');
    const steps = portSteps(t, gb.length, ids.length).filter((s) => !s.some((x) => typeof x === 'string' && x.includes('@zip')));
    const emu = !gb.length ? [] : t === 'ti84ce' ? [[TIBOY.files.join(' '), 'TI-Boy CE, which plays the Game Boy games']]
      : [[portFiles(list[rg.id]).join(' '), 'Retro-Go, which plays the Game Boy games']];
    const files = ids.map((id) => [portFiles(list[id]).join(' '), byId[id].title]).concat(emu, gb.map((x) => [x.names.join(' '), x.title]));
    const w = Math.max(...files.map(([f]) => f.length)) + 3;
    return ['NumPlay for the ' + c.name, '', 'How to install them']
      .concat(steps.map((s, i) => (i + 1) + '. ' + line(s)), c.warn ? ['', line(c.warn)] : [], ['', 'The games'],
        files.map(([f, title]) => f.padEnd(w) + title),
        gb.length && t === 'ti84ce' ? ['', 'TI-Boy CE is by calc84maniac, under the GNU GPL 3.0 (TI-Boy CE/LICENSE.html). Its source: ' + npRoms.TIBOY_SOURCE] : [],
        ['', 'Made by Mason Chen as part of NumPlay', 'https://github.com/Mason363/NumPlay', ''])
      .join('\r\n');
  }
  async function portGo(btn) {
    const t = st.calc, c = CALCS[t], list = portList(t), ids = portPicks(), gb = gbs().filter((r) => r.on);
    const keys = [$('#install')];
    if ((!ids.length && !gb.length) || btn.classList.contains('busy')) return;
    for (const b of keys) b.classList.add('busy');
    openPortSheet(t, gb.length, ids.length);
    try {
      const names = [...new Set(ids.flatMap((id) => portFiles(list[id])))];
      // (and with Game Boy games, their emulator: TI-Boy CE's files and its license, or Retro-Go)
      const emu = !gb.length ? [] : t === 'ti84ce' ? TIBOY.files.concat(['LICENSE.html']).map((n) => ['tiboyce/' + n, n === 'LICENSE.html' ? 'TI-Boy CE/' + n : n])
        : portFiles(list[rg.id]).map((n) => [KIT + 'ports/' + t + '/' + encodeURIComponent(n), n]);
      const data = await Promise.all(names.map((n) => fetchBytes(KIT + 'ports/' + t + '/' + encodeURIComponent(n))).concat(emu.map(([u]) => fetchBytes(u))));
      const files = names.map((name, i) => ({ name, data: data[i] })).concat(emu.map(([, name], i) => ({ name, data: data[names.length + i] })));
      const made = [];
      if (gb.length) {
        // (TI-Boy CE's AppVars named apart from every one NumPlay's games have)
        const taken = t === 'ti84ce' ? Object.values(list).flatMap(portFiles).map((n) => n.split('.')[0].toUpperCase()) : null;
        npRoms.files(t, gb.map((r) => r.g), taken).forEach((x, i) => {
          for (const f of x.files) files.push({ name: f.name, data: f.bytes });
          made.push({ names: x.files.map((f) => f.name), title: gb[i].name });
        });
      }
      files.push({ name: 'README.txt', data: new TextEncoder().encode(readme(t, ids, made)) });
      download(zip(files), c.zip, 'application/zip');
    } catch (e) {
      console.error(e);
      closeSheet();
      toast("Couldn't make " + c.zip + ', try again');
    } finally {
      for (const b of keys) b.classList.remove('busy');
    }
  }
  function openPortSheet(t, gb, kit) {
    const c = CALCS[t];
    const fill = (node, segs) => {
      for (const x of segs) {
        if (typeof x === 'string') node.append(x.replace('@zip', c.zip));
        else node.appendChild(el('a', '', { href: x[1], target: '_blank', rel: 'noopener' })).textContent = x[0];
      }
    };
    $('#port-file').textContent = c.zip;
    const ol = $('#port-steps'), warn = $('#port-warn');
    ol.textContent = '';
    portSteps(t, gb, kit).forEach((segs, i) => {
      const li = ol.appendChild(el('li'));
      li.appendChild(el('span', 'step-icon n')).textContent = i + 1;
      fill(li.appendChild(el('span')), segs);
    });
    warn.textContent = '';
    warn.hidden = !c.warn;
    if (c.warn) fill(warn, c.warn);
    $('#port-sheet').hidden = false;
    $('#port-sheet .sheet-close').focus();
  }

  // ------------------------------------------------------------------ the calculator in 3D, and its sticker
  // The calculator is built from its photo (1018 by 2000 pixels; --u is one of them on the page): its front
  // has a hole where the screen sits, down in a recess 14 deep, with the recess's walls round it; its long
  // edges are rounded (a quarter circle of 30, as the photo shows them) before its sides, 132 deep. The
  // star sticker is one piece of foil laid over all of that: flat on the frame by the screen, down the step
  // into the recess, and round the edge onto the side. Each surface is lit from the same light.
  const STAR = { size: 230, from: 849, lip: 915, step: 14, edge: 988, top: 215 };  // (the artwork's span, unfolded)
  const EDGE_R = 30, EDGE_N = 9, EDGE_C = 2 * EDGE_R * Math.sin(Math.PI / 4 / EDGE_N), DEPTH = 132;
  const EDGE_A = Array.from({ length: EDGE_N }, (_, i) => (i + 0.5) * 90 / EDGE_N);  // (each facet's angle)
  const LIGHT = [-0.25, -0.6, 0.76];
  const lit = (n) => 0.78 + 0.22 * (n[0] * LIGHT[0] + n[1] * LIGHT[1] + n[2] * LIGHT[2]) / 0.76;  // (the front is 1)
  const U = (n) => 'calc(var(--u) * ' + (+n.toFixed(3)) + ')';
  const grey = (n, base) => { const v = Math.round(Math.min(255, base * lit(n))); return 'rgb(' + v + ',' + v + ',' + v + ')'; };
  const part = (parent, tag, cls, css) => { const e = el(tag, cls); Object.assign(e.style, css); parent.appendChild(e); return e; };
  const deg = (a) => a * Math.PI / 180;
  // The sticker itself is a picture drawn by a small WebGL shader, from a map of what's where on it (drawn
  // with a 2D canvas: the white vinyl die-cut round a star, the gold foil on it, the ink printed on the foil,
  // and the height of it all, for its rounded edge and the line embossed in the foil). The vinyl is matte
  // white with a soft edge and a thin shadow under it; the foil is metal, so it shows the room it's in (soft
  // lights up left and up right, a strip light above, a darker floor), with a fine grain, and that sliding
  // across it as the calculator turns; the ink is matte; a clear gloss coat over it all catches the
  // pointer's light. Every piece of the sticker on the calculator copies this one picture.
  const ART = 512;
  const sticker = { draw: null, leaves: [], text: ['STAR', 'ON GITHUB'], view: [0.3, 0.05], light: [-0.5, 0.6, 0.8] };
  function starPath(ctx, k, scale) {  // (the star of app.css's --star-paper: 100 units, turned -12 degrees)
    ctx.beginPath();
    for (let i = 0; i < 10; i++) {
      const a = deg(-90 + 36 * i - 12), r = (i % 2 ? 17.5 : 40) * scale;
      const x = (50 + r * Math.cos(a)) * k, y = (52 + r * Math.sin(a)) * k;
      if (i) ctx.lineTo(x, y); else ctx.moveTo(x, y);
    }
    ctx.closePath();
  }
  function stickerMap() {
    const k = ART / 100;
    const layer = (draw, blur) => {
      const c = el('canvas');
      c.width = c.height = ART;
      const x = c.getContext('2d', { willReadFrequently: true });
      if (blur) x.filter = 'blur(' + blur + 'px)';
      x.fillStyle = x.strokeStyle = '#ffffff';
      x.lineJoin = 'round';
      draw(x);
      return x.getImageData(0, 0, ART, ART).data;
    };
    const font = (w, px) => w + ' ' + px + 'px -apple-system, BlinkMacSystemFont, "Helvetica Neue", Arial, sans-serif';
    const vinyl = (x) => { starPath(x, k, 1); x.lineWidth = 14 * k; x.fill(); x.stroke(); };
    const foil = (x) => { starPath(x, k, 1); x.lineWidth = 3 * k; x.fill(); x.stroke(); };
    const ridge = (x) => { starPath(x, k, 0.8); x.lineWidth = 0.8 * k; x.stroke(); };
    const ink = (x) => {
      const [big, small] = sticker.text;
      x.translate(50 * k, 53 * k);
      x.rotate(deg(-12));
      x.textAlign = 'center';
      x.font = font(800, (big.length > 3 ? 11.5 : 14.5) * k);
      x.fillText(big, 0, 2.5 * k);
      x.font = font(750, 3.6 * k);
      if ('letterSpacing' in x) x.letterSpacing = (0.5 * k) + 'px';
      x.fillText(small, 0, 8.6 * k);
    };
    const V = layer(vinyl), F = layer(foil), I = layer(ink), Vb = layer(vinyl, 0.9 * k), Fb = layer(foil, 0.3 * k), Rb = layer(ridge, 0.35 * k);
    const out = new Uint8Array(ART * ART * 4);
    for (let i = 3; i < out.length; i += 4) {
      out[i - 3] = V[i]; out[i - 2] = F[i]; out[i - 1] = I[i];
      out[i] = Math.min(255, Vb[i] * 0.6 + Fb[i] * 0.16 + Rb[i] * 0.3 + I[i] * 0.04);
    }
    return out;
  }
  const STICKER_FS = `precision highp float;
    varying vec2 uv;
    uniform sampler2D map;
    uniform vec3 light;  // toward the light, in the sticker's space (x right, y up, z out of it)
    uniform vec2 view;   // where the viewer is, as the calculator turns
    uniform float px;
    uniform float shadowed;  // (the pieces round the edge overlap a little: only the flat ones draw the shadow)
    float H(vec2 q) { return texture2D(map, q).a; }
    float hash(vec2 q) { return fract(sin(dot(q, vec2(12.9898, 78.233))) * 43758.5453); }
    float blob(vec2 q, vec2 c, float r) { vec2 d = q - c; return exp(-dot(d, d) / r); }
    // the room behind the viewer, as a mirror at this angle sees it: brighter above, a soft box up left, a
    // strip light across the ceiling, a window to the right, something dark low down
    float room(vec3 R) {
      vec2 q = R.xy / max(R.z, 0.2);
      float e = 0.34 + 0.24 * clamp(q.y + 0.35, 0.0, 1.0);
      e += 1.3 * blob(q, vec2(-0.55, 0.12), 0.035);
      e += 0.85 * exp(-pow((q.y - 0.3 + 0.18 * q.x) / 0.035, 2.0));
      e += 0.75 * blob(q, vec2(0.22, -0.08), 0.02);
      e -= 0.24 * blob(q, vec2(-0.25, -0.5), 0.06);
      return max(e, 0.05);
    }
    void main() {
      vec4 m = texture2D(map, uv);
      float g = hash(floor(uv * 640.0));
      vec3 n = normalize(vec3((H(uv - vec2(px, 0.0)) - H(uv + vec2(px, 0.0))) * 9.0 + (g - 0.5) * 0.05 * m.g,
        (H(uv + vec2(0.0, px)) - H(uv - vec2(0.0, px))) * 9.0 + (hash(floor(uv * 640.0) + 7.0) - 0.5) * 0.05 * m.g, 1.0));
      vec2 p = (uv - 0.5) * vec2(1.0, -1.0);
      vec3 V = normalize(vec3(view - p * 0.9, 1.0)), L = normalize(light), R = reflect(-V, n);
      float e = room(R) + 1.1 * pow(max(dot(R, L), 0.0), 16.0);
      float flake = pow(g, 28.0) * pow(max(dot(R, L), 0.0), 3.0) * 1.4;
      vec3 gold = vec3(1.0, 0.76, 0.33);
      vec3 foil = gold * e * (0.92 + 0.16 * g) + vec3(1.0, 0.95, 0.82) * (pow(max(e - 0.9, 0.0), 2.0) * 0.5 + flake);
      float diff = max(dot(n, L), 0.0);
      vec3 vinyl = vec3(0.968, 0.964, 0.955) * (0.8 + 0.2 * diff) * (0.985 + 0.03 * hash(floor(uv * 860.0)));
      vec3 ink = vec3(0.2, 0.12, 0.02) * (0.85 + 0.15 * diff);
      vec3 c = mix(vinyl, foil, m.g);
      c = mix(c, ink, m.b * m.g);
      vec3 h = normalize(L + V);
      c += pow(max(dot(n, h), 0.0), 160.0) * 0.6 + pow(1.0 - max(dot(n, V), 0.0), 4.0) * 0.1;
      float shadow = shadowed * (1.0 - m.r) * texture2D(map, uv + vec2(-light.x, light.y) * 2.5 * px).a * 0.34;
      gl_FragColor = vec4(c * m.r, m.r + shadow);
    }`;
  function stickerRenderer() {
    const c = el('canvas');
    c.width = c.height = ART;
    const gl = c.getContext('webgl', { premultipliedAlpha: true, preserveDrawingBuffer: true, antialias: false });
    if (!gl) {  // (no WebGL: the same sticker, flat)
      const x = c.getContext('2d'), k = ART / 100;
      x.lineJoin = 'round';
      return () => {
        x.clearRect(0, 0, ART, ART);
        starPath(x, k, 1); x.lineWidth = 14 * k; x.fillStyle = x.strokeStyle = '#f6f5f2'; x.fill(); x.stroke();
        const gr = x.createLinearGradient(0, 0, ART, ART);
        gr.addColorStop(0, '#fbe7a1'); gr.addColorStop(0.5, '#c8901a'); gr.addColorStop(1, '#f2cf6a');
        starPath(x, k, 1); x.lineWidth = 3 * k; x.fillStyle = x.strokeStyle = gr; x.fill(); x.stroke();
        return c;
      };
    }
    const sh = (type, src) => { const o = gl.createShader(type); gl.shaderSource(o, src); gl.compileShader(o); return o; };
    const prog = gl.createProgram();
    gl.attachShader(prog, sh(gl.VERTEX_SHADER, 'attribute vec2 p; varying vec2 uv; void main() { uv = vec2(p.x * 0.5 + 0.5, 0.5 - p.y * 0.5); gl_Position = vec4(p, 0.0, 1.0); }'));
    gl.attachShader(prog, sh(gl.FRAGMENT_SHADER, STICKER_FS));
    gl.linkProgram(prog);
    gl.useProgram(prog);
    gl.bindBuffer(gl.ARRAY_BUFFER, gl.createBuffer());
    gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-1, -1, 1, -1, -1, 1, -1, 1, 1, -1, 1, 1]), gl.STATIC_DRAW);
    const p = gl.getAttribLocation(prog, 'p');
    gl.enableVertexAttribArray(p);
    gl.vertexAttribPointer(p, 2, gl.FLOAT, false, 0, 0);
    gl.bindTexture(gl.TEXTURE_2D, gl.createTexture());
    for (const [k, v] of [[gl.TEXTURE_MIN_FILTER, gl.LINEAR], [gl.TEXTURE_MAG_FILTER, gl.LINEAR], [gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE], [gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE]])
      gl.texParameteri(gl.TEXTURE_2D, k, v);
    const upload = (data) => gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, ART, ART, 0, gl.RGBA, gl.UNSIGNED_BYTE, data);
    sticker.lose = () => { const e = gl.getExtension('WEBGL_lose_context'); if (e) e.loseContext(); };
    upload(stickerMap());
    sticker.remap = () => upload(stickerMap());
    const u = (n) => gl.getUniformLocation(prog, n);
    gl.uniform1f(u('px'), 1 / ART);
    gl.viewport(0, 0, ART, ART);
    return (shadowed) => {
      gl.uniform1f(u('shadowed'), shadowed ? 1 : 0);
      gl.uniform3fv(u('light'), sticker.light);
      gl.uniform2fv(u('view'), sticker.view);
      gl.clearColor(0, 0, 0, 0);
      gl.clear(gl.COLOR_BUFFER_BIT);
      gl.drawArrays(gl.TRIANGLES, 0, 6);
      return c;
    };
  }
  // draw the sticker, then each of its pieces on the calculator
  function paintSticker() {
    if (!sticker.draw) return;
    for (const shadowed of [true, false]) {
      const src = sticker.draw(shadowed);
      for (const l of sticker.leaves) if (l.shadowed === shadowed) { l.x.clearRect(0, 0, ART, ART); l.x.drawImage(src, 0, 0); }
    }
  }

  // The keys at the top of the keypad, where the photo has them (measured from it): the D-pad's cross with
  // its corners rounded (a quadratic curve through each corner), OK and Back's circles, and pills.
  const KEY_H = 12;
  function roundPoly(pts, radii, n) {
    const out = [];
    pts.forEach((p, i) => {
      const a = pts[(i + pts.length - 1) % pts.length], b = pts[(i + 1) % pts.length], r = radii[i];
      const da = Math.hypot(a[0] - p[0], a[1] - p[1]), db = Math.hypot(b[0] - p[0], b[1] - p[1]);
      const p1 = [p[0] + (a[0] - p[0]) * r / da, p[1] + (a[1] - p[1]) * r / da], p2 = [p[0] + (b[0] - p[0]) * r / db, p[1] + (b[1] - p[1]) * r / db];
      for (let k = 0; k <= n; k++) {
        const t = k / n, s = 1 - t;
        out.push([s * s * p1[0] + 2 * s * t * p[0] + t * t * p2[0], s * s * p1[1] + 2 * s * t * p[1] + t * t * p2[1]]);
      }
    });
    return out;
  }
  const circlePts = (cx, cy, r, n = 40) => Array.from({ length: n }, (_, i) => [cx + r * Math.cos(i * 2 * Math.PI / n), cy + r * Math.sin(i * 2 * Math.PI / n)]);
  const pill = (x0, y0, x1, y1, r, n = 7) => roundPoly([[x0, y0], [x1, y0], [x1, y1], [x0, y1]], [r, r, r, r], n);
  // an outline moved out by d (along each corner's bisector), for the hole a key stands in
  function grow(pts, d) {
    const nrm = (a, b) => { const dx = b[0] - a[0], dy = b[1] - a[1], l = Math.hypot(dx, dy) || 1; return [dy / l, -dx / l]; };
    return pts.map((p, i) => {
      const a = pts[(i + pts.length - 1) % pts.length], b = pts[(i + 1) % pts.length];
      const n1 = nrm(a, p), n2 = nrm(p, b), bx = n1[0] + n2[0], by = n1[1] + n2[1], l = Math.hypot(bx, by) || 1;
      const k = d / Math.max(0.35, (bx * n1[0] + by * n1[1]) / l);
      return [p[0] + bx / l * k, p[1] + by / l * k];
    });
  }
  // a shape as a mask (outlines in the photo's pixels, drawn on a canvas, w x h from x0, y0; evenodd: holes)
  function maskOf(outlines, x0, y0, w, h, scale, evenodd) {
    const c = el('canvas');
    c.width = Math.ceil(w * scale); c.height = Math.ceil(h * scale);
    const x = c.getContext('2d');
    x.scale(scale, scale);
    x.translate(-x0, -y0);
    x.beginPath();
    for (const pts of outlines) { pts.forEach(([px, py], i) => (i ? x.lineTo(px, py) : x.moveTo(px, py))); x.closePath(); }
    x.fill(evenodd ? 'evenodd' : 'nonzero');
    return 'url(' + c.toDataURL() + ')';
  }
  function keyOutlines() {
    // Measured from the photo: each key's outline runs along the outer edge of the dark line the photo draws
    // round it, so its top carries that line and none of the front's white. Its sides follow a coarser outline
    // (fewer walls) laid just outside it, and it stands in a hole a hair wider, the gap only a crease.
    const cross = [[193, 797], [266.5, 797], [266.5, 887.5], [355.5, 887.5], [355.5, 957.5], [266.5, 957.5], [266.5, 1050.5], [193, 1050.5],
      [193, 957.5], [104, 957.5], [104, 887.5], [193, 887.5]];
    const cr = [22, 22, 7.5, 22, 22, 7.5, 22, 22, 7.5, 22, 22, 7.5];
    const white = [222, 222, 219];
    const keys = [
      { id: 'dpad', pts: roundPoly(cross, cr, 6), walls: grow(roundPoly(cross, cr, 3), 0.6), side: white },
      { id: 'home', box: [439.5, 817.5, 578.5, 906.5], side: [212, 148, 34] },
      { id: 'power', box: [439.5, 940.5, 578.5, 1029.5], side: [36, 36, 38] },
      { id: 'ok', pts: circlePts(718.5, 924, 56.5), walls: circlePts(718.5, 924, 57, 20), side: white },
      { id: 'back', pts: circlePts(858, 924, 56.5), walls: circlePts(858, 924, 57, 20), side: white },
    ];
    const xs = [[102.5, 216.5], [241.5, 356.5], [381.5, 495.5], [521.5, 635.5], [661.5, 775.5], [800.5, 914.5]];
    [[1092.5, 1169.5], [1204.5, 1281.5], [1316.5, 1393.5]].forEach(([y0, y1], r) =>
      xs.forEach(([x0, x1], c) => keys.push({ id: 'row' + r + c, box: [x0, y0, x1, y1], side: white })));
    for (const k of keys) {
      if (k.box) {
        const [x0, y0, x1, y1] = k.box, r = (y1 - y0) / 2;
        k.pts = pill(x0, y0, x1, y1, r);
        k.walls = grow(pill(x0, y0, x1, y1, r, 3), 0.6);
      }
      k.hole = grow(k.pts, 0.4);
    }
    return keys;
  }
  // each key: its top, cut from the photo, standing on its sides, a wall at each step of its outline lit by
  // the calculator's light, a little darker where it meets the front and dark down in its hole. Under them
  // all, the keypad's bed. OK and Back carry Install and Download.
  const KEY_DOWN = 8;
  function keys3d(calc, keys) {
    part(calc, 'i', 'keybed', { left: U(90), top: U(780), width: U(840), height: U(1220), transform: 'translateZ(' + U(-KEY_DOWN) + ')' });
    for (const k of keys) {
      const xs = k.pts.map((p) => p[0]), ys = k.pts.map((p) => p[1]);
      const x0 = Math.floor(Math.min(...xs)) - 1, y0 = Math.floor(Math.min(...ys)) - 1;
      const w = Math.ceil(Math.max(...xs)) + 1 - x0, h = Math.ceil(Math.max(...ys)) + 1 - y0;
      const g = part(calc, 'div', 'key3d', { left: U(x0), top: U(y0), width: U(w), height: U(h) });
      g.dataset.key = k.id;
      k.walls.forEach(([x, y], i) => {
        const [x2, y2] = k.walls[(i + 1) % k.walls.length], len = Math.hypot(x2 - x, y2 - y);
        if (len < 0.01) return;
        const phi = Math.atan2(y2 - y, x2 - x), n = [Math.sin(phi), -Math.cos(phi), 0];  // (facing out)
        const tone = (f) => 'rgb(' + k.side.map((v) => Math.round(Math.min(255, v * lit(n) * f))).join(',') + ')';
        const at = (z) => (100 * (z + KEY_DOWN) / (KEY_H + KEY_DOWN)).toFixed(1) + '%';
        part(g, 'i', 'kwall', { left: U(x - x0), top: U(y - y0), width: U(len + 1.4), height: U(KEY_H + KEY_DOWN),  // (over its neighbours: no seams)
          transform: 'rotateZ(' + (phi * 180 / Math.PI).toFixed(2) + 'deg) translate3d(' + U(-0.7) + ', 0, ' + U(-KEY_DOWN) + ') rotateX(90deg)',
          background: 'linear-gradient(' + tone(0.4) + ', ' + tone(0.78) + ' ' + at(0) + ', ' + tone(0.94) + ' ' + at(KEY_H * 0.45) + ', ' + tone(1) + ')' });
      });
      const top = part(g, 'i', 'ktop', { transform: 'translateZ(' + U(KEY_H) + ')' });
      top.style.setProperty('--key', maskOf([k.pts], x0, y0, w, h, 3));
      const img = el('img', '', { src: 'calculator.webp', alt: '', draggable: 'false' });
      Object.assign(img.style, { left: U(-x0), top: U(-y0), width: U(1018), height: U(2000) });
      top.appendChild(img);
    }
    for (const [key, b] of [['ok', $('#ok-key')], ['back', $('#back-key')]]) {
      calc.querySelector('.key3d[data-key="' + key + '"]').appendChild(b);
      b.style.transform = 'translateZ(' + U(KEY_H + 0.5) + ')';
    }
  }

  function build3d() {
    const body = document.querySelector('.body3d'), star = $('#star');
    // the rounded edges and the sides: the quarter circle in facets, then the side
    const step = 90 / EDGE_N;
    for (const dir of [1, -1]) {
      let f = part(body, 'i', 'fold', { left: U(dir > 0 ? 1018 - EDGE_R : EDGE_R), transform: 'rotateY(' + step / 2 * dir + 'deg)' });
      EDGE_A.forEach((a, i) => {
        const n0 = [Math.sin(deg(a - step / 2)) * dir, 0, Math.cos(deg(a - step / 2))], n1 = [Math.sin(deg(a + step / 2)) * dir, 0, Math.cos(deg(a + step / 2))];
        part(f, 'i', 'facet', { left: dir > 0 ? '0' : U(-EDGE_C - 1.2), width: U(EDGE_C + 1.2),
          background: 'linear-gradient(' + (dir > 0 ? 90 : 270) + 'deg, ' + grey(n0, 248) + ', ' + grey(n1, 248) + ')' });
        f = part(f, 'i', 'fold', { left: U(EDGE_C * dir), transform: 'rotateY(' + (i < EDGE_N - 1 ? step : step / 2) * dir + 'deg)' });
      });
      const side = DEPTH - EDGE_R, n = [dir, 0, 0];  // (its front edge meets the last facet's light)
      part(f, 'i', 'facet', { left: dir > 0 ? '0' : U(-side), width: U(side),
        background: 'linear-gradient(' + (dir > 0 ? 90 : 270) + 'deg, ' + grey(n, 246) + ', ' + grey(n, 240) + ' 46%, ' + grey(n, 214) + ' 47%, ' +
          grey(n, 236) + ' 48.5%, ' + grey(n, 222) + ')' });
    }
    // the top, its ends following the rounded edges
    const prof = [[0, 0]];
    for (const a of EDGE_A) { const [x, y] = prof[prof.length - 1]; prof.push([x + EDGE_C * Math.cos(deg(a)), y + EDGE_C * Math.sin(deg(a))]); }
    const right = prof.map(([x, y]) => [1018 - EDGE_R + x, y]), left = prof.map(([x, y]) => [EDGE_R - x, y]);
    const poly = right.concat([[1018, DEPTH], [0, DEPTH]], left.slice().reverse())
      .map(([x, y]) => (100 * x / 1018).toFixed(3) + '% ' + U(y)).join(', ');
    part(body, 'i', 'top', { height: U(DEPTH), clipPath: 'polygon(' + poly + ')',
      background: 'linear-gradient(' + grey([0, -1, 0], 244) + ', ' + grey([0, -1, 0], 236) + ' 46%, ' + grey([0, -1, 0], 212) + ' 47%, ' +
        grey([0, -1, 0], 232) + ' 48.5%, ' + grey([0, -1, 0], 220) + ')' });
    // the walls of the screen's recess, all the way round its rounded corners
    const X0 = 104, X1 = 915, Y0 = 107, Y1 = 743, R = 36, ring = [];
    const corner = (cx, cy, a0) => { for (let i = 0; i <= 4; i++) { const a = deg(a0 + 22.5 * i); ring.push([cx + R * Math.cos(a), cy + R * Math.sin(a)]); } };
    corner(X1 - R, Y0 + R, -90); corner(X1 - R, Y1 - R, 0); corner(X0 + R, Y1 - R, 90); corner(X0 + R, Y0 + R, 180);
    ring.forEach(([x, y], i) => {
      const [x2, y2] = ring[(i + 1) % ring.length], len = Math.hypot(x2 - x, y2 - y);
      if (len < 0.01) return;
      const phi = Math.atan2(y2 - y, x2 - x), n = [-Math.sin(phi), Math.cos(phi), 0];  // (facing into the recess)
      part(body, 'i', 'rim', { left: U(x), top: U(y), width: U(len + 0.6), height: U(14.6),
        transform: 'rotateZ(' + (phi * 180 / Math.PI).toFixed(2) + 'deg) rotateX(-90deg)',
        background: 'linear-gradient(' + grey(n, 236) + ', ' + grey(n, 214) + ')' });
    });
    // the keys, standing up off the front, each a hole in its photo
    const keys = keyOutlines();
    keys3d(document.querySelector('#calc'), keys);
    $('#calc').style.setProperty('--plate-mask', maskOf([[[0, 0], [1018, 0], [1018, 2000], [0, 2000]], pill(104, 107, 915, 743, 36)]
      .concat(keys.map((k) => k.hole)), 0, 0, 1018, 2000, 2, true));
    // the sticker: each piece shows its own span of the one artwork
    const S = STAR;
    Object.assign(star.style, { left: (100 * S.lip / 1018) + '%', top: (100 * S.top / 2000) + '%', width: U(S.edge - S.lip), height: U(S.size) });
    star.style.setProperty('--star', U(S.size));
    const paper = el('canvas');
    paper.width = paper.height = 256;
    const px = paper.getContext('2d');
    starPath(px, 2.56, 1);
    px.lineWidth = 14 * 2.56; px.lineJoin = 'round'; px.fill(); px.stroke();
    star.style.setProperty('--star-paper', 'url(' + paper.toDataURL() + ')');
    const art = (key) => {
      const a = el('canvas', 'art');
      a.width = a.height = ART;
      sticker.leaves.push({ x: a.getContext('2d'), shadowed: ['front', 'step', 'floor'].includes(key) });
      return a;
    };
    const leaf = (parent, from, to, x, key, over = 0) => {  // (over: how far it runs under the next piece)
      const l = part(parent, 'span', 'leaf', { left: U(x), width: U(to - from + over) });
      const a = art(key);
      a.style.left = U(S.from - from);
      l.appendChild(a);
      const sh = part(l, 'span', 'shade', { left: U(S.from - from), backgroundSize: U(to - from + over) + ' 100%', backgroundPosition: U(from - S.from) + ' 0' });
      sh.dataset.piece = key;
      sh.dataset.end = (100 * (to - from) / (to - from + over)).toFixed(2);  // (its light runs on over the overlap)
      return l;
    };
    const fold = (parent, x, transform) => part(parent, 'span', 'fold', { left: U(x), transform });
    leaf(star, S.lip, S.edge, 0, 'front', 1.5);
    let f = fold(star, 0, 'rotateY(-90deg)');  // down the step...
    leaf(f, S.lip - S.step, S.lip, -S.step, 'step');
    f = fold(f, -S.step, 'rotateY(90deg)');  // ...onto the recess's floor
    leaf(f, S.from, S.lip - S.step, -(S.lip - S.step - S.from), 'floor');
    let g = fold(star, S.edge - S.lip, 'rotateY(var(--b0))');  // round the edge, onto the side
    let u = S.edge;
    EDGE_A.forEach((a, i) => {
      leaf(g, u, u + EDGE_C, 0, 'bend' + i, 1.5);  // (a little over the next, so no hairline shows between them)
      u += EDGE_C;
      g = fold(g, EDGE_C, 'rotateY(var(--b' + (i < EDGE_N - 1 ? 1 : 2) + '))');
    });
    leaf(g, u, S.from + S.size, 0, 'side');
    shadeStar(0);
    sticker.draw = stickerRenderer();
    paintSticker();
  }
  // how much light each piece of the sticker gets, as the part round the edge lifts (0 to 1)
  function shadeStar(lift) {
    const k = 1 - 0.85 * lift, step = 90 / EDGE_N * k, star = $('#star');
    star.style.setProperty('--b0', (step / 2).toFixed(2) + 'deg');
    star.style.setProperty('--b1', step.toFixed(2) + 'deg');
    star.style.setProperty('--b2', (step / 2).toFixed(2) + 'deg');
    // (each piece from the light at its one edge to the light at its other, so the curve has no bands)
    const at = (a) => lit([Math.sin(deg(a)), 0, Math.cos(deg(a))]);
    const dark = (l) => 'rgba(20, 14, 0, ' + Math.max(0, 1 - l).toFixed(3) + ')';
    const light = { front: [1, 1], step: [lit([-1, 0, 0]) * 0.94, lit([-1, 0, 0]) * 0.94], floor: [0.97, 0.97], side: [at(90 * k), at(90 * k) * 0.97] };
    EDGE_A.forEach((a, i) => { light['bend' + i] = [at((a - 45 / EDGE_N) * k), at((a + 45 / EDGE_N) * k)]; });
    for (const sh of star.querySelectorAll('.shade')) {
      const [l0, l1] = light[sh.dataset.piece];
      sh.style.backgroundImage = 'linear-gradient(90deg, ' + dark(l0) + ', ' + dark(l1) + ' ' + sh.dataset.end + '%, ' + dark(l1) + ')';
    }
  }

  // The calculator faces you straight, and turns a little toward the pointer when it's on it. The light on
  // the foil comes from where the pointer is, and under the pointer the part of the sticker round the edge
  // peels up off the side.
  function depth() {
    if (matchMedia('(prefers-reduced-motion: reduce)').matches || light.on) return;
    const calc = $('#calc'), star = $('#star'), dev = document.querySelector('.device');
    let mx = innerWidth * 0.6, my = innerHeight * 0.2, tx = 0, ty = 0, x = 0, y = 0;
    let over = false, lift = 0, raf = 0;
    const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
    const draw = (now) => {
      raf = 0;
      if (light.on) return;
      frameTime(now);
      x += (tx - x) * 0.07; y += (ty - y) * 0.07;
      calc.style.setProperty('--ry', (x * 18).toFixed(2) + 'deg');
      calc.style.setProperty('--rx', (-y * 10).toFixed(2) + 'deg');
      calc.style.setProperty('--lx', (50 - x * 100).toFixed(1) + '%');
      const r = star.getBoundingClientRect(), cx = r.left + r.width * 0.68, cy = r.top + r.height / 2;
      const want = over ? 0.45 + 0.55 * clamp((mx - r.left) / (r.width * 1.3), 0, 1) : 0;
      lift += (want - lift) * 0.14;
      // (the pointer is the light; the calculator's turn is where the sticker is seen from)
      sticker.light = [(mx - cx) / 260, -(my - cy) / 260, 0.85];
      sticker.view = [-x * 18 / 38 + 0.12, -y * 10 / 38];
      paintSticker();
      shadeStar(lift);
      if (Math.abs(tx - x) + Math.abs(ty - y) > 0.0005 || Math.abs(want - lift) > 0.002) raf = requestAnimationFrame(draw);
    };
    const kick = () => { if (!raf && !light.on) raf = requestAnimationFrame(draw); };
    addEventListener('pointermove', (e) => {
      if (e.pointerType === 'touch') return;
      mx = e.clientX; my = e.clientY;
      const r = dev.getBoundingClientRect(), on = mx >= r.left && mx <= r.right && my >= r.top && my <= r.bottom;
      tx = on ? clamp((mx - r.left) / r.width - 0.5, -0.5, 0.5) : 0;
      ty = on ? clamp((my - r.top) / r.height - 0.4, -0.5, 0.5) : 0;
      // (away from the calculator, with it at rest, nothing is drawn: the sticker keeps the light it had. Drawing
      // it for every move anywhere, 13 canvases in the 3D scene, made each move over the games cost a whole scene)
      if (on || over || Math.abs(x) + Math.abs(y) > 0.0005) kick();
    }, { passive: true });
    document.documentElement.addEventListener('pointerleave', () => { tx = 0; ty = 0; kick(); });
    star.addEventListener('pointerenter', (e) => { if (e.pointerType !== 'touch') { over = true; kick(); } });
    star.addEventListener('pointerleave', () => { over = false; kick(); });
    kick();
  }

  // ------------------------------------------------------------------ the light calculator
  // The 3D calculator is heavy for slow computers and phones. The light one is the same photo, flat: OK and Back
  // go in when pressed, and the sticker is drawn once, as the 3D one looks from the front. It's the light one from
  // the start on small or touch screens, with reduced motion, or with ?flat in the address (?3d: never); otherwise
  // the page times its frames while things move, in its first seconds and as the calculator turns, and goes light
  // for the rest of the visit when they're slow.
  const light = { on: false, later: false, list: [], last: 0 };
  const flag = (f) => new RegExp('[?&]' + f + '(=|&|$)').test(location.search);
  function lightFromStart() {
    if (flag('3d')) return false;
    if (flag('flat')) return true;
    try { if (sessionStorage.getItem('numplay-flat')) return true; } catch (e) { /* (no storage) */ }
    return innerWidth < 900 || matchMedia('(pointer: coarse)').matches || matchMedia('(prefers-reduced-motion: reduce)').matches;
  }
  // each frame drawn while something moves: when half of 30 in a row take over 30 ms (fewer than 33 a second), slow
  function frameTime(now) {
    if (light.on || flag('3d') || now - light.last < 1) return;
    if (document.hidden) { light.last = 0; return; }
    if (light.last && now - light.last < 500) light.list.push(now - light.last);
    light.last = now;
    if (light.list.length < 30) return;
    const median = light.list.sort((a, b) => a - b)[15];
    light.list = [];
    if (median > 30) goLight();
  }
  function watchFrames() {  // (the first seconds: the page coming up, and the intro the first time)
    const t0 = performance.now();
    const tick = (now) => {
      if (light.on || now - t0 > 6000) { light.last = 0; return; }
      if (now - t0 > 700) frameTime(now);
      requestAnimationFrame(tick);
    };
    requestAnimationFrame(tick);
  }
  function goLight() {
    if (light.on) return;
    try { sessionStorage.setItem('numplay-flat', '1'); } catch (e) { /* (no storage: light until the page is left) */ }
    // the 3D calculator goes: its sides, its keys (OK and Back keep their buttons), its sticker
    const calc = $('#calc'), plate = calc.querySelector('.plate');
    for (const b of [$('#ok-key'), $('#back-key')]) { b.style.transform = ''; plate.appendChild(b); }
    for (const e of calc.querySelectorAll('.key3d, .keybed')) e.remove();
    document.querySelector('.body3d').textContent = '';
    if (sticker.lose) sticker.lose();
    Object.assign(sticker, { draw: null, remap: null, lose: null, leaves: [] });
    const star = $('#star');
    star.textContent = '';
    star.removeAttribute('style');
    for (const v of ['--plate-mask', '--rx', '--ry', '--lx']) calc.style.removeProperty(v);
    buildFlat();
  }
  function buildFlat() {
    light.on = true;
    document.documentElement.classList.add('flat');
    const plate = $('#calc').querySelector('.plate'), r = 57.5, cy = 924;
    for (const [key, b, cx] of [['ok', $('#ok-key'), 718.5], ['back', $('#back-key'), 858]]) {
      const k = part(plate, 'div', 'fkey', { left: U(cx - r), top: U(cy - r), width: U(2 * r), height: U(2 * r) });
      k.dataset.key = key;
      const img = el('img', '', { src: 'calculator.webp', alt: '', draggable: 'false' });
      Object.assign(img.style, { left: U(r - cx), top: U(r - cy), width: U(1018), height: U(2000) });
      part(k, 'i', 'ftop', {}).appendChild(img);
      k.appendChild(b);
    }
    flatStar();
  }
  // The sticker, flat: its picture (the white vinyl, the gold foil and the line embossed in it, the ink), then seen
  // from the front as it lies on the calculator: over the screen's bezel, a little darker down in it, and round the
  // edge, squeezed and darker as the edge turns away; the part on the side is out of sight.
  function stickerArt() {
    const c = el('canvas');
    c.width = c.height = ART;
    const x = c.getContext('2d'), k = ART / 100;
    x.lineJoin = 'round';
    x.save();
    x.shadowColor = 'rgba(0, 0, 0, 0.3)'; x.shadowBlur = 1.4 * k; x.shadowOffsetY = 0.5 * k;
    starPath(x, k, 1); x.lineWidth = 14 * k; x.fillStyle = x.strokeStyle = '#f7f6f2'; x.fill(); x.stroke();
    x.restore();
    const g = x.createLinearGradient(14 * k, 8 * k, 84 * k, 96 * k);
    [[0, '#fff0b5'], [0.2, '#e8bd52'], [0.42, '#b47e14'], [0.6, '#f4d47c'], [0.78, '#c28b1c'], [1, '#f2d27a']]
      .forEach(([o, col]) => g.addColorStop(o, col));
    starPath(x, k, 1); x.lineWidth = 3 * k; x.fillStyle = x.strokeStyle = g; x.fill(); x.stroke();
    for (const [d, col] of [[0.3, 'rgba(120, 76, 0, 0.55)'], [-0.3, 'rgba(255, 249, 222, 0.75)']]) {
      x.save(); x.translate(d * k, d * k); starPath(x, k, 0.8); x.lineWidth = 0.7 * k; x.strokeStyle = col; x.stroke(); x.restore();
    }
    const [big, small] = sticker.text;
    x.save();
    x.translate(50 * k, 53 * k);
    x.rotate(deg(-12));
    x.textAlign = 'center';
    x.fillStyle = 'rgba(52, 31, 4, 0.92)';
    const font = (w, px) => w + ' ' + px + 'px -apple-system, BlinkMacSystemFont, "Helvetica Neue", Arial, sans-serif';
    x.font = font(800, (big.length > 3 ? 11.5 : 14.5) * k);
    x.fillText(big, 0, 2.5 * k);
    x.font = font(750, 3.6 * k);
    if ('letterSpacing' in x) x.letterSpacing = (0.5 * k) + 'px';
    x.fillText(small, 0, 8.6 * k);
    x.restore();
    return c;
  }
  function flatStar() {
    // (the step down into the bezel, which the front doesn't see, shifts it as much: its tip at the screen's edge)
    const S = STAR, star = $('#star'), K = ART / S.size, x0 = S.from + S.step, x1 = 1018;
    const art = stickerArt(), c = el('canvas'), w = Math.ceil((x1 - x0) * K);
    c.width = w; c.height = ART;
    const x = c.getContext('2d');
    for (let i = 0; i < w; i++) {
      const px = x0 + (i + 0.5) / K;  // (in the photo's pixels)
      let u = px - S.step, du = 1, l = 1;
      if (px < S.lip) l = px > S.lip - 1.6 ? 0.84 : 0.96;  // (down in the bezel, and its edge)
      else if (px > S.edge) {  // (round the edge)
        const a = Math.asin(Math.min(1, (px - S.edge) / EDGE_R));
        u = S.edge - S.step + EDGE_R * a; du = 1 / Math.max(0.2, Math.cos(a)); l = lit([Math.sin(a), 0, Math.cos(a)]);
      }
      x.drawImage(art, (u - S.from) * K - du / 2, 0, du, ART, i, 0, 1, ART);
      if (l < 1) {
        x.save(); x.globalCompositeOperation = 'source-atop'; x.fillStyle = 'rgba(20, 14, 0, ' + (1 - l).toFixed(3) + ')';
        x.fillRect(i, 0, 1, ART); x.restore();
      }
    }
    star.textContent = '';
    Object.assign(star.style, { left: (100 * x0 / 1018) + '%', top: (100 * S.top / 2000) + '%', width: U(x1 - x0), height: U(S.size) });
    star.appendChild(c);
  }

  // ------------------------------------------------------------------ GitHub's star count, for the sticker
  async function stars() {
    try {
      let n = sessionStorage.getItem('numplay-stars');
      if (!n) {
        const r = await fetch('https://api.github.com/repos/Mason363/NumPlay');
        if (!r.ok) return;
        n = String((await r.json()).stargazers_count);
        sessionStorage.setItem('numplay-stars', n);
      }
      const v = +n, t = v >= 1000 ? (v / 1000).toFixed(v >= 10000 ? 0 : 1) + 'k' : String(v);
      sticker.text = [t, v === 1 ? 'STAR' : 'STARS'];
      if (sticker.remap) { sticker.remap(); paintSticker(); }
      if (light.on) flatStar();
    } catch (e) { /* (offline, or GitHub said no: the button still works) */ }
  }

  // ------------------------------------------------------------------ on a phone: install from under your thumb
  // Once the stage's Install is scrolled away, a bar at the bottom has it, with the game you tapped or your NumPlay.
  function dockSet(away) {
    const gone = away && tab === 'games';
    $('#dock').classList.toggle('show', gone);
    document.body.classList.toggle('docked', gone);
  }
  // (the observer only tells of a change: coming back from Saves, Install may be out of sight as it was before)
  function dockNow() {
    const r = $('#install').getBoundingClientRect();
    if (r.width && getComputedStyle($('#dock')).display !== 'none') dockSet(r.bottom <= 0 || r.top >= innerHeight);
  }
  function dock() {
    if (!window.IntersectionObserver) return;
    new IntersectionObserver(([e]) => dockSet(!e.isIntersecting)).observe($('#install'));
  }

  // ------------------------------------------------------------------ the sheet, tips and toasts
  function openSheet(file) {
    const s = $('#sheet');
    for (const f of s.querySelectorAll('.sheet-file')) f.textContent = file;
    for (const li of s.querySelectorAll('.xl-only')) li.hidden = !nwagra();
    s.hidden = false;
    s.querySelector('.sheet-card a.install').focus();
  }
  function closeSheet() { $('#sheet').hidden = true; $('#port-sheet').hidden = true; }
  let toastTimer = 0;
  function toast(msg) {
    const t = $('#toast');
    t.textContent = msg;
    t.classList.add('show');
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => t.classList.remove('show'), 2800);
  }
  function tips() {
    const tip = $('#tip');
    let on = null;
    document.addEventListener('pointerover', (e) => {
      if (e.pointerType === 'touch' || dragging) return;
      const t = e.target.closest('[data-tip]');
      if (t === on) return;
      on = t;
      if (!t) { tip.classList.remove('show'); return; }
      const [a, b] = t.dataset.tip.split('|');
      tip.textContent = a;
      if (b) tip.appendChild(el('small')).textContent = b;
      tip.classList.add('show'); /* (shown first: a hidden tip measures 0, and one at the right edge ran off it) */
      const r = t.getBoundingClientRect(), w = tip.offsetWidth, h = tip.offsetHeight;
      const vw = document.documentElement.clientWidth; /* (without the scroll bar) */
      const x = Math.max(8, Math.min(vw - w - 8, r.left + r.width / 2 - w / 2));
      const y = r.top - h - 8 < 8 ? r.bottom + 8 : r.top - h - 8;
      tip.style.left = x + 'px';
      tip.style.top = y + 'px';
    });
    document.addEventListener('pointerdown', () => tip.classList.remove('show'));
  }

  // ------------------------------------------------------------------ the tabs: Games, and Saves
  // Your saves, backed up from the calculator and put back: saves.js, usb.js and saves-ui.js, fetched when Saves is
  // first opened, or right away when the address asks for it (?saves, which it keeps while Saves is open)
  let savesUi = null, tab = 'games';
  const saves = () => {
    if (!savesUi) savesUi = script('saves.js').then(() => script('usb.js')).then(() => script('saves-ui.js'))
      .then(() => npSavesUi.start(kit, toast)).catch((e) => { savesUi = null; throw e; });
    return savesUi;
  };
  function showTab(name) {
    if (name === 'saves' && other()) name = 'games';  // (Saves talks to the NumWorks: the others keep their saves their own way)
    if (name === 'saves' && installing) return toast(waitTill());  // (one calculator, one at a time)
    const was = tab;
    stopArrival();
    tab = name;
    for (const t of ['games', 'saves']) {
      $('#tab-' + t).setAttribute('aria-selected', t === name);
      $('#' + t).hidden = t !== name;
    }
    document.querySelector('.search').style.visibility = name === 'saves' ? 'hidden' : '';
    if (name === 'saves') $('#dock').classList.remove('show');
    closePops();
    deselect();  // (a game that was shown is put away: Saves has the stage)
    if (name === 'games') dockNow();
    try {
      const u = new URL(location.href);
      u.searchParams.delete('saves');
      const q = [...u.searchParams].map(([k, v]) => encodeURIComponent(k) + (v ? '=' + encodeURIComponent(v) : ''));
      if (name === 'saves') q.push('saves');
      history.replaceState(null, '', u.pathname + (q.length ? '?' + q.join('&') : '') + u.hash);
    } catch (e) { /* (a file:// page) */ }
    if (name === 'saves')
      saves().then(() => { if (tab === 'saves') npSavesUi.open(); })
        .catch(() => { toast("Saves didn't load, try again"); if (tab === 'saves') showTab('games'); });
    else if (was === 'saves' && window.npSavesUi) npSavesUi.close();
  }

  // ------------------------------------------------------------------ search
  // A game shows when what's typed is in its name, its id or its initials ("fnaf", "hk", "pvz"), accents and
  // punctuation aside. The others are only hidden, except yours: what you have stays in sight, and the ones among
  // them that match are ringed
  const plain = (t) => (t || '').normalize('NFD').replace(/[\u0300-\u036f]/g, '').toLowerCase().replace(/[^a-z0-9]+/g, ' ').trim();
  let searchApply = () => {};
  function search() {
    const box = $('#search'), keys = new Map();
    for (const [id, b] of buttons) {
      const words = plain(byId[id].title).split(' ');
      keys.set(b, [words.join(''), id, words.map((w) => (/^\d+$/.test(w) ? w : w[0])).join('')].join(' '));
    }
    const apply = () => {
      const q = plain(box.value).replace(/ /g, '');
      let n = 0;
      const shown = (b) => !b.hidden && !b.classList.contains('away'), yours = $('#in');
      for (const [b, k] of keys) {
        const hit = !q || k.includes(q), mine = b.parentNode === yours;
        b.hidden = !hit && !mine;
        b.classList.toggle('found', !!q && hit && mine);
        if (hit && shown(b)) n++;
      }
      for (const k of ['small', 'big']) {
        const here = [...$('#' + k).children].filter(shown).length;
        $('#' + k + '-sec').hidden = $('#' + k).hidden = !here;
        $('#n-' + k).textContent = here;  // (how many are shown: in a search, how many it found there)
      }
      const none = $('#no-match');
      none.hidden = !!n || !q;
      if (none.hidden) return;
      none.textContent = 'No game called "' + box.value.trim() + '"' + (other() ? ' for the ' + CALCS[st.calc].name : '') + ' yet. The ';
      const a = none.appendChild(el('a', '', { href: 'https://github.com/Mason363/NumPlay#roadmap', target: '_blank', rel: 'noopener' }));
      a.textContent = 'roadmap';
      none.append(" has what's coming.");
    };
    searchApply = apply;
    box.addEventListener('input', apply);
    box.addEventListener('keydown', (e) => { if (e.key === 'Escape' && box.value && !(dragging && dragging.on)) { e.stopPropagation(); box.value = ''; apply(); } });
    document.addEventListener('keydown', (e) => {
      if (e.key === '/' && tab === 'games' && !e.target.closest('input, textarea, select') && !e.metaKey && !e.ctrlKey) { e.preventDefault(); box.focus(); }
    });
    apply();
  }

  // ------------------------------------------------------------------ start
  async function start() {
    const portsJson = fetch(KIT + 'ports/ports.json').then((r) => (r.ok ? r.json() : null)).catch(() => null);
    try {
      kit = await fetch(KIT + 'kit.json').then((r) => { if (!r.ok) throw new Error(r.status); return r.json(); });
    } catch (e) {
      document.documentElement.classList.remove('loading');
      toast("The games didn't load, try again in a minute");
      return;
    }
    kit.langs = kit.langs || ['en'];
    if (kit.version) { const v = $('#ver'); v.textContent = 'Version ' + kit.version; v.href = 'https://github.com/Mason363/NumPlay/releases/tag/v' + kit.version; v.hidden = false; }
    for (const g of kit.games) byId[g.id] = g;
    kit.byId = byId;
    kits.en = kit;
    rg = kit.games.find((g) => g.roms) || null;
    pk = kit.games.find((g) => g.carts) || null;
    ports = await portsJson;
    if (!ports || !ports.targets || typeof ports.targets !== 'object') ports = null;
    try {
      const c = store('numplay-icon');
      if (c) { const j = JSON.parse(c); custom = { url: j.url, obj: Uint8Array.from(atob(j.obj), (x) => x.charCodeAt(0)) }; }
    } catch (e) { custom = null; }

    // the shelf: every game its icon and the bar of its size; render puts each in its group. Pointing at one names
    // it; pressing it shows it on the stage; pressing it twice adds it or takes it out
    shelfOrder = kit.games.filter((g) => g !== rg && g !== pk).sort((a, b) => (big(a.id) - big(b.id)) || ((a.rank || 99) - (b.rank || 99))).map((g) => g.id);
    // (where you left them, when you have moved some: a game you haven't seen yet comes in beside its neighbor in rank)
    const left = (store('numplay-shelf') || '').split(',').filter((id) => shelfOrder.includes(id));
    if (left.length) {
      shelfOrder.forEach((id, i) => {
        if (left.includes(id)) return;
        const prev = shelfOrder.slice(0, i).reverse().find((x) => left.includes(x));
        left.splice(prev ? left.indexOf(prev) + 1 : 0, 0, id);
      });
      shelfOrder = left.sort((a, b) => big(a) - big(b));
    }
    for (const id of shelfOrder) {
      const g = byId[id];
      const b = el('button', 'app', { type: 'button', 'aria-label': g.title, 'data-id': id, 'data-tip': g.title });
      b.appendChild(el('img', '', { src: KIT + 'icons/' + id + '.png', alt: '', draggable: 'false', width: 55, height: 56 }));
      b.appendChild(sizeMark(id));
      b.dataset.size = sizeOf(id);
      b.addEventListener('click', (e) => {
        if (justDragged) { justDragged = false; return; }
        if (e.detail === 2) { if (pointed !== id) select(id, b); flyToggle(id); } else if (e.detail < 2) select(id, b);
        // (by keyboard: on to its button, the stage's or the bar's, so Enter again adds it or takes it out)
        if (!e.detail && pointed === id) ($('#dock').classList.contains('show') ? $('#dock-install') : $('#w-act')).focus({ preventScroll: true });
      });
      b.addEventListener('contextmenu', (e) => { if (holding || e.pointerType === 'touch') e.preventDefault(); });
      $('#small').appendChild(b);
      buttons.set(id, b);
    }
    draggable();
    ownDraggable();
    search();
    for (const t of ['games', 'saves']) $('#tab-' + t).addEventListener('click', () => showTab(t));

    // the app's settings
    const sec = $('#secret');
    SECRETS.forEach((s, i) => { const o = el('option', '', { value: String(i) }); o.textContent = s; sec.appendChild(o); });
    sec.addEventListener('change', () => { st.app.secret = +sec.value; render(); });
    $('#hint').addEventListener('change', (e) => { st.app.hint = e.target.checked; render(); });
    $('#app-name').addEventListener('input', (e) => { st.app.name = e.target.value.slice(0, 20); render(); });
    for (const b of document.querySelectorAll('[data-open]'))
      b.addEventListener('click', () => { st.app.open = b.dataset.open; renderApp(); render(); });
    $('#icon-file').addEventListener('change', async (e) => {
      const f = e.target.files[0];
      e.target.value = '';
      if (!f) return;
      try {
        custom = await iconFrom(f);
        store('numplay-icon', JSON.stringify({ url: custom.url, obj: btoa(String.fromCharCode(...custom.obj)) }));
        st.app.icon = 'custom';
        if (PRESETS[st.app.name] === undefined && st.app.name === ' ') st.app.name = 'NumPlay';
        renderApp(); render();
      } catch (err) { toast("That picture didn't work, try a PNG or JPEG"); }
    });
    $('#calc-chip').addEventListener('click', (e) => { renderCalcs(); openPop($('#calc-pop'), e.currentTarget); });
    $('#app-link').addEventListener('click', (e) => { renderApp(); openPop($('#app-pop'), e.currentTarget, true); });
    $('#lang-link').addEventListener('click', (e) => { renderApp(); openPop($('#lang-pop'), e.currentTarget, true); });
    $('#space-link').addEventListener('click', (e) => { renderSpaces(); openPop($('#space-pop'), e.currentTarget, true); });
    document.addEventListener('pointerdown', (e) => {
      if (popOpen && !e.target.closest('.pop, [aria-haspopup]')) closePops();
    });
    // Install and Download: the stage's buttons and the calculator's OK and Back keys. The stage's other button
    // adds the game shown, or takes it out. A phone's bar has whichever of the two the stage is showing
    for (const [b, sheet] of [[$('#install'), true], [$('#ok-key'), true], [$('#download'), false], [$('#back-key'), false]]) {
      b.addEventListener('click', (e) => go(e.currentTarget, sheet));
      b.addEventListener('pointerenter', prefetch, { once: true });
      b.addEventListener('focus', prefetch, { once: true });
    }
    $('#w-act').addEventListener('click', act);
    $('#w-back').addEventListener('click', deselect);
    $('#clear').addEventListener('click', clearAll);
    $('#dock-install').addEventListener('click', (e) => (pointed ? act() : go(e.currentTarget, true)));
    dock();
    for (const s of [$('#sheet'), $('#port-sheet')])
      s.addEventListener('click', (e) => { if (e.target === s || e.target.closest('.sheet-close')) closeSheet(); });
    document.addEventListener('keydown', (e) => {
      if (e.key === 'Escape' && dragging && dragging.on) { cancelDrag(); return; }  // (the icon back where it was picked up)
      if (e.key === 'Escape') { closeSheet(); if (popOpen) closePops(); else if (pointed) deselect(); if (holding) { holding.classList.remove('held'); holding = null; } }
    });

    // your own files: "Add your own" takes them all, and so does the page when they are dropped anywhere on it. It
    // says what it takes: the consoles when Retro-Go is in the kit, PICO-8 when NumPico is, and apps
    const exts = rg ? Object.keys(EXT).filter((x) => (rg.systems || [1, 2, 3]).includes(EXT[x])).map((x) => '.' + x) : [];
    $('#own-file').accept = ownAccept = exts.concat(pk ? ['.p8', '.png'] : [], ['.nwa']).join(',');
    $('#add-what').textContent = ownWhat = (rg ? ['Game Boy, NES, Sega'] : []).concat(pk ? ['PICO-8'] : [], ['an app']).join(', ').replace(/, ([^,]*)$/, ' or $1');
    // ...and "Add files" your pictures, PDFs, videos and books (a page dropped anywhere sorts them by their kind)
    for (const id of ['#own-file', '#files-file'])
      $(id).addEventListener('change', (e) => { (other() ? addGb : addFiles)([...e.target.files]); e.target.value = ''; });
    let fileDrag = 0;
    const files = (e) => e.dataTransfer && [...e.dataTransfer.types].includes('Files');
    const takes = () => (!other() || gbCalc()) && tab === 'games';  // (the other calculators but these take no files)
    addEventListener('dragenter', (e) => { if (files(e) && takes()) { fileDrag++; document.body.classList.add('dragging'); e.preventDefault(); } });
    addEventListener('dragover', (e) => { if (files(e)) e.preventDefault(); });
    addEventListener('dragleave', () => { if (--fileDrag <= 0) { fileDrag = 0; document.body.classList.remove('dragging'); } });
    addEventListener('drop', (e) => {
      if (!files(e)) return;
      e.preventDefault();
      fileDrag = 0;
      document.body.classList.remove('dragging');
      if (takes()) (other() ? addGb : addFiles)([...e.dataTransfer.files]);
    });
    tips();
    if (lightFromStart()) buildFlat();
    else { build3d(); depth(); watchFrames(); }
    addEventListener('resize', () => { if (innerWidth < 900) goLight(); });
    addEventListener('resize', () => { fitTitle(); if (popOpen) placePop(); });
    restore();
    // the calculator: the address's (?calc=ti84ce, from its page), or last time's
    const asked = new URLSearchParams(location.search).get('calc'), want = known(asked) ? asked : store('numplay-calc');
    setCalc(want);
    if (want && st.calc === want) store('numplay-calc', want);
    else if (known(asked)) toast('Games for the ' + CALCS[asked].name + ' are coming soon');
    if (st.lang !== 'en') loadKit(st.lang).then(render).catch(() => { st.lang = 'en'; render(); });
    render();
    if (flag('saves')) showTab('saves');
    addEventListener('hashchange', () => { restore(true); render(); });
    stars();
    // The linker (ld and objcopy, 1.9 MB) is ready before Install is pressed: fetched at the first press or key
    // anywhere, not as the page comes up (someone who only looks never pays for it), and not at all ahead of
    // time when the browser asks to save data (then Install fetches it)
    const eager = () => {
      removeEventListener('pointerdown', eager, true);
      removeEventListener('keydown', eager, true);
      if (other() || (navigator.connection && navigator.connection.saveData)) return;
      (window.requestIdleCallback || setTimeout)(() => loadTools().catch(() => {}), { timeout: 3000 });
    };
    addEventListener('pointerdown', eager, true);
    addEventListener('keydown', eager, true);
    document.documentElement.classList.remove('loading');
    showLoad();
  }
  start();
})();
