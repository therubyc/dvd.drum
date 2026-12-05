// =============================================================================================
// dvd.drum prototype v3: the reduced design on the whole device.
// Screens are 1-bit (paper + ink); accent = bank colours, red = what moves.
// Needs: draw.js, art.js, model.js. Inside the plugin it talks to the processor through the JUCE bridge;
// opened in a browser with preview data it plays a demo groove instead.
// =============================================================================================
LOOKS.mono = ['#efeee6', '#c9c8c0', '#8a8983', '#111111', '#c41e12'];
LOOKS.inv = ['#111111', '#3a3a3a', '#777777', '#efeee6', '#ff5a4e'];
var NV = 12, BS = 3; // twelve voices in four banks of three
var BANKCOL = ['#aa5500', '#aa00aa', '#00aaaa', '#00aa00'], BANKNAME = ['bottom', 'skin', 'hats + cym', 'metal + bits'];
var FXN = { OFF: ['A', 'B'], DRIVE: ['GAIN', 'TONE'], FUZZ: ['GAIN', 'MIX'], FOLD: ['FOLD', 'BIAS'], CRUSH: ['BITS', 'MIX'], COMB: ['FREQ', 'FDBK'], RING: ['FREQ', 'MIX'], ECHO: ['TIME', 'FDBK'], XMOD: ['SRC', 'MIX'] };
var TW = ['FILL', 'SHATTER', 'RATCHET', 'GHOST', 'DROP', 'MADNESS'];
var PAGES5 = ['VOICE', 'FX', 'CHAIN', 'MOD', 'ANALOG', 'PATCH', 'TWIST', 'SEQ'];
// SEQUENCER (from the plugin's full message; a demo pattern in the browser)
var SEQ = null, seqPage = 0, seqFollow = true, seqPos = -1, seqMorphWas = false, seqPaint = -1;
var DIVS = [4, 2, 4 / 3, 1, 2 / 3, 0.5, 1 / 3], DIVN = ['1/4', '1/8', '1/8T', '1/16', '1/16T', '1/32', '1/32T'];
var KITS = ['CLASSIC', 'MODULAR SWAMP'], kitIx = 0;
var LINKT = ['OFF', 'TRIG', 'CHOKE', 'DUCK', 'XMOD', 'FM', 'SYNC', 'LFO', 'STEAL'], LINKON = 9, patchFrom = -1;
var HITX = { DEEP: 'sweep', PULSE: 'sweep', BOOM: 'pitch', SKIN: 'strike point', CLAP: 'width', SIX: 'closed→open', CYM: 'edge→bell', METAL: 'ratio', CHIP: 'arp note', PING: 'pitch', OFF: '' };
var DEMO = ['x.......x.......', '..........x.....', '....x.......x...', '....x.......x..x', '...........x....', '..x.....x....x..', 'x.x.x.x.x.x.x.x.', '..x.......x.....', 'x...x...x...x...', 'x...............', '......x.......x.', '....x.......x...'];
var GLYPH = {
  FILL: ['............', '..........##', '..........##', '.......##.##', '.......##.##', '....##.##.##', '....##.##.##', '.##.##.##.##', '.##.##.##.##', '.##.##.##.##', '............', '############'],
  SHATTER: ['............', '.###....##..', '.###....##..', '.###..#.....', '......#..###', '..##.....###', '..##..#..###', '.........#..', '.##..##.....', '.##..##..#..', '.....##.....', '............'],
  RATCHET: ['............', '.#..#..#..#.', '.#..#..#..#.', '.#..#..#..#.', '.#..#..#..#.', '.#..#..#..#.', '.#..#..#..#.', '.#..#..#..#.', '.#..#..#..#.', '.#..#..#..#.', '.#..#..#..#.', '............'],
  GHOST: ['............', '.....####...', '....#....#..', '...#.#..#.#.', '...#......#.', '...#......#.', '...#......#.', '...#......#.', '...#.#.#.##.', '...##.#.#...', '............', '#.#.#.#.#.#.'],
  DROP: ['###.........', '###.........', '###.........', '...###......', '...###......', '......###...', '......###...', '.........###', '.........###', '............', '............', '############'],
  MADNESS: ['############', '#..........#', '#.########.#', '#.#......#.#', '#.#.####.#.#', '#.#.#..#.#.#', '#.#.#.##.#.#', '#.#.#....#.#', '#.#.######.#', '#.#........#', '#.##########', '#...........']
};

var tw = TW.map(function (n, i) { return { on: i === 2, d: [4, 5, 3, 4, 3, 2][i], held: false }; }), twSel = 2;
var alle = 1, ribbon = 0, ribbonHeld = false, morphMode = 'sound', jx = 0.5, jy = 0.5, rec = { on: false, data: [], len: 2, playing: false, t0: 0 };
var playMode = 0, grabbing = false, hitMarks = [], roll = null, lastPt = null, demoOn = true, page = 0, focus = 2, drag = null, outLvl = 0;
var mods = []; for (var mv = 0; mv < NV; mv++) mods.push({ rnd: new Array(8).fill(0), steps: [0, 1, 2, 3, 4, 5, 6, 7].map(function () { return new Array(16).fill(0); }), rat: new Array(16).fill(1) });
var qmod = new Array(NV).fill(null), modDirty = {};
function sendMods() { if (!JB) return; for (var i in modDirty) { var m = mods[i]; send({ op: 'mod', voice: +i, steps: m.steps, rnd: m.rnd, rat: m.rat }); } modDirty = {}; }

function $(id) { return document.getElementById(id); }
function mk(tag, cls, html) { var e = document.createElement(tag); if (cls) e.className = cls; if (html !== undefined) e.innerHTML = html; return e; }
function bankOf(i) { return Math.floor(i / BS); }
function stripId2(i, b) { var info = mInfo(i), idx = [info.pitch, info.decay, info.modify][b]; return idx >= 0 ? vid(i, 'syn' + (idx + 1)) : null; }

// ---- 1-bit canvases sized from their box --------------------------------------------------------
var CV = {};
function cvs(id) { var c = $(id), par = c.parentElement, w = Math.max(4, Math.floor(par.clientWidth / 2)), h = Math.max(4, Math.floor(par.clientHeight / 2)); c.width = w * 2; c.height = h * 2; c.style.width = w * 2 + 'px'; c.style.height = h * 2 + 'px'; CV[id] = { c: c, B: mkbuf(w, h), w: w, h: h }; return CV[id]; }
function flat(id, look, fn) { var d = CV[id]; if (!d) return; setLook(look || 'mono'); var p = P(d.B); p.clear(); fn(p, d.w, d.h); p.blit(d.c); }
function glyph(p, name, x0, y0, s, col) { var g = GLYPH[name]; for (var y = 0; y < 12; y++) for (var x = 0; x < 12; x++) if (g[y][x] === '#') for (var yy = 0; yy < s; yy++) for (var xx = 0; xx < s; xx++) p.set(x0 + x * s + xx, y0 + y * s + yy, col); }

// ---- small value rows ------------------------------------------------------------------------------
var VALS = [];
function valRow(parent, idFn, labFn, fmt, big) {
  var r = mk('div', 'val', '<span></span><span></span><div class="b"><i></i></div>'); if (big) r.style.fontSize = '22px';
  r.onpointerdown = function (ev) { ev.stopPropagation(); var id = idFn(); if (id) grab(ev, id, 120); };
  r.ondblclick = function (ev) { ev.stopPropagation(); var id = idFn(); if (id) setDefault(id); };
  parent.appendChild(r); var o = { el: r, idFn: idFn, labFn: labFn, fmt: fmt }; VALS.push(o); return o;
}
var ICO = { pitch: '<path d="M0 6 Q2 0 4 5 T8 5 T12 3"/>', decay: '<path d="M1 1 V9 H12 Q4 8 1 1Z" fill="currentColor"/>', vol: '<path d="M0 3h3l4-3v10l-4-3H0z" fill="currentColor"/><path d="M9 2q3 3 0 6"/>' };
var CRS = [];
function compactRow(parent, idFn, icon, name) {
  var r = mk('div', 'cr', '<svg viewBox="0 0 12 10">' + ICO[icon] + '</svg><div class="b"><i></i></div>');
  r.onpointerdown = function (ev) { ev.stopPropagation(); var id = idFn(); if (id) grab(ev, id, 120); };
  r.ondblclick = function (ev) { ev.stopPropagation(); var id = idFn(); if (id) setDefault(id); };
  r.dataset.tip = name + ': drag to change, double-click = default.';
  parent.appendChild(r); CRS.push({ el: r, idFn: idFn, bar: r.querySelector('i') });
}
function drawVal(o) { var id = o.idFn(); o.el.classList.toggle('dis', !id); o.el.children[0].textContent = o.labFn(); o.el.children[1].textContent = id ? (o.fmt ? o.fmt(id) : Math.round(val(id))) : '--'; o.el.children[2].firstChild.style.width = (id ? norm(id) * 100 : 0) + '%'; }
function grab(ev, id, sc) { ev.preventDefault(); send({ op: 'begin', id: id }); drag = { kind: 'val', id: id, x: ev.clientX, y: ev.clientY, start: norm(id), scale: sc, step: /_machine$|_type$|master_mode|osc_enabled/.test(id) || (RG[id] && RG[id].max === 127) }; }

// ---- build -------------------------------------------------------------------------------------------
function build() {
  var banks = $('banks');
  for (var b = 0; b < 4; b++) {
    var sc = mk('div', 'scr'); sc.innerHTML = '<div class="bar"><i style="background:' + BANKCOL[b] + '"></i><span>' + 'ABCD'[b] + ' ' + BANKNAME[b].toUpperCase() + '</span><span class="sp"></span><span style="font-size:15px">' + noteName(b * BS) + '-' + noteName(b * BS + BS - 1) + '</span></div>';
    var body = mk('div'); body.style.cssText = 'display:grid;grid-template-columns:repeat(3,1fr);gap:2px;padding:4px;flex-grow:1;min-height:0;align-items:start';
    for (var j = 0; j < BS; j++) (function (i) {
      var v = mk('div', 'vc'); v.id = 'v' + i;
      var nm = mk('span', 'nm'); nm.id = 'nm' + i; nm.style.background = BANKCOL[bankOf(i)]; v.appendChild(nm);
      var chn = mk('div', 'cchan'); chn.id = 'ch' + i; v.appendChild(chn);   // cable channel
      var pic = mk('div', 'box pic'); pic.style.height = '44px'; pic.style.flexShrink = '0'; pic.style.marginTop = '4px'; var c = mk('canvas'); c.id = 'pic' + i; pic.appendChild(c);
      var ms = mk('span', 'mach'); ms.id = 'mach' + i; ms.style.display = 'none'; v.appendChild(ms);
      // three compact rows with icons instead of names: pitch, decay, volume (the rest lives in EDIT)
      compactRow(v, function () { return stripId2(i, 0); }, 'pitch', 'PITCH');
      compactRow(v, function () { return stripId2(i, 1); }, 'decay', 'DECAY');
      compactRow(v, function () { return vid(i, 'vol'); }, 'vol', 'VOLUME');
      v.appendChild(pic);
      v.onpointerenter = function () { hoverVoice = i; drawCables(); }; v.onpointerleave = function () { hoverVoice = -1; drawCables(); };
      v.onpointerdown = function () { sel = i; focus = mInfo(i).modify >= 0 ? mInfo(i).modify : 0; trig2(i, 0.85); dirty = true; };
      body.appendChild(v);
    })(b * BS + j);
    sc.appendChild(body); banks.appendChild(sc);
  }
  // master
  var ms2 = mk('div', 'scr'); ms2.innerHTML = '<div class="bar"><span>MASTER</span><span class="sp"></span><span id="mmode"></span></div>';
  var mb = mk('div'); mb.style.cssText = 'display:flex;flex-direction:column;gap:5px;padding:6px 8px;flex-grow:1;min-height:0';
  var mt = mk('div', 'tabs'); mt.style.cssText = 'justify-content:space-between;font-size:16px';
  ['CLN', 'TAPE', 'CONS', 'BIT', 'SPC', 'RIOT', 'PURE', 'IRON', 'FALT'].forEach(function (n, k) { var s = mk('span', '', n); s.style.padding = '1px 1px'; s.style.fontSize = '13px'; s.onclick = function () { setVal('master_mode', k, true); dirty = true; }; mt.appendChild(s); });
  mb.appendChild(mt); UI.mtabs = mt.children;
  var pol = mk('div'); pol.style.cssText = 'display:flex;align-items:flex-end;gap:8px;cursor:ew-resize;touch-action:none';
  pol.innerHTML = '<span class="huge" style="font-size:46px" id="polV">0</span><span style="font-size:18px;padding-bottom:2px">POLISH</span><div class="box" style="flex-grow:1;height:26px;margin-bottom:3px"><canvas id="mview"></canvas></div>';
  pol.onpointerdown = function (ev) { grab(ev, 'master_polish', 160); }; pol.ondblclick = function () { setDefault('master_polish'); };
  mb.appendChild(pol); mb.appendChild(mk('div', 'hatch'));
  var g6 = mk('div'); g6.style.cssText = 'display:grid;grid-template-columns:repeat(3,1fr);gap:3px 10px';
  [['CUT', 'master_cut'], ['RES', 'master_res'], ['DRIVE', 'master_drive'], ['GLUE', 'master_glue'], ['AIR', 'master_air'], ['WIDTH', 'master_width'], ['VOL', 'master_volume'], ['OSC', 'osc_enabled'], ['OS', 'circuit_os']].forEach(function (d) { var sp = function () { return d[1] === 'circuit_os' && Math.round(val('master_mode')) === 4; }; valRow(g6, function () { return sp() ? 'master_space' : d[1]; }, function () { return sp() ? 'VERB' : d[0]; }, function (id) { return id === 'osc_enabled' ? (val(id) > 0.5 ? 'ON' : 'OFF') : id === 'circuit_os' ? (val(id) > 0.5 ? '4X' : '2X') : id === 'master_cut' ? (val(id) > 0.995 ? 'OPEN' : String(Math.round(20 * Math.pow(2, val(id) * 10))) ) : String(Math.round(norm(id) * 100)); }); });
  mb.appendChild(g6); ms2.appendChild(mb); banks.appendChild(ms2);

  // edit tiles
  UI.tiles = [];
  for (var k = 0; k < 8; k++) (function (k) {
    var tl = mk('div', 'tl'); tl.style.gridColumn = String(2 + k % 4); tl.style.gridRow = String(1 + (k >> 2));
    tl.innerHTML = '<div class="top"><span></span><span></span></div><div class="cv"><canvas id="tile' + k + '"></canvas></div><div class="b"><i></i></div>';
    tl.onpointerdown = function (ev) { var s = slots2()[k]; focus = k; if (!s.dis && s.id) grab(ev, s.id, s.opts ? 60 : 160); dirty = true; };
    tl.onmouseenter = function () { if (!drag) { focus = k; dirty = true; } };
    tl.ondblclick = function () { var s = slots2()[k]; if (!s.dis && s.id) setDefault(s.id); };
    $('tiles').appendChild(tl); UI.tiles.push(tl);
  })(k);
  PAGES5.forEach(function (n, k) { var s = mk('span', '', n); s.onclick = function () { page = k; dirty = true; layoutPage(); }; $('pages').appendChild(s); });
  ['HIT', 'MORPH', 'GRAB'].forEach(function (n, k) { var s = mk('span', '', n); s.onclick = function () { playMode = k; dirty = true; }; $('playtabs').appendChild(s); });
  $('mPrev').onclick = function () { cycleMachine(-1); }; $('mNext').onclick = function () { cycleMachine(1); };
  $('bType').onclick = function () { var info = mInfo(sel); if (info.variants.length > 1) { setVal(vid(sel, 'type'), (Math.round(val(vid(sel, 'type'))) + 1) % info.variants.length, true); trig2(sel, 0.85); } };
  $('bInit').onclick = function () { loadMachine(sel, machineOf(sel)); }; $('bDice').onclick = dice;
  $('bLoad').onclick = function () { if (JB) send({ op: 'sampleBrowse', voice: sel }); else $('tip').textContent = 'LOAD works inside the plugin.'; };
  $('artbx').onpointerdown = function () { if (page === 0) trig2(sel, 0.85); };
  // playfield
  $('playbx').onpointerdown = function (ev) {
    ev.preventDefault(); var r = $('play').getBoundingClientRect(), x = cl((ev.clientX - r.left) / r.width), y = cl((ev.clientY - r.top) / r.height);
    if (playMode === 0) { trig2(sel, 0.3 + 0.7 * (1 - y)); hitMarks.push({ x: x, y: y, t: t }); roll = { x0: ev.clientX, y0: ev.clientY, x: x, y: y, next: 0, rate: 0, div: 0, idx: -1 }; drag = { kind: 'hit' }; }
    else if (playMode === 1) { drag = { kind: 'vmorph' }; voiceMorph(x, y, true); }
    else { grabbing = true; drag = { kind: 'grab' }; ages[sel] = 99; }
  };
  // morph
  $('joybx').onpointerdown = function (ev) { ev.preventDefault(); if (morphMode === 'sound') morphCapture(); drag = { kind: 'joy' }; joyAt(ev); if (rec.on) { rec.data = []; rec.t0 = t; rec.playing = false; } };
  // double-click: back to the centre = the current sound, TWIST push 0
  $('joybx').ondblclick = function () { jx = 0.5; jy = 0.5; if (morphMode === 'sound') applyMorph(); dirty = true; };
  $('playbx').ondblclick = function () { if (playMode === 1 && vbase[sel]) voiceMorph(0.5, 0.5, false); };
  $('mSound').onclick = function () { morphMode = 'sound'; dirty = true; }; $('mPlay').onclick = function () { morphMode = 'play'; dirty = true; };
  ['A', 'B', 'C', 'D'].forEach(function (n, k) { var s = mk('span', '', n); s.onclick = function () { if (morphMode === 'sound') morphCapture(); jx = k % 2; jy = k >> 1; applyMorph(); }; $('scenes').appendChild(s); });
  $('rec').onclick = function () { rec.on = !rec.on; if (!rec.on && rec.data.length) rec.playing = true; dirty = true; };
  $('recLen').onclick = function () { rec.len = rec.len === 1 ? 2 : rec.len === 2 ? 4 : 1; dirty = true; };
  // twist
  TW.forEach(function (n, k) {
    var e = mk('div', 'tw'); e.innerHTML = '<i class="ck"></i><div class="top"><span>' + n + '</span><span class="gd"><i></i><i></i><i></i><i></i></span><span class="dn"></span></div><div class="g"><canvas id="twg' + k + '"></canvas></div><div class="b"><i></i></div>';
    Array.prototype.forEach.call(e.querySelector('.gd').children, function (dot, b) { dot.onpointerdown = function (ev) { ev.stopPropagation(); ev.preventDefault(); var id = 'tw_g' + (k + 1); if (RG[id]) setVal(id, Math.round(val(id)) ^ (1 << b), true); }; dot.dataset.tip = 'BAR ' + (b + 1) + ': ' + n + ' acts in bar ' + (b + 1) + ' of 4 (dot on) or not. All on = every bar.'; });
    e.onpointerdown = function (ev) { ev.preventDefault(); twSel = k; drag = { kind: 'tw', k: k, x: ev.clientX, y: ev.clientY, start: tw[k].d, moved: false, t0: t }; tw[k].held = false; dirty = true; };
    $('twtiles').appendChild(e); tw[k].el = e;
  });
  $('alle').onpointerdown = function (ev) { ev.preventDefault(); drag = { kind: 'alle', x: ev.clientX, y: ev.clientY, start: alle }; };
  $('ribbx').onpointerdown = function (ev) { ev.preventDefault(); ribbonHeld = true; drag = { kind: 'ribbon', r: $('ribbx').getBoundingClientRect() }; ribbonAt(ev); };
  $('modbx').onpointerdown = function (ev) { ev.preventDefault(); drag = { kind: 'mod' }; modPointer(ev, true); };
  patchInit(); twvInit();
  $('twbar').onclick = function () { page = 6; dirty = true; layoutPage(); };
  if (D.kits && D.kits.length) KITS = D.kits;
  function kitLoad(k) { kitIx = (k + KITS.length) % KITS.length; $('kitName').textContent = ('0' + (kitIx + 1)).slice(-2) + ' ' + KITS[kitIx] + ' \u25be'; if (JB) send({ op: 'kit', k: kitIx }); kitOpen(false); dirty = true; }
  function kitOpen(on) {
    var l = $('kitlist'); l.style.display = on ? '' : 'none'; if (!on) return;
    l.innerHTML = ''; KITS.forEach(function (n, k) { var b = mk('span', k === kitIx ? 'on' : '', ('0' + (k + 1)).slice(-2) + ' ' + n); b.onclick = function () { kitLoad(k); }; b.dataset.tip = 'KIT ' + n + ': load (voices, cables, TWIST, master).'; l.appendChild(b); });
  }
  // style box + SEQ page
  $('seqOn').onclick = function () { if (RG.seq_on) setVal('seq_on', seqOn() ? 0 : 1, true); else demoSeqOn = !demoSeqOn; dirty = true; };
  $('styPrev').onclick = function () { styleLoad(seqStyle() - 1, 0); }; $('styNext').onclick = function () { styleLoad(seqStyle() + 1, 0); };
  $('styDice').onclick = function () { styleLoad(seqStyle(), 1 + Math.floor(Math.random() * 9999)); };
  $('styName').onclick = function () { page = 7; dirty = true; layoutPage(); };
  $('seqbx').onpointerdown = function (ev) { ev.preventDefault(); if (ev.target.closest && ev.target.closest('.sqside')) return; drag = { kind: 'seq' }; seqPaint = -1; seqPointer(ev); };
  $('kitPrev').onclick = function () { kitLoad(kitIx - 1); }; $('kitNext').onclick = function () { kitLoad(kitIx + 1); };
  $('kitName').onclick = function () { kitOpen($('kitlist').style.display === 'none'); };
  $('kitName').dataset.tip = 'KIT: click opens the list of all kits.';
  // pads
  for (var i = 0; i < NV; i++) (function (i) {
    var pd = mk('button', 'pad', '<span class="led"></span><span>' + (i + 1) + '</span><span style="font-size:14px;opacity:.7">' + noteName(i) + '</span><span class="s" style="background:' + BANKCOL[bankOf(i)] + '"></span>');
    pd.onpointerdown = function (ev) { var r = pd.getBoundingClientRect(); sel = i; if (page === 5) patchFrom = i; trig2(i, 0.45 + 0.55 * cl(1 - (ev.clientY - r.top) / r.height * 0.8)); pd.classList.add('down'); dirty = true; };
    pd.onpointerup = pd.onpointerleave = function () { pd.classList.remove('down'); };
    $('pads').appendChild(pd);
  })(i);
  $('demo').onclick = function () { demoOn = !demoOn; $('demo').classList.toggle('on', demoOn); $('demo').innerHTML = demoOn ? '&#9654; DEMO' : '&#9632; DEMO'; };
  window.addEventListener('pointermove', move); window.addEventListener('pointerup', up);
  window.addEventListener('resize', function () { fit(); FW.lanes = null; }); fit();
}
function ribbonAt(ev) { var r = drag.r; ribbon = cl(1 - (ev.clientY - r.top) / r.height); }
function joyAt(ev) { var r = $('joy').getBoundingClientRect(); jx = cl((ev.clientX - r.left) / r.width); jy = cl((ev.clientY - r.top) / r.height); applyMorph(); }
function move(ev) {
  if (!drag) return;
  if (drag.kind === 'seq') { seqPointer(ev); return; }
  if (drag.kind === 'val') { var n = cl(drag.start + ((ev.clientX - drag.x) - (ev.clientY - drag.y)) / (drag.scale * scale * (ev.shiftKey ? 5 : 1))); var v = fromNorm(drag.id, n); if (drag.step) v = Math.round(v); if (v !== PV[drag.id]) { PV[drag.id] = v; send({ op: 'set', id: drag.id, v: v }); dirty = true; } }
  else if (drag.kind === 'joy') joyAt(ev);
  else if (drag.kind === 'tw') { var nd = Math.max(1, Math.min(10, Math.round(drag.start + ((ev.clientX - drag.x) - (ev.clientY - drag.y)) / (14 * scale)))); if (nd !== tw[drag.k].d) { tw[drag.k].d = nd; drag.moved = true; pushTw(drag.k); dirty = true; } }
  else if (drag.kind === 'alle') { alle = Math.max(0, Math.min(2, drag.start + ((ev.clientX - drag.x) - (ev.clientY - drag.y)) / (120 * scale))); setQuiet('tw_alle', Math.round(alle * 100) / 100); dirty = true; }
  else if (drag.kind === 'ribbon') ribbonAt(ev);
  else if (drag.kind === 'hit') {
    // drag distance picks a tempo-synced division; the processor plays it on the host grid
    var dd = Math.hypot(ev.clientX - roll.x0, ev.clientY - roll.y0) / scale, idx = dd < 8 ? -1 : Math.min(DIVS.length - 1, Math.floor((dd - 8) / 18));
    if (idx !== roll.idx) { roll.idx = idx; roll.div = idx < 0 ? 0 : DIVS[idx]; roll.rate = idx < 0 ? 0 : (idx + 1) / DIVS.length; roll.next = t; if (JB) send({ op: 'roll', voice: idx < 0 ? -1 : sel, div: roll.div, vel: 0.3 + 0.7 * (1 - roll.y) }); dirty = true; }
  }
  else if (drag.kind === 'vmorph') { var r = $('play').getBoundingClientRect(); voiceMorph(cl((ev.clientX - r.left) / r.width), cl((ev.clientY - r.top) / r.height)); }
  else if (drag.kind === 'mod') modPointer(ev, false);
}
function up() {
  if (!drag) return;
  if (drag.kind === 'val') send({ op: 'end', id: drag.id });
  if (drag.kind === 'grab') grabbing = false;
  if (drag.kind === 'ribbon') ribbonHeld = false;
  if (drag.kind === 'hit') { if (JB && roll && roll.idx >= 0) send({ op: 'roll', voice: -1 }); roll = null; dirty = true; }
  if (drag.kind === 'tw') { if (!drag.moved && t - drag.t0 < 0.3) tw[drag.k].on = !tw[drag.k].on; tw[drag.k].held = false; pushTw(drag.k); dirty = true; }
  drag = null;
}
function fit() { var W = window.innerWidth, H = window.innerHeight; scale = Math.min(W / 1360, H / 886); var f = $('fit'); f.style.transform = 'scale(' + scale + ')'; f.style.left = Math.max(0, (W - 1360 * scale) / 2) + 'px'; f.style.top = Math.max(0, (H - 886 * scale) / 2) + 'px'; }

// ---- morph -------------------------------------------------------------------------------------------
var scenes = null, vscenes = {};
function setQuiet(id, v) { if (PV[id] === v) return; PV[id] = v; send({ op: 'set', id: id, v: v }); }
function synOf(i) { var a = []; for (var k = 0; k < 8; k++) a.push(val(vid(i, 'syn' + (k + 1)))); return a; }
function varied(a, amt, seed) { return a.map(function (x, k) { return Math.max(0, Math.min(127, Math.round(x + nz(seed * 97 + k * 13) * 127 * amt))); }); }
// The centre of every morph field is the current setting; the four corners are four states to morph into.
// The base is re-taken whenever the sound was changed elsewhere since the last morph.
var morphBase = null, morphOut = null, vbase = {}, vout = {};
function moved(a, b) { if (!a || !b) return true; for (var i = 0; i < a.length; i++) for (var k = 0; k < a[i].length; k++) if (Math.abs(a[i][k] - b[i][k]) > 0.5) return true; return false; }
function morphDist(x, y) { return Math.min(1, Math.max(Math.abs(x - 0.5), Math.abs(y - 0.5)) * 2); }
function morphCapture() {
  var cur = []; for (var i = 0; i < NV; i++) cur.push(synOf(i));
  if (!morphBase || moved(cur, morphOut)) { morphBase = cur; scenes = [0, 1, 2, 3].map(function (c) { return cur.map(function (b, i) { return varied(b, 0.35, c * 31 + i + 1); }); }); }
}
function applyMorph() {
  if (morphMode !== 'sound') { dirty = true; return; }
  if (!morphBase) morphCapture();
  var w = [(1 - jx) * (1 - jy), jx * (1 - jy), (1 - jx) * jy, jx * jy], d = morphDist(jx, jy); morphOut = [];
  for (var i = 0; i < NV; i++) { var o = []; for (var k = 0; k < 8; k++) { var m = 0; for (var c = 0; c < 4; c++) m += scenes[c][i][k] * w[c]; var v = Math.round(morphBase[i][k] + (m - morphBase[i][k]) * d); o.push(v); setQuiet(vid(i, 'syn' + (k + 1)), v); } morphOut.push(o); }
  dirty = true;
}
function voiceMorph(x, y, first) {
  var cur = synOf(sel);
  if (first && (!vbase[sel] || moved([cur], [vout[sel]]))) { vbase[sel] = cur; vscenes[sel] = [7, 13, 29, 41].map(function (sd) { return varied(cur, 0.45, sd); }); }
  if (!vbase[sel]) return;
  var s = vscenes[sel], b = vbase[sel], w = [(1 - x) * (1 - y), x * (1 - y), (1 - x) * y, x * y], d = morphDist(x, y), o = [];
  for (var k = 0; k < 8; k++) { var m = 0; for (var c = 0; c < 4; c++) m += s[c][k] * w[c]; var v = Math.round(b[k] + (m - b[k]) * d); o.push(v); setQuiet(vid(sel, 'syn' + (k + 1)), v); }
  vout[sel] = o; lastPt = { x: x, y: y }; dirty = true;
}

// ---- twist -------------------------------------------------------------------------------------------
function pushTw(k) { if (!JB) return; setQuiet('tw_on' + (k + 1), (tw[k].on || tw[k].held) ? 1 : 0); setQuiet('tw_d' + (k + 1), tw[k].d); }
function pullTw() { if (!JB || PV.tw_alle === undefined) return; for (var k = 0; k < 6; k++) { if (!tw[k].held) tw[k].on = PV['tw_on' + (k + 1)] > 0.5; tw[k].d = Math.round(PV['tw_d' + (k + 1)]); } if (!(drag && drag.kind === 'alle')) alle = PV.tw_alle; }
function cornerDepth(k) { if (morphMode !== 'play') return 0; var idx = [0, 1, 2, 5].indexOf(k); if (idx < 0) return 0; var w = [(1 - jx) * (1 - jy), jx * (1 - jy), (1 - jx) * jy, jx * jy][idx]; return Math.max(0, (w - 0.25) / 0.75) * 10; }
// RIBBON and the MORPH corners push TWIST: the switched-on modes, or all of them when none is on
function twTargets() { var any = tw.some(function (m) { return m.on || m.held; }); return tw.map(function (m) { return !any || m.on || m.held; }); }
function extra(k) { var tg = twTargets()[k], soundPush = morphMode === 'sound' ? morphDist(jx, jy) * 4 : 0; return Math.min(10, (tg ? ribbon * 6 + soundPush : 0) + cornerDepth(k)); }
function pushExtras() { if (!RG.tw_x1) return; for (var k = 0; k < 6; k++) setQuiet('tw_x' + (k + 1), Math.round(extra(k) * 10) / 10); }
function eff(k) { var m = tw[k], base = (m.on || m.held) ? m.d * alle : 0; return Math.min(10, base + extra(k)); }
function chaos() { var s = 0; for (var k = 0; k < 6; k++) s += eff(k); return s / 25; }

// ---- sound stand-in + demo groove -----------------------------------------------------------------------
function trig2(i, vel) { if (grabbing && i === sel) return; if (JB) { send({ op: 'trig', voice: i, vel: vel || 0.85 }); return; } shown(i, vel || 0.85); }
function shown(i, vel) { cableHit(i); hit(i); ledT[i] = 0.1; fwHit(i, vel); outLvl = Math.max(outLvl, vel); }
var demo = { step: -1, acc: 0, bar: 0, ratchets: [] };
function demoTick(dt) {
  var sd = 60 / 122 / 4; demo.acc += dt;
  demo.ratchets = demo.ratchets.filter(function (r) { r.t -= dt; if (r.t <= 0) { trig2(r.i, r.v); return false; } return true; });
  while (demo.acc >= sd) {
    demo.acc -= sd; demo.step = (demo.step + 1) % 16; if (demo.step === 0) demo.bar++;
    if (demoSeqOn) seqPos = (demo.bar * 16 + demo.step) % 64; if (demoSeqOn && seqFollow) seqPage = seqPos >> 4;
    var st = demo.step, src = st, e = TW.map(function (n, k) { return eff(k) / 10; });
    if (e[1] > 0 && Math.random() < e[1]) tw[1].fire = t;
    if (e[1] > 0 && Math.random() < e[1]) src = [0, 1, 0, 1, 4, 4, 6, 7, 8, 9, 8, 9, 15, 14, 13, 12][(st + Math.round(e[1] * 9) * 3) % 16];
    for (var i = 0; i < NV; i++) {
      var on = demoSeqOn ? seqData().steps[i][(demo.bar * 16 + st) % seqData().len[i]] > 0 : DEMO[i][src] === 'x', vel = 0.85;
      if (e[4] > 0 && bankOf(i) >= 4 - Math.round(e[4] * 3)) { if (on) tw[4].fire = t; on = false; }
      if (e[3] > 0 && !on && (i === 3 || i === 4 || i === 8) && Math.random() < e[3] * 0.5) { on = true; vel = 0.3; tw[3].fire = t; }
      if (e[0] > 0 && demo.bar % 2 === 1 && st >= 16 - Math.round(e[0] * 8) && (i === 3 || i === 5 || i === 6) && !on && Math.random() < 0.4 + e[0] * 0.4) { on = true; tw[0].fire = t; }
      if (!on) continue;
      var mo = mods[i]; qmod[i] = mo.steps.map(function (row, k) { return row[st] * 0.4 + (Math.random() - 0.5) * mo.rnd[k] * 0.8; });
      if (e[5] > 0 && Math.random() < e[5] * 0.6 && (tw[5].fire = t)) qmod[i] = qmod[i].map(function () { return (Math.random() - 0.5) * e[5]; });
      trig2(i, vel * (0.75 + Math.random() * 0.25));
      var rr = mo.rat[st] - 1 + (e[2] > 0 && Math.random() < 0.3 + e[2] * 0.5 ? 1 + Math.round(e[2] * 4) : 0);
      if (rr > 0 && e[2] > 0) tw[2].fire = t;
      for (var r = 1; r <= rr; r++) demo.ratchets.push({ i: i, v: vel * Math.pow(0.8, r), t: r * sd / (rr + 1) });
    }
    dirty = true;
  }
}
function vobj2(i) { var v = vobj(i); if (qmod[i]) v.q = v.q.map(function (x, k) { return cl(x + qmod[i][k]); }); return v; }

// ---- firework: one rule per machine; ink is XOR (difference), some figures come in their bank colour -------
// FIREWORKS: one field per voice, right under its cell; a hit drops in from the voice above. Only loud
// moments may leave the field, drawn as a difference (inverted) so you see they come from elsewhere.
// The field under MASTER mixes every figure by XOR, so the voices interfere there.
var FW = { bits: null, cbits: null, xbits: null, w: 0, h: 0, events: [], energy: new Array(NV).fill(0), lanes: null, master: null, clip: null, loud: false };
function tg(x, y) {
  x = Math.round(x); y = Math.round(y); if (x < 0 || y < 0 || x >= FW.w || y >= FW.h) return; var k = y * FW.w + x;
  if (FW.clip && (x < FW.clip[0] || x >= FW.clip[1])) { if (FW.loud) FW.xbits[k] = 1; return; }
  if (FW.col >= 0) FW.cbits[k] = FW.col + 1; else FW.bits[k] ^= 1;
}
function fwLanes(w) {
  var fr = $('fw').getBoundingClientRect(), f = w / fr.width, L = [];
  for (var i = 0; i < NV; i++) { var r = $('v' + i).getBoundingClientRect(); L.push([Math.round((r.left - fr.left) * f), Math.round((r.right - fr.left) * f)]); }
  var m = $('banks').lastElementChild.getBoundingClientRect(); FW.master = [Math.round((m.left - fr.left) * f), Math.round((m.right - fr.left) * f)];
  FW.lanes = L;
  // field per column: 0..3 = bank, 4 = MASTER, -1 = gap
  FW.field = new Int8Array(w).fill(-1);
  for (var b = 0; b < 4; b++) for (var x = Math.max(0, L[b * BS][0]); x < Math.min(w, L[b * BS + BS - 1][1]); x++) FW.field[x] = b;
  for (var x2 = Math.max(0, FW.master[0]); x2 < Math.min(w, FW.master[1]); x2++) FW.field[x2] = 4;
}
function ln(x0, y0, x1, y1, step) { var n = Math.max(Math.abs(x1 - x0), Math.abs(y1 - y0), 1); for (var k = 0; k <= n; k += (step || 1)) tg(x0 + (x1 - x0) * k / n, y0 + (y1 - y0) * k / n); }
function el2(cx, cy, rx, ry, step) { var n = Math.max(12, Math.round((rx + ry) * 2.2)); for (var k = 0; k < n; k += (step || 1)) { var a = k / n * TAU; tg(cx + Math.cos(a) * rx, cy + Math.sin(a) * ry); } }
function bay2(x, y, d) { return (BAYER[(y & 3) * 4 + (x & 3)] + 0.5) / 16 < d; }
var RULES = {
  DEEP: function (e, a, x, H, v) { for (var k = 0; k < 3; k++) { var r = a * (50 + v * 110) - k * 12; if (r > 0) el2(x, H / 2, r, H * 0.42 * Math.min(1, r / 30), k + 1); } },
  PULSE: function (e, a, x, H, v) { var r = a * 140 * v; ln(x - r, H / 2, x + r, H / 2); ln(x - r * 0.6, H / 2 - 4, x + r * 0.6, H / 2 - 4, 2); },
  BOOM: function (e, a, x, H, v) { var r = 16 + a * 70; for (var y = 0; y < H; y += 2) for (var xx = -r; xx <= r; xx += 2) if (bay2(Math.round(x + xx), y, (1 - Math.abs(xx) / r) * (1 - a) * 0.5)) tg(x + xx, y); },
  SKIN: function (e, a, x, H, v) { var w = 24 + v * 40; for (var k = 0; k < 2; k++) for (var xx = -w; xx <= w; xx += 2) tg(x + xx, H / 2 + Math.sin(xx * (0.18 + k * 0.09)) * Math.cos(a * 30 + k) * H * 0.4 * (1 - a)); },
  CLAP: function (e, a, x, H, v) { for (var k = 0; k < 14 * v; k++) { var dx = nz(e.seed + k * 3) * (14 + a * 90), dy = nz(e.seed + k * 7) * H * 0.48; if (bay2(Math.round(x + dx), Math.round(H / 2 + dy), 1 - a)) tg(x + dx, H / 2 + dy); } },
  SIX: function (e, a, x, H, v) { var n = 2 + Math.round(v * 2); for (var k = 0; k < n; k++) { var xx = x + (k - n / 2) * 4 + a * 30 * (k % 2 ? 1 : -1); ln(xx, 3 + (k % 3) * 3, xx, H - 4 - (k % 2) * 4, 2); } },
  CYM: function (e, a, x, H, v) { for (var k = 0; k < 120; k += 2) { var t2 = k / 120 * TAU * 2, r = 20 + a * 150; tg(x + Math.cos(t2 + a * 3) * r * (k / 120), H / 2 + Math.sin(t2 * 1.5) * H * 0.45); } },
  METAL: function (e, a, x, H, v) { var w = 18 + a * 40; for (var k = -2; k <= 2; k++) { ln(x + k * 5 - w * 0.3, 0, x + k * 5 + w * 0.3, H - 1, 2); ln(x + k * 6 + w * 0.3, 0, x + k * 6 - w * 0.3, H - 1, 2); } },
  CHIP: function (e, a, x, H, v) { var steps = 3 + Math.floor(a * 8); for (var k = 0; k < steps; k++) for (var yy = 0; yy < 3; yy++) for (var xx = 0; xx < 4; xx++) tg(x + k * 5 + xx - steps * 2.5, H - 4 - (k % 6) * 4 - yy); },
  PING: function (e, a, x, H, v) { el2(x, H / 2, 2 + a * 60, 2 + a * 9, 3); for (var k = 0; k < 14; k++) tg(x + k * 6 * (a + 0.2), H / 2); }
};
function fwHit(i, vel) {
  var c = chaos(), m = MKEY[machineOf(i)];
  // now and then a figure comes in its bank colour: hard hits, busy voices, or just by chance
  var coloured = vel > 0.92 || FW.energy[i] > 3 || Math.random() < 0.12 + c * 0.25;
  FW.events.push({ i: i, t: t, v: vel, m: m, seed: Math.floor(Math.random() * 9999), col: coloured ? bankOf(i) : -1 });
  FW.energy[i] = Math.min(8, FW.energy[i] + vel); if (FW.events.length > 48) FW.events.shift();
  FW.pk = (FW.pk || []).concat([{ i: i, t: t }]).slice(-40);
}
function drawFW(p, w, h) {
  if (!FW.bits || FW.w !== w || FW.h !== h) { FW.w = w; FW.h = h; FW.bits = new Uint8Array(w * h); FW.cbits = new Uint8Array(w * h); FW.xbits = new Uint8Array(w * h); FW.lanes = null; }
  if (!FW.lanes) fwLanes(w);
  FW.bits.fill(0); FW.cbits.fill(0); FW.xbits.fill(0);
  var life = 0.7 + chaos() * 0.5, mc = (FW.master[0] + FW.master[1]) / 2;
  FW.events = FW.events.filter(function (e) { return t - e.t < life; });
  FW.events.forEach(function (e) {
    var a = (t - e.t) / life, spread = 1 + FW.energy[e.i] * 0.15, L = FW.lanes[e.i], x = (L[0] + L[1]) / 2, sc = (L[1] - L[0]) / 70;
    // the hit drops in from the voice cell above
    if (a < 0.3) { FW.clip = L; FW.loud = false; FW.col = -1; var d = h / 2 * (a / 0.3); for (var y = 0; y < d; y += 2) tg(x, y); }
    FW.clip = L; FW.loud = e.v > 0.86 || FW.energy[e.i] > 4; FW.col = e.col;
    (RULES[e.m] || RULES.PING)(e, a, x, h, e.v * spread * Math.max(0.5, sc));
    // master: all figures interfere (XOR), smaller
    FW.clip = FW.master; FW.loud = false; FW.col = -1;
    (RULES[e.m] || RULES.PING)(e, a, mc + (e.i - 7.5) * 2, h, e.v * 0.55);
  });
  FW.col = -1; FW.clip = null;
  for (var i = 0; i < NV; i++) FW.energy[i] *= 0.985;
  // fields in the bank colour (MASTER black), figures in white; what breaks out of its field inverts
  var BG = BANKCOL.map(hx).concat([hx('#141414')]), WH = hx('#ffffff'), INK = hx('#141414');
  for (var y = 0; y < h; y++) for (var x = 0; x < w; x++) {
    var f = FW.field[x], k = y * w + x;
    if (f < 0) { p.set(x, y, 0); continue; }
    var fig = FW.bits[k] || FW.cbits[k], c = fig ? WH : BG[f];
    if (FW.xbits[k]) c = fig ? BG[f] : (f === 4 ? WH : INK);
    if (y === h - 1 || x === 0 || FW.field[x - 1] !== f || x === w - 1 || FW.field[x + 1] !== f) c = INK; // field frame
    p.set(x, y, c);
  }
  // the ways into MASTER: a rail along the bottom; every hit sends a packet from its lane into the mix
  var ry = h - 5;
  for (var x3 = FW.lanes[0][0]; x3 < FW.master[0]; x3++) { var f3 = FW.field[x3]; if (f3 < 0) p.set(x3, ry, INK); else if (x3 % 2 === 0) p.set(x3, ry, WH); }
  FW.pk = (FW.pk || []).filter(function (q) { return t - q.t < 0.5; });
  FW.pk.forEach(function (q) { var L = FW.lanes[q.i], x0 = (L[0] + L[1]) / 2, a = (t - q.t) / 0.5, x = Math.round(x0 + (FW.master[0] + 4 - x0) * a * a);
    for (var dy = -1; dy <= 1; dy++) for (var dx = -1; dx <= 1; dx++) { var xx = x + dx; if (xx >= 0 && xx < w) p.set(xx, ry + dy, FW.field[xx] < 0 ? INK : WH); } });
  // dotted lane dividers inside a bank
  FW.lanes.forEach(function (L, i) { if (i % BS) for (var y = 1; y < h - 1; y += 3) p.set(L[0] - 1, y, WH); });
}

// ---- edit pages ----------------------------------------------------------------------------------------
function slots2() {
  var i = sel, info = mInfo(i), mk2 = function (defs) { return defs.map(function (d) { return { label: d[0], kind: d[1], id: vid(i, d[2]), opts: d[3] === 'fx' ? D.fxTypes : null, dis: false }; }); };
  if (page === 0 || page >= 5) { var ks = KINDS[machineOf(i)] || []; return info.params.map(function (name, k) { return { label: name || '--', kind: ks[k] || 'none', id: vid(i, 'syn' + (k + 1)), opts: null, dis: !name }; }); }
  if (page === 1) { var t1 = D.fxTypes[pick(D.fxTypes, (val(vid(i, 'fx1t')) + 0.5) / 128)], t2 = D.fxTypes[pick(D.fxTypes, (val(vid(i, 'fx2t')) + 0.5) / 128)];
    return mk2([['FX1', 'fxtype', 'fx1t', 'fx'], ['FX1 ' + FXN[t1][0], 'fxa1', 'fx1a'], ['FX1 ' + FXN[t1][1], 'fxb1', 'fx1b'], ['DIST', 'drive', 'dist'], ['FX2', 'fxtype', 'fx2t', 'fx'], ['FX2 ' + FXN[t2][0], 'fxa2', 'fx2a'], ['FX2 ' + FXN[t2][1], 'fxb2', 'fx2b'], ['SRR', 'srr', 'srr']]); }
  if (page === 2) return mk2(CHP);
  return ['ROUT', 'ACUT', 'ARES', 'AENV', 'MTNZ', 'MTLV', 'FDEC', 'VDEC'].map(function (n) { return { label: n, kind: 'none', id: null, opts: null, dis: true }; });
}
function layoutPage() { var isMod = page === 3, isPat = page === 5, isTw = page === 6, isSeq = page === 7; UI.tiles.forEach(function (tl) { tl.style.display = (isMod || isPat || isTw || isSeq) ? 'none' : ''; }); $('twvbx').style.display = isTw ? '' : 'none'; $('seqbx').style.display = isSeq ? '' : 'none'; if (isSeq) requestAnimationFrame(function () { cvs('seqc'); seqOverlay(); dirty = true; }); $('modbx').style.display = isMod ? '' : 'none'; $('patbx').style.display = isPat ? '' : 'none'; if (isMod) requestAnimationFrame(function () { cvs('modc'); dirty = true; }); }
function modGeom(w, h) { var rows = 9, top = 6, rh = Math.floor((h - top - 2) / rows), lx = 26, rx = lx + 20, cw = (w - rx - 2) / 16; return { rows: rows, top: top, rh: rh, lx: lx, rx: rx, cw: cw }; }
function drawMod(p, w, h) {
  var g = modGeom(w, h), mo = mods[sel], info = mInfo(sel), r, s, x, y;
  for (s = 0; s < 16; s++) { x = Math.round(g.rx + s * g.cw); if (s % 4 === 0) for (y = 1; y < h - 1; y += 2) p.set(x, y, C.lg); if (s === demo.step) for (y = 1; y < h - 1; y++) p.set(x + Math.round(g.cw / 2), y, C.acc); }
  for (r = 0; r < 9; r++) {
    var y0 = g.top + r * g.rh, cy = y0 + g.rh / 2;
    for (x = g.rx; x < w - 2; x += 3) p.set(x, cy, C.lg);
    if (r < 8) {
      if (!info.params[r]) continue;
      var rn = mo.rnd[r]; for (x = 0; x < 16; x += 2) for (y = y0 + 3; y < y0 + g.rh - 3; y++) p.set(g.lx + 1 + x, y, x < rn * 16 ? C.ink : (y % 2 ? C.lg : C.bg));
      for (s = 0; s < 16; s++) { var v = mo.steps[r][s], x1 = Math.round(g.rx + s * g.cw + 2), x2 = Math.round(g.rx + (s + 1) * g.cw - 2), yv = Math.round(cy - v * (g.rh / 2 - 2)); if (v !== 0) for (x = x1; x < x2; x++) p.line(x, cy, x, yv, C.ink); }
    } else {
      for (s = 0; s < 16; s++) { var n = mo.rat[s], x1b = Math.round(g.rx + s * g.cw + 2), wb = Math.max(2, Math.floor((g.cw - 4) / 4)); for (var q = 0; q < n; q++) for (y = y0 + 3; y < y0 + g.rh - 3; y++) p.line(x1b + q * wb, y, x1b + q * wb + Math.max(1, wb - 2), y, n > 1 ? C.acc : C.lg); }
    }
  }
}
// ---- PATCH page: 8 link rows; click a field to step it, right click steps back, drag the bar for the amount.
function patchRows() {
  if (!RG.pt_type1) { $('patbx').innerHTML = '<div class="chain">PATCH only in the plugin.</div>'; return; }
  var h = '<div class="pat"><div class="ph">Drag pad onto pad = cable (TRIG). Click: next, right-click: back.</div>';
  for (var k = 1; k <= 8; k++) {
    var t = Math.round(val('pt_type' + k)), on = t > 0, a = val('pt_amt' + k);
    h += '<div class="pr' + (on ? '' : ' off') + '" data-row="' + k + '"><b>' + k + '</b><span data-k="' + k + '" data-f="src">' + Math.round(val('pt_src' + k)) + '</span>&#8250;<span data-k="' + k + '" data-f="dst">' + Math.round(val('pt_dst' + k)) + '</span>' +
      '<span class="pt" data-k="' + k + '" data-f="type">' + (LINKT[t] || '?') + '</span><span class="pa" data-k="' + k + '" data-f="amt"><i style="width:' + Math.round(a * 100) + '%"></i></span><em>' + Math.round(a * 100) + '</em></div>';
  }
  $('patbx').innerHTML = h + '</div>';
}
// ---- PATCH cables drawn between the voices: from the source cell down through the fireworks and up into
// the target, arrow at the target, colour per type, a tag with type and amount. Faint outside the PATCH page.
var hoverVoice = -1;
var LINKC = ['#000000', '#f2f2ee', '#e62b25', '#1730e6', '#e0861b', '#c22fc2', '#0fa9c0', '#2f9e2f', '#6a6963'], hoverLink = 0, cableFire = [];
function rel(el) { var r = el.getBoundingClientRect(), f = $('fit').getBoundingClientRect(); return { x: (r.left - f.left) / scale, y: (r.top - f.top) / scale, w: r.width / scale, h: r.height / scale }; }
function drawCables() {
  var svg = $('cables'); if (!svg || !RG.pt_type1 || !$('ch0')) return;
  var h = '', on = page === 5, idx = 0;
  // the cable display: one dark strip across all four banks, between the names and the parameters
  var c0 = rel($('ch0')), b0 = rel($('banks').children[0]), b3 = rel($('banks').children[3]), dx0 = b0.x + 4, dx1 = b3.x + b3.w - 4, dy0 = c0.y, dy1 = c0.y + c0.h;
  h += '<rect x="' + dx0 + '" y="' + dy0 + '" width="' + (dx1 - dx0) + '" height="' + (dy1 - dy0) + '" fill="#161616" stroke="#000" stroke-width="2"/>';
  for (var gx = dx0 + 6; gx < dx1; gx += 8) for (var gy = dy0 + 5; gy < dy1 - 2; gy += 8) h += '<rect x="' + gx + '" y="' + gy + '" width="1" height="1" fill="#3c3c3a"/>';
  for (var vi = 0; vi < NV; vi++) { var cv = rel($('ch' + vi)); h += '<rect x="' + (cv.x + cv.w / 2 - 3) + '" y="' + (dy1 - 3) + '" width="6" height="3" fill="' + BANKCOL[bankOf(vi)] + '"/>'; }
  for (var k = 1; k <= 8; k++) {
    var ty = Math.round(val('pt_type' + k)); if (!ty) continue;
    var a = Math.round(val('pt_src' + k)) - 1, b = Math.round(val('pt_dst' + k)) - 1; if (a === b) continue;
    // right-angled inside the cable channel of the voice cells: down from the source, along its track, down into the target
    var ca = rel($('ch' + a)), cb = rel($('ch' + b)), off = (idx % 3 - 1) * 5, x1 = Math.round(ca.x + ca.w / 2 + off), x2 = Math.round(cb.x + cb.w / 2 - off);
    var top = Math.min(ca.y, cb.y), tr = top + 5 + idx * 3, bot = cb.y + cb.h;
    var col = LINKC[ty], hot = hoverLink === k || hoverVoice === a || hoverVoice === b, op = hot ? 1 : on ? 0.95 : 0.6, w = hot ? 3.5 : 2;
    var d = 'M' + x1 + ',' + (ca.y + 1) + ' V' + tr + ' H' + x2 + ' V' + (bot - 5);
    h += '<path id="cab' + k + '" d="' + d + '" fill="none" stroke="' + col + '" stroke-width="' + w + '" opacity="' + op + '"' + (ty === 2 ? ' stroke-dasharray="5 3"' : '') + '/>';
    h += '<path d="M' + (x2 - 4) + ',' + (bot - 6) + ' L' + x2 + ',' + bot + ' L' + (x2 + 4) + ',' + (bot - 6) + 'Z" fill="' + col + '" opacity="' + op + '"/>';
    h += '<rect x="' + (x1 - 3) + '" y="' + (ca.y - 1) + '" width="6" height="4" fill="' + col + '" opacity="' + op + '"/>';
    if (hot) { var lx = (x1 + x2) / 2, lab = LINKT[ty] + ' ' + Math.round(val('pt_amt' + k) * 100), lw = lab.length * 6 + 8;
      h += '<rect x="' + (lx - lw / 2) + '" y="' + (tr - 6) + '" width="' + lw + '" height="12" fill="' + col + '"/><text x="' + lx + '" y="' + (tr + 4) + '" fill="#fff" font-family="Inter,sans-serif" font-weight="600" font-size="9" text-anchor="middle">' + lab + '</text>'; }
    idx++;
  }
  h += '<g id="cdots"></g>'; svg.innerHTML = h;
}
function cableDots() {
  var g = $('cdots'); if (!g) return; cableFire = cableFire.filter(function (c) { return t - c.t < 0.45; });
  var h = ''; cableFire.forEach(function (c) { var p = $('cab' + c.k); if (!p) return; var L = p.getTotalLength(), q = p.getPointAtLength(L * Math.min(1, (t - c.t) / 0.45)); h += '<circle cx="' + q.x + '" cy="' + q.y + '" r="5" fill="' + LINKC[Math.round(val('pt_type' + c.k))] + '" stroke="#fff" stroke-width="2"/>'; });
  g.innerHTML = h;
}
function cableHit(i) { if (!RG.pt_type1) return; for (var k = 1; k <= 8; k++) if (Math.round(val('pt_type' + k)) > 0 && Math.round(val('pt_src' + k)) - 1 === i) cableFire.push({ k: k, t: t }); }
function patchStep(k, f, dir) {
  var id = 'pt_' + f + k, v = Math.round(val(id));
  if (f === 'type') v = (v + dir + LINKON) % LINKON; else v = (v - 1 + dir + NV) % NV + 1;
  setVal(id, v, true);
}
function patchAdd(a, b) {
  if (!RG.pt_type1 || a === b) return;
  var free = 0, k;
  for (k = 1; k <= 8; k++) { if (Math.round(val('pt_type' + k)) > 0 && Math.round(val('pt_src' + k)) === a + 1 && Math.round(val('pt_dst' + k)) === b + 1) { patchStep(k, 'type', 1); return; } if (!free && Math.round(val('pt_type' + k)) === 0) free = k; }
  if (!free) return;
  setVal('pt_src' + free, a + 1, true); setVal('pt_dst' + free, b + 1, true); setVal('pt_amt' + free, 1, true); setVal('pt_type' + free, 1, true);
}
function patchInit() {
  var bx = $('patbx');
  bx.onpointerdown = function (ev) { var e = ev.target; if (!e.dataset || !e.dataset.f) e = e.parentNode; if (!e || !e.dataset || !e.dataset.f) return; ev.preventDefault(); if (e.dataset.f === 'amt') grab(ev, 'pt_amt' + e.dataset.k, 120); else patchStep(e.dataset.k, e.dataset.f, ev.button === 2 ? -1 : 1); };
  bx.oncontextmenu = function (ev) { ev.preventDefault(); };
  bx.onpointerover = function (ev) { var r = ev.target.closest ? ev.target.closest('.pr') : null, k = r ? +r.dataset.row : 0; if (k !== hoverLink) { hoverLink = k; drawCables(); } };
  bx.onpointerleave = function () { hoverLink = 0; drawCables(); };
  window.addEventListener('pointerup', function (ev) {
    if (patchFrom < 0) return;
    var el = document.elementFromPoint(ev.clientX, ev.clientY), pd = el && el.closest ? el.closest('.pad') : null, to = pd ? Array.prototype.indexOf.call($('pads').children, pd) : -1;
    if (to >= 0) patchAdd(patchFrom, to);
    patchFrom = -1;
  });
}
// ---- TWIST per voice (EDIT page): on/off and strength for each voice ------------------------------------
function twvRows() {
  if (!RG.tw_v1_on) { $('twvbx').innerHTML = '<div class="chain">TWIST per voice only in the plugin.</div>'; return; }
  var h = '<div class="twv">';
  for (var i = 0; i < NV; i++) { var on = val('tw_v' + (i + 1) + '_on') > 0.5, a = val('tw_v' + (i + 1) + '_amt');
    h += '<div class="tv' + (on ? '' : ' off') + '"><i style="background:' + BANKCOL[bankOf(i)] + '"></i><span data-v="' + (i + 1) + '" data-f="on">' + (on ? 'ON' : 'OFF') + '</span><b>' + (i < 9 ? '0' : '') + (i + 1) + ' ' + voiceName(i) + '</b><span class="pa" data-v="' + (i + 1) + '" data-f="amt"><i style="width:' + Math.round(a * 100) + '%"></i></span><em>' + Math.round(a * 100) + '</em></div>'; }
  $('twvbx').innerHTML = h + '</div>';
}
function twvInit() {
  var bx = $('twvbx');
  bx.onpointerdown = function (ev) { var e = ev.target; if (!e.dataset || !e.dataset.f) e = e.parentNode; if (!e || !e.dataset || !e.dataset.f) return; ev.preventDefault(); var id = 'tw_v' + e.dataset.v + '_' + e.dataset.f; if (e.dataset.f === 'amt') grab(ev, id, 120); else setVal(id, val(id) > 0.5 ? 0 : 1, true); };
  bx.dataset.tip = 'TWIST PER VOICE: ON/OFF switches TWIST for this voice, the bar is the strength.';
}
function modOverlay() { var d = CV.modc; if (!d) return; var g = modGeom(d.w, d.h), info = mInfo(sel), html = ''; for (var r = 0; r < 9; r++) html += '<span class="modl" style="top:' + ((g.top + r * g.rh + g.rh / 2) * 2 - 8) + 'px">' + (r < 8 ? (info.params[r] || '') : 'RATCH') + '</span>'; html += '<span class="modl" style="top:1px;left:' + (g.lx * 2) + 'px;font-size:12px">RND</span>'; $('modov').innerHTML = html; }
function modPointer(ev, first) {
  var d = CV.modc, r = $('modc').getBoundingClientRect(), x = (ev.clientX - r.left) / scale / 2, y = (ev.clientY - r.top) / scale / 2, g = modGeom(d.w, d.h);
  var row = Math.floor((y - g.top) / g.rh); if (row < 0 || row > 8) return; var mo = mods[sel]; modDirty[sel] = true;
  if (x >= g.lx && x < g.rx - 1 && row < 8) { mo.rnd[row] = cl((x - g.lx) / 16); return; }
  var s = Math.floor((x - g.rx) / g.cw); if (s < 0 || s > 15) return;
  if (row === 8) { if (first) mo.rat[s] = mo.rat[s] % 4 + 1; return; }
  var cy = g.top + row * g.rh + g.rh / 2, v = Math.max(-1, Math.min(1, (cy - y) / (g.rh / 2 - 2))); mo.steps[row][s] = Math.abs(v) < 0.15 ? 0 : Math.round(v * 4) / 4;
}

// ---- views ---------------------------------------------------------------------------------------------
function masterView(p, w, h) { var mode = Math.round(val('master_mode')), drive = norm('master_drive'), pol = norm('master_polish'), x, prev = null;
  for (x = 0; x < w; x++) { var s = Math.sin(x * 0.4 - t * 12) * (0.25 + outLvl * 0.75), raw = s * (1 + drive * 3), out = mode === 3 ? Math.round(Math.tanh(raw) * 4) / 4 : mode === 5 ? Math.max(-0.9, Math.min(0.9, raw * 1.5)) : Math.tanh(raw * (1 + pol)) * (0.8 + pol * 0.2), y = h / 2 - out * (h / 2 - 1); if (prev !== null) p.line(x - 1, prev, x, y, Math.abs(out) > 0.85 ? C.acc : C.ink); prev = y; } }
function drawJoy(p, w, h) {
  var x, y, wt = [(1 - jx) * (1 - jy), jx * (1 - jy), (1 - jx) * jy, jx * jy];
  for (y = 3; y < h; y += 5) for (x = 3; x < w; x += 5) p.set(x, y, Math.hypot((x - jx * w) / w, (y - jy * h) / h) < 0.14 ? C.ink : C.lg);
  if (rec.data.length) rec.data.forEach(function (d) { p.set(d[1] * (w - 1), d[2] * (h - 1), rec.playing ? C.acc : C.dim); });
  [[0, 0], [w - 12, 0], [0, h - 9], [w - 12, h - 9]].forEach(function (c, k) { for (y = 0; y < 9; y++) for (x = 0; x < 12; x++) if (wt[k] > 0.4 || x === 0 || y === 0 || x === 11 || y === 8) p.set(c[0] + x, c[1] + y, wt[k] > 0.4 && morphMode === 'play' ? C.acc : C.ink);
    if (morphMode === 'play') glyph(p, ['FILL', 'SHATTER', 'RATCHET', 'MADNESS'][k], c[0] + 3, c[1] + 2, 0.5 > 1 ? 1 : 1, wt[k] > 0.4 ? C.bg : C.ink); });
  var px = jx * (w - 1), py = jy * (h - 1); p.line(px, 0, px, h - 1, C.ink, 2); p.line(0, py, w - 1, py, C.ink, 2); for (y = -2; y <= 2; y++) for (x = -2; x <= 2; x++) p.set(px + x, py + y, C.ink);
}
function drawPlay(p, w, h) {
  var x, y;
  if (playMode === 0) {
    for (y = 4; y < h; y += 6) for (x = 4; x < w; x += 6) p.set(x, y, C.lg);
    hitMarks = hitMarks.filter(function (m) { return t - m.t < 0.6; });
    hitMarks.forEach(function (m) { var a = t - m.t, r = 2 + a * 40; ell(p, m.x * w, m.y * h, r, r * 0.62, a < 0.08 ? C.acc : C.ink, a > 0.2 ? 3 : 0); });
    if (roll) { p.line(roll.x * w, 0, roll.x * w, h - 1, C.ink, 2); for (var k = 0; k < Math.round(roll.rate * 8); k++) p.set(roll.x * w + 3 + k * 2, roll.y * h, C.acc); }
  } else if (playMode === 1) {
    for (y = 3; y < h; y += 5) for (x = 3; x < w; x += 5) p.set(x, y, C.lg);
    ['A', 'B', 'C', 'D'].forEach(function (n, k) { var cx = k % 2 ? w - 9 : 1, cy = k > 1 ? h - 8 : 1; p.frame(cx, cy, 8, 7, C.ink); });
    if (lastPt) { var px = lastPt.x * (w - 1), py = lastPt.y * (h - 1); p.line(px, 0, px, h - 1, C.ink, 2); p.line(0, py, w - 1, py, C.ink, 2); for (y = -2; y <= 2; y++) for (x = -2; x <= 2; x++) p.set(px + x, py + y, C.acc); }
  } else { for (y = 0; y < h; y++) for (x = 0; x < w; x++) if ((x - y) % (grabbing ? 3 : 8) === 0) p.set(x, y, C.ink); }
}

// ---- refresh + frame -----------------------------------------------------------------------------------
function refresh() {
  pullTw();
  var info = mInfo(sel), name = voiceName(sel);
  for (var i = 0; i < NV; i++) { $('v' + i).classList.toggle('sel', i === sel); var nm = voiceName(i); if ($('nm' + i).textContent !== nm) $('nm' + i).textContent = nm; var mi = mInfo(i), vn = variantOf(i), mt = mi.name + (mi.variants.length > 1 && mi.name.indexOf(vn) < 0 ? ' ' + vn : ''); if ($('mach' + i).textContent !== mt) $('mach' + i).textContent = mt; }
  VALS.forEach(drawVal);
  CRS.forEach(function (o) { var id = o.idFn(); o.el.classList.toggle('dis', !id); o.bar.style.width = (id ? norm(id) * 100 : 0) + '%'; });
  var mm = Math.round(val('master_mode')); Array.prototype.forEach.call(UI.mtabs, function (s, k) { s.classList.toggle('on', k === mm); }); $('mmode').textContent = D.masterModes[mm]; { var sq = seqData(), sn = ('0' + (sq.style + 1)).slice(-2) + ' ' + sq.styles[sq.style]; if ($('styName').textContent !== sn) $('styName').textContent = sn; $('seqOn').classList.toggle('on', seqOn()); } $('polV').textContent = Math.round(norm('master_polish') * 100);
  $('editTitle').textContent = (sel < 9 ? '0' : '') + (sel + 1) + ' ' + name; $('editDot').style.background = BANKCOL[bankOf(sel)]; $('edit').style.setProperty('--acc', BANKCOL[bankOf(sel)]); $('editMach').textContent = info.name + (info.variants.length > 1 ? ' · ' + variantOf(sel) : '') + ' · ' + PAGES5[page];
  Array.prototype.forEach.call($('pages').children, function (s, k) { s.classList.toggle('on', k === page); });
  Array.prototype.forEach.call($('playtabs').children, function (s, k) { s.classList.toggle('on', k === playMode); });
  $('mName').textContent = info.name;
  var sl = slots2(), hot = page === 0 ? info.modify : -1, fs = sl[focus] || sl[0];
  UI.tiles.forEach(function (tl, k) { var s = sl[k]; tl.classList.toggle('dis', !!s.dis); tl.classList.toggle('on', k === focus && !s.dis); tl.classList.toggle('hot', k === hot); tl.children[0].children[0].textContent = 'ABCDEFGH'[k] + ' ' + s.label; tl.children[0].children[1].textContent = s.id && !s.dis ? slotText(s) : '--'; tl.children[2].firstChild.style.width = (s.id && !s.dis ? norm(s.id) * 100 : 0) + '%'; });
  $('bigv').textContent = fs.id && !fs.dis ? String(slotText(fs)) : '--'; $('bigl').textContent = fs.label;
  $('playov').textContent = [roll && roll.idx >= 0 ? 'ROLL ' + DIVN[roll.idx] : '', '', ''][playMode];
  $('mSound').classList.toggle('on', morphMode === 'sound'); $('mPlay').classList.toggle('on', morphMode === 'play');
  Array.prototype.forEach.call($('scenes').children, function (s, k) { s.textContent = morphMode === 'sound' ? 'ABCD'[k] : ['FIL', 'SHA', 'RAT', 'MAD'][k]; });
  $('rec').classList.toggle('on', rec.on); $('recLen').textContent = rec.len + (rec.len === 1 ? ' BAR' : ' BARS');
  $('joybx').dataset.tip = morphMode === 'sound' ? 'MORPH SOUND: centre = current sound, corners = four kit scenes. Double-click = back to the centre.' : 'MORPH PLAY: centre = normal, corners = FILL, SHATTER, RATCHET, MADNESS.';
  TW.forEach(function (n, k) { var m = tw[k], e = m.el; e.classList.toggle('on', m.on); e.classList.toggle('sel', k === twSel); e.classList.toggle('held', m.held); e.classList.toggle('fire', t - (m.fire || -9) < 0.18); e.querySelector('.dn').textContent = m.d; e.querySelector('.b').firstChild.style.width = (eff(k) * 10) + '%'; var gv = RG['tw_g' + (k + 1)] ? Math.round(val('tw_g' + (k + 1))) : 15; Array.prototype.forEach.call(e.querySelector('.gd').children, function (dot, b) { dot.classList.toggle('on', ((gv >> b) & 1) === 1); }); });
  $('alle').style.setProperty('--r', (alle / 2 * 270 - 135) + 'deg'); $('alleV').textContent = Math.round(alle * 100) + '%';
  $('twV').textContent = tw[twSel].d; $('twN').textContent = TW[twSel];
  if (page === 1) { var v = vobj(sel), f1 = D.fxTypes[pick(D.fxTypes, v.fx[0])], f2 = D.fxTypes[pick(D.fxTypes, v.fx[4])], bk = function (n, on) { return '<span class="bk' + (on ? ' on' : ' off') + '">' + n + '</span>'; };
    $('artov').innerHTML = '<div class="chain"><div class="r">' + bk('FX1 ' + f1, f1 !== 'OFF') + '&#8250;' + bk('AMD', val(vid(sel, 'amd')) > 0) + '&#8250;' + bk('EQ', Math.abs(val(vid(sel, 'eqg')) - 64) > 0.5) + '&#8250;' + bk('FILT', val(vid(sel, 'fltf')) > 0 || val(vid(sel, 'fltw')) < 127) + '</div><div class="r">&#8250;' + bk('FX2 ' + f2, f2 !== 'OFF') + '&#8250;' + bk('SRR', val(vid(sel, 'srr')) > 0) + '&#8250;' + bk('DIST', val(vid(sel, 'dist')) > 0) + '&#8250;' + bk('OUT', true) + '</div></div>'; }
  else if (page === 4) $('artov').innerHTML = '<div class="chain"><div>ANALOG PATH</div><div style="font-size:15px">source + noise colour &#8250; filter &#8250; VCA. Coming later.</div></div>';
  else $('artov').innerHTML = '';
  if (page === 3) modOverlay();
  if (page === 5) patchRows();
  drawCables();
  if (page === 6) twvRows();
}
function frame(ts) {
  var now = ts / 1000, dt = last ? Math.max(0, Math.min(0.05, now - last)) : 0.016; last = now; t += dt;
  if (demoOn && !JB) demoTick(dt);
  if (drag && drag.kind === 'tw' && !drag.moved && t - drag.t0 > 0.3 && !tw[drag.k].held) { tw[drag.k].held = true; pushTw(drag.k); dirty = true; }
  if (!ribbonHeld && ribbon > 0) ribbon = Math.max(0, ribbon - dt * 3);
  if (!JB && roll && roll.div > 0 && t >= roll.next) { trig2(sel, 0.6); roll.next = t + 60 / 122 / 4 * roll.div; }
  if (JB) { pushExtras(); sendMods(); }
  if (cableFire.length) cableDots();
  if (rec.on && drag && drag.kind === 'joy') rec.data.push([(t - rec.t0) % (rec.len * 4 * 60 / 122), jx, jy]);
  // SEQUENCER: the style's 4-bar MORPH moves drive the joystick; still bars park it in the centre (= the current sound)
  if (SEQ && SEQ.morph && seqPos >= 0 && seqOn() && !(drag && drag.kind === 'joy')) { var mb = SEQ.morph[seqPos >> 4]; if (mb) { jx = 0.5 + 0.5 * mb[seqPos & 15][0]; jy = 0.5 + 0.5 * mb[seqPos & 15][1]; applyMorph(); } else if (seqMorphWas) { jx = 0.5; jy = 0.5; applyMorph(); } seqMorphWas = !!mb; }
  if (rec.playing && rec.data.length && !(drag && drag.kind === 'joy')) { var L = rec.len * 4 * 60 / 122, ph = (t - rec.t0) % L, best = rec.data[0]; rec.data.forEach(function (d) { if (Math.abs(d[0] - ph) < Math.abs(best[0] - ph)) best = d; }); jx = best[1]; jy = best[2]; applyMorph(); }
  outLvl = Math.max(0, outLvl - dt * 2.5);
  for (var i = 0; i < NV; i++) { ages[i] += dt; if (ledT[i] > 0) ledT[i] -= dt; if (grabbing && i === sel) ages[i] = 99; }
  if (dirty) { dirty = false; refresh(); }
  Array.prototype.forEach.call($('pads').children, function (pd, k) { pd.firstChild.classList.toggle('on', ledT[k] > 0); pd.classList.toggle('hit', ledT[k] > 0); pd.classList.toggle('cur', k === sel); });
  // voice pictures: 1-bit with the bank colour as the accent, inverted for the selected voice
  // voice icons: bank colour as background, figure mostly white, details dark; the hit accent is red where it
  // reads (cyan, green) and yellow on brown and magenta, where red would drown
  for (i = 0; i < NV; i++) (function (i) { var v = vobj2(i), save = IDCOL[v.m], b = bankOf(i); LOOKS['bk' + b] = [BANKCOL[b], '#ffffff', '#e4e4e0', '#ffffff', b < 2 ? '#ffe600' : '#e62b25']; IDCOL[v.m] = '#141414'; flat('pic' + i, 'bk' + b, function (p, w, h) { if (v.m === 'OFF') ell(p, w / 2, h / 2, w * 0.3, h * 0.2, C.dim, 3); else artFor(p, v, ages[i], 0, 0, w, h, t, false); }); IDCOL[v.m] = save; })(i);
  var v0 = vobj2(sel), e = Math.exp(-ages[sel] / decayT(v0)), save0 = IDCOL[v0.m]; IDCOL[v0.m] = BANKCOL[bankOf(sel)];
  flat('art', 'mono', function (p, w, h) { if (page === 0 || page === 3 || page === 7) { if (v0.m !== 'OFF') artFor(p, v0, ages[sel], 0, 0, w, h, t, true); } else if (page === 2) drawChainBig(p, sel); });
  IDCOL[v0.m] = save0;
  flat('play', 'mono', drawPlay);
  var bc = BANKCOL[bankOf(sel)]; LOOKS.monoA = LOOKS.mono.slice(0, 4).concat([bc]); LOOKS.invA = LOOKS.inv.slice(0, 4).concat([bc]);
  if (page !== 3) { var sl = slots2(); for (var k = 0; k < 8; k++) (function (k) { var s = sl[k]; flat('tile' + k, k === focus && !s.dis ? 'invA' : 'monoA', function (p) { if (!s.dis && s.id) drawSlotBare(p, s, norm(s.id), v0, e); }); })(k); }
  else if (CV.modc) flat('modc', 'mono', drawMod);
  if (page === 7 && CV.seqc) { flat('seqc', 'mono', drawSeq); seqOverlayUpdate(); }
  flat('fw', 'mono', drawFW);
  flat('mview', 'mono', masterView);
  flat('joy', 'mono', drawJoy);
  flat('rib', 'mono', function (p, w, h) { var lv = Math.round(Math.min(1, chaos() / 2.4 + ribbon * 0.5) * h); for (var y = 0; y < h; y += 2) for (var x = 1; x < w - 1; x++) if (h - y <= lv) p.set(x, y, h - y > h * 0.8 ? C.acc : C.ink); else if (y % 8 === 0) p.set(x, y, C.lg); });
  TW.forEach(function (n, k) { flat('twg' + k, tw[k].on ? 'inv' : 'mono', function (p, w, h) { glyph(p, n, Math.round(w / 2 - 6), Math.round(h / 2 - 6), 1, C.ink); }); });
  flat('outc', 'mono', function (p, w, h) { for (var x = 1; x < w - 1; x += 2) if (x < outLvl * w) for (var y = 2; y < h - 2; y++) p.set(x, y, x > w * 0.8 ? C.acc : C.ink); });
  requestAnimationFrame(frame);
}
// tile drawings without their own frame (the tile already has one)
function drawSlotBare(p, s, n, v, e) { drawSlot(p, s, n, v, e); var W = p.w, H = p.h; for (var x = 0; x < W; x++) { p.set(x, 0, C.bg); p.set(x, H - 1, C.bg); } for (var y = 0; y < H; y++) { p.set(0, y, C.bg); p.set(W - 1, y, C.bg); } }
function applyFull(full) { if (full && full.seq) SEQ = full.seq; if (full && full.mods) full.mods.forEach(function (m, i) { if (mods[i]) { mods[i].steps = m.steps; mods[i].rnd = m.rnd; mods[i].rat = m.rat; } }); D = full; PV = {}; RG = {}; full.params.forEach(function (e) { PV[e.id] = e.v; RG[e.id] = { min: e.min, max: e.max, def: e.def }; }); dirty = true; }

function applyTick(tk) {
  if (tk.p) { for (var id in tk.p) if (!drag || drag.id !== id) PV[id] = tk.p[id]; dirty = true; }
  if (tk.hits) tk.hits.forEach(function (n, i) { if (n > 0) shown(i, 0.85); });
  if (tk.tw) tk.tw.forEach(function (n, k) { if (n > 0) tw[k].fire = t; });
  if (tk.st !== undefined) { seqPos = tk.st; if (seqFollow && seqPos >= 0) seqPage = seqPos >> 4; }
  if (tk.lv) outLvl = Math.max(outLvl, Math.min(1, Math.max.apply(null, tk.lv) * 1.5));
}
// ---- tooltip bar: every element with data-tip explains itself at the bottom ---------------------------
var TIPS = [
  ['#kitPrev', 'KIT: load the previous kit (voices, PATCH cables and TWIST).'], ['#kitNext', 'KIT: load the next kit (voices, PATCH cables and TWIST).'],
  ['#mPrev', 'MACHINE: previous machine for the selected voice (loads its defaults).'], ['#mNext', 'MACHINE: next machine for the selected voice.'],
  ['#bType', 'TYPE: next variant of the machine, e.g. SKIN: TOM, SNARE, CONGA, SYNTH.'], ['#bInit', 'INIT: load the machine defaults.'], ['#bDice', 'DICE: random values for the voice.'], ['#bLoad', 'LOAD: pick an audio file for this voice (it becomes a SAMPLE voice). Or drop a file onto a voice.'],
  ['#ribbx', 'RIBBON: pushes the active TWIST modes up while you hold it; with none active, all of them.'], ['#twbar', 'TWIST: click opens the per-voice settings in EDIT.'], ['#alle', 'ALL: overall strength of the active TWIST modes (0-200 %).'],
  ['#joybx', 'MORPH: drag = four states around the centre. Double-click = back to the centre (current sound).'], ['#mSound', 'SOUND: the corners are four sound scenes of the kit.'], ['#mPlay', 'PLAY: the corners turn up FILL, SHATTER, RATCHET and MADNESS.'],
  ['#rec', 'REC: record the joystick movement and play it as a loop.'], ['#recLen', 'Length of the recording in bars.'],
  ['#seqbx', 'SEQ: click a step = on / off, shift-click = ghost. Drag paints. P1-P4: the four pages of 64 steps.'], ['#seqOn', 'SEQ: the built-in sequencer plays with the host transport.'], ['#styPrev', 'STYLE: previous pattern style (only the pattern changes, the sound stays).'], ['#styNext', 'STYLE: next pattern style (only the pattern changes, the sound stays).'], ['#styDice', 'DICE: a new variation of the style: other ghost notes and other bars that move.'], ['#styName', 'STYLE: open the SEQ page.'],
  ['#patbx', 'PATCH: drag pad onto pad = cable. Click a field: next, right-click: back, drag the bar: amount.'],
  ['#fw', 'FIREWORKS: every voice draws into its field below; only loud hits break out (inverted). Under MASTER everything mixes.'], ['#outc', 'OUT: Ausgangspegel.']
];
var TIPLIST = [
  ['#pages', ['VOICE: the eight sound parameters of the machine.', 'FX: two effect slots per voice.', 'CHAIN: the channel chain (AM, EQ, filter, SRR, drive, volume, pan).', 'MOD: every parameter varies per step (sixteenth); left: random per parameter, bottom: ratchet per step.', 'ANALOG', 'PATCH: wire voices together (TRIG, CHOKE, DUCK, LFO, XMOD, FM, SYNC, STEAL).', 'TWIST: on/off and strength per voice.']],
  ['#playtabs', ['HIT: tap plays the voice, height = velocity, sideways = the machine\'s main move. Hold and drag = tempo-synced roll, drag further = faster (1/4 to 1/32T).', 'MORPH: centre = current sound, corners = four variants. Double-click = back to the centre.', 'GRAB: hold to choke the voice.']],
  ['#twtiles', ['FILL: extra hits towards the end of the bar, getting louder.', 'SHATTER: a hit breaks into faster, falling repeats.', 'RATCHET: hits repeat inside a sixteenth.', 'GHOST: quiet in-between hits on skins and hats.', 'DROP: takes banks away, bank A stays.', 'MADNESS: hits jump to other voices of the bank.']],
  ['#scenes', ['Ecke A', 'Ecke B', 'Ecke C', 'Ecke D']]
];
// ---- SAMPLE: drop an audio file onto a voice cell or pad ---------------------------------------------------
function sendSampleFile(i, file) {
  if (!file) return;
  if (!JB) { $('tip').textContent = 'SAMPLE: drop works inside the plugin.'; return; }
  if (file.size > 48 * 1024 * 1024) { $('tip').textContent = 'SAMPLE: file too big (max 48 MB).'; return; }
  var r = new FileReader();
  // in pieces: big messages can get lost on the way to the plugin
  r.onload = function () { var b64 = String(r.result).split(',')[1] || '', n = 256 * 1024;
    send({ op: 'sampleBegin', voice: i, name: file.name });
    for (var k = 0; k < b64.length; k += n) send({ op: 'sampleChunk', voice: i, data: b64.slice(k, k + n) });
    send({ op: 'sampleEnd', voice: i }); $('tip').textContent = 'SAMPLE: loading ' + file.name + ' ...'; };
  r.onerror = function () { $('tip').textContent = 'SAMPLE: could not read ' + file.name; };
  r.readAsDataURL(file);
}
function dropTarget(el, i) {
  el.addEventListener('dragenter', function (ev) { ev.preventDefault(); el.classList.add('drop'); });
  el.addEventListener('dragover', function (ev) { ev.preventDefault(); if (ev.dataTransfer) ev.dataTransfer.dropEffect = 'copy'; el.classList.add('drop'); });
  el.addEventListener('dragleave', function () { el.classList.remove('drop'); });
  el.addEventListener('drop', function (ev) { ev.preventDefault(); ev.stopPropagation(); el.classList.remove('drop'); var f = ev.dataTransfer && ev.dataTransfer.files; if (f && f.length) { sel = i; sendSampleFile(i, f[0]); dirty = true; } else $('tip').textContent = 'SAMPLE: the drop carried no file (try LOAD).'; });
}
function initTips() {
  TIPS.forEach(function (t) { var e = document.querySelector(t[0]); if (e) e.dataset.tip = t[1]; });
  TIPLIST.forEach(function (t) { var e = document.querySelector(t[0]); if (e) Array.prototype.forEach.call(e.children, function (c, k) { if (t[1][k]) c.dataset.tip = t[1][k]; }); });
  for (var i = 0; i < NV; i++) { var v = $('v' + i); if (v) v.dataset.tip = 'VOICE ' + (i + 1) + ': click selects and plays. Drag the bars: pitch, decay, volume. Drop an audio file here = SAMPLE.'; }
  Array.prototype.forEach.call($('pads').children, function (p, k) { p.dataset.tip = 'PAD ' + (k + 1) + ': plays the voice, height = velocity. On the PATCH page: drag onto another pad = cable.'; });
  var def = 'Hover over anything to see what it does.';
  $('tip').textContent = def;
  document.addEventListener('pointerover', function (ev) { var e = ev.target.closest ? ev.target.closest('[data-tip]') : null; var t = e ? e.dataset.tip : def, i = t.indexOf(':'); $('tip').innerHTML = i > 0 && i < 14 ? '<b>' + t.slice(0, i) + '</b>' + t.slice(i + 1) : t; });
}
function setup() {
  if (JB) {
    // inside the plugin: no demo, the host plays; pages without engine support yet are hidden (MOD, ANALOG)
    $('demoBox').style.display = 'none';
    JB.addEventListener('full', function (f) { var first = !D; applyFull(f); if (first) start(); });
    JB.addEventListener('tick', applyTick);
    JB.addEventListener('status', function (m) { $('tip').textContent = String(m && m.text !== undefined ? m.text : m); });
    send({ op: 'ready' });
  } else { applyFull(window.__DVD_PREVIEW__); start(); }
}
function start() {
  build();
  initTips();
  for (var di = 0; di < NV; di++) { dropTarget($('v' + di), di); dropTarget($('pads').children[di], di); }
  document.addEventListener('dragover', function (ev) { ev.preventDefault(); }); document.addEventListener('drop', function (ev) { ev.preventDefault(); });
  if (JB) [4].forEach(function (k) { $('pages').children[k].style.display = 'none'; });
  requestAnimationFrame(function () {
    var te = UI.tiles[4].getBoundingClientRect(), pc = $('playcol').getBoundingClientRect();
    // TWIST: the ALLE row starts exactly where the second tile row starts (section border 2 + bar 20 + padding 8)
    $('playcol').style.gridTemplateRows = ((te.top - pc.top) / scale - 10 - 30) + 'px 1fr';
    requestAnimationFrame(function () {
      for (var i = 0; i < NV; i++) cvs('pic' + i);
      ['art', 'play', 'fw', 'mview', 'joy', 'rib', 'outc'].forEach(cvs);
      for (var k = 0; k < 8; k++) cvs('tile' + k);
      TW.forEach(function (n, k) { var c = $('twg' + k); c.parentElement.style.minHeight = '28px'; CV['twg' + k] = { c: c, B: mkbuf(16, 14), w: 16, h: 14 }; c.width = 32; c.height = 28; c.style.width = '32px'; c.style.height = '28px'; });
      dirty = true; requestAnimationFrame(frame);
    });
  });
}
if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', setup); else setup();

// ---- SEQUENCER page -----------------------------------------------------------------------------------
var demoSeqOn = false;
function seqOn() { return RG.seq_on ? val('seq_on') > 0.5 : demoSeqOn; }
function seqStyle() { return SEQ ? SEQ.style : 0; }
function seqData() {
  if (SEQ) return SEQ;
  // browser preview: the demo pattern, repeated over 64 steps
  SEQ = { steps: DEMO.map(function (d) { var a = []; for (var s = 0; s < 64; s++) a.push(d[s % 16] === 'x' ? 100 : 0); return a; }), len: DEMO.map(function () { return 16; }), swing: 0, style: 0,
    styles: ['FOUR FLOOR', 'BROKEN 2STEP', 'ELECTRO', 'JUNGLE', 'HALFTIME', 'DUB SPACE', 'POLY 3:4:5', 'TOM MACHINE', 'TRAP ROLLS', 'BOOM BAP', 'AFRO 6', 'DEMBOW', 'BREAKBEAT', 'INDUSTRIAL', 'GLITCH', 'MINIMAL'], morph: [null, null, null, null] };
  return SEQ;
}
function styleLoad(k, variation) { var q = seqData(), n = q.styles.length; k = (k % n + n) % n; if (JB) send({ op: 'style', k: k, var: variation }); else { q.style = k; demoSeqOn = true; } dirty = true; }
function seqGeom(w, h) { var lx = 18, top = 7, rw = 37, rh = Math.floor((h - top - 2) / NV), cw = (w - lx - rw - 2) / 16; return { lx: lx, top: top, rh: rh, cw: cw, gw: w - lx - rw - 2 }; }
function drawSeq(p, w, h) {
  var q = seqData(), g = seqGeom(w, h), r, s, x, y, yy, base = seqPage * 16, playing = seqPos >= 0 && (seqPos >> 4) === seqPage;
  for (s = 0; s <= 16; s++) { x = Math.round(g.lx + s * g.cw); if (s % 4 === 0) for (y = 1; y < g.top + NV * g.rh; y += 2) p.set(x, y, C.lg); }
  if (playing) { x = Math.round(g.lx + (seqPos & 15) * g.cw); for (var xx = x + 1; xx < x + g.cw - 1; xx++) { p.set(xx, 1, C.acc); p.set(xx, 2, C.acc); } }
  for (r = 0; r < NV; r++) {
    y = g.top + r * g.rh; var L = q.len[r];
    if (r === sel) for (x = 1; x < g.lx - 2; x++) for (yy = y + 1; yy < y + g.rh - 1; yy++) p.set(x, yy, C.ink);
    for (s = 0; s < 16; s++) {
      // a voice shorter than the page loops: its steps repeat there, drawn lighter
      var st = base + s, rep = st >= L, x1 = Math.round(g.lx + s * g.cw + 1), x2 = Math.round(g.lx + (s + 1) * g.cw - 1), v = q.steps[r][st % L], hot = playing && s === (seqPos & 15);
      if (rep && v > 0) { for (x = x1; x < x2; x++) for (yy = y + g.rh - 4; yy < y + g.rh - 2; yy++) p.set(x, yy, C.lg); continue; }
      if (rep) continue;
      if (v > 0) { var hh = Math.max(2, Math.round((g.rh - 3) * (v >= 120 ? 1 : v >= 80 ? 0.75 : 0.4))); for (x = x1; x < x2; x++) for (yy = y + g.rh - 2 - hh; yy < y + g.rh - 2; yy++) p.set(x, yy, hot ? C.acc : C.ink); }
      else { for (x = x1; x < x2; x++) p.set(x, y + g.rh - 2, hot ? C.acc : C.lg); }
    }
  }
}
function seqOverlay() {
  var d = CV.seqc; if (!d) return; var g = seqGeom(d.w, d.h), html = '';
  for (var r = 0; r < NV; r++) html += '<span class="modl sqn" data-v="' + r + '" style="top:' + ((g.top + r * g.rh + g.rh / 2) * 2 - 8) + 'px;pointer-events:auto;cursor:pointer">' + voiceName(r).slice(0, 5) + '</span>';
  html += '<div class="sqside"><div class="sqrow"><span data-pg="0">P1</span><span data-pg="1">P2</span></div><div class="sqrow"><span data-pg="2">P3</span><span data-pg="3">P4</span></div>' +
    '<span id="sqFollow">FOLLOW</span><span class="v" id="sqLenV">LEN 16</span><div class="sqrow"><span id="sqLenM">-</span><span id="sqLenP">+</span></div>' +
    '<span class="v" id="sqSwV">SWING 0</span><div class="sqrow"><span id="sqSwM">-</span><span id="sqSwP">+</span></div><span id="sqClr">CLEAR</span></div>';
  $('seqov').innerHTML = html;
  Array.prototype.forEach.call($('seqov').querySelectorAll('.sqn'), function (e) { e.onpointerdown = function (ev) { ev.stopPropagation(); sel = +e.dataset.v; dirty = true; }; });
  Array.prototype.forEach.call($('seqov').querySelectorAll('[data-pg]'), function (e) { e.onclick = function () { var k = +e.dataset.pg; seqFollow = seqPage === k && !seqFollow ? true : false; seqPage = k; dirty = true; }; });
  $('sqFollow').onclick = function () { seqFollow = !seqFollow; dirty = true; };
  var setLen = function (d) { var q = seqData(), n = Math.max(1, Math.min(64, q.len[sel] + d)); q.len[sel] = n; send({ op: 'seqlen', voice: sel, len: n }); dirty = true; };
  $('sqLenM').onclick = function (ev) { setLen(ev.shiftKey ? -16 : -1); }; $('sqLenP').onclick = function (ev) { setLen(ev.shiftKey ? 16 : 1); };
  var setSw = function (d) { var q = seqData(); q.swing = Math.max(0, Math.min(1, Math.round((q.swing + d) * 20) / 20)); send({ op: 'seqswing', swing: q.swing }); dirty = true; };
  $('sqSwM').onclick = function () { setSw(-0.05); }; $('sqSwP').onclick = function () { setSw(0.05); };
  $('sqClr').onclick = function () { var q = seqData(); q.steps.forEach(function (row) { for (var s = 0; s < row.length; s++) row[s] = 0; }); send({ op: 'seqclear' }); dirty = true; };
}
function seqOverlayUpdate() {
  var q = seqData(); if (!$('sqLenV')) return;
  Array.prototype.forEach.call($('seqov').querySelectorAll('[data-pg]'), function (e) { var k = +e.dataset.pg; e.classList.toggle('on', k === seqPage); e.textContent = 'P' + (k + 1) + (seqPos >= 0 && (seqPos >> 4) === k ? ' •' : ''); });
  $('sqFollow').classList.toggle('on', seqFollow);
  $('sqLenV').textContent = 'LEN ' + q.len[sel]; $('sqSwV').textContent = 'SWING ' + Math.round(q.swing * 100);
  Array.prototype.forEach.call($('seqov').querySelectorAll('.sqn'), function (e) { e.style.color = +e.dataset.v === sel ? '#fff' : ''; e.style.fontWeight = +e.dataset.v === sel ? '700' : ''; });
}
function seqPointer(ev) {
  var d = CV.seqc; if (!d) return; var r = $('seqc').getBoundingClientRect(), x = (ev.clientX - r.left) / scale / 2, y = (ev.clientY - r.top) / scale / 2, g = seqGeom(d.w, d.h);
  var row = Math.floor((y - g.top) / g.rh), s = Math.floor((x - g.lx) / g.cw); if (row < 0 || row >= NV || s < 0 || s > 15) return;
  var q = seqData(), st = (seqPage * 16 + s) % q.len[row];
  if (seqPaint < 0) seqPaint = q.steps[row][st] > 0 ? 0 : (ev.shiftKey ? 48 : 100);
  if (q.steps[row][st] !== seqPaint) { q.steps[row][st] = seqPaint; send({ op: 'seqstep', voice: row, step: st, vel: seqPaint }); }
  sel = row; dirty = true;
}
