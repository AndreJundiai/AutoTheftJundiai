import maplibregl from 'maplibre-gl';
import 'maplibre-gl/dist/maplibre-gl.css';
import { CONFIG } from '../config.js';
import { hyp } from '../core/math.js';

const $ = (id) => document.getElementById(id);

// HUD mínimo: objetivo, timer, vida, estrelas, velocímetro, telefone, balões e minimapa.
// Minimapa = MapLibre GL (tiles vetoriais OpenFreeMap) + canvas por cima com marcadores dinâmicos.
// Se os tiles não carregarem, o canvas desenha as ruas a partir do grafo do OSM.
export class HUD {
  constructor(proj) {
    this.proj = proj;
    this.cache = {};
    this.mm = $('mm-canvas').getContext('2d');
    this.mapOk = false;
    this.mpp = (156543.03392 * Math.cos((proj.lat0 * Math.PI) / 180)) / 2 ** 16; // metros por pixel CSS no zoom 16
    try {
      this.map = new maplibregl.Map({
        container: 'mm-map', style: CONFIG.minimapStyle, center: proj.toLonLat(0, 0), zoom: 16,
        interactive: false, attributionControl: false, fadeDuration: 0,
      });
      this.map.on('load', () => { this.mapOk = true; });
      this.map.on('error', () => {});
    } catch { this.map = null; }
    this.bubbleEls = Array.from({ length: 8 }, () => $('bubbles').appendChild(document.createElement('div')));
    this.toastT = 0;
    this.callT = 0;
  }

  _set(id, prop, val) {
    const C = (this.cache[prop] ??= {}); // cache por propriedade → por id (sem montar a chave "id+prop" a cada chamada)
    if (C[id] === val) return;
    C[id] = val;
    const el = $(id);
    if (prop === 'html') el.innerHTML = val; else if (prop === 'text') el.textContent = val; else el.style[prop] = val;
  }

  toast(text, color = '#fff') {
    const t = $('toast');
    t.textContent = text;
    t.style.color = color;
    t.style.opacity = 1;
    this.toastT = 3.2;
  }

  call(from, text, talk = false, face = null) {
    $('call').classList.toggle('talk', talk); // conversa cara a cara (💬) em vez de ligação (📞)
    let img = $('call').querySelector('img.face');
    if (!img) { img = document.createElement('img'); img.className = 'face'; img.alt = ''; $('call').prepend(img); }
    img.style.display = face ? '' : 'none';
    if (face) img.src = face;
    $('call').querySelector('.from').textContent = from;
    $('call').querySelector('.text').textContent = text;
    $('call').classList.add('show');
    this.callT = 7;
  }

  /** Compatível: temporizadores + conteúdo no mesmo quadro. */
  update(dt, s) { this.tick(dt); this.content(s); }

  /** Temporizadores do aviso e da ligação (todo quadro, sem alocação). */
  tick(dt) {
    if (this.toastT > 0 && (this.toastT -= dt) <= 0) $('toast').style.opacity = 0;
    if (this.callT > 0 && (this.callT -= dt) <= 0) $('call').classList.remove('show');
  }

  /** Textos e números do HUD. O jogo chama 10×/s (não 60): os textos montados aqui são o único lixo do HUD. */
  content(s) {
    this._set('mission-title', 'text', s.title);
    this._set('objective', 'text', s.objective);
    this._set('timer', 'text', s.timer != null ? `${Math.floor(s.timer / 60)}:${String(Math.floor(s.timer % 60)).padStart(2, '0')}` : '');
    this._set('search', 'text', s.search ? `Em busca · ${s.search}s` : '');
    if (this._stars !== s.stars) { this._stars = s.stars; this._set('stars', 'html', [1, 2, 3].map((i) => `<span class="${i <= s.stars ? 'on' : 'off'}">★</span>`).join('')); }
    this._set('health-bar', 'width', `${Math.max(0, s.health)}%`);
    this._set('briefcase', 'display', s.briefcase ? 'block' : 'none');
    this._set('groceries', 'display', s.groceries ? 'block' : 'none');
    this._set('money', 'text', `R$ ${(s.money ?? 0).toFixed(2).replace('.', ',')}`);
    this._set('speed', 'html', s.speed != null ? `<small class="gear">${s.gear < 0 ? 'R' : 'D' + s.gear}</small> ${s.speed}<small> km/h</small><i class="rev"><b style="width:${Math.round(s.rpm / 68)}%"></b></i>` : '');
    this._set('street', 'text', s.street);
    this._set('clock', 'text', s.clock || '');
    this._set('job', 'text', s.job || '');
    this._set('job', 'display', s.job ? 'block' : 'none');
    this._set('perf', 'text', s.perf || '');
    this._set('prompt', 'text', s.prompt);
    this._set('prompt', 'display', s.prompt ? 'block' : 'none');
  }

  /**
   * Balões de fala dos pedestres mais perto (até 35 m). Sem alocação por quadro: lê os pedestres direto,
   * escolhe os K mais perto num vetor fixo (inserção ordenada) e só troca o texto quando ele muda.
   * @param npc NPCController (peds[0..active) e statics) · @param hAt altura do terreno (x, z)
   */
  bubbles(npc, camera, hAt) {
    const v = (this._v ??= camera.position.clone()), els = this.bubbleEls, K = els.length;
    const sel = (this._bsel ??= []), sd = (this._bsd ??= new Float64Array(Math.max(1, K)));
    const cx = camera.position.x, cz = camera.position.z, P = npc.peds, nA = npc.active, S = npc.statics;
    sel.length = 0;
    for (let i = 0, n = nA + S.length; i < n; i++) {
      const p = i < nA ? P[i] : S[i - nA];
      if (!p.bubble) continue;
      const d = hyp(p.pos.x - cx, p.pos.z - cz);
      if (d >= 35 || (sel.length === K && d >= sd[K - 1])) continue;
      let k = sel.length < K ? sel.length : K - 1;
      if (sel.length < K) sel.push(p);
      while (k > 0 && sd[k - 1] > d) { sd[k] = sd[k - 1]; sel[k] = sel[k - 1]; k--; }
      sd[k] = d; sel[k] = p;
    }
    for (let k = 0; k < K; k++) {
      const el = els[k], p = sel[k];
      if (p) {
        const x = p.pos.x, z = p.pos.z;
        v.set(x, 2.2 + hAt(x, z), z).project(camera);
        if (v.z < 1 && Math.abs(v.x) < 1.1 && Math.abs(v.y) < 1.1) {
          if (el._on !== true) { el.style.display = 'block'; el._on = true; }
          el.style.transform = `translate(${(((v.x + 1) / 2) * innerWidth) | 0}px, ${(((1 - v.y) / 2) * innerHeight) | 0}px) translate(-50%, -100%)`;
          if (el._txt !== p.bubble) { el.textContent = p.bubble; el._txt = p.bubble; }
          continue;
        }
      }
      if (el._on !== false) { el.style.display = 'none'; el._on = false; }
    }
  }

  // yaw da câmera define a rotação; markers: [{x,z,color,r,edge}]
  minimap(px, pz, yaw, heading, markers, graph) {
    const c = this.mm, W = 440, C = W / 2, k = 2 / this.mpp;
    const fx = -Math.sin(yaw), fz = -Math.cos(yaw), rx = Math.cos(yaw), rz = -Math.sin(yaw);
    // mundo → tela do minimapa sem criar arrays (antes: um array novo por ponto desenhado)
    const sx = (x, z) => C + ((x - px) * rx + (z - pz) * rz) * k, sy = (x, z) => C - ((x - px) * fx + (z - pz) * fz) * k;
    const bearing = (-yaw * 180) / Math.PI;
    if (this.map && this.mapOk) this.map.jumpTo({ center: this.proj.toLonLat(px, pz), bearing });
    c.clearRect(0, 0, W, W);
    if (!this.mapOk) {
      c.fillStyle = '#1d2a1f';
      c.fillRect(0, 0, W, W);
      c.strokeStyle = '#5d6470';
      c.lineWidth = 7;
      c.beginPath();
      const near = graph.nodesNear(px, pz, 300, (this._mmNodes ??= []));
      for (let i = 0; i < near.length; i++) {
        const n = near[i], E = n.edges;
        for (let j = 0; j < E.length; j++) {
          const e = E[j];
          if (typeof e.to === typeof n.id ? e.to < n.id : String(e.to) < String(n.id)) continue; // cada rua uma vez só
          const m = graph.get(e.to);
          c.moveTo(sx(n.x, n.z), sy(n.x, n.z)); c.lineTo(sx(m.x, m.z), sy(m.x, m.z));
        }
      }
      c.stroke();
    }
    for (const m of markers) {
      let x = sx(m.x, m.z), y = sy(m.x, m.z);
      const dx = x - C, dy = y - C, d = hyp(dx, dy), R = C - 14;
      if (d > R) { if (!m.edge) continue; x = C + (dx / d) * R; y = C + (dy / d) * R; }
      c.beginPath();
      c.arc(x, y, m.r || 7, 0, Math.PI * 2);
      c.fillStyle = m.color;
      c.fill();
      c.lineWidth = 2;
      c.strokeStyle = '#000a';
      c.stroke();
    }
    const comp = Math.atan2(Math.sin(heading), -Math.cos(heading)) * (180 / Math.PI);
    this._set('mm-player', 'transform', `rotate(${(comp - bearing).toFixed(1)}deg)`);
  }
}
