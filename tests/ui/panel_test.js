// Mouse tests of the front panel in a real browser, with real parameter data.
//   dvd-plugin-tests --preview full.json && node tests/ui/panel_test.js full.json [folder for pictures]
const { chromium } = require('playwright'), fs = require('fs'), path = require('path');
const full = JSON.parse(fs.readFileSync(process.argv[2], 'utf8')), out = process.argv[3], html = path.resolve(__dirname, '../../plugin/ui/index.html');
let failed = 0; const check = (ok, what, more) => { console.log((ok ? '  [ok] ' : '  [FAILED] ') + what + (ok || more === undefined ? '' : ' (' + more + ')')); if (!ok) failed++; };
(async () => {
  const b = await chromium.launch(), pg = await b.newPage({ viewport:{ width:1120, height:900 }, deviceScaleFactor:2 }), errors = [];
  pg.on('pageerror', e => errors.push(e.message));
  await pg.addInitScript(f => { window.SENT = []; const L = {}; window.HOST = L; window.__JUCE__ = { backend:{ emitEvent:(n, m) => SENT.push(JSON.parse(JSON.stringify(m))), addEventListener:(n, fn) => { L[n] = fn; } } }; window.FULL = f; }, full);
  await pg.goto('file://' + html); await pg.waitForTimeout(400); await pg.evaluate(() => HOST.full(FULL)); await pg.waitForTimeout(150);
  const shot = async n => { if (out) await pg.screenshot({ path:path.join(out, n + '.png') }); };
  const at = async (x, y) => pg.evaluate(([x, y]) => { const r = px.getBoundingClientRect(); return [r.left + x * r.width / W, r.top + y * r.height / H]; }, [x, y]);
  const spot = async find => { const h = await pg.evaluate(f => { const h = S.hits.filter(eval(f)).pop(); return h && [h.x + h.w / 2, h.y + h.h / 2]; }, find); if (!h) throw new Error('no zone ' + find); return at(...h); };
  const v = id => pg.evaluate(id => val(id), id), page = async (m, i) => { await pg.evaluate(([m, i]) => { S.mode = m; S.pg[m] = i; }, [m, i]); await pg.waitForTimeout(80); };
  const pull = async (pt, dx, dy, end = true) => { await pg.mouse.move(...pt); await pg.mouse.down(); await pg.mouse.move(pt[0] + dx / 2, pt[1] + dy / 2, { steps:6 }); await pg.mouse.move(pt[0] + dx, pt[1] + dy, { steps:6 }); await pg.waitForTimeout(60); if (end) { await pg.mouse.up(); await pg.waitForTimeout(400); } };
  // every knob and field of every page follows the mouse, does not jump on the press, and reaches the plugin in one gesture
  for (const [m, i] of [[0, 0], [0, 2], [0, 3], [0, 4], [0, 5], [2, 1]]) {
    await page(m, i); const pars = await pg.evaluate(() => S.hits.map((h, k) => [h, k]).filter(([h]) => h.t === 'par' && h.pid !== undefined).map(([h, k]) => ({ id:h.id, x:h.x + h.w / 2, y:h.y + h.h / 2, many:!!choices(h.id) }))); let bad = [];
    for (const q of pars) { const pt = await at(q.x, q.y); await pg.evaluate(id => { const r = RG[id]; PV[id] = r.min + (r.max - r.min) * .5; if (r.max - r.min > 2) PV[id] = Math.round(PV[id]); }, q.id); const v0 = await v(q.id);
      await pg.evaluate(() => { SENT.length = 0; }); await pg.mouse.move(...pt); await pg.mouse.down(); await pg.waitForTimeout(25); const v1 = await v(q.id); await pg.mouse.move(pt[0] + 45, pt[1], { steps:5 }); const v2 = await v(q.id); await pg.mouse.up(); await pg.waitForTimeout(30);
      const ops = await pg.evaluate(id => SENT.filter(m => m.id === id || (m.op === 'sets' && id in m.p)).map(m => m.op), q.id);
      if (v1 !== v0) bad.push(q.id + ' jumps'); if (!q.many && !(v2 > v0)) bad.push(q.id + ' stays at ' + v0); if (!q.many && (ops[0] !== 'begin' || ops[ops.length - 1] !== 'end' || !ops.includes('sets'))) bad.push(q.id + ' ' + ops); await pg.waitForTimeout(10); }
    check(pars.length > 0 && !bad.length, `page ${m}/${i}: ${pars.length} knobs and fields follow the mouse`, bad.join(', ')); }
  await page(0, 0);
  let pt = await spot(`h => h.id === 'v1_syn3' && h.h < 60`); const d0 = await v('v1_syn3'); await pull(pt, 0, -60, false); await shot('drag'); check(await v('v1_syn3') > d0, 'a knob also turns by pulling up'); await pg.mouse.up();
  await pg.waitForTimeout(400); await pg.mouse.click(...pt); await pg.waitForTimeout(60); await pg.mouse.click(...pt); await pg.waitForTimeout(60); check(await v('v1_syn3') === await pg.evaluate(() => defOf('v1_syn3')), 'double click = reset');
  pt = await spot(`h => h.id === 'master_drive'`); await pull(pt, 40, 0, false); await shot('drive'); check(await v('master_drive') > 0, 'the big knob turns MASTER DRIVE'); await pg.mouse.up();
  // TWIST: a key switches the mode on, the bar sets its depth, the TWIST key aims the big knob at it, DROP marks the pads it mutes
  pt = await spot(`h => h.t === 'twon' && h.k === 3`); await pg.mouse.click(...pt); await pg.waitForTimeout(80); check(await pg.evaluate(() => twM()) === 3, 'a TWIST key switches its mode on');
  await pg.evaluate(() => { PV.tw_d3 = 2; }); await pg.waitForTimeout(80); pt = await spot(`h => h.id === 'tw_d3' && !h.big`); let t0 = await v('tw_d3'); await pull(pt, 45, 0); check(await v('tw_d3') > t0, 'the TWIST bar sets the depth');
  pt = await spot(`h => h.t === 'kt' && h.i === 1`); await pg.mouse.click(...pt); await pg.waitForTimeout(80); pt = await spot(`h => h.id === 'tw_d3' && h.big`); t0 = await v('tw_d3'); await pull(pt, 40, 0); check(await v('tw_d3') > t0, 'the big knob turns the picked mode');
  await pg.evaluate(() => { PV.tw_mode = 5; PV.tw_d5 = 10; PV.tw_g5 = 15; PV.tw_alle = 1; }); await pg.waitForTimeout(80); check(await pg.evaluate(() => [...Array(12).keys()].filter(dropped).join()) === '3,4,5,6,7,8,9,10,11', 'DROP marks the pads it mutes'); await shot('drop'); await pg.evaluate(() => { PV.tw_mode = 0; S.kt = 0; });
  for (const id of ['life', 'dna']) { await pg.evaluate(id => { PV[id] = .3; }, id); await pg.waitForTimeout(60); await pull(await spot(`h => h.id === '${id}'`), 30, 0); check(await v(id) > .3, id.toUpperCase() + ' has its own knob'); }
  // keys 1 to 7, and a sentence for every parameter
  await page(0, 0); for (let k = 1; k <= 6; k++) { await pg.keyboard.press(String(k)); if (await pg.evaluate(() => S.pg[S.mode]) !== k - 1) check(false, 'key ' + k); } await pg.keyboard.press('7'); check(await pg.evaluate(() => S.mode === 2), 'keys 1 to 6 pick a page, 7 goes to MASTER'); await pg.keyboard.press('7'); check(await pg.evaluate(() => S.mode === 0), '7 again goes back');
  const dumb = await pg.evaluate(() => { const miss = new Set(), keep = PV.v1_machine; D.machines.forEach((m, k) => { PV.v1_machine = k; m.params.forEach((n, i) => { if (n && !explain('v1_syn' + (i + 1))) miss.add(m.id + '.' + n); }); }); PV.v1_machine = keep; Object.keys(RG).forEach(id => { if (!/_syn\d$|_machine$|_type$|^tw_g|^tw_(mode|on|x)|^pt_(src|dst|type)|master_mode|circuit_os|^osc|^seq|^sw|swing/.test(id) && !explain(id)) miss.add(id); }); return [...miss]; }); check(!dumb.length, 'every parameter is explained', dumb.slice(0, 20).join(' '));
  // let go outside the window: the next move without a button must not drag on
  pt = await spot(`h => h.id === 'v1_syn2' && h.h < 60`); await pg.mouse.move(...pt); await pg.mouse.down(); await pg.mouse.move(pt[0] + 10, pt[1]); await pg.evaluate(([x, y]) => px.dispatchEvent(new PointerEvent('pointermove', { clientX:x + 200, clientY:y, buttons:0 })), pt); check(await pg.evaluate(() => drag === null), 'a button let go outside ends the drag'); await pg.mouse.up();
  await page(0, 2); await pg.evaluate(() => { PV.v1_fx1t = 0; }); pt = await spot(`h => h.id === 'v1_fx1t' && h.h > 41 && h.w > 60`); await pg.mouse.click(...pt); await pg.waitForTimeout(60); check(await pg.evaluate(() => choiceIx('v1_fx1t')) === 1, 'a click on the FX picture = next effect');
  await pg.evaluate(() => { SENT.length = 0; }); pt = await spot(`h => h.t === 'kit' && h.i === 5`); await pg.mouse.click(...pt); await pg.waitForTimeout(330); await shot('kit'); check(await pg.evaluate(() => SENT.some(m => m.op === 'kit' && m.k === 5) && kitIx === 5), 'one click on the rail loads a kit');
  await pg.keyboard.press('ArrowRight'); await pg.waitForTimeout(60); check(await pg.evaluate(() => kitIx === 6), 'arrow keys change the kit'); await pg.waitForTimeout(1000); check(await pg.evaluate(() => S.kitFx === null), 'the loading picture ends');
  const n = await pg.evaluate(() => [HOV.length, S.hits.length]); await pg.waitForTimeout(1500); const n2 = await pg.evaluate(() => [HOV.length, S.hits.length]); check(n[0] === n2[0] && Math.abs(n[1] - n2[1]) < 5, 'the click zones do not pile up', n + ' -> ' + n2);
  await page(0, 4); pt = await spot(`h => h.id === 'v1_acut' && h.w > 60`); await pg.mouse.move(...pt); await pg.waitForTimeout(100); await shot('field');
  pt = await spot(`h => h.t === 'softm'`); await pg.mouse.click(...pt); await pg.waitForTimeout(150); await shot('flat'); pt = await spot(`h => h.t === 'par'`); check(!!pt, 'the flat mode has its fields');
  check(!errors.length, 'no script errors', errors.join('; ')); await b.close(); console.log(failed ? failed + ' FAILED' : 'all panel tests passed'); process.exit(failed ? 1 : 0);
})().catch(e => { console.error(e); process.exit(1); });
