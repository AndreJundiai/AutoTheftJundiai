// Roda a LÓGICA do jogo (o _frame inteiro, com o desenho final desligado) N vezes e mede:
// tempo por quadro de lógica e memória criada por quadro, por função (amostragem do heap via CDP).
const { chromium } = require('playwright');
(async () => {
  const N = +process.argv[2] || 600, TOP = +process.argv[3] || 30;
  const b = await chromium.launch({ args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--enable-precise-memory-info', '--js-flags=--min-semi-space-size=128 --max-semi-space-size=128 --expose-gc'] });
  const p = await b.newPage({ viewport: { width: 640, height: 360 } });
  p.on('pageerror', (e) => console.log('ERR', e.message));
  await p.addInitScript(() => { localStorage.setItem('quality', 'medio'); localStorage.removeItem('autotheft-save-v1'); });
  await p.goto((process.env.URL || 'http://localhost:5173') + '/?hora=12&mapa=teste');
  await p.waitForFunction(() => !document.querySelector('.tt-play')?.disabled, null, { timeout: 200000 });
  await p.click('.tt-play'); await p.waitForSelector('#title.intro'); await p.click('.tt-intro');
  await p.waitForFunction(() => !document.getElementById('title') && !window.game.paused, null, { timeout: 30000 });
  await p.waitForTimeout(5000);
  // congela o laço normal e desliga só o desenho final (o resto do quadro roda inteiro)
  await p.evaluate(() => {
    const g = window.game; g.hud.toast = () => {};
    g.renderer.setAnimationLoop(null);
    g.postfx.render = () => {}; g.frameTimer.getDelta = () => 1 / 60;
    g.input.down = (...k) => k.includes('KeyW');
    for (let i = 0; i < 120; i++) g._frame(); // aquece (JIT, spawns)
  });
  const cdp = await p.context().newCDPSession(p);
  // medida exata (sem amostragem): crescimento do heap em 100 quadros, sem coleta no meio (área nova grande)
  await cdp.send('HeapProfiler.collectGarbage');
  const exact = await p.evaluate(() => { const g = window.game, m0 = performance.memory.usedJSHeapSize; for (let i = 0; i < 100; i++) g._frame(); return (performance.memory.usedJSHeapSize - m0) / 100; });
  console.log(`EXATO: ${(exact / 1024).toFixed(1)} KB/quadro (crescimento do heap em 100 quadros, sem coleta)`);
  // memória exata de cada sistema: desliga um por vez e mede quanto o quadro deixa de criar
  const SYS = ['traffic.update', 'npc.update', 'hud.update', 'hud.minimap', 'hud.bubbles', 'sound.update', 'realCrowd.update', 'named.update', 'quests.update',
    'missions.update', 'rig.update', 'player.updateFoot', 'phys.step', 'particles.update', 'ground.update', 'domModel.update', 'domModel.draw', 'npc.draw', 'crowd.end',
    'cityEvents.update', 'bus.update', 'jobs.update', 'wanted.update', 'clock.update', 'rainFx.update', 'streamer.update', 'streamer.nearbyLights', 'streamer.nearbyLamps',
    'streamer.updateLOD', 'landmarks.update', 'prof.end', 'prof.mark', '_updateBlobs', '_shadowUpdate', '_nightLightsUpdate', 'npc.bubbles', '_prompt', 'skyDome.follow', 'quality.update', 'input.endFrame', 'touch.update'];
  const SYS2 = process.env.SYS ? process.env.SYS.split(',') : SYS;
  const res = await p.evaluate(async (SYS) => {
    const g = window.game, out = [];
    const exact = () => { const m0 = performance.memory.usedJSHeapSize; for (let i = 0; i < 150; i++) g._frame(); return (performance.memory.usedJSHeapSize - m0) / 150; };
    const gc = () => new Promise((r) => setTimeout(r, 50));
    for (let w = 0; w < 6; w++) exact(); // aquece bem o JIT antes de comparar
    window.gc?.(); await gc(); const base = exact();
    for (const path of SYS) {
      const parts = path.split('.'), key = parts.pop(), obj = parts.reduce((o, k) => o?.[k], g);
      if (!obj || typeof obj[key] !== 'function') continue;
      const orig = obj[key];
      obj[key] = key === 'nearbyLights' || key === 'nearbyLamps' || key === 'bubbles' ? () => [] : key === '_prompt' ? () => '' : () => {};
      window.gc?.(); await gc();
      const m = exact();
      obj[key] = orig;
      window.gc?.(); await gc();
      const b1 = exact();
      window.gc?.(); await gc();
      obj[key] = key === 'nearbyLights' || key === 'nearbyLamps' || key === 'bubbles' ? () => [] : key === '_prompt' ? () => '' : () => {};
      const m2 = exact();
      obj[key] = orig;
      window.gc?.(); await gc();
      const b2 = exact();
      out.push([path, (b1 + b2) / 2 - (m + m2) / 2, Math.abs(b1 - b2)]);
    }
    return { base, out };
  }, SYS2);
  console.log(`BASE ${(res.base / 1024).toFixed(1)} KB/quadro`);
  for (const [k, v, ruido] of res.out.sort((a, b) => b[1] - a[1])) console.log(`${(v / 1024).toFixed(1).padStart(7)} KB/q  ${k.padEnd(26)} (ruído ${(ruido / 1024).toFixed(1)})`);
  await cdp.send('HeapProfiler.enable');
  await cdp.send('HeapProfiler.collectGarbage');
  await cdp.send('HeapProfiler.startSampling', { samplingInterval: 256, includeObjectsCollectedByMinorGC: true, includeObjectsCollectedByMajorGC: true });
  const ms = await p.evaluate((N) => { const g = window.game, t = performance.now(); for (let i = 0; i < N; i++) g._frame(); return (performance.now() - t) / N; }, N);
  const { profile } = await cdp.send('HeapProfiler.stopSampling');
  const agg = new Map();
  const walk = (n, stack) => {
    const cf = n.callFrame, own = cf.url.includes('/src/');
    const k = `${cf.functionName || '(anon)'} ${cf.url.replace(/^.*\/(src|deps)\//, '').replace(/\?.*/, '')}:${cf.lineNumber + 1}`;
    // atribui a alocação ao quadro do JOGO mais próximo (para achar quem chamou o three.js)
    const owner = own ? k : stack;
    if (n.selfSize) agg.set(owner || k, (agg.get(owner || k) || 0) + n.selfSize);
    n.children.forEach((c) => walk(c, owner));
  };
  walk(profile.head, null);
  const total = [...agg.values()].reduce((a, b) => a + b, 0);
  const st = await p.evaluate(() => ({ peds: window.game.npc.active, cars: window.game.traffic.cars.filter((c) => c.active).length, named: window.game.named.live.size }));
  console.log(`lógica: ${ms.toFixed(2)} ms/quadro · memória criada: ${(total / N / 1024).toFixed(2)} KB/quadro · ${JSON.stringify(st)}`);
  for (const [k, v] of [...agg].sort((a, b) => b[1] - a[1]).slice(0, TOP)) console.log(`${(v / N).toFixed(0).padStart(7)} B/q  ${k}`);
  await b.close();
})();
