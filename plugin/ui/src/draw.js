// Pixel drawing for dvd.drum: palettes, the painter, the voice pictures (art), parameter tiles and the hidden states.
// Taken over from the design mockup; app.js decides what is drawn where.
var BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5];
var TAU = Math.PI * 2;
function hx(h) { var n = parseInt(h.slice(1), 16); return ((255 << 24) | ((n & 255) << 16) | (n & 0xff00) | ((n >> 16) & 255)) >>> 0; }
// screen palettes: bg, dark grey (fills, dots), mid grey, ink, accent
var LOOKS = { screen: ['#0a0a0a', '#2a2a2a', '#5a5a5a', '#f2f2f2', '#ff3b2f'], paper: ['#f4f4f4', '#c8c8c8', '#888888', '#000000', '#aa0000'], phosphor: ['#031a07', '#0c3d17', '#167a2c', '#39ff6a', '#d8ffe0'] };
var C = {};
function setLook(n) { var L = LOOKS[n] || LOOKS.screen; C.bg = hx(L[0]); C.lg = hx(L[1]); C.dim = hx(L[2]); C.ink = hx(L[3]); C.acc = hx(L[4]); }
setLook('screen');
function bay(x, y) { return (BAYER[(y & 3) * 4 + (x & 3)] + 0.5) / 16; }
function mkbuf(w, h) { var c = document.createElement('canvas'); c.width = w; c.height = h; var x = c.getContext('2d'); var img = x.createImageData(w, h); return { c: c, x: x, img: img, b: new Uint32Array(img.data.buffer), w: w, h: h }; }
function P(B) { var b = B.b, w = B.w, h = B.h; var o = {
  w: w, h: h,
  clear: function () { b.fill(C.bg); },
  set: function (X, Y, c) { X = Math.round(X); Y = Math.round(Y); if (X >= 0 && X < w && Y >= 0 && Y < h) b[Y * w + X] = c; },
  line: function (x0, y0, x1, y1, c, dash) { x0 = Math.round(x0); y0 = Math.round(y0); x1 = Math.round(x1); y1 = Math.round(y1); var dx = Math.abs(x1 - x0), dy = -Math.abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy, i = 0; for (;;) { if (x0 >= 0 && x0 < w && y0 >= 0 && y0 < h && (!dash || (i % dash) < dash / 2)) b[y0 * w + x0] = c; if (x0 === x1 && y0 === y1) break; var e2 = 2 * e; if (e2 >= dy) { e += dy; x0 += sx; } if (e2 <= dx) { e += dx; y0 += sy; } i++; } },
  frame: function (x0, y0, ww, hh, c, dash) { o.line(x0, y0, x0 + ww - 1, y0, c, dash); o.line(x0, y0 + hh - 1, x0 + ww - 1, y0 + hh - 1, c, dash); o.line(x0, y0, x0, y0 + hh - 1, c, dash); o.line(x0 + ww - 1, y0, x0 + ww - 1, y0 + hh - 1, c, dash); },
  shade: function (X, Y, d, c) { X = Math.round(X); Y = Math.round(Y); if (X >= 0 && X < w && Y >= 0 && Y < h && bay(X, Y) < d) b[Y * w + X] = c; },
  vfill: function (X, y0, y1, d, c) { if (y0 > y1) { var t = y0; y0 = y1; y1 = t; } for (var y = Math.round(y0); y <= Math.round(y1); y++) o.shade(X, y, d, c); },
  ring: function (cx, cy, rx, ry, c, d) { var n = Math.max(12, Math.round((rx + ry) * 3)); for (var k = 0; k < n; k++) { var a = k / n * TAU; if (d === undefined || bay(Math.round(cx + Math.cos(a) * rx), Math.round(cy + Math.sin(a) * ry)) < d) o.set(cx + Math.cos(a) * rx, cy + Math.sin(a) * ry, c); } },
  blit: function (cv) { B.x.putImageData(B.img, 0, 0); var g = cv.getContext('2d'); g.imageSmoothingEnabled = false; g.drawImage(B.c, 0, 0, w * 2, h * 2); }
}; return o; }
function cl(v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
function nz(i) { var h = Math.imul(i | 0, 374761393) | 0; h = Math.imul(h ^ (h >>> 13), 1274126177); return (((h ^ (h >>> 16)) >>> 0) / 4294967296) * 2 - 1; }
var FXT = ['OFF', 'DRIVE', 'FUZZ', 'FOLD', 'CRUSH', 'COMB', 'RING', 'ECHO', 'XMOD'];
function decayT(v) { var d = v.q[1]; switch (v.m) { case 'CYM': return 0.8 + d * 1.6; case 'SIX': return v.type === 'OPEN' ? 0.5 : 0.12 + d * 0.1; case 'BOOM': return 0.5 + d; default: return 0.15 + d * 0.5; } }
// Render methods, chosen per subject (as in dvd.layer): solid lines and contours for shapes,
// hatching for areas, flat grey fills for bodies, stippling for noise, scanlines/checker for
// digital things, Bayer dither only where a soft gradient is the point. Red = what moves.
function dots(p, ox, oy, W, H) { for (var y = oy + 2; y < oy + H; y += 4) for (var x = ox + 2; x < ox + W; x += 4) p.set(x, y, C.lg); }
function hatch(p, x, y, c, step, dir) { if ((((dir ? x - y : x + y) % step) + step) % step === 0) p.set(x, y, c); }
function thick(p, x0, y0, x1, y1, c) { p.line(x0, y0, x1, y1, c); p.line(x0, y0 + 1, x1, y1 + 1, c); }

// One abstract family: every voice is built from discs, rings and stacked plates seen from slightly
// above (like the discs in dvd.layer). Each machine family has its CGA identity colour, as the layers
// in dvd.layer do; black for structure, hatching for shade, red for what is moving right now.
var IDCOL = { DEEP: '#aa5500', PULSE: '#aa5500', BOOM: '#aa5500', SKIN: '#00aaaa', CLAP: '#aa00aa', SIX: '#00aa00', CYM: '#0000aa', METAL: '#5555ff', CHIP: '#555555', CIRC: '#aa5500', PING: '#00aaaa' };
function ell(p, cx, cy, rx, ry, c, dash) { var n = Math.max(16, Math.round((Math.abs(rx) + Math.abs(ry)) * 3)), prev = null; for (var k = 0; k <= n; k++) { var a = k / n * TAU, x = cx + Math.cos(a) * rx, y = cy + Math.sin(a) * ry; if (prev && (!dash || (k % dash) < dash / 2)) p.line(prev[0], prev[1], x, y, c); prev = [x, y]; } }
function ellFill(p, cx, cy, rx, ry, fn) { for (var y = Math.floor(cy - ry); y <= cy + ry; y++) for (var x = Math.floor(cx - rx); x <= cx + rx; x++) { var dx = (x - cx) / rx, dy = (y - cy) / ry, r = dx * dx + dy * dy; if (r <= 1) { var c = fn(x, y, Math.sqrt(r), Math.atan2(dy, dx)); if (c !== null) p.set(x, y, c); } } }
function shadow(p, cx, cy, rx, ry, c) { ellFill(p, cx, cy, rx, ry, function (x, y) { return (x + y) % 4 === 0 ? (c || C.lg) : null; }); }

function art(p, v, age, ox, oy, W, H, t, big) {
  var K = C.ink, G = C.dim, L = C.lg, R = C.acc, ID = hx(IDCOL[v.m] || '#000000'), q = v.q, T = decayT(v), e = Math.exp(-age / T), k, x, y;
  var cx = ox + W / 2, tilt = 0.36, hot = age < T;
  switch (v.m) {
    case 'DEEP': case 'PULSE': case 'BOOM': {
      // a cone of rings around a dust cap; the hit pushes it out, it swings back slower and slower
      var boom = v.m === 'BOOM', pulse = v.m === 'PULSE', rx = W * (boom ? 0.45 : pulse ? 0.36 : 0.42), ry = Math.min(rx * tilt, H * 0.3), cy = oy + H * 0.56;
      var f0 = 2.5 + q[0] * 3, bend = 1 + q[2] * (boom ? 1 : 5), tau = pulse ? 0.03 : boom ? 0.12 : 0.08;
      var ph = TAU * (f0 * age + f0 * (bend - 1) * tau * (1 - Math.exp(-age / tau)));
      var amp = (pulse ? Math.exp(-age / (T * 0.5)) : e) * Math.cos(ph) * (hot ? 1 : 0), push = amp * H * (boom ? 0.22 : 0.16);
      shadow(p, cx, cy + ry + H * 0.12, rx * 0.95, ry * 0.45, ID);
      ell(p, cx, cy, rx, ry, ID); ell(p, cx, cy, rx - 1, ry - 1, ID);
      var rings = big ? 7 : 4;
      for (k = 1; k <= rings; k++) { var f = 1 - k / (rings + 1), dy = -(1 - f) * push, col = (k === Math.max(1, Math.round(q[2] * rings)) && hot) ? R : (k % 2 ? K : G); ell(p, cx, cy + dy, rx * f, ry * f, col); }
      var cr = rx * 0.2; ellFill(p, cx, cy - push, cr, cr * tilt * 1.4, function () { return K; });
      if (hot && e > 0.3) ell(p, cx, cy - push, cr + 1, cr * tilt * 1.4 + 1, R);
      if (boom) for (k = 1; k <= 3; k++) ell(p, cx, cy + ry + 2 + k * 2, rx * (1 - k * 0.08), ry * 0.3, ID, 3);
      if (pulse && age < 0.06) ell(p, cx, cy, rx + 2 + age * 120, ry + 1 + age * 40, R);
      break;
    }
    case 'SKIN': {
      // a drum as a stack of rings: the top ring is the head (ripples, nodal lines), the stack below is the shell
      var shape = { TOM: [0.38, 5, 0], SNARE: [0.42, 3, 0], CONGA: [0.24, 9, 0], BONGO: [0.22, 2, 0], TABLA: [0.28, 5, 0], TIMPANI: [0.46, 5, 1], FRAME: [0.46, 1, 0] }[v.type] || [0.38, 5, 0];
      var rxS = W * shape[0], ryS = rxS * tilt, stack = shape[1], bowl = shape[2], topY = oy + H * 0.28, gap = Math.min(4, H * 0.5 / (stack + 1));
      shadow(p, cx, topY + stack * gap + ryS + 3, rxS * 1.05, ryS * 0.45, ID);
      for (k = stack; k >= 1; k--) { var shrink = bowl ? 1 - (k / (stack + 1)) * 0.7 : (v.type === 'CONGA' ? 1 - Math.abs(k / stack - 0.5) * 0.2 : 1); ell(p, cx, topY + k * gap, rxS * shrink, ryS * shrink, k === stack ? ID : (k % 2 ? ID : L)); }
      var bendR = 1 + q[4] * 0.6 * Math.exp(-age / 0.12), modes = { TOM: 2, SNARE: 1, CONGA: 3, BONGO: 2, TABLA: 4, TIMPANI: 3, FRAME: 2 }[v.type] || 2;
      for (k = 0; k < modes; k++) { var an = k / modes * Math.PI + 0.3; p.line(cx - Math.cos(an) * rxS, topY - Math.sin(an) * ryS, cx + Math.cos(an) * rxS, topY + Math.sin(an) * ryS, G, 2); }
      if (hot) for (k = 0; k < 4; k++) { var rr = ((age * (2 + q[0] * 4)) * bendR + k * 0.25) % 1; if (rr * (1 - e) < 0.9) ell(p, cx, topY, rxS * rr, ryS * rr, k === 0 ? R : K, k > 1 ? 3 : 0); }
      if (v.type === 'TABLA') ellFill(p, cx, topY, rxS * 0.25, ryS * 0.25, function () { return K; });
      if (v.type === 'SNARE' || q[7] > 0.3) for (k = 0; k < 3; k++) p.line(cx - rxS + 2, topY + stack * gap + 2 + k * 2, cx + rxS - 2, topY + stack * gap + 2 + k * 2, hot ? R : G, 3);
      ell(p, cx, topY, rxS, ryS, K); ell(p, cx, topY + 1, rxS, ryS, K);
      var sx = cx + rxS * (q[3] * 0.8), sz = big ? 2 : 1; for (y = -sz; y <= sz; y++) for (x = -sz; x <= sz; x++) p.set(sx + x, topY + y, R);
      break;
    }
    case 'CLAP': {
      // thin plates that slap together one after another
      var n = v.type === 'SNAP' ? 1 : v.type === 'CROWD' ? 6 : 2 + Math.round(q[3] * 3), gapC = 0.008 + q[2] * 0.02, ryC = Math.max(1.5, W * 0.4 * 0.22), baseY = oy + H * 0.8, spacing = H * 0.55 / (n + 1);
      shadow(p, cx, baseY + ryC + 2, W * 0.38, ryC * 0.6, ID);
      for (k = 0; k < n; k++) { var tk = age - k * gapC, hit = tk >= 0 && tk < 0.05, close = tk >= 0 ? Math.max(0, 1 - Math.exp(-tk / 0.004)) * Math.exp(-tk / 0.08) : 0, yy = baseY - (k + 1) * spacing * (1 - close * 0.8);
        ell(p, cx, yy, W * 0.4, ryC, hit && k === n - 1 ? R : ID); if (k === n - 1 && hot) ellFill(p, cx, yy, W * 0.4, ryC, function (x2, y2) { return (x2 + y2) % 2 ? (hit ? R : null) : null; }); }
      ell(p, cx, baseY, W * 0.4, ryC, K);
      if (hot) for (k = 0; k < (big ? 40 : 8); k++) { var d = age * 1.5 + Math.abs(nz(k * 7)) * 0.3; if (d * W < W * 0.6) p.set(cx + nz(k * 13) * d * W, baseY - H * 0.4 - Math.abs(nz(k * 3)) * d * H, K); }
      break;
    }
    case 'SIX': {
      // two plates, the gap is open/closed, the top one shivers after a hit
      var openG = v.type === 'OPEN' ? H * 0.16 : v.type === 'PEDAL' ? H * 0.07 : H * 0.03, ryH = W * 0.4 * 0.2, midY = oy + H * 0.55, shiver = hot ? Math.sin(age * 90) * e * H * 0.04 : 0;
      shadow(p, cx, oy + H - 4, W * 0.3, ryH * 0.5, ID);
      ell(p, cx, midY, W * 0.4, ryH, ID);
      for (k = 1; k < 3; k++) ell(p, cx, midY, W * 0.4 * k / 3, ryH * k / 3, L);
      var ty2 = midY - openG + shiver;
      ell(p, cx, ty2, W * 0.4 * (1 + shiver / H), ryH, hot && e > 0.2 ? R : ID); ell(p, cx, ty2 - 1, W * 0.12, ryH * 0.4, K);
      for (k = 1; k < 3; k++) ell(p, cx, ty2, W * 0.4 * k / 3, ryH * k / 3, G, 3);
      break;
    }
    case 'CYM': {
      // one plate with grooves that wobbles; ride/bell have a red bell, crash tilts hard, china has a turned-up edge
      var rxC = W * (v.type === 'SPLASH' ? 0.3 : 0.44), wob = hot ? Math.sin(age * (6 + q[4] * 10)) * e : 0, ryW = Math.max(1, rxC * (0.22 + 0.14 * wob * (v.type === 'CRASH' ? 1.6 : 1))), cyC = oy + H * 0.45;
      shadow(p, cx, oy + H - 3, W * 0.3, 2, ID);
      for (k = 1; k <= (big ? 10 : 5); k++) { var ff = k / (big ? 10 : 5); ell(p, cx, cyC, rxC * ff, ryW * ff, k % 2 ? L : G); }
      if (v.type === 'CHINA') { var np = big ? 20 : 12, prevC = null; for (k = 0; k <= np; k++) { var a2 = k / np * TAU, up = (k % 2 ? 1 : -1) * H * 0.03 * (1 + e); var xC = cx + Math.cos(a2) * rxC, yC = cyC + Math.sin(a2) * ryW - Math.abs(Math.cos(a2)) * H * 0.04 + up; if (prevC) p.line(prevC[0], prevC[1], xC, yC, ID); prevC = [xC, yC]; } }
      else { ell(p, cx, cyC, rxC, ryW, ID); ell(p, cx, cyC + 1, rxC, ryW, ID); }
      if (v.type === 'RIDE' || v.type === 'BELL') ellFill(p, cx, cyC - 1, rxC * (0.12 + q[2] * 0.1), ryW * 0.5 + 1, function () { return R; });
      else ellFill(p, cx, cyC - 1, rxC * 0.1, ryW * 0.3 + 1, function () { return K; });
      if (hot && v.type === 'CRASH') for (k = 0; k < (big ? 30 : 6); k++) { var aa = nz(k * 11) * Math.PI, dd = rxC * (1.05 + age * 1.5 + Math.abs(nz(k * 5)) * 0.2); p.set(cx + Math.cos(aa) * dd, cyC + Math.sin(aa) * dd * 0.3, k % 4 ? K : R); }
      break;
    }
    case 'METAL': {
      // two ring systems that beat against each other; their overlap is where the metal is
      var sep = W * (v.type === 'TICK' ? 0.08 : 0.14 + q[2] * 0.1), rM = W * (v.type === 'TICK' ? 0.18 : 0.28), cyM = oy + H * 0.5, n2 = big ? 6 : 3, beat = hot ? Math.abs(Math.cos(age * (8 + q[2] * 20))) * e : 0;
      shadow(p, cx, cyM + rM * tilt + H * 0.14, rM * 1.5, rM * 0.15, ID);
      for (k = 1; k <= n2; k++) { var f1 = k / n2, pulse1 = 1 + (hot ? 0.06 * Math.sin(age * 40 + k) * e : 0), pulse2 = 1 + (hot ? 0.06 * Math.sin(age * 59 + k) * e : 0);
        ell(p, cx - sep, cyM, rM * f1 * pulse1, rM * tilt * f1 * pulse1, k === n2 ? ID : L); ell(p, cx + sep, cyM, rM * f1 * pulse2, rM * tilt * f1 * pulse2, k === n2 ? ID : L); }
      ellFill(p, cx, cyM, Math.max(1, rM - sep) * (0.6 + beat * 0.4), rM * tilt * 0.8, function (x2, y2) { return (x2 + y2) % 2 === 0 ? (hot ? R : K) : null; });
      if (v.type === 'TONG') for (k = 1; k <= 3; k++) ell(p, cx, cyM - k * 3, rM * (1 - k * 0.2), rM * tilt * 0.4, G, 3);
      break;
    }
    case 'CHIP': {
      // a stack of blocky plates; the arp lights them one after another
      var blk = big ? 3 : 1, plates = 4, cur = Math.floor(t * (6 + q[5] * 14)) % plates, rxB = W * 0.4, ryB = rxB * 0.22, baseB = oy + H * 0.78, spB = H * 0.15;
      shadow(p, cx, baseB + ryB + 2, rxB, ryB * 0.5, ID);
      for (k = 0; k < plates; k++) { var py = baseB - k * spB, lit = hot && k === cur, w2 = rxB * (1 - k * 0.12) * (0.5 + q[2]);
        for (y = -ryB; y <= ryB; y += blk + 1) for (x = -w2; x <= w2; x += blk + 1) { if ((x / w2) * (x / w2) + (y / ryB) * (y / ryB) > 1) continue; for (var yy3 = 0; yy3 < blk; yy3++) for (var xx3 = 0; xx3 < blk; xx3++) if (lit || (Math.round(x / (blk + 1)) + Math.round(y / (blk + 1))) % 2 === 0 || k === 0) p.set(cx + x + xx3, py + y + yy3, lit ? R : (k === 0 ? ID : K)); } ell(p, cx, py, w2 + 1, ryB + 1, k === 0 ? ID : G); }
      break;
    }
    case 'PING': {
      // a still surface: a drop falls, rings run outwards
      var rxP = W * 0.44, ryP = rxP * 0.3, cyP = oy + H * 0.6, dx0 = cx + rxP * (q[0] - 0.5) * 0.6;
      ell(p, cx, cyP, rxP, ryP, ID);
      for (y = cyP - ryP + 2; y < cyP + ryP; y += 3) for (x = cx - rxP; x < cx + rxP; x += 6) if (((x - cx) / rxP) * ((x - cx) / rxP) + ((y - cyP) / ryP) * ((y - cyP) / ryP) < 0.9) p.set(x + (y % 2) * 3, y, L);
      for (k = 0; k < 5; k++) { var rp = (age * (0.8 + q[0]) - k * 0.07) * rxP * 2.2; if (!hot || rp <= 0 || rp > rxP * 0.95) continue; ell(p, dx0, cyP, rp, rp * 0.3, k === 0 ? R : K, k > 1 ? 4 : 0); }
      var dropY = age < 0.05 ? cyP - (1 - age / 0.05) * H * 0.5 : (hot && age < 0.15 ? cyP - (0.15 - age) * H * 2 : -99), dsz = big ? 2 : 1;
      if (dropY > -50) for (y = -dsz; y <= dsz; y++) for (x = -dsz; x <= dsz; x++) p.set(dx0 + x, dropY + y, R);
      break;
    }
  }
}

// One tile per parameter: draws what it changes, red = its own part.
function tile(p, kind, val, v, t, e) {
  var W = p.w, H = p.h, K = C.ink, G = C.dim, L = C.lg, R = C.acc, x, y, k, mid = H / 2, prev = null, yy;
  p.clear();
  switch (kind) {
    case 'pitch': p.line(0, mid, W - 1, mid, L); for (x = 0; x < W; x++) { yy = mid - Math.sin(x / W * TAU * (1 + val * 9) + t * 2) * (H / 2 - 4) * (0.4 + 0.6 * e); if (prev !== null) { p.line(x - 1, prev, x, yy, R); p.line(x - 1, prev + 1, x, yy + 1, R); } prev = yy; } break;
    case 'decay': case 'damp': { var tau = 0.04 + val * 0.9; for (x = 0; x < W; x++) { yy = H - 3 - Math.exp(-(x / W) / tau) * (H - 6); for (y = Math.round(yy); y < H - 3; y++) hatch(p, x, y, K, 3, 1); if (prev !== null) p.line(x - 1, prev, x, yy, R); prev = yy; } var ex = Math.min(W - 2, Math.round(W * tau * 2.3)); p.line(ex, 3, ex, H - 3, R, 2); p.line(0, H - 3, W - 1, H - 3, K); break; }
    case 'sweep': case 'bend': for (y = 6; y < H - 3; y += 6) p.line(0, y, W - 1, y, L, 2); for (x = 0; x < W; x++) { var u = x / W, f = kind === 'bend' ? Math.exp(-u / 0.15) * val - (1 - Math.exp(-u / 0.4)) * val * 0.4 : Math.exp(-u / 0.12) * val; yy = H - 4 - (f * 0.8 + 0.1) * (H - 8); if (prev !== null) thick(p, x - 1, prev, x, yy, R); prev = yy; } break;
    case 'time': { var tx = 2 + val * (W - 6); for (x = 0; x < tx; x++) for (y = 2; y < H - 2; y++) p.set(x, y, L); for (x = 0; x < W; x++) { yy = H - 4 - Math.exp(-(x / W) / 0.15) * (H - 8); if (prev !== null) p.line(x - 1, prev, x, yy, K); prev = yy; } thick(p, tx, 2, tx, H - 3, R); break; }
    case 'hold': { var hx2 = 4 + val * W * 0.5; for (x = 0; x < W; x++) { yy = x < hx2 ? 5 : 5 + (1 - Math.exp(-(x - hx2) / (W * 0.2))) * (H - 10); for (y = Math.round(yy); y < H - 3; y++) p.set(x, y, L); p.set(x, yy, x < hx2 ? R : K); } thick(p, 4, 4, hx2, 4, R); break; }
    case 'drive': { var kk = 1 + val * val * 14; for (x = 0; x < W; x += 6) p.line(x, 2, x, H - 3, L, 2); p.line(0, mid, W - 1, mid, G); p.line(W * 0.25, H - 3, W * 0.75, 2, G, 3); for (x = 0; x < W; x++) { var s1 = x / W * 2 - 1; yy = mid - Math.tanh(kk * s1) / Math.tanh(kk) * (H / 2 - 4); if (prev !== null) thick(p, x - 1, prev, x, yy, R); prev = yy; } break; }
    case 'click': { p.line(6, mid, W - 1, mid, L); var ch = val * (H / 2 - 3); for (k = 5; k <= 8; k++) p.line(k, mid - ch, k, mid + ch * 0.6, R); for (x = 9; x < W; x++) { yy = mid - Math.sin(x * 0.3) * Math.exp(-(x - 9) / 20) * (H / 2 - 6); if (prev !== null) p.line(x - 1, prev, x, yy, K); prev = yy; } break; }
    case 'tone': { var cut = 4 + val * (W - 8); for (x = 0; x < W; x++) { var lvl = x < cut ? 1 - x / W * 0.3 : Math.max(0, (1 - x / W * 0.3) - (x - cut) / (W * 0.15)); yy = H - 3 - lvl * (H - 8); for (y = Math.round(yy); y < H - 3; y++) p.set(x, y, L); p.set(x, yy, K); } thick(p, cut, 2, cut, H - 3, R); break; }
    case 'noise': for (y = 2; y < H - 2; y++) for (x = 2; x < W - 2; x++) { var nn = Math.abs(nz(x * 131 + y * 17 + Math.floor(t * 15) * 7919)); if (nn < val * 0.55) p.set(x, y, nn < val * 0.1 ? R : K); } break;
    case 'pos': { var cxp = W / 2, cyp = mid; for (k = 2; k < 6; k++) p.ring(cxp, cyp, W * 0.3 * k / 6, H * 0.38 * k / 6, L); p.ring(cxp, cyp, W * 0.3, H * 0.38, K); p.ring(cxp, cyp, W * 0.3 + 1, H * 0.38 + 1, K); var sx = Math.round(cxp + W * 0.27 * val); for (y = -2; y <= 2; y++) for (x = -2; x <= 2; x++) p.set(sx + x, cyp + y, R); break; }
    case 'ratio': { var r1 = W * 0.2, r2 = r1 * (1 + val * 2.5); for (x = 0; x < W; x += 3) p.set(x, H - 3, G); thick(p, r1, H - 3, r1, 6, K); if (r2 < W) { p.line(r2, H - 3, r2, 10, R); p.line(r2 + 1, H - 3, r2 + 1, 10, R); } p.line(r1, 4, Math.min(W - 1, r2), 4, R, 2); break; }
    case 'index': { var c0 = W / 2; for (k = -6; k <= 6; k++) { var hh = Math.exp(-Math.abs(k) / (0.4 + val * 3)) * (H - 8), xx = Math.round(c0 + k * W * 0.07); for (y = Math.round(H - 3 - hh); y < H - 3; y++) { p.set(xx, y, k === 0 ? R : K); p.set(xx + 1, y, k === 0 ? R : K); } } p.line(0, H - 3, W - 1, H - 3, K); break; }
    case 'spread': { for (k = 0; k < 7; k++) { var xs = W / 2 + (k - 3) * (2 + val * W * 0.06); if (k === 3) thick(p, xs, 5, xs, H - 4, K); else p.line(xs, 5, xs, H - 4, R, 2); } break; }
    case 'width': { var per = W / 4; for (x = 0; x < W; x++) { var hi = (x % per) / per < val * 0.9 + 0.05; yy = hi ? 6 : H - 6; if (hi) for (y = 6; y < H - 6; y++) if ((x + y) % 2 === 0) p.set(x, y, R); p.set(x, yy, K); if (x % per < 1 || Math.abs((x % per) - (val * 0.9 + 0.05) * per) < 1) p.line(x, 6, x, H - 6, K); } break; }
    case 'arp': { var st = 2 + Math.round(val * 6), cur = Math.floor(t * 8) % st; for (k = 0; k < st; k++) { var x0 = Math.round(k * W / st), x1 = Math.round((k + 1) * W / st) - 2, y0 = H - 6 - (k % 3) * (H - 12) / 3; for (x = x0 + 1; x <= x1; x++) for (y = Math.round(y0); y < H - 3; y++) p.set(x, y, k === cur ? R : L); p.line(x0 + 1, y0, x1, y0, k === cur ? R : K); } break; }
    case 'gap': case 'count': { var nb = kind === 'count' ? 1 + Math.round(val * 6) : 4, g = kind === 'gap' ? 3 + val * W * 0.18 : W / 9; for (k = 0; k < nb; k++) { var bx = Math.round(6 + k * g); if (bx > W - 4) break; for (y = 6; y < H - 4; y++) for (x = bx; x < bx + 3; x++) p.set(x, y, k === nb - 1 ? R : K); } p.line(0, H - 4, W - 1, H - 4, K); break; }
    case 'shimmer': for (y = 2; y < H - 2; y++) for (x = 2; x < W - 2; x++) { var fr = (Math.hypot(x - W / 2, (y - mid) * 2) * (0.25 + val * 0.4) + t * 2) % 1; var fr2 = (Math.hypot(x - W / 2 - 5, (y - mid) * 2) * (0.25 + val * 0.4)) % 1; if (fr < 0.12) p.set(x, y, K); else if (fr2 < 0.1) p.set(x, y, val > 0.5 ? R : G); } break;
  }
  p.frame(0, 0, W, H, K);
}
// Tipping points: past ~85 % on a voice's MOD parameter its picture tips into a hidden state
// that joins two old ideas. Found once, a notch stays in the box.
var SECRETS = { DEEP: 'ORBIT', PULSE: 'ORBIT', BOOM: 'PLANET', SKIN: 'TIDE', CLAP: 'PUNCHCARD', SIX: 'COMPASS', CYM: 'SHATTER', METAL: 'TOLL', CHIP: 'LOOM', PING: 'RAIN' };
var SECRET_TEXT = { ORBIT: 'die Membran bekommt einen Ring und einen Mond: der Sweep kreist', PLANET: 'der Sub wird zum Planeten, sein Mond zieht am Pitch', TIDE: 'das Fell wird zur Wasserfläche, Gezeiten statt Knotenlinien', PUNCHCARD: 'jeder Klatscher stanzt ein Loch: die Karte ist das Pattern', COMPASS: 'die sechs Quadrate richten sich aus wie eine Kompassrose', SHATTER: 'das Becken zerspringt, die Splitter klingen weiter', TOLL: 'die Glocke läutet nach, Schallbögen wandern', LOOM: 'das Arpeggio webt: Kette und Schuss', RAIN: 'aus einem Tropfen wird Regen' };
function secretArt(p, v, age, ox, oy, W, H, t, big) {
  var K = C.ink, G = C.dim, R = C.acc, cx = ox + W / 2, k, x, y, s = Math.min(W, H);
  switch (v.m) {
    case 'DEEP': case 'PULSE': case 'BOOM': {
      var cy = oy + H * 0.56, rx = W * 0.49, ry = Math.max(2, H * 0.1);
      ell(p, cx, cy, rx, ry, K, v.m === 'BOOM' ? 0 : 4); ell(p, cx, cy, rx * 0.9, ry * 0.85, G, 3);
      var a = t * (0.8 + v.q[0]), mx = cx + Math.cos(a) * rx, my = cy + Math.sin(a) * ry, mr = big ? 3 : 1;
      if (Math.sin(a) > -0.2 || v.m === 'BOOM') for (y = -mr; y <= mr; y++) for (x = -mr; x <= mr; x++) if (x * x + y * y <= mr * mr + 1) p.set(mx + x, my + y, R);
      break;
    }
    case 'SKIN': {
      var ty = oy + H * 0.3, rr = W * 0.38;
      for (k = 0; k < 3; k++) { var f = ((t * 0.4 + k / 3) % 1); ell(p, cx + rr * 0.2, ty, rr * f, rr * f * 0.36, k === 0 ? R : G, 4); }
      for (x = -rr; x < rr; x += 3) p.set(cx + x, ty + Math.sin(x * 0.5 + t * 3) * 1.2, K);
      break;
    }
    case 'CLAP': {
      var cw = Math.max(1, Math.floor((W - 6) / 8)), x0 = ox + 3, y0 = oy + 3, rows = 2, cell = Math.max(2, cw);
      p.frame(x0 - 1, y0 - 1, cw * 8 + 2, cell * rows + 2, K);
      for (k = 0; k < 16; k++) { var hx3 = x0 + (k % 8) * cw, hy3 = y0 + Math.floor(k / 8) * cell; if (v.pat[k] === 'x') for (y = 0; y < cell - 1; y++) for (x = 0; x < cw - 1; x++) p.set(hx3 + x, hy3 + y, k === (Math.floor(t * 8) % 16) ? R : K); }
      break;
    }
    case 'SIX': {
      var cy6 = oy + H * 0.55, L6 = s * 0.42;
      for (k = 0; k < 8; k++) { var a6 = k / 8 * TAU - Math.PI / 2, len = L6 * (k % 2 ? 0.55 : 1); p.line(cx, cy6, cx + Math.cos(a6) * len, cy6 + Math.sin(a6) * len * 0.8, k === 0 ? R : K); }
      ell(p, cx, cy6, L6 * 0.25, L6 * 0.2, K);
      break;
    }
    case 'CYM': {
      var cyC = oy + H * 0.45, rC = W * 0.44;
      for (k = 0; k < 7; k++) { var aC = k / 7 * TAU + 0.4; p.line(cx, cyC, cx + Math.cos(aC) * rC, cyC + Math.sin(aC) * rC * 0.3, C.bg); p.line(cx + 1, cyC, cx + Math.cos(aC) * rC + 1, cyC + Math.sin(aC) * rC * 0.3, C.bg); }
      for (k = 0; k < (big ? 10 : 4); k++) { var aS = nz(k * 17) * Math.PI, dS = rC * (1.02 + ((t * 0.15 + Math.abs(nz(k * 3))) % 0.3)), sx = cx + Math.cos(aS) * dS, sy = cyC + Math.sin(aS) * dS * 0.3; p.line(sx, sy, sx + 2, sy + 1, k % 3 ? K : R); }
      break;
    }
    case 'METAL': {
      var bY = oy + H * 0.72;
      for (k = 1; k <= 3; k++) { var rA = s * (0.18 + k * 0.1 + ((t * 0.3) % 0.1)); for (var a2 = -0.9; a2 <= 0.9; a2 += 0.08) { p.set(cx - W * 0.32 - Math.cos(a2) * rA * 0.3, bY - H * 0.25 + Math.sin(a2) * rA, k === 1 ? R : G); p.set(cx + W * 0.32 + Math.cos(a2) * rA * 0.3, bY - H * 0.25 + Math.sin(a2) * rA, k === 1 ? R : G); } }
      break;
    }
    case 'CHIP': {
      var step = big ? 6 : 3, ph = Math.floor(t * 4);
      for (x = ox + 2; x < ox + W - 2; x += step) p.line(x, oy + 2, x, oy + H - 3, G);
      for (y = oy + 3, k = 0; y < oy + H - 3; y += step, k++) for (x = ox + 2; x < ox + W - 2; x++) if (Math.floor((x - ox) / step + k + ph) % 2 === 0) p.set(x, y, k % 4 === 0 ? R : K);
      break;
    }
    case 'PING': {
      for (k = 0; k < (big ? 14 : 5); k++) { var dx = ox + 2 + Math.abs(nz(k * 31)) * (W - 4), dy = oy + ((t * (0.6 + Math.abs(nz(k * 7)) * 0.6) + Math.abs(nz(k * 13))) % 1) * H * 0.55; p.line(dx, dy, dx, dy + (big ? 3 : 1), k % 4 ? K : R); }
      break;
    }
  }
}
LOOKS.blue = ['#a9b8d4', '#93a3c2', '#5f6f91', '#0b1440', '#aa0000'];
LOOKS.grey = ['#e6e6e6', '#c0c0c0', '#888888', '#000000', '#aa0000'];
LOOKS.lcd = ['#aeb89a', '#98a284', '#6b7460', '#1e2219', '#a3140e'];
var FX_KIND = { OFF: ['noise', 'noise'], DRIVE: ['drive', 'tone'], FUZZ: ['drive', 'width'], FOLD: ['drive', 'ratio'], CRUSH: ['width', 'tone'], COMB: ['pitch', 'decay'], RING: ['pitch', 'spread'], ECHO: ['time', 'decay'], XMOD: ['index', 'spread'] };
function pick(opts, v) { return Math.min(opts.length - 1, Math.floor(v * opts.length)); }
function lfoAt(shape, ph) { ph = ((ph % 1) + 1) % 1; if (shape === 0) return Math.sin(ph * TAU); if (shape === 1) return ph < 0.5 ? ph * 4 - 1 : 3 - ph * 4; if (shape === 2) return 1 - ph * 2; if (shape === 3) return ph < 0.5 ? 1 : -1; return nz(Math.floor(ph * 8) + 3); }
