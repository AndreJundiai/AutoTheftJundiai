import * as THREE from 'three';
import { generateQuest, validateQuest, metros } from './QuestGenerator.js';
import { Vehicle } from '../player/Vehicle.js';
import { hyp } from '../core/math.js';

/**
 * Missões de rua geradas na hora, em lugares reais do mapa carregado (skill runtime-world-and-quest-generator).
 *  1. `buildQuestPayload` empacota os pontos de interesse reais por perto (payload da seção 4 da skill);
 *  2. `generateQuest` cria a missão no formato JSON da skill (e `validateQuest` confere a ancoragem);
 *  3. este executor roda o JSON no jogo: marcador, objetivo na tela, prazo, pessoas, carro e polícia.
 * O celular oferece uma missão de vez em quando; tecla K (ou ⭐ no celular) aceita.
 */
export const QUEST_RADIUS = 1500; // m: área do mapa considerada "carregada" para as missões

const brl = (v) => 'R$ ' + v.toFixed(2).replace('.', ',');

/** Categoria da skill a partir das etiquetas do lugar (OSM ou Overture). null = não serve para missão. */
export function categorize(t = {}, name = '') {
  const a = t.amenity, s = t.shop, n = name.toLowerCase();
  if (a === 'hospital' || a === 'clinic' || /hospital|pronto.?socorro|upa\b/.test(n)) return 'hospital';
  if (a === 'pharmacy' || /farm[aá]cia|drogaria|drogasil|droga raia/.test(n)) return 'farmacia';
  if (a === 'bank' || a === 'atm' || /\bbanco\b|ita[uú]|bradesco|santander|caixa econ/.test(n)) return 'banco';
  if (s === 'jewelry' || /joalheria|joias/.test(n)) return 'joalheria';
  if (a === 'police' || /delegacia|pol[ií]cia|guarda municipal/.test(n)) return 'delegacia';
  if (a === 'fire_station' || t.military || /bombeiro|quartel|tiro de guerra/.test(n)) return 'quartel';
  if (a === 'bus_station' || t.railway === 'station' || /terminal|esta[çc][ãa]o|rodovi[áa]ria/.test(n)) return 'estacao';
  if (/^pra[çc]a\b/.test(n) || t.place === 'square') return 'praca';
  if (t.leisure === 'park' || t.leisure === 'garden' || t.leisure === 'playground' || /parque|bosque/.test(n)) return 'parque';
  if (t.historic || t.tourism === 'attraction' || a === 'place_of_worship' || /catedral|igreja|monumento|museu|fepasa/.test(n)) return 'monumento';
  if (t._rodovia) return 'rodovia';
  if (t.industrial || /ind[uú]stria|galp[aã]o|metal[uú]rgica|log[ií]stica/.test(n)) return 'industria';
  if (/armaz[eé]m|dep[oó]sito|atacad/.test(n)) return 'armazem';
  if (s || a === 'restaurant' || a === 'cafe' || a === 'fast_food' || a === 'marketplace') return 'comercio';
  return null;
}

/** Payload da skill (seção 4) com os lugares reais carregados perto do jogador. */
export function buildQuestPayload(g, raio = QUEST_RADIUS) {
  const p = g.player.pos, [lon0, lat0] = g.proj.toLonLat(p.x, p.z), spawn = { lat: lat0, lon: lon0 };
  const pois = [];
  for (const pl of g.streamer.places) {
    if (!pl.cat) continue;
    const d = hyp(pl.x - p.x, pl.z - p.z);
    if (d > raio) continue;
    const [lon, lat] = g.proj.toLonLat(pl.x, pl.z);
    pois.push({ poi_id: pl.id, nome: pl.name, categoria: pl.cat, lat: +lat.toFixed(6), lon: +lon.toFixed(6), distancia_metros: Math.round(d) });
  }
  const vias = new Set();
  for (const n of g.carGraph.nodesNear(p.x, p.z, 400)) for (const e of n.edges) if (e.hw) vias.add({ motorway: 'rodovia', trunk: 'rodovia', primary: 'avenida', secondary: 'avenida', residential: 'rua_residencial' }[e.hw] || 'rua');
  const clima = g.clock?.rain > 0.3 ? 'chuva' : g.night ? 'noite' : 'limpo';
  return { sessao_id: g.questSession, player_spawn: spawn, clima_atual: clima, pois_disponiveis: pois, vias_proximas: [...vias] };
}

export class QuestRunner {
  constructor(game) {
    this.g = game;
    game.questSession ??= 'sess_' + Math.floor(Math.random() * 1e9).toString(36);
    this.n = 0;
    this.offer = null;
    this.active = null;
    this.offerT = 45; // primeira oferta depois de 45 s de jogo
    this.done = 0;
    this.item = new THREE.Mesh(new THREE.OctahedronGeometry(0.45), new THREE.MeshBasicMaterial({ color: 0xb36bff, toneMapped: false }));
    this.item.visible = false;
    game.scene.add(this.item);
  }

  /** Gera uma missão agora (também usado pelo menu de pausa e pelos testes). */
  generate() {
    const payload = buildQuestPayload(this.g);
    const q = generateQuest(payload, { seed: this.g.questSession, n: ++this.n, raio: QUEST_RADIUS });
    if (!q) return { quest: null, payload, problems: ['poucos lugares reais carregados por perto'] };
    return { quest: q, payload, problems: validateQuest(q, payload, QUEST_RADIUS) };
  }

  get line() {
    if (this.active) { const s = this.active.q.etapas[this.active.k]; return `⭐ ${this.active.q.titulo}: ${this.active.hud || s.texto_hud}${this.active.timer != null ? ` · ${Math.ceil(this.active.timer)} s` : ''}`; }
    if (this.offer) return `📱 Missão de rua: ${this.offer.titulo} — K aceita`;
    return '';
  }
  get marker() {
    if (!this.active) return null;
    const t = this.active.targets[this.active.k];
    return { x: t.x, z: t.z, color: '#b36bff', r: 8, edge: true };
  }

  update(dt) {
    const g = this.g;
    if (!this.active && !this.offer && (this.offerT -= dt) <= 0) {
      this.offerT = 90;
      const { quest, problems } = this.generate();
      if (quest && !problems.length) { this.offer = quest; g.hud.call('Número desconhecido', `${quest.sinopse} (tecla K para aceitar)`); }
    }
    if (g.input.hit('KeyK')) this.accept();
    if (this.active) this._run(dt);
  }

  accept(q = this.offer) {
    if (!q || this.active) return false;
    const g = this.g;
    this.offer = null;
    const targets = q.etapas.map((e) => { const [x, z] = g.proj.toXZ(e.coordenadas_alvo.lon, e.coordenadas_alvo.lat); const s = g.pedGraph.nearest(x, z); return hyp(s.x - x, s.z - z) < 40 ? { x: s.x, z: s.z } : { x, z }; });
    this.active = { q, k: 0, targets, timer: q.tempo_limite_segundos > 0 ? q.tempo_limite_segundos : null, hold: 0, spawned: [], hud: '' };
    g.hud.toast(`⭐ ${q.titulo}`, '#b36bff');
    this._enter();
    return true;
  }

  // entrou numa etapa: cria o que a etapa pede (pessoa, carro, item, polícia)
  _enter() {
    const g = this.g, A = this.active, e = A.q.etapas[A.k], t = A.targets[A.k];
    A.hold = 0; A.hud = ''; A.armed = false;
    this.item.visible = false;
    for (const s of e.spawn_entidades) {
      if (s.tipo === 'npc_aliado') A.spawned.push({ npc: g.npc.spawnStatic(t.x + 1.2, t.z + 1.2) });
      if (s.tipo === 'item_missao') { this.item.position.set(t.x, 1.2, t.z); this.item.visible = true; }
      if (s.tipo === 'veiculo') {
        const v = new Vehicle(0x3a3f46, false, 'van');
        g.placeOnRoad(v, g.carGraph.nearest(t.x, t.z));
        g.scene.add(v.mesh); g.parked.push(v);
        A.spawned.push({ car: v });
      }
      if (s.tipo === 'inimigo') A.armed = s.quantidade; // a polícia entra quando a etapa for cumprida (a fuga começa)
    }
  }

  _run(dt) {
    const g = this.g, P = g.player, A = this.active, e = A.q.etapas[A.k], t = A.targets[A.k];
    this.item.rotation.y += dt * 2;
    if (A.timer != null && (A.timer -= dt) <= 0) return this._end(false, 'Tempo esgotado');
    const d = hyp(P.pos.x - t.x, P.pos.z - t.z), r = Math.max(e.raio_ativacao_metros, P.vehicle ? 12 : 6);
    const need = e.tipo_objetivo;
    if (need === 'ir_para' && d < r) return this._next();
    if (need === 'escapar') { A.hud = g.wanted.level > 0 ? `Despiste a polícia e chegue a ${e.nome_local}` : ''; if (d < r && g.wanted.level === 0) return this._next(); }
    if (need === 'defender') {
      if (d < r) { A.hold += dt; A.hud = `Segure a posição em ${e.nome_local}: ${Math.max(0, 20 - A.hold).toFixed(0)} s`; if (A.hold >= 20) return this._next(); }
      else A.hud = '';
    }
    A.near = (need === 'interagir' || need === 'coletar' || need === 'eliminar') && d < r && !P.vehicle;
  }

  prompt() { if (!this.active?.near) return ''; const e = this.active.q.etapas[this.active.k]; return e.tipo_objetivo === 'coletar' ? `[E] Pegar o item (${e.nome_local})` : `[E] Falar com o contato (${e.nome_local})`; }
  interact() { if (!this.active?.near) return false; this.g.sound?.cash(); this._next(); return true; }

  _next() {
    const g = this.g, A = this.active;
    if (A.armed) g.wanted.set(Math.min(5, A.armed), 'Alguém chamou a polícia!');
    A.near = false;
    if (++A.k >= A.q.etapas.length) return this._end(true);
    g.hud.toast(A.q.etapas[A.k].texto_hud, '#d9b3ff');
    this._enter();
  }

  _end(ok, reason = '') {
    const g = this.g, A = this.active;
    this.item.visible = false;
    for (const s of A.spawned) {
      if (s.npc) g.npc.removeStatic(s.npc);
      if (s.car && g.player.vehicle !== s.car) { g.scene.remove(s.car.mesh); g.parked = g.parked.filter((v) => v !== s.car); }
    }
    if (ok) {
      const R = A.q.recompensas;
      g.player.money += R.moeda;
      g.player.xp = (g.player.xp || 0) + R.xp;
      this.done++;
      g.sound?.missionDone();
      g.hud.toast(`MISSÃO DE RUA CONCLUÍDA  +${brl(R.moeda)} · +${R.xp} XP`, '#7dff7d');
    } else { g.sound?.missionFail(); g.hud.toast(`Missão de rua falhou: ${reason}`, '#ff5050'); }
    this.active = null;
    this.offerT = 60;
  }

  /** Distância total da missão ativa (m), para a interface. */
  get length() { return this.active ? this.active.q.etapas.slice(1).reduce((a, e, i) => a + metros(this.active.q.etapas[i].coordenadas_alvo, e.coordenadas_alvo), 0) : 0; }
}
