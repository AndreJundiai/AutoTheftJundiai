// Página de abertura do jogo no navegador: cada jeito de NÃO abrir tem de dizer o motivo e deixar um caminho que funciona.
//   node tools/navegador/abertura.cjs [pasta das fotos] [pasta com atj.js/.wasm/.data de verdade]
// Sem a segunda pasta usa um jogo de mentira (só a página é testada). Leva menos de um minuto.
const { chromium } = require('playwright'); const http = require('http'), fs = require('fs'), path = require('path');
const [FOTOS, JOGO] = process.argv.slice(2), WEB = path.join(__dirname, '../../cpp/web');
const TIPO = { '.html': 'text/html', '.js': 'text/javascript', '.wasm': 'application/wasm', '.webmanifest': 'application/json', '.png': 'image/png' };
// jogo de mentira: "carrega" por 3 s, abre e conta o mapa chegando
const FALSO = `REMOTE={"remote_package_size": 64}; (async()=>{const M=window.Module;M.setStatus('x (10/64)');
  const d=M.getPreloadedPackage('atj.data',64);if(!d){const r=await fetch('atj.data?v=');if(!r.ok)throw new Error('atj.data '+r.status);}
  setTimeout(()=>{M.postRun.forEach((f)=>f());M.atjProgresso(37,'Carregando as ruas de Jundiaí');},3000);})(); var FS={syncfs:(a,b)=>b&&b()};`;
let quebra = {}; // arquivo -> código (0 = derruba a conexão)
const srv = http.createServer((q, r) => {
  const nome = q.url.split('?')[0].slice(1) || 'index.html', isolada = quebra.isolada !== false;
  if (nome in quebra) { if (!quebra[nome]) return q.socket.destroy(); r.writeHead(quebra[nome]); return r.end(); }
  const cab = { 'Content-Type': TIPO[path.extname(nome)] || 'application/octet-stream', ...(isolada ? { 'Cross-Origin-Opener-Policy': 'same-origin', 'Cross-Origin-Embedder-Policy': 'require-corp' } : {}) };
  const arq = [path.join(WEB, nome), JOGO && path.join(JOGO, nome)].find((a) => a && fs.existsSync(a));
  if (arq) { r.writeHead(200, cab); return fs.createReadStream(arq).pipe(r); }
  if (nome === 'atj.js') { r.writeHead(200, cab); return r.end(FALSO); }
  if (nome === 'atj.data') { r.writeHead(200, cab); return r.end(Buffer.alloc(64)); }
  r.writeHead(404); r.end();
});
let falhas = 0; const conf = (nome, ok, extra = '') => { if (!ok) falhas++; console.log(`${ok ? 'ok    ' : 'FALHOU'} ${nome}${extra ? ' · ' + extra : ''}`); };
const PC = { viewport: { width: 1280, height: 720 } }, EM_PE = { viewport: { width: 390, height: 844 }, isMobile: true, hasTouch: true, userAgent: 'Mozilla/5.0 (Linux; Android 13; Aparelho) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/140.0.0.0 Mobile Safari/537.36' };
const ZAP = { ...EM_PE, userAgent: EM_PE.userAgent.replace('Aparelho', 'Aparelho; wv') + ' WhatsApp/2.25' };
(async () => {
  await new Promise((ok) => srv.listen(0, ok)); const URL_ = `http://localhost:${srv.address().port}/`;
  const b = await chromium.launch({ args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'] });
  /** Abre a página num aparelho novo, com `antes` rodando antes de tudo, e devolve o que está escrito. */
  const abre = async (opc, antes, espera = 2500) => {
    const c = await b.newContext(opc), p = await c.newPage(); if (antes) await p.addInitScript(antes); await p.goto(URL_); await p.waitForTimeout(espera);
    return { c, p, ve: () => p.evaluate(() => { const v = (i) => { const e = document.getElementById(i); return !!e && e.checkVisibility() && e.getBoundingClientRect().height > 0; }; const t = (i) => v(i) ? document.getElementById(i).textContent : '';
      return { estado: t('estado'), motivo: t('motivo'), denovo: v('de-novo'), copiar: v('copiar'), abrir: v('abrir'), link: v('link'), mapa: t('mapa-texto'), carga: v('carga'), texto: document.body.innerText, alvos: [...document.querySelectorAll('#ajuda button, #ajuda a, .rodape a')].filter((e) => e.checkVisibility()).every((e) => e.getBoundingClientRect().height >= 40), fora: document.documentElement.scrollWidth > innerWidth }; }) };
  };
  const foto = (p, n) => FOTOS && p.screenshot({ path: path.join(FOTOS, n + '.png') });
  const erro = async (nome, opc, antes, motivo, arq, espera) => { const a = await abre(opc, antes, espera), v = await a.ve(); conf(nome, motivo.test(v.motivo) && v.denovo && v.copiar && v.alvos && !v.fora, v.motivo || v.estado); await foto(a.p, arq); return a; };

  { const a = await abre(PC, null, 1500), v = await a.ve(); conf('computador: nome, comandos e progresso enquanto baixa', /Resenha Jundiaí/.test(v.texto) && /W A S D/.test(v.texto) && v.carga, v.estado); await foto(a.p, 'pc'); await a.c.close(); }
  { const a = await abre(EM_PE, null, 1500), v = await a.ve(); conf('celular em pé: nome, toques e o que está baixando', /Resenha Jundiaí/.test(v.texto) && /Lado esquerdo/.test(v.texto) && v.carga && v.estado !== '' && !v.fora, v.estado); await foto(a.p, 'em-pe-baixando');
    if (!JOGO) { await a.p.waitForTimeout(3000); const w = await a.ve(); conf('celular em pé: depois de abrir, mostra o mapa chegando', !w.carga && /37% · Carregando as ruas/.test(w.mapa), w.mapa); await foto(a.p, 'em-pe-mapa'); } await a.c.close(); }
  await (await erro('sem WebGL 2', PC, () => { const g = HTMLCanvasElement.prototype.getContext; HTMLCanvasElement.prototype.getContext = function (t, o) { return t === 'webgl2' ? null : g.call(this, t, o); }; }, /WebGL 2/, 'sem-webgl')).c.close();
  quebra = { isolada: false };
  await (await erro('service worker recusado (aba anônima)', EM_PE, () => { navigator.serviceWorker.register = () => Promise.reject(new DOMException('não', 'SecurityError')); }, /SecurityError/, 'anonima')).c.close();
  await (await erro('armazenamento bloqueado', PC, () => { Object.defineProperty(window, 'sessionStorage', { get() { throw new DOMException('não', 'SecurityError'); } }); }, /armazenamento bloqueado/, 'bloqueado')).c.close();
  { const a = await erro('dentro do WhatsApp', ZAP, () => { navigator.serviceWorker.register = () => Promise.reject(new DOMException('não', 'SecurityError')); navigator.clipboard.writeText = () => Promise.reject(new Error('não')); }, /SecurityError/, 'whatsapp');
    await a.p.evaluate(() => { const l = document.getElementById('abrir'); l.addEventListener('click', (e) => e.preventDefault()); l.click(); }); await a.p.waitForTimeout(2200); const v = await a.ve();
    conf('o botão do Chrome não abriu: manda copiar o link e mostra ele', !v.abrir && v.link && /Copiar o link/.test(v.estado), v.estado); await a.p.click('#copiar'); await a.p.waitForTimeout(200); conf('cópia proibida: ensina a copiar do texto', /Segure o dedo/.test((await a.ve()).texto)); await foto(a.p, 'intent'); await a.c.close(); }
  for (const [nome, q, re] of [['o jogo não baixou (erro 503)', { 'atj.js': 503 }, /atj\.js: o servidor respondeu 503/], ['os dados não baixaram (conexão caiu)', { 'atj.data': 0 }, /atj\.data: o servidor não respondeu/]]) {
    quebra = q; const a = await erro(nome, PC, null, re, 'download', 3000); quebra = {}; await a.p.click('#de-novo'); await a.p.waitForTimeout(1500); const v = await a.ve(); conf('  Tentar novamente recomeça e baixa', !v.motivo && !v.denovo, v.estado); await a.c.close();
  }
  await b.close(); srv.close(); console.log(falhas ? 'REPROVADO' : 'APROVADO'); process.exit(falhas ? 1 : 0);
})();
