// Parameter model shared by the front panel: bridge to the plugin, voice/machine helpers, parameter slots,
// tile drawings. The layout and behaviour live in app.js; functions defined there replace any older ones here.
// ---------------------------------------------------------------------------------------------
// dvd.drum front panel: state, bridge to the plugin, layout, drawing loop.
// Everything below talks to real plugin parameters; the drawing functions above come from the mockup.
// ---------------------------------------------------------------------------------------------
var P_ = P; // the pixel painter from the drawing library
var JB = (window.__JUCE__ && window.__JUCE__.backend && window.__JUCE__.backend.emitEvent) ? window.__JUCE__.backend : null;
function send(o) { if (JB) JB.emitEvent('dvd', o); }

// plugin machine index -> drawing family (the GND machines share the drop)
var MKEY = ['OFF', 'PING', 'PING', 'PING', 'PULSE', 'DEEP', 'METAL', 'SKIN', 'BOOM', 'SIX', 'CYM', 'CLAP', 'CHIP', 'CIRC', 'SIX', 'SMPL'];
IDCOL.OFF = '#555555';
// what each synth parameter does, per machine: decides how its tile is drawn
var KINDS = [
  [], ['pitch', 'decay', 'sweep', 'time'], ['tone', 'decay'], ['time'],
  ['pitch', 'decay', 'sweep', 'time', 'click', 'noise', 'drive', 'drive'],
  ['pitch', 'decay', 'sweep', 'time', 'hold', 'drive', 'click', 'tone'],
  ['pitch', 'decay', 'ratio', 'index', 'time', 'noise', 'spread', 'sweep'],
  ['pitch', 'decay', 'tone', 'pos', 'bend', 'damp', 'ratio', 'noise'],
  ['pitch', 'decay', 'sweep', 'click', 'tone', 'hold', 'drive', 'click'],
  ['ratio', 'decay', 'tone', 'tone', 'spread', 'index', 'time', 'drive'],
  ['pitch', 'decay', 'index', 'spread', 'shimmer', 'tone', 'time', 'drive'],
  ['tone', 'decay', 'gap', 'count', 'spread', 'decay', 'noise', 'drive'],
  ['pitch', 'decay', 'width', 'width', 'arp', 'time', 'ratio', 'tone'],
  ['pitch', 'decay', 'index', 'sweep', 'time', 'noise', 'drive', 'tone'],
  ['pitch', 'decay', 'tone', 'tone', 'none', 'index', 'time', 'drive'],
  ['pitch', 'decay', 'time', 'time', 'tone', 'index', 'none', 'drive']];
var HINT = { SMPL: 'SAMPLE: drop an audio file (WAV, AIFF, FLAC) onto a voice. The waveform is the sample.', OFF: 'OFF: empty. ◂ ▸ picks a machine.', DEEP: 'DEEP: analog kick. Pressure waves, red = start of the sweep.', PULSE: 'PULSE: hard kick. One sharp wave.', BOOM: 'BOOM: sub. A disc that slowly breathes out.', SKIN: 'SKIN: membrane. Every type rings differently, red = strike point.', CLAP: 'CLAP: hits as plates, then dust.', SIX: 'SIX: six squares, the shimmer is the metal.', CYM: 'CYM: cymbals. Ride with bell, crash sprays, china jags.', METAL: 'METAL: FM metal. Rings within rings.', CHIP: 'CHIP: block plates, the arpeggio runs through.', PING: 'PING: one click into the filter.', CIRCUIT: 'CIRCUIT: the filter itself sounds. One push, the ladder rings out.' };
// machine order for ◂ ▸
var CYCLE = [5, 13, 4, 8, 7, 11, 9, 14, 10, 6, 12, 15, 3, 1, 2, 0];
var NOTE = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
function noteName(i) { var n = 36 + i; return NOTE[n % 12] + (Math.floor(n / 12) - 2); }
var LETTERS = ['A', 'B', 'C', 'D', 'E', 'F', 'G', 'H'];
var PAGES = ['VOICE', 'FX', 'CHAIN', 'MASTER'];
var FXP = [['FX1', 'fxtype', 'fx1t', 'fx'], ['FX1 A', 'fxa1', 'fx1a'], ['FX1 B', 'fxb1', 'fx1b'], ['FX2', 'fxtype', 'fx2t', 'fx'], ['FX2 A', 'fxa2', 'fx2a'], ['FX2 B', 'fxb2', 'fx2b'], ['DIST', 'drive', 'dist'], ['SRR', 'srr', 'srr']];
var CHP = [['AMD', 'amd', 'amd'], ['AMF', 'pitch', 'amf'], ['EQF', 'eqf', 'eqf'], ['EQG', 'eq', 'eqg'], ['FLTF', 'hp', 'fltf'], ['FLTW', 'spread', 'fltw'], ['FLTQ', 'index', 'fltq'], ['PAN', 'pan', 'pan']];
var MSP = [['MODE', 'mmode', 'master_mode', 'modes'], ['POLISH', 'sweep', 'master_polish'], ['DRIVE', 'drive', 'master_drive'], ['GLUE', 'hold', 'master_glue'], ['AIR', 'tone', 'master_air'], ['WIDTH', 'spread', 'master_width'], ['VOL', 'level', 'master_volume'], ['OSC', 'onoff', 'osc_enabled', 'onoff']];
var MASTER_TEXT = ['transparent', 'tape: soft, saturation, wow', 'console: punch, glue, analog', '12-bit sampler grit', 'a room around everything', 'brutal: clip, pump, dirt'];
var PAGE_HINT = ['VOICE: the eight parameters of the machine. Drag a box, double-click = reset.', 'FX: two effect slots, distortion and sample rate in the voice chain.', 'CHAIN: amplitude modulation, EQ, filter and pan of the voice.', 'MASTER: character modes. POLISH makes it analog and finished in one move.'];

var D = null, PV = {}, RG = {}, sel = 0, page = 0, t = 0, last = 0, drag = null, dirty = true, scale = 1;
var ages = [], ledT = [], found = {}, pats = [], status = 'column = voice · drag boxes · play pads · double-click = default';
for (var i0 = 0; i0 < 16; i0++) { ages.push(9); ledT.push(0); pats.push('................'.split('')); }

function vid(i, key) { return 'v' + (i + 1) + '_' + key; }
function val(id) { return PV[id] === undefined ? 0 : PV[id]; }
function norm(id) { var r = RG[id]; if (!r) return 0; return cl((val(id) - r.min) / ((r.max - r.min) || 1)); }
function fromNorm(id, n) { var r = RG[id]; return r.min + cl(n) * (r.max - r.min); }
function setVal(id, v, oneShot) { if (!RG[id]) return; PV[id] = v; dirty = true; send({ op: 'set', id: id, v: v, g: oneShot ? 1 : 0 }); }
function machineOf(i) { return Math.round(val(vid(i, 'machine'))); }
function mInfo(i) { return D.machines[machineOf(i)] || D.machines[0]; }
function variantOf(i) { var info = mInfo(i); return info.variants[Math.max(0, Math.min(info.variants.length - 1, Math.round(val(vid(i, 'type')))))]; }
function voiceName(i) {
  var m = MKEY[machineOf(i)], ty = variantOf(i), id = mInfo(i).id;
  if (m === 'SMPL') { var sn = D && D.samples && D.samples[i] && D.samples[i].name; return sn ? sn.replace(/\.[^.]+$/, '').toUpperCase().slice(0, 8) : 'SAMPLE'; }
  if (m === 'DEEP' || m === 'PULSE') return 'KICK'; if (m === 'CIRC') return { KICK: 'KICK', TOM: 'TOM', ZAP: 'ZAP', PING: 'PING' }[ty] || 'CIRC'; if (m === 'BOOM') return 'SUB';
  if (m === 'SIX') return { CLOSED: 'HAT', PEDAL: 'PEDAL', OPEN: 'OPEN' }[ty] || 'HAT';
  if (m === 'METAL') return { COWBELL: 'BELL' }[ty] || ty;
  if (m === 'CHIP') return 'CHIP'; if (id === 'gnd-sin') return 'SINE'; if (id === 'gnd-noise') return 'NOISE'; if (id === 'gnd-imp') return 'PING';
  if (m === 'OFF') return 'OFF'; return ty;
}
// the object the mockup's drawing functions expect
function vobj(i) {
  var q = []; for (var k = 0; k < 8; k++) q.push(val(vid(i, 'syn' + (k + 1))) / 127);
  var fx = [(val(vid(i, 'fx1t')) + 0.5) / 128, val(vid(i, 'fx1a')) / 127, val(vid(i, 'fx1b')) / 127, val(vid(i, 'fltw')) / 127, (val(vid(i, 'fx2t')) + 0.5) / 128, val(vid(i, 'fx2a')) / 127, val(vid(i, 'fx2b')) / 127, val(vid(i, 'dist')) / 127];
  return { i: i, m: MKEY[machineOf(i)], type: variantOf(i), q: q, pat: pats[i], fx: fx, mi: mInfo(i).modify };
}
function isSecret(i, v) { return v.mi >= 0 && v.q[v.mi] >= 0.85; }

// ---------------------------------------------------------------------------------------------
// layout
function el(tag, cls, html) { var e = document.createElement(tag); if (cls) e.className = cls; if (html !== undefined) e.innerHTML = html; return e; }
function cv(w, h, cw, ch) { var c = document.createElement('canvas'); c.width = w; c.height = h; c.style.width = (cw || w) + 'px'; c.style.height = (ch || h) + 'px'; return c; }
var UI = {};
function hover(e, txt) { e.addEventListener('mouseenter', function () { status = typeof txt === 'function' ? txt() : txt; UI.status.textContent = status; }); }

function boxEl(label) {
  var b = el('button', 'box');
  b.innerHTML = '<div class="txt"><span></span><span></span></div><div class="fill"><div class="txt inv"><span></span><span></span></div></div><div class="mark"></div><div class="notch" style="display:none"></div>';
  b._t = b.querySelectorAll('span'); b._fill = b.querySelector('.fill'); b._mark = b.querySelector('.mark'); b._notch = b.querySelector('.notch');
  return b;
}
function setBox(b, label, text, n, dis) {
  if (b._l !== label) { b._t[0].textContent = b._t[2].textContent = label; b._l = label; }
  if (b._v !== text) { b._t[1].textContent = b._t[3].textContent = text; b._v = text; }
  var pct = Math.round(n * 100) + '%'; if (b._p !== pct) { b._fill.style.width = pct; b._mark.style.left = 'calc(' + pct + ' - 1px)'; b._p = pct; }
  b.classList.toggle('dis', !!dis);
}

function build() {
  var root = document.getElementById('root');
  root.innerHTML = document.getElementById('tpl').innerHTML;
  UI.root = root;
  UI.tabs = root.querySelector('#tabs'); UI.title = root.querySelector('#ptitle'); UI.chips = root.querySelector('#chips');
  UI.status = root.querySelector('#status'); UI.padTitle = root.querySelector('#padtitle');
  UI.art = root.querySelector('#art'); UI.joy = root.querySelector('#joy');
  UI.btnVoice = root.querySelector('#bVoice'); UI.btnMaster = root.querySelector('#bMaster'); UI.mName = root.querySelector('#mName');
  UI.artBuf = mkbuf(105, 75); UI.joyBuf = mkbuf(124, 94);

  PAGES.forEach(function (pg, k) { var b = el('button', 'tabl', pg); b.onclick = function () { page = k; dirty = true; }; hover(b, PAGE_HINT[k]); UI.tabs.appendChild(b); });
  UI.btnVoice.onclick = function () { page = 0; dirty = true; };
  UI.btnMaster.onclick = function () { page = page === 3 ? 0 : 3; dirty = true; };
  hover(UI.btnMaster, PAGE_HINT[3]);
  root.querySelector('#mPrev').onclick = function () { cycleMachine(-1); };
  root.querySelector('#mNext').onclick = function () { cycleMachine(1); };
  hover(root.querySelector('#mPrev'), 'Change the machine of the selected voice (loads its defaults).');
  hover(root.querySelector('#mNext'), 'Change the machine of the selected voice (loads its defaults).');
  root.querySelector('#bInit').onclick = function () { loadMachine(sel, machineOf(sel)); };
  hover(root.querySelector('#bInit'), 'INIT: the voice back to the defaults of its machine.');
  root.querySelector('#bDice').onclick = dice;
  hover(root.querySelector('#bDice'), 'DICE: rolls new values close to the current sound.');
  UI.art.onpointerdown = function () { if (page === 0) trig(sel); };
  hover(UI.art, function () { return HINT[MKEY[machineOf(sel)]] || ''; });
  hover(UI.joy, 'MORPH: four scenes, one joystick.');

  // eight parameter cells
  UI.cells = [];
  var grid = root.querySelector('#cells');
  for (var k = 0; k < 8; k++) (function (k) {
    var c = el('button', 'cellp');
    c.innerHTML = '<div class="row"><span class="lt cl"></span><span class="lt cv"></span></div>';
    var canvas = cv(104, 52); c.appendChild(canvas);
    var bar = el('div', 'bar'); bar.innerHTML = '<div></div>'; c.appendChild(bar);
    c._l = c.querySelector('.cl'); c._v = c.querySelector('.cv'); c._c = canvas; c._b = bar.firstChild; c._buf = mkbuf(52, 26);
    c.onpointerdown = function (ev) { var s = slots()[k]; if (s.dis) return; grab(ev, s.id, s.opts ? 60 : 160); };
    c.ondblclick = function () { var s = slots()[k]; if (!s.dis) setDefault(s.id); };
    hover(c, function () { var s = slots()[k]; return s.dis ? '' : LETTERS[k] + ' ' + s.label + ' · drag the box (up/right = more, shift = fine). The drawing shows what happens.'; });
    grid.appendChild(c); UI.cells.push(c);
  })(k);

  // 16 voice strips and 16 pads
  UI.cols = []; UI.pads = [];
  var strips = root.querySelector('#strips'), pads = root.querySelector('#pads');
  for (var i = 0; i < 16; i++) (function (i) {
    var col = el('div', 'col');
    var mini = el('div', 'mini'); var kc = cv(64, 96); mini.appendChild(kc);
    var tag = el('span', 'tag'); mini.appendChild(tag); var led = el('span', 'led'); led.style.cssText = 'position:absolute;right:3px;top:3px'; mini.appendChild(led);
    col.appendChild(mini);
    var mach = el('span', 'silk2 mach'); col.appendChild(mach);
    var boxes = []; for (var b = 0; b < 4; b++) (function (b) { var bx = boxEl(); bx.onpointerdown = function (ev) { var id = stripId(i, b); if (id) grab(ev, id, 120); }; bx.ondblclick = function (ev) { ev.stopPropagation(); var id = stripId(i, b); if (id) setDefault(id); }; boxes.push(bx); col.appendChild(bx); })(b);
    var fx = el('button', 'mv'); fx.innerHTML = '<span class="lt mvh">FX</span>'; var fc = cv(62, 48); fx.appendChild(fc); var fxt = el('span', 'lt mvt'); fx.appendChild(fxt); col.appendChild(fx);
    var fl = el('button', 'mv'); fl.innerHTML = '<span class="lt mvh">CHAIN</span>'; var lc = cv(62, 48); fl.appendChild(lc); var flt = el('span', 'lt mvt'); fl.appendChild(flt); col.appendChild(fl);
    fx.onpointerdown = function (ev) { ev.stopPropagation(); sel = i; page = 1; dirty = true; };
    fl.onpointerdown = function (ev) { ev.stopPropagation(); sel = i; page = 2; dirty = true; };
    col.onpointerdown = function () { sel = i; if (page === 3) page = 0; trig(i); dirty = true; };
    hover(col, function () { return noteName(i) + ' · ' + voiceName(i) + ' · ' + (HINT[MKEY[machineOf(i)]] || ''); });
    hover(fx, 'Voice FX: red = FX1, black = FX2, bottom = distortion. Click opens it above.');
    hover(fl, 'Voice chain: filter and EQ as a curve, bottom = volume. Click opens it above.');
    strips.appendChild(col);
    UI.cols.push({ col: col, kc: kc, kb: mkbuf(32, 48), tag: tag, led: led, mach: mach, boxes: boxes, fc: fc, fb: mkbuf(31, 24), fxt: fxt, lc: lc, lb: mkbuf(31, 24), flt: flt });

    var pad = el('button', 'trig'); pad.innerHTML = '<span class="led"></span><span>' + (i + 1) + ' · ' + noteName(i) + '</span>';
    pad._led = pad.firstChild;
    pad.onpointerdown = function (ev) { var r = pad.getBoundingClientRect(), vel = 0.45 + 0.55 * cl(1 - (ev.clientY - r.top) / r.height * 0.8); sel = i; trig(i, vel); pad.classList.add('down'); dirty = true; };
    pad.onpointerup = pad.onpointerleave = function () { pad.classList.remove('down'); };
    hover(pad, 'Pad ' + (i + 1) + ' spielt ' + noteName(i) + ' (MIDI ' + (36 + i) + '). Oben anschlagen = lauter.');
    pads.appendChild(pad); UI.pads.push(pad);
  })(i);

  window.addEventListener('pointermove', function (ev) {
    if (!drag) return;
    var sc = (ev.shiftKey ? 5 : 1) * drag.scale * scale;
    var n = cl(drag.start + ((ev.clientX - drag.x) - (ev.clientY - drag.y)) / sc);
    var v = fromNorm(drag.id, n); if (drag.step) v = Math.round(v);
    if (v !== PV[drag.id]) { PV[drag.id] = v; dirty = true; send({ op: 'set', id: drag.id, v: v }); }
  });
  window.addEventListener('pointerup', function () { if (drag) { send({ op: 'end', id: drag.id }); drag = null; } });
  window.addEventListener('resize', fit); fit();
}
function sizeInv() { UI.cols.forEach(function (S) { S.boxes.forEach(function (b) { var w = b.clientWidth - 6; if (w > 0) b.querySelector('.txt.inv').style.width = w + 'px'; }); }); }
function fit() { sizeInv(); scale = Math.min(window.innerWidth / 1280, window.innerHeight / 820) || 1; UI.root.style.transform = 'scale(' + scale + ')'; }

// strip boxes: PITCH, DECAY, the machine's MODIFY parameter, VOL
function stripId(i, b) {
  var info = mInfo(i), idx = [info.pitch, info.decay, info.modify][b];
  if (b === 3) return vid(i, 'vol');
  return idx >= 0 ? vid(i, 'syn' + (idx + 1)) : null;
}
function isStepped(id) { return /_machine$|_type$|master_mode|osc_enabled/.test(id); }
function grab(ev, id, sc) { ev.stopPropagation(); ev.preventDefault(); drag = { id: id, x: ev.clientX, y: ev.clientY, start: norm(id), scale: sc || 140, step: isStepped(id) || (RG[id] && RG[id].max === 127) }; send({ op: 'begin', id: id }); }
function setDefault(id) { if (RG[id] && RG[id].def !== undefined) setVal(id, RG[id].def, true); }
function trig(i, vel) { send({ op: 'trig', voice: i, vel: vel || 0.85 }); if (!JB) hit(i); }
function hit(i) { ages[i] = 0; ledT[i] = 0.12; pats[i][Math.floor(t * 8) % 16] = 'x'; pats[i][(Math.floor(t * 8) + 8) % 16] = '.'; }
function loadMachine(i, m) {
  send({ op: 'machine', voice: i, m: m });
  var info = D.machines[m]; PV[vid(i, 'machine')] = m; PV[vid(i, 'type')] = 0;
  for (var k = 0; k < 8; k++) PV[vid(i, 'syn' + (k + 1))] = info.defaults[k];
  trig(i); dirty = true;
}
function cycleMachine(d) { var k = CYCLE.indexOf(machineOf(sel)); if (k < 0) k = 0; loadMachine(sel, CYCLE[(k + d + CYCLE.length) % CYCLE.length]); }
function dice() {
  var info = mInfo(sel);
  for (var k = 0; k < 8; k++) if (info.params[k]) { var id = vid(sel, 'syn' + (k + 1)); setVal(id, Math.round(cl(val(id) / 127 + (Math.random() - 0.5) * 0.6) * 127), true); }
  if (info.variants.length > 1) setVal(vid(sel, 'type'), Math.floor(Math.random() * info.variants.length), true);
  trig(sel);
}

// the eight cells of the current page: { label, kind, id, opts, dis }
function slots() {
  var i = sel, info = mInfo(i);
  var mk = function (defs) { return defs.map(function (d) { var opts = d[3] === 'fx' ? D.fxTypes : d[3] === 'modes' ? D.masterModes : d[3] === 'onoff' ? ['OFF', 'ON'] : null; var id = /^(master|osc)/.test(d[2]) ? d[2] : vid(i, d[2]); return { label: d[0], kind: d[1], id: id, opts: opts, dis: false }; }); };
  if (page === 0) { var ks = KINDS[machineOf(i)] || []; return info.params.map(function (name, k) { return { label: name || '--', kind: ks[k] || 'none', id: vid(i, 'syn' + (k + 1)), opts: null, dis: !name }; }); }
  if (page === 1) return mk(FXP);
  if (page === 2) return mk(CHP);
  return mk(MSP);
}
function slotText(s) {
  if (s.dis) return '--';
  if (s.opts) return s.opts[Math.max(0, Math.min(s.opts.length - 1, s.kind === 'fxtype' ? Math.floor((val(s.id) + 0.5) * s.opts.length / 128) : Math.round(val(s.id))))];
  if (/^master|^osc/.test(s.id)) return Math.round(norm(s.id) * 100);
  return Math.round(val(s.id));
}

// ---------------------------------------------------------------------------------------------
// drawings for the new parameter kinds, the chain, the master
function fxKindOf(v, slot, ab) { var ty = D.fxTypes[pick(D.fxTypes, v.fx[slot])]; return (FX_KIND[ty] || FX_KIND.OFF)[ab]; }
function respAt(i, u) {
  // rough magnitude of the voice's EQ + filter at u (0..1 on a log axis), in "dB-ish" units
  var b = val(vid(i, 'fltf')) / 127, top = Math.min(1, b + val(vid(i, 'fltw')) / 127), q = val(vid(i, 'fltq')) / 127;
  var y = 0;
  if (u < b) y -= (b - u) * 40; if (u > top) y -= (u - top) * 40;
  y += q * 8 * (Math.exp(-Math.pow((u - b) / 0.03, 2)) * (b > 0.01 ? 1 : 0) + Math.exp(-Math.pow((u - top) / 0.03, 2)) * (top < 0.99 ? 1 : 0));
  var ef = val(vid(i, 'eqf')) / 127, eg = (val(vid(i, 'eqg')) - 64) / 64;
  y += eg * 8 * Math.exp(-Math.pow((u - ef) / 0.08, 2));
  return y;
}
function drawResp(p, i, x0, y0, w, h, col) {
  var prev = null;
  for (var x = 0; x < w; x++) { var y = respAt(i, x / (w - 1)), Y = y0 + h * 0.45 - y / 16 * (h * 0.45); Y = Math.max(y0, Math.min(y0 + h - 1, Y)); if (prev !== null) p.line(x0 + x - 1, prev, x0 + x, Y, col); prev = Y; }
}
function drawSlot(p, s, n, v, e) {
  var W = p.w, H = p.h, x, y, k, prev = null, yy;
  if (s.dis) { p.clear(); dots(p, 0, 0, W, H); p.frame(0, 0, W, H, C.dim, 2); return; }
  var kind = s.kind;
  if (kind === 'fxtype') { var ty = s.opts[pick(s.opts, (val(s.id) + 0.5) / 128)]; tile(p, ty === 'OFF' ? 'noise' : (FX_KIND[ty] || FX_KIND.OFF)[0], ty === 'OFF' ? 0 : 0.7, v, t, e); return; }
  if (/^fx[ab][12]$/.test(kind) && v.fx[kind.charAt(3) === '1' ? 0 : 4] < 1 / 9) { p.clear(); dots(p, 0, 0, W, H); p.frame(0, 0, W, H, C.dim, 2); return; }
  if (kind === 'fxa1') { tile(p, fxKindOf(v, 0, 0), n, v, t, e); return; }
  if (kind === 'fxb1') { tile(p, fxKindOf(v, 0, 1), n, v, t, e); return; }
  if (kind === 'fxa2') { tile(p, fxKindOf(v, 4, 0), n, v, t, e); return; }
  if (kind === 'fxb2') { tile(p, fxKindOf(v, 4, 1), n, v, t, e); return; }
  p.clear();
  if (kind === 'srr') { var stp = 1 + Math.round(n * 9); for (x = 0; x < W; x++) { var xs = Math.floor(x / stp) * stp; yy = H / 2 - Math.sin(xs / W * TAU * 2 + t) * (H / 2 - 5); if (prev !== null) p.line(x - 1, prev, x, yy, n > 0.02 ? C.acc : C.ink); prev = yy; } }
  else if (kind === 'amd') { var amf = 1.5 + val(vid(sel, 'amf')) / 127 * 6; for (x = 0; x < W; x++) { var env = 1 - n * 0.5 * (1 + Math.sin(x / W * TAU * amf + t * 3)); yy = H / 2 - Math.sin(x * 1.3) * (H / 2 - 4) * env; if (prev !== null) p.line(x - 1, prev, x, yy, C.ink); prev = yy; p.set(x, H / 2 - (H / 2 - 4) * env, C.acc); } }
  else if (kind === 'eq') { var g = (n - 0.5) * 2; p.line(0, H / 2, W - 1, H / 2, C.lg); for (x = 0; x < W; x++) { yy = H / 2 - g * Math.exp(-Math.pow((x / W - val(vid(sel, 'eqf')) / 127) / 0.12, 2)) * (H / 2 - 4); if (prev !== null) thick(p, x - 1, prev, x, yy, C.acc); prev = yy; } }
  else if (kind === 'eqf') { var g2 = (val(vid(sel, 'eqg')) - 64) / 64; p.line(0, H / 2, W - 1, H / 2, C.lg); for (x = 0; x < W; x++) { yy = H / 2 - (Math.abs(g2) < 0.05 ? 0.5 : g2) * Math.exp(-Math.pow((x / W - n) / 0.12, 2)) * (H / 2 - 4); if (prev !== null) p.line(x - 1, prev, x, yy, C.ink); prev = yy; } thick(p, n * (W - 1), 2, n * (W - 1), H - 3, C.acc); }
  else if (kind === 'hp') { var cut = 4 + n * (W - 8); for (x = 0; x < W; x++) { var lvl = x > cut ? 1 : Math.max(0, 1 - (cut - x) / (W * 0.15)); yy = H - 3 - lvl * (H - 8); for (y = Math.round(yy); y < H - 3; y++) p.set(x, y, C.lg); p.set(x, yy, C.ink); } thick(p, cut, 2, cut, H - 3, C.acc); }
  else if (kind === 'pan') { p.line(6, H / 2, W - 7, H / 2, C.ink); p.line(W / 2, H / 2 - 4, W / 2, H / 2 + 4, C.dim); var px = 6 + n * (W - 13); for (y = -4; y <= 4; y++) for (x = -2; x <= 2; x++) p.set(px + x, H / 2 + y, C.acc); p.set(4, H / 2 - 6, C.ink); p.set(W - 5, H / 2 - 6, C.ink); }
  else if (kind === 'mmode') { var nm = s.opts.length, idx = Math.round(val(s.id)); for (k = 0; k < nm; k++) { var bx = 2 + k * (W - 4) / nm; for (y = 4; y < H - 4; y++) for (x = Math.round(bx); x < bx + (W - 4) / nm - 1; x++) if (k === idx || (x + y) % 3 === 0) p.set(x, y, k === idx ? C.acc : C.lg); } }
  else if (kind === 'level') { var lv = Math.round(n * (H - 4)); for (y = 0; y < H - 4; y += 2) for (x = W / 2 - 8; x < W / 2 + 8; x++) p.set(x, H - 2 - y, y < lv ? C.ink : C.lg); p.line(W / 2 - 12, H - 2 - Math.round(0.5 * (H - 4)), W / 2 + 12, H - 2 - Math.round(0.5 * (H - 4)), C.dim, 2); p.line(W / 2 - 12, H - 2 - lv, W / 2 + 12, H - 2 - lv, C.acc); }
  else if (kind === 'onoff') { var on = n >= 0.5; for (y = 6; y < H - 6; y++) for (x = 10; x < W - 10; x++) if (on ? (x + y) % 2 === 0 : (x === 10 || x === W - 11 || y === 6 || y === H - 7)) p.set(x, y, on ? C.acc : C.ink); }
  else { tile(p, kind, n, v, t, e); return; }
  p.frame(0, 0, W, H, C.ink);
}
function ortho(p, x0, y0, x1, y1, c, dash) { var mx = Math.round((x0 + x1) / 2); p.line(x0, y0, mx, y0, c, dash); p.line(mx, y0, mx, y1, c, dash); p.line(mx, y1, x1, y1, c, dash); }
function glyph(p, kind, x0, y0, w, h, amt, col) {
  var prev = null;
  for (var x = 1; x < w - 1; x++) { var u = (x - 1) / (w - 3), s = u * 2 - 1, y;
    if (kind === 0 || kind === 4 || kind === 6) { var kk = 1 + amt * amt * 12; y = Math.tanh(kk * s) / Math.tanh(kk); }
    else if (kind === 1) y = Math.sin(u * TAU * 2) * 0.7; else if (kind === 2) y = Math.exp(-Math.pow((u - 0.5) * 5, 2)) * 1.4 - 0.4;
    else if (kind === 3) y = Math.min(cl(u * 5), cl((0.95 - u) * 4)) * 1.6 - 0.8; else y = Math.sin(Math.floor(u * 6) / 6 * TAU) * 0.8;
    var Y = y0 + h / 2 - y * (h / 2 - 2); if (prev !== null) p.line(x0 + x - 1, prev, x0 + x, Y, col); prev = Y; }
}
// FX page: the voice's chain, FX1 -> AMD -> EQ -> FILTER -> FX2 -> SRR -> DIST
var CHAIN_NAMES = ['FX1', 'AMD', 'EQ', 'FILT', 'FX2', 'SRR', 'DIST'];
function drawChain(p, v, i) {
  var bw = 20, bh = 14, k, R = C.acc, K = C.ink, G = C.dim;
  var on = [v.fx[0] >= 1 / 9, val(vid(i, 'amd')) > 0, Math.abs(val(vid(i, 'eqg')) - 64) > 0.5, val(vid(i, 'fltf')) > 0 || val(vid(i, 'fltw')) < 127, v.fx[4] >= 1 / 9, val(vid(i, 'srr')) > 0, v.fx[7] > 0];
  var amt = [v.fx[1], val(vid(i, 'amd')) / 127, 0.4, v.fx[3], v.fx[5], val(vid(i, 'srr')) / 127, v.fx[7]];
  var pos = [[8, 10], [33, 10], [58, 10], [83, 10], [83, 48], [58, 48], [33, 48]], flow = Math.floor(t * 20) % 6;
  p.line(0, 17, 8, 17, K);
  for (k = 0; k < 6; k++) { var A = pos[k], B = pos[k + 1]; if (A[1] === B[1]) p.line(A[0] + (A[0] < B[0] ? bw : 0), A[1] + bh / 2, B[0] + (A[0] < B[0] ? 0 : bw), B[1] + bh / 2, (k + flow) % 3 === 0 ? R : K); else p.line(A[0] + bw / 2, A[1] + bh, B[0] + bw / 2, B[1], K); }
  for (k = 0; k < 7; k++) { var P2 = pos[k]; p.frame(P2[0], P2[1], bw, bh, on[k] ? K : G, on[k] ? 0 : 2); glyph(p, k, P2[0], P2[1], bw, bh, amt[k], on[k] ? R : G); }
  var lastB = pos[6]; p.line(lastB[0], lastB[1] + bh / 2, 1, lastB[1] + bh / 2, K);
}
// CHAIN page: what the filter and EQ do to the spectrum, plus the AM wobble
function drawChainBig(p, i) {
  var W = p.w, H = p.h, x, y, R = C.acc, K = C.ink, L = C.lg, G = C.dim;
  for (x = 0; x < W; x += 8) for (y = 4; y < 52; y += 2) p.set(x, y, L);
  for (var pass = 0; pass < 2; pass++) drawResp(p, i, 2 + pass * 0, 6 + pass, W - 4, 44, pass ? R : R);
  var b = val(vid(i, 'fltf')) / 127, top = Math.min(1, b + val(vid(i, 'fltw')) / 127);
  p.line(2 + b * (W - 5), 4, 2 + b * (W - 5), 52, K, 3); p.line(2 + top * (W - 5), 4, 2 + top * (W - 5), 52, K, 3);
  p.line(0, 54, W - 1, 54, K);
  var amd = val(vid(i, 'amd')) / 127, amf = 1 + val(vid(i, 'amf')) / 127 * 8, prev = null;
  for (x = 0; x < W; x++) { var env = 1 - amd * 0.5 * (1 + Math.sin(x / W * TAU * amf + t * 4)), Y = 64 - Math.sin(x * 0.9) * 8 * env; if (prev !== null) p.line(x - 1, prev, x, Y, K); prev = Y; }
  var pan = val(vid(i, 'pan')) / 127; for (y = 0; y < 3; y++) for (x = -1; x <= 1; x++) p.set(2 + pan * (W - 5) + x, 72 + y - 1, R);
  p.line(2, 73, W - 3, 73, G, 2);
}
function drawMaster(p) {
  var W = 105, H = 75, mode = Math.round(val('master_mode')), x, i, k, prev = null, R = C.acc, K = C.ink, G = C.dim, L = C.lg, lvl = 0;
  for (i = 0; i < 16; i++) lvl = Math.max(lvl, Math.exp(-ages[i] / 0.3));
  var drive = norm('master_drive'), polish = norm('master_polish');
  if (mode === 0) { p.line(10, 52, 95, 8, K); for (x = 10; x < 96; x += 4) p.set(x, 52, L); }
  if (mode === 1) { for (k = 0; k < 2; k++) { var cx = 28 + k * 50, cy = 26, r = 16; ell(p, cx, cy, r, r, K); ell(p, cx, cy, 4, 4, K); for (i = 0; i < 3; i++) { var a = t * (2 + lvl * 4) + i * TAU / 3; p.line(cx + Math.cos(a) * 5, cy + Math.sin(a) * 5, cx + Math.cos(a) * (r - 2), cy + Math.sin(a) * (r - 2), i === 0 ? R : G); } } p.line(12, 44, 93, 44, K); for (x = 12; x < 93; x++) if (Math.sin(x * 0.7 + t * 6) > 0.3) p.set(x, 45 + Math.round(Math.sin(x * 0.2 + t) * drive), L); }
  if (mode === 2) { var cxv = 52, cyv = 50; for (k = 0; k <= 20; k++) { var an = Math.PI * (1.15 + k / 20 * 0.7), r1 = k % 5 === 0 ? 30 : 33; p.line(cxv + Math.cos(an) * r1, cyv + Math.sin(an) * r1, cxv + Math.cos(an) * 36, cyv + Math.sin(an) * 36, k > 15 ? R : K); } var na = Math.PI * (1.2 + Math.min(1, lvl * (0.6 + drive)) * 0.6); p.line(cxv, cyv, cxv + Math.cos(na) * 34, cyv + Math.sin(na) * 34, K); ell(p, cxv, cyv, 3, 3, K); }
  if (mode === 3) { var steps = Math.max(2, Math.round(5 - drive * 3)); for (x = 4; x < W - 4; x++) { var xs = Math.floor(x / 5) * 5, yv = Math.round(Math.sin(xs * 0.12 + t * 3) * steps) / steps; var Y = 30 - yv * 22; if (prev !== null) p.line(x - 1, prev, x, Y, x % 9 === 0 ? R : K); prev = Y; } }
  if (mode === 4) { for (k = 0; k < 6; k++) { var rr = ((t * 0.3 + k / 6) % 1) * 48; ell(p, 52, 30, rr, rr * 0.45, k === 0 ? R : (k % 2 ? K : G), k > 2 ? 3 : 0); } }
  if (mode === 5) { for (x = 4; x < W - 4; x++) { var raw = Math.sin(x * 0.25 + t * 9) * (1 + drive * 4) + nz(x + Math.floor(t * 20)) * 0.4; var yc = Math.max(-1, Math.min(1, raw)); var Y2 = 30 - yc * 24; if (prev !== null) p.line(x - 1, prev, x, Y2, Math.abs(raw) > 1 ? R : K); prev = Y2; } for (k = 0; k < 6; k++) if (lvl > 0.3) p.set(10 + Math.abs(nz(k * 3 + Math.floor(t * 12))) * 85, 4 + Math.abs(nz(k * 7)) * 8, R); }
  // POLISH: raw (grey) vs finished (black, red once it is really polished)
  for (x = 0; x < 48; x++) { var rw = Math.sin(x * 0.5) * Math.exp(-x / 20) * 7 + nz(x) * 1.5; p.set(4 + x, 64 - rw, G); var pw = Math.tanh(Math.sin(x * 0.5) * Math.exp(-x / (20 + polish * 30)) * (1 + polish * 3)) * 7; p.set(54 + x, 64 - pw, polish > 0.6 ? R : K); }
  p.line(52, 56, 52, 72, L);
}
function miniFx(p, v) {
  var rows = [[0, 1, C.acc, 3], [4, 5, C.ink, 13]], x;
  rows.forEach(function (r) { var ty = pick(D.fxTypes, v.fx[r[0]]), y0 = r[3], prev = null, amt = v.fx[r[1]];
    if (ty === 0) { p.line(1, y0 + 4, 29, y0 + 4, C.dim, 3); return; }
    for (x = 1; x < 30; x++) { var s = (x - 1) / 14 - 1, yv, kind = D.fxTypes[ty];
      if (kind === 'CRUSH') { var lv = Math.max(2, Math.round(7 - amt * 5)); yv = Math.round(Math.sin(s * Math.PI) * lv) / lv; }
      else if (kind === 'COMB' || kind === 'RING') yv = Math.sin(s * (6 + amt * 14)) * (kind === 'COMB' ? Math.exp(-(s + 1)) : 1);
      else if (kind === 'ECHO') yv = ((x - 1) % Math.round(4 + amt * 8) === 0 ? 1 : 0) * Math.exp(-(x - 1) / 15) * 2 - 1;
      else if (kind === 'FOLD') yv = Math.sin(s * (1.5 + amt * 6));
      else { var kk = 1 + amt * amt * 12; yv = Math.tanh(kk * s) / Math.tanh(kk); }
      var Y = y0 + 4 - yv * 4; if (prev !== null) p.line(x - 1, prev, x, Y, r[2]); prev = Y; } });
  for (x = 1; x < 30; x++) if (x / 30 < v.fx[7]) p.set(x, 22, C.ink);
}
function miniChain(p, i) {
  for (var x = 1; x < 30; x += 3) p.set(x, 9, C.lg);
  drawResp(p, i, 1, 2, 29, 16, C.acc);
  var vol = val(vid(i, 'vol')) / 127; for (x = 1; x < 30; x++) if (x / 30 < vol) p.set(x, 22, C.ink);
  var pan = val(vid(i, 'pan')) / 127; p.set(1 + pan * 28, 20, C.ink); p.set(1 + pan * 28, 19, C.ink);
}
function chainText(i) { var f = val(vid(i, 'fltf')), w = val(vid(i, 'fltw')), am = val(vid(i, 'amd')); return (f > 0 || w < 127 ? 'FLT ' : '--- ') + (am > 0 ? 'AM' : (Math.abs(val(vid(i, 'eqg')) - 64) > 0.5 ? 'EQ' : '--')); }

