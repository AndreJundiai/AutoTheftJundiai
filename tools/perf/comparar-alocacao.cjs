// Antes × depois no build de produção: lixo por quadro (exato, regime estável), tempo de lógica por quadro
// (CPU normal e 4× mais lenta) e pior quadro. O desenho final é desligado (o servidor não tem GPU).
const { chromium } = require('playwright');
async function run(url) {
  const b = await chromium.launch({ args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--enable-precise-memory-info', '--js-flags=--min-semi-space-size=128 --max-semi-space-size=128 --expose-gc'] });
  const p = await b.newPage({ viewport: { width: 640, height: 360 } });
  await p.addInitScript(() => { localStorage.setItem('quality', 'medio'); localStorage.removeItem('autotheft-save-v1'); });
  await p.goto(url + '/?hora=12&mapa=teste');
  await p.waitForFunction(() => !document.querySelector('.tt-play')?.disabled, null, { timeout: 200000 });
  await p.click('.tt-play'); await p.waitForSelector('#title.intro'); await p.click('.tt-intro');
  await p.waitForFunction(() => !document.getElementById('title') && !window.game.paused, null, { timeout: 30000 });
  await p.waitForTimeout(4000);
  const prep = () => p.evaluate(() => { const g = window.game; g.hud.toast = () => {}; g.renderer.setAnimationLoop(null); g.postfx.render = () => {}; g.frameTimer.getDelta = () => 1 / 60; g.input.down = (...k) => k.includes('KeyW'); for (let i = 0; i < 900; i++) g._frame(); });
  await prep();
  const meas = () => p.evaluate(() => {
    const g = window.game; gc();
    const m0 = performance.memory.usedJSHeapSize, t = [];
    for (let i = 0; i < 300; i++) { const a = performance.now(); g._frame(); t.push(performance.now() - a); }
    const kb = (performance.memory.usedJSHeapSize - m0) / 300 / 1024;
    t.sort((a, b) => a - b);
    return { kb, med: t[150], p99: t[296], max: t[299] };
  });
  const r = await meas();
  const cdp = await p.context().newCDPSession(p);
  await cdp.send('Emulation.setCPUThrottlingRate', { rate: 4 });
  const s = await meas();
  await b.close();
  return { kb: r.kb, med: r.med, p99: r.p99, max: r.max, med4: s.med, p99_4: s.p99, max4: s.max };
}
(async () => {
  const res = {};
  for (const [nome, url] of [['antes', 'http://localhost:4174'], ['depois', 'http://localhost:4173']]) {
    const runs = [];
    for (let k = 0; k < 3; k++) runs.push(await run(url));
    const med = (f) => runs.map((x) => x[f]).sort((a, b) => a - b)[1];
    res[nome] = Object.fromEntries(Object.keys(runs[0]).map((f) => [f, +med(f).toFixed(2)]));
    console.log(nome, JSON.stringify(res[nome]));
  }
})();
