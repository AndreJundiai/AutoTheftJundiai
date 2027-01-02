// O jogo COMPILADO para o navegador baixa o mapa e chega ao JOGAR? (a bateria do cpp/testes.sh roda no Linux e não vê o que só trava aqui:
// por exemplo, baixar pela thread principal, que no navegador nunca funciona)
//   node tools/navegador/mapa.cjs <pasta do site ou endereço> [segundos, padrão 300] [pasta das fotos]
// Sai com 0 quando o título mostra "está pronta"; com 1 se o prazo acabar, dizendo onde parou.
const { chromium, devices } = require('playwright'); const http = require('http'), fs = require('fs'), path = require('path');
const [ALVO, PRAZO = '300', FOTOS] = process.argv.slice(2);
const TIPO = { '.html': 'text/html', '.js': 'text/javascript', '.wasm': 'application/wasm', '.webmanifest': 'application/json', '.png': 'image/png' };
(async () => {
  if (!ALVO) throw new Error('falta a pasta ou o endereço');
  let url = ALVO, srv;
  if (!/^https?:/.test(ALVO)) {
    const raiz = path.resolve(ALVO);
    srv = http.createServer((q, r) => {
      const arq = path.join(raiz, decodeURIComponent(q.url.split('?')[0]).replace(/\/$/, '/index.html'));
      if (!arq.startsWith(raiz + path.sep) || !fs.existsSync(arq)) { r.writeHead(404); return r.end(); }
      r.writeHead(200, { 'Content-Type': TIPO[path.extname(arq)] || 'application/octet-stream', 'Content-Length': fs.statSync(arq).size, 'Cross-Origin-Opener-Policy': 'same-origin', 'Cross-Origin-Embedder-Policy': 'require-corp' });
      fs.createReadStream(arq).pipe(r);
    });
    await new Promise((ok) => srv.listen(0, ok)); url = `http://localhost:${srv.address().port}/`;
  }
  const b = await chromium.launch({ args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'] });
  const c = await b.newContext({ ...devices['iPhone 13 landscape'], deviceScaleFactor: 1 }), p = await c.newPage();
  p.on('pageerror', (e) => console.log('erro na página:', e.message));
  const t0 = Date.now(), seg = () => Math.round((Date.now() - t0) / 1000); let antes = '', bom = false;
  await p.goto(url);
  while (!bom && seg() < Number(PRAZO)) {
    await p.waitForTimeout(1000); const m = await p.evaluate(() => [parseInt(document.getElementById('mapa-barra').style.width) || 0, document.getElementById('mapa-texto').textContent]).catch(() => [0, '']), agora = m[1]; // o que o jogo conta à página (Plataforma::progresso), mesmo com a caixa escondida
    if (agora && agora !== antes) console.log(`${seg()} s · ${antes = agora}`);
    bom = m[0] === 100;
  }
  if (FOTOS) { fs.mkdirSync(FOTOS, { recursive: true }); await p.waitForTimeout(1500); await p.screenshot({ path: path.join(FOTOS, 'mapa.png') }); }
  console.log(bom ? `ok     mapa pronto em ${seg()} s` : `FALHOU o mapa não ficou pronto em ${PRAZO} s; parou em: ${antes || 'nada (o jogo não abriu)'}`);
  await b.close(); if (srv) srv.close(); process.exit(bom ? 0 : 1);
})().catch((e) => { console.log('FALHOU', e.message); process.exit(1); });
