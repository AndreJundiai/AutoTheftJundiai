import { LUGARES } from '../map/ImportantPlaces.js';
import { portraitURL } from '../npcs/Portraits.js';
// Menu de pausa: P / Esc (ao soltar o mouse) no PC, botão ⏸ no celular.
export class PauseMenu {
  constructor(game) {
    this.g = game;
    const el = (this.el = document.createElement('div'));
    el.id = 'pause';
    el.innerHTML = `<div class="pm-box"><h2>PAUSA</h2>
      <button data-a="resume">▶ CONTINUAR</button>
      <button data-a="quality"></button>
      <button data-a="sound"></button>
      <button data-a="quest">⭐ NOVA MISSÃO DE RUA (LUGARES REAIS)</button>
      <button data-a="guia"></button>
      <button data-a="people"></button>
      <button data-a="radio"></button>
      <button data-a="perf"></button>
      <button data-a="restart">↺ REINICIAR MISSÃO</button>
      <button data-a="title">⌂ SALVAR E VOLTAR AO TÍTULO</button>
      <small>Progresso salvo automaticamente</small></div>`;
    document.body.appendChild(el);
    el.addEventListener('click', (e) => { const a = e.target.dataset?.a; if (a) this[a](); });
  }
  get open() { return this.el.classList.contains('show'); }
  refresh() {
    const q = this.g.quality, s = this.g.sound;
    this.el.querySelector('[data-a=quality]').textContent = `⚙ GRÁFICOS: ${q.p.label.toUpperCase()}${q.auto ? ' (AUTO)' : ''}`;
    this.el.querySelector('[data-a=sound]').textContent = `🔊 SOM: ${s?.muted ? 'DESLIGADO' : 'LIGADO'}`;
    this.el.querySelector('[data-a=guia]').textContent = `🗺 GUIA DE JUNDIAÍ (${this.g.places?.visited.size || 0}/${this.g.places?.total || 0} VISITADOS)`;
    this.el.querySelector('[data-a=people]').textContent = `👥 PESSOAS QUE VOCÊ CONHECEU (${this.g.named?.met || 0})`;
    this.el.querySelector('[data-a=radio]').textContent = `📻 RÁDIO DO CARRO: ${s?.radioOn ? 'LIGADO' : 'DESLIGADO'}`;
    this.el.querySelector('[data-a=perf]').textContent = `📊 MEDIDOR DE DESEMPENHO: ${this.g.prof?.on ? 'LIGADO' : 'DESLIGADO'}`;
  }
  show() { if (this.g.paused) return; this.g.paused = true; this.g.menuPaused = true; this.refresh(); this.el.classList.add('show'); }
  resume() { this.el.classList.remove('show'); this.g.menuPaused = false; this.g.paused = false; this.g.frameTimer.getDelta(); }
  quality() { this.g.quality.cycle(); this.refresh(); }
  sound() { this.g.sound?.toggleMute(); this.refresh(); }
  quest() {
    const q = this.g.quests;
    if (q.active) { this.g.hud.toast('Termine a missão de rua atual primeiro', '#ffb347'); return; }
    const { quest, problems } = q.generate();
    if (!quest || problems.length) { this.g.hud.toast('Poucos lugares reais carregados por aqui — ande um pouco e tente de novo', '#ffb347'); return; }
    this.resume();
    q.accept(quest);
  }
  /** Guia de Jundiaí: lugares importantes, curiosidade de cada um e botão para marcar no GPS. */
  guia() {
    let el = document.getElementById('guia');
    const P = this.g.places;
    if (!el) {
      el = document.createElement('div'); el.id = 'guia'; el.className = 'atj-sheet'; document.body.appendChild(el);
      el.addEventListener('click', async (e) => {
        const b = e.target.closest?.('button'); if (!b) return;
        if (b.dataset.a === 'close') { el.classList.remove('show'); return; }
        const l = P.byId(b.dataset.gps); if (!l) return;
        b.disabled = true; b.textContent = 'procurando…';
        if (await P.gps(l)) { el.classList.remove('show'); this.resume(); } else { b.disabled = false; b.textContent = '📍 LEVAR O GPS'; }
      });
    }
    const esc = (t) => String(t).replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));
    P.scan();
    const me = this.g.player.pos;
    const cards = LUGARES.map((l) => {
      const p = P.pos.get(l.id), d = p ? `${(Math.hypot(p.x - me.x, p.z - me.z) / 1000).toFixed(1)} km` : 'ainda fora do mapa carregado';
      return `<div class="card${P.visited.has(l.id) ? ' ok' : ''}"><b>${esc(l.nome)}</b><span class="cat">${esc(l.categoria)} · ${d}${P.visited.has(l.id) ? ' · ✔ visitado' : ''}</span><p>${esc(l.texto)}</p><button data-gps="${l.id}">📍 LEVAR O GPS</button></div>`;
    }).join('');
    el.innerHTML = `<h2>🗺 Guia de Jundiaí</h2><div class="sub">${P.visited.size}/${P.total} lugares visitados · chegue perto de um lugar para ver a curiosidade · de táxi (T) também conta · textos: Prefeitura de Jundiaí e guias de turismo</div><div class="grid">${cards}</div><button data-a="close">FECHAR</button>`;
    el.classList.add('show');
  }
  /** Galeria com o rosto (Multiavatar) de cada NPC com quem você já conversou. */
  people() {
    let el = document.getElementById('people');
    if (!el) { el = document.createElement('div'); el.id = 'people'; document.body.appendChild(el); el.addEventListener('click', (e) => { if (e.target.dataset?.a === 'close') el.classList.remove('show'); }); }
    const list = (this.g.named?.known || []).slice(0, 120);
    const esc = (t) => String(t).replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));
    el.innerHTML = `<h2>👥 Pessoas que você conheceu</h2><div class="sub">${this.g.named?.met || 0} pessoas · aperte E perto de alguém com nome para conversar · Avatares: Multiavatar.com</div>
      <div class="grid">${list.map((k) => `<div class="card"><img loading="lazy" alt="" src="${portraitURL(k.id)}"><b>${esc(k.nome)}</b><span>${esc(k.papel)}</span><br><span>${k.vez} conversa${k.vez > 1 ? 's' : ''}</span></div>`).join('') || '<p>Ninguém ainda. Ande pela cidade e converse com as pessoas.</p>'}</div>
      <button data-a="close">FECHAR</button>`;
    el.classList.add('show');
  }
  radio() { this.g.sound?.toggleRadio(); this.refresh(); }
  perf() { this.g.prof?.toggle(); this.refresh(); }
  restart() { this.resume(); this.g.missions.fail('Reiniciada pelo jogador'); }
  title() { this.g.save(); location.reload(); }
}
