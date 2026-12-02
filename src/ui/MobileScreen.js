import { isTouchDevice } from './TouchControls.js';

/**
 * Ajuste de tela no celular (principalmente no site do GitHub Pages):
 *  - celular em pé → aviso por cima de tudo pedindo para deitar o aparelho (o jogo pausa se estiver rodando);
 *  - ao tocar em JOGAR / NOVO JOGO → entra em tela cheia e trava na horizontal (onde o navegador permite:
 *    Android/Chrome; o pedido precisa vir de um toque, por isso fica no clique do botão);
 *  - iPhone/iPad (o Safari não tem tela cheia para páginas) → dica "Adicionar à Tela de Início";
 *  - botão ⛶ no canto para voltar à tela cheia se a pessoa sair dela.
 * Nada disso roda no computador. No APK (Capacitor) só o aviso de "deite o celular" vale.
 */
const ios = () => /iPhone|iPad|iPod/.test(navigator.userAgent) || (navigator.platform === 'MacIntel' && navigator.maxTouchPoints > 1);
const native = () => !!window.Capacitor?.isNativePlatform?.();
const installed = () => matchMedia('(display-mode: fullscreen), (display-mode: standalone)').matches || navigator.standalone === true;
const fsEl = () => document.fullscreenElement || document.webkitFullscreenElement;
const canFs = () => !!(document.documentElement.requestFullscreen || document.documentElement.webkitRequestFullscreen);

/** Tela cheia + horizontal. Chamar só dentro de um toque/clique (regra do navegador). */
export async function enterFullscreenLandscape() {
  if (native()) return;
  try {
    const de = document.documentElement;
    if (!fsEl()) await (de.requestFullscreen?.({ navigationUI: 'hide' }) ?? de.webkitRequestFullscreen?.());
  } catch { /* o navegador recusou: segue sem tela cheia */ }
  try { await screen.orientation?.lock?.('landscape'); } catch { /* sem trava de orientação (iPhone, navegador antigo) */ }
}

export function installMobileScreen() {
  if (!isTouchDevice()) return;
  const el = document.createElement('div');
  el.id = 'rotate';
  const dica = native() || installed() ? ''
    : ios() ? '<p class="ms-tip">Para jogar em tela cheia no iPhone: toque em <b>Compartilhar</b> <span class="ms-ico">⬆</span> e depois em <b>Adicionar à Tela de Início</b>.</p>'
    : canFs() ? '<button class="ms-full">⛶ TELA CHEIA DEITADO</button>' : '';
  el.innerHTML = `<div class="ms-box">
      <div class="ms-phone"><div></div></div>
      <h2>Deite o celular</h2>
      <p>Auto Theft Jundiaí é jogado com o celular na horizontal.<br>Gire a tela (e desligue a trava de rotação, se estiver ligada).</p>
      ${dica}
      <button class="ms-skip">continuar assim mesmo</button>
    </div>`;
  document.body.appendChild(el);
  const corner = document.createElement('button');
  corner.id = 'fs-btn'; corner.className = 'ms-full'; corner.textContent = '⛶'; corner.title = 'Tela cheia';
  document.body.appendChild(corner);

  let skipped = false;
  const portrait = matchMedia('(orientation: portrait)');
  const update = () => {
    const show = portrait.matches && !skipped;
    el.classList.toggle('show', show);
    if (show) { const g = window.game; if (g && !g.paused && !g.dead && g.pause) g.pause.show(); } // jogo rodando: pausa
    corner.classList.toggle('show', !native() && !installed() && canFs() && !fsEl() && !portrait.matches && !document.getElementById('title'));
  };
  portrait.addEventListener?.('change', update);
  addEventListener('resize', update);
  document.addEventListener('fullscreenchange', update);
  document.addEventListener('webkitfullscreenchange', update);
  setInterval(update, 1500); // a tela de título some sozinha: atualiza o botão ⛶ de vez em quando

  el.querySelector('.ms-skip').onclick = () => { skipped = true; update(); };
  // tela cheia ao tocar em JOGAR / NOVO JOGO / ⛶ (o clique é o "gesto do usuário" que o navegador exige)
  document.addEventListener('click', (e) => {
    if (e.target.closest?.('.tt-play, .tt-new, .ms-full')) enterFullscreenLandscape().then(update);
  }, true);
  update();
}
