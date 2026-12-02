// ---------------------------------------------------------------------------------------------
// Voice artworks, second generation: compositions of squares, discs, rings and lines.
// Every machine has its own composition, every variant its own twist on it. The frame crops:
// shapes are drawn larger than the window, as if we look at a detail. Red = what moves now.
// ---------------------------------------------------------------------------------------------
var RING = false;
function dS(p, cx, cy, r, c, pat) {
  if (RING) { // a disc seen slightly from above: rings inside, a hatched shadow below
    var ry = r * 0.62;
    ellFill(p, cx, cy + ry * 0.9, r * 0.95, ry * 0.45, function (x, y) { return (x + y) % 4 === 0 ? C.lg : null; });
    if (c === C.bg) { ellFill(p, cx, cy, r, ry, function () { return C.bg; }); return; }
    for (var k = 0; k < 4; k++) { var f = 1 - k * 0.24; ell(p, cx, cy, r * f, ry * f, k % 2 ? C.dim : c); }
    if (pat === 0 || pat === undefined) ellFill(p, cx, cy, r * 0.16, ry * 0.16, function () { return C.ink; });
    return;
  } ellFill(p, cx, cy, r, r, function (x, y) { return !pat || (pat === 1 ? (x + y) % 2 === 0 : pat === 2 ? (x - y) % 3 === 0 : (x % 2 === 0 && y % 2 === 0)) ? c : null; }); }
function dE(p, cx, cy, rx, ry, c, pat) { ellFill(p, cx, cy, Math.max(0.5, rx), Math.max(0.5, ry), function (x, y) { return !pat || (pat === 1 ? (x + y) % 2 === 0 : (x - y) % 3 === 0) ? c : null; }); }
function rS(p, x0, y0, w, h, c, pat) {
  if (RING && w > 3 && h > 2) { // a block seen slightly from above: front face hatched, back edges as lines
    var dx = Math.max(1, Math.round(Math.min(w, h) * 0.35)), dy = -dx;
    p.line(x0, y0, x0 + dx, y0 + dy, C.dim); p.line(x0 + w, y0, x0 + w + dx, y0 + dy, C.dim); p.line(x0 + w, y0 + h, x0 + w + dx, y0 + h + dy, C.dim);
    p.line(x0 + dx, y0 + dy, x0 + w + dx, y0 + dy, C.dim); p.line(x0 + w + dx, y0 + dy, x0 + w + dx, y0 + h + dy, C.dim);
    for (var yy = Math.round(y0); yy < y0 + h; yy++) for (var xx = Math.round(x0); xx < x0 + w; xx++) if ((xx - yy) % 3 === 0) p.set(xx, yy, c);
    p.frame(Math.round(x0), Math.round(y0), Math.round(w), Math.round(h), c === C.acc ? C.acc : C.ink);
    return;
  } for (var y = Math.round(y0); y < y0 + h; y++) for (var x = Math.round(x0); x < x0 + w; x++) if (!pat || (pat === 1 ? (x + y) % 2 === 0 : pat === 2 ? (x - y) % 3 === 0 : (x % 2 === 0 && y % 2 === 0))) p.set(x, y, c); }
function rO(p, x0, y0, w, h, c, th) { for (var k = 0; k < (th || 1); k++) p.frame(Math.round(x0) + k, Math.round(y0) + k, Math.round(w) - 2 * k, Math.round(h) - 2 * k, c); }
function cO(p, cx, cy, r, c, th, dash) { if (RING) { for (var kk = 0; kk < (th || 1); kk++) ell(p, cx, cy, r - kk, (r - kk) * 0.62, c, dash); return; } for (var k = 0; k < (th || 1); k++) ell(p, cx, cy, r - k, r - k, c, dash); }
function decayVis(v) { var d = v.q[1]; if (v.m === 'CYM') return v.type === 'CHINA' ? 0.25 + d * 0.45 : v.type === 'CRASH' ? 0.6 + d * 1.2 : 0.5 + d * 1.0; return decayT(v); }

function art2(p, v, age, ox, oy, W, H, t, big) {
  var K = C.ink, G = C.dim, L = C.lg, R = C.acc, ID = hx(IDCOL[v.m] || '#000000'), q = v.q;
  var T = decayVis(v), e = Math.exp(-age / T), hot = age < T, fl = age < 0.035;
  var S = Math.min(Math.max(W, H), Math.min(W, H) * 1.7), cx = ox + W / 2, cy = oy + H / 2, th = big ? 2 : 1, k, x, y, a;
  switch (v.m) {
    case 'CIRC':
    case 'DEEP': {
      // a big disc low and left, a small square that clicks, a horizon that bends with the sweep
      var r = S * 0.46 * (1 + 0.12 * e * hot), dx = cx - S * 0.12, dy = cy + S * 0.22;
      dS(p, dx, dy, r, ID, 1); cO(p, dx, dy, r, ID, th);
      for (k = 1; k <= 3; k++) { var rr = r + ((age * (40 + q[0] * 60) + k * S * 0.12) % (S * 0.5)); if (hot && e > 0.1) cO(p, dx, dy, rr, k === 1 ? R : K, 1, k > 1 ? 3 : 0); }
      var hy = cy - S * 0.08 + q[2] * e * S * 0.18; p.line(ox, hy, ox + W, hy, K); if (big) p.line(ox, hy + 1, ox + W, hy + 1, K);
      var sq = S * (0.12 + q[6] * 0.1); rS(p, cx + S * 0.18, cy - S * 0.32, sq, sq, fl ? R : K);
      break;
    }
    case 'PULSE': {
      // a square frame with a disc inside; the hit is a hard flash of the square
      var s = S * 0.62, x0 = cx - s / 2, y0 = cy - s / 2 + S * 0.05;
      if (fl) rS(p, x0, y0, s, s, R, 1);
      rO(p, x0, y0, s, s, K, big ? 3 : 2);
      dS(p, cx, y0 + s / 2, s * 0.32 * (0.7 + 0.3 * e), ID);
      p.line(ox, y0 + s / 2, x0, y0 + s / 2, K); p.line(x0 + s, y0 + s / 2, ox + W, y0 + s / 2 - q[2] * e * S * 0.2, hot ? R : K);
      break;
    }
    case 'BOOM': {
      // a huge sun rising from below and slowly setting again
      var rise = hot ? e : 0, ry2 = cy + S * 0.55 - rise * S * 0.25;
      dS(p, cx, ry2, S * 0.55, ID, v.type === 'LONG' ? 2 : 1); cO(p, cx, ry2, S * 0.55, ID, th);
      p.line(ox, cy + S * 0.18, ox + W, cy + S * 0.18, K);
      for (k = 0; k < 3; k++) p.line(ox, cy + S * (0.26 + k * 0.08), ox + W, cy + S * (0.26 + k * 0.08), k === 0 && hot ? R : G, 2);
      rS(p, cx - S * 0.36, cy - S * 0.34, S * 0.08, S * 0.08, fl ? R : K);
      break;
    }
    case 'SKIN': {
      var hr = S * (v.type === 'BONGO' ? 0.24 : v.type === 'CONGA' ? 0.26 : 0.36), hx0 = cx, hy0 = cy - S * 0.06;
      if (v.type === 'TOM' || v.type === 'SNARE') rS(p, hx0 - hr, hy0, hr * 2, S * 0.6, ID, v.type === 'SNARE' ? 2 : 1);
      if (v.type === 'CONGA') { rS(p, hx0 - hr, hy0, hr * 2, S * 0.7, ID, 1); rO(p, hx0 - hr, hy0, hr * 2, S * 0.7, ID); }
      if (v.type === 'TIMPANI') dS(p, hx0, hy0 + hr * 0.3, hr * 1.25, ID, 1);
      if (v.type === 'BONGO') { dS(p, hx0 + hr * 1.3, hy0 + hr * 0.4, hr * 0.85, ID); cO(p, hx0 + hr * 1.3, hy0 + hr * 0.4, hr * 0.85, K, th); hx0 -= hr * 0.7; }
      dS(p, hx0, hy0, hr, C.bg); cO(p, hx0, hy0, hr, K, big ? 3 : 2);
      if (v.type === 'TABLA') { dS(p, hx0, hy0, hr * 0.3, K); cO(p, hx0, hy0, hr * 0.62, ID, th); }
      if (v.type === 'FRAME') for (k = 0; k < 6; k++) { a = k / 6 * TAU + 0.3; rS(p, hx0 + Math.cos(a) * hr * 1.25 - 1, hy0 + Math.sin(a) * hr * 1.25 - 1, big ? 4 : 2, big ? 4 : 2, hot && k === Math.floor(age * 30) % 6 ? R : ID); }
      if (v.type === 'SNARE') for (k = 0; k < 4; k++) { var zy = hy0 + hr + S * 0.08 + k * S * 0.06, jit = hot ? Math.round(Math.sin(age * 120 + k) * e * 3) : 0; for (x = hx0 - hr; x < hx0 + hr; x += 2) p.set(x, zy + ((x >> 1) % 2 ? 1 : -1) + jit, hot ? R : K); }
      var sx = hx0 + hr * (q[3] - 0.5) * 1.4;
      if (hot) for (k = 0; k < 3; k++) { var rp = ((age * (S * (1.5 + q[0] * 2))) + k * hr * 0.4) % (hr * 1.1); cO(p, sx, hy0, rp, k === 0 ? R : G, 1, k ? 3 : 0); }
      rS(p, sx - th, hy0 - th, th * 2 + 1, th * 2 + 1, R);
      break;
    }
    case 'CLAP': {
      // plates (bars) that slap together, then dust
      var n = v.type === 'SNAP' ? 1 : v.type === 'CROWD' ? 6 : 2 + Math.round(q[3] * 3), gap = (0.008 + q[2] * 0.02), bh = Math.max(2, S * 0.07), sp = S * 0.16;
      for (k = 0; k < n; k++) { var tk = age - k * gap, close = tk >= 0 ? Math.min(1, tk / 0.006) * Math.exp(-tk / 0.07) : 0, by = cy + S * 0.25 - k * sp * (1 - close * 0.7);
        var bw = S * (0.75 - k * 0.04); rS(p, cx - bw / 2 + (k % 2 ? S * 0.06 : 0), by, bw, bh, tk >= 0 && tk < 0.03 ? R : ID, k % 2 ? 1 : 0); }
      if (hot) for (k = 0; k < (big ? 50 : 12); k++) { var d = age * 2 + Math.abs(nz(k * 7)) * 0.3; p.set(cx + nz(k * 13) * d * S, cy - S * 0.1 - Math.abs(nz(k * 3)) * d * S * 0.8, k % 5 ? K : R); }
      rS(p, ox, cy + S * 0.25 + bh + 2, W, 1, K);
      break;
    }
    case 'SIX': {
      // two long bars (the plates) and six small squares (the six oscillators) that flicker
      var gapH = (v.type === 'OPEN' ? 0.22 : v.type === 'PEDAL' ? 0.1 : 0.05) * S + (hot ? Math.sin(age * 80) * e * S * 0.03 : 0), by0 = cy + S * 0.05;
      rS(p, ox, by0, W, Math.max(2, S * 0.06), ID); rS(p, ox, by0 - gapH - S * 0.06, W, Math.max(2, S * 0.06), hot && e > 0.3 ? R : ID, 1);
      for (k = 0; k < 6; k++) { var on = hot && nz(k * 31 + Math.floor(age * 60)) > 0.1 - e; var ss = Math.max(2, S * 0.07); rS(p, cx - S * 0.36 + k * S * 0.13, cy - S * 0.36, ss, ss, on ? R : K, on ? 0 : 3); }
      if (v.type === 'PEDAL') for (k = 0; k < S * 0.2; k++) p.line(cx - k, by0 + S * 0.12 + k, cx + k, by0 + S * 0.12 + k, G);
      if (v.type === 'OPEN') p.line(cx, by0 - gapH, cx, by0, K, 2);
      break;
    }
    case 'CYM': {
      // a large ring cropped by the frame, spokes that shimmer; bell = red disc; china = a jagged star
      var FY = RING ? 0.62 : 1, rc = S * (v.type === 'SPLASH' ? 0.38 : 0.62), ccx = cx + S * 0.12, ccy = cy + S * 0.18, rot = age < 0.18 ? Math.sin((0.18 - age) / 0.18 * Math.PI * 0.5) * (0.5 + q[4] * 0.6) : 0, sp2 = v.type === 'CHINA' ? 7 : v.type === 'CRASH' ? 12 : 9;
      if (v.type === 'CHINA') { var prev = null; for (k = 0; k <= sp2 * 2; k++) { a = k / (sp2 * 2) * TAU + rot; var rr2 = rc * (k % 2 ? 0.62 : 1) * (1 + (hot ? 0.06 * e : 0)); var X = ccx + Math.cos(a) * rr2, Y = ccy + Math.sin(a) * rr2 * 0.8; if (prev) { p.line(prev[0], prev[1], X, Y, hot && e > 0.4 ? R : ID); if (big) p.line(prev[0] + 1, prev[1], X + 1, Y, ID); } prev = [X, Y]; } }
      else { cO(p, ccx, ccy, rc, ID, big ? 3 : 2); dS(p, ccx, ccy, rc * 0.82, ID, 3); }
      for (k = 0; k < sp2; k++) { a = k / sp2 * TAU + rot; p.line(ccx + Math.cos(a) * rc * 0.2, ccy + Math.sin(a) * rc * 0.2 * FY, ccx + Math.cos(a) * rc * 0.95, ccy + Math.sin(a) * rc * 0.95 * FY, k === 0 && age < 0.18 ? R : G, k % 2 ? 2 : 0); }
      var bell = v.type === 'RIDE' || v.type === 'BELL', br = rc * (bell ? 0.2 + q[2] * 0.08 : 0.1); if (RING && bell) { dE(p, ccx, ccy - br * 0.2, br, br * 0.8, R); ell(p, ccx, ccy - br * 0.2, br, br * 0.8, C.ink); } else dS(p, ccx, ccy, br, bell ? R : K);
      if (hot && v.type === 'CRASH') for (k = 0; k < (big ? 40 : 10); k++) { a = nz(k * 11) * Math.PI; var dd = rc * (1.05 + age * 2 + Math.abs(nz(k * 5)) * 0.3); rS(p, ccx + Math.cos(a) * dd, ccy + Math.sin(a) * dd * 0.8 * FY, th + 1, th + 1, k % 4 ? K : R); }
      break;
    }
    case 'METAL': {
      // two circles that overlap; the overlap is where the metal rings; cowbell is a block, tick a grid
      var sep = S * (0.1 + q[2] * 0.12) * (1 + (hot ? 0.3 * Math.abs(Math.sin(age * 30)) * e : 0)), r3 = S * 0.3;
      if (v.type === 'COWBELL') { for (y = 0; y < S * 0.5; y++) { var w2 = S * (0.22 + y / S * 0.35); p.line(cx - w2, cy - S * 0.22 + y, cx + w2, cy - S * 0.22 + y, (y + Math.round(cx)) % 2 ? ID : C.bg); } rO(p, cx - S * 0.12, cy - S * 0.34, S * 0.24, S * 0.12, K, th); }
      else if (v.type === 'TICK') { for (k = 0; k < 9; k++) { var ts = S * 0.14; rS(p, cx - S * 0.3 + (k % 3) * S * 0.22, cy - S * 0.3 + Math.floor(k / 3) * S * 0.22, ts, ts, hot && k === Math.floor(age * 50) % 9 ? R : (k % 2 ? ID : K)); } }
      else { cO(p, cx - sep, cy, r3, ID, big ? 3 : 2); cO(p, cx + sep, cy, r3, K, big ? 3 : 2);
        ellFill(p, cx, cy, Math.max(1, r3 - sep), r3 * 0.85, function (x2, y2) { return (x2 + y2) % 2 === 0 ? (hot ? R : ID) : null; }); }
      if (v.type === 'TONG') for (k = 0; k < 2; k++) rS(p, cx - S * 0.2 + k * S * 0.32, cy - S * 0.45, S * 0.08, S * 0.9, k ? K : ID, k ? 0 : 1);
      break;
    }
    case 'CHIP': {
      // a grid of squares; the arp lights them one by one, the wave turns squares into discs
      var cols = 4, cell = S * 0.2, cur = Math.floor(t * (6 + q[5] * 14)) % (cols * cols), round = q[3] > 0.5;
      for (k = 0; k < cols * cols; k++) { var gx = cx - cell * 2 + (k % cols) * cell, gy = cy - cell * 2 + Math.floor(k / cols) * cell, lit = hot && k === cur, sz = cell * (0.4 + q[2] * 0.5);
        if (round) dS(p, gx + cell / 2, gy + cell / 2, sz / 2, lit ? R : (k % 3 ? K : ID), lit ? 0 : (k % 2 ? 0 : 3)); else rS(p, gx + (cell - sz) / 2, gy + (cell - sz) / 2, sz, sz, lit ? R : (k % 3 ? K : ID), lit ? 0 : (k % 2 ? 0 : 3)); }
      break;
    }
    case 'PING': {
      // a dot and the rings it leaves; noise = a field of grains, sine = one clean ring
      var px = cx + (q[0] - 0.5) * S * 0.3;
      p.line(ox, cy + S * 0.2, ox + W, cy + S * 0.2, G, 2);
      if (hot) for (k = 0; k < 4; k++) { var rp2 = (age * S * 1.4 - k * S * 0.12); if (rp2 > 0) cO(p, px, cy, rp2, k === 0 ? R : K, 1, k > 1 ? 3 : 0); }
      dS(p, px, cy, S * (0.06 + 0.06 * e), fl ? R : ID);
      break;
    }
    default: rO(p, cx - S * 0.25, cy - S * 0.25, S * 0.5, S * 0.5, G, 1);
  }
}

// the mix: abstract compositions, drawn with the old technique (rings, hatched shadows, blocks seen from above)
function art3(p, v, age, ox, oy, W, H, t, big) { RING = true; try { art2(p, v, age, ox, oy, W, H, t, big); } finally { RING = false; } }
// the snare: the original drawing plus a stick that really comes down on the head
function snareStick(p, v, age, ox, oy, W, H, t, big) {
  art(p, v, age, ox, oy, W, H, t, big);
  var rxS = W * 0.42, topY = oy + H * 0.28, cx = ox + W / 2, sx = cx + rxS * (v.q[3] * 0.8);
  var lift = age < 0.02 ? 0 : Math.min(1, (age - 0.02) / 0.2), tipY = topY - lift * H * 0.16, tipX = sx + lift * W * 0.1;
  var bx = ox + W * 1.1, by = oy + H * 0.62 - lift * H * 0.1;
  // the stick sits in front of the drum: a light outline so it reads over the dark rings, a dark core
  for (var tk = -2; tk <= 2; tk++) p.line(bx, by + tk, tipX, tipY + tk, C.bg);
  for (var tk2 = -1; tk2 <= 0; tk2++) p.line(bx, by + tk2, tipX, tipY + tk2, C.ink);
  var bead = big ? 2 : 1; for (var y = -bead; y <= bead; y++) for (var x = -bead; x <= bead; x++) p.set(tipX + x, tipY + y, age < 0.05 ? C.acc : C.ink);
  if (age < 0.05) for (var k = 0; k < 6; k++) { var a = k / 6 * TAU; p.line(sx + Math.cos(a) * 3, topY + Math.sin(a) * 1.5, sx + Math.cos(a) * (6 + (big ? 6 : 2)), topY + Math.sin(a) * (3 + (big ? 3 : 1)), C.acc); }
}
// which drawing each machine / variant uses (decided case by case)
var ARTCHOICE = { DEEP: 'mix', PULSE: 'mix', BOOM: 'mix', SKIN: 'mix', 'SKIN SNARE': 'stick', CLAP: 'mix', SIX: 'abstract', CYM: 'mix', 'CYM RIDE': 'old', METAL: 'mix', CHIP: 'mix', PING: 'mix' };
// SAMPLE: the waveform of the loaded file, mirrored around the middle; without a file a drop hint
function smplArt(p, v, age, ox, oy, W, H, t) {
  var s = D && D.samples && D.samples[v.i], pk = s && s.peaks, mid = oy + H / 2, x, y;
  if (!pk || !pk.length) { for (x = ox + 2; x < ox + W - 2; x += 3) { p.set(x, oy + 2, C.dim); p.set(x, oy + H - 3, C.dim); } for (y = 0; y < H * 0.3; y++) { p.set(ox + W / 2, oy + H * 0.25 + y, C.ink); } for (x = -3; x <= 3; x++) p.set(ox + W / 2 + x, oy + H * 0.55 - Math.abs(x), C.ink); return; }
  var head = Math.min(1, age * 1.5);
  for (x = 0; x < W; x++) { var a = pk[Math.min(pk.length - 1, Math.floor(x / W * pk.length))] * (H / 2 - 2); for (y = -a; y <= a; y++) p.set(ox + x, mid + y, x / W < head ? C.acc : C.ink); }
}
function artFor(p, v, age, ox, oy, W, H, t, big) {
  if (v.m === 'SMPL') { smplArt(p, v, age, ox, oy, W, H, t); return; }
  var c = ARTCHOICE[v.m + ' ' + v.type] || ARTCHOICE[v.m] || 'mix';
  if (c === 'stick') snareStick(p, v, age, ox + (W - Math.min(W, H * 1.6)) / 2, oy, Math.min(W, H * 1.6), H, t, big);
  else if (c === 'abstract') art2(p, v, age, ox, oy, W, H, t, big);
  else if (c === 'old') art(p, v, age, ox, oy, W, H, t, big);
  else art3(p, v, age, ox, oy, W, H, t, big);
}

