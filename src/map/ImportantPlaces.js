import DATA from './LugaresJundiai.json';
import { geocode } from './Geocoder.js';
import { makeBeacon } from '../live/util.js';
import { hyp } from '../core/math.js';
import { CENTRO_JUNDIAI } from './BuildingHeights.js';

/**
 * Lugares importantes de Jundiaí (LugaresJundiai.json): Guia, GPS, curiosidade ao chegar e destinos do táxi.
 * Posição SEMPRE de dados em tempo de execução: o nome do lugar no mapa carregado (Overture/OSM) ou, se o
 * lugar ainda não apareceu, o geocodificador (Nominatim/Photon, com cache). Nada de coordenada embutida.
 */
export const LUGARES = DATA.lugares.map((l) => ({ ...l, re: new RegExp(l.busca, 'i') }));
const KEY = 'atj-lugares-visitados';
const VISIT_R = 45; // m: chegou no lugar

export class ImportantPlaces {
  constructor(game) {
    this.g = game;
    this.pos = new Map(); // id → { x, z, fonte: 'mapa' | 'busca' }
    this.visited = new Set((() => { try { return JSON.parse(localStorage.getItem(KEY)) || []; } catch { return []; } })());
    this.target = null; // lugar marcado no GPS
    this.beacon = makeBeacon(game.scene, 0xff8c1a);
    this._seen = 0; // quantos lugares do mapa já foram conferidos (varredura incremental)
    this._t = 0;
  }

  get total() { return LUGARES.length; }
  byId(id) { return LUGARES.find((l) => l.id === id); }

  /**
   * Confere os lugares do mapa que chegaram desde a última vez (só os novos: barato).
   * Vários lugares podem bater (ex.: 'Praça Jundiaí Shopping' e 'Jundiaí Shopping'): vale o de NOME MAIS
   * CURTO (o nome puro do lugar, não o de uma loja dentro dele), dentro do raio_km do Centro, se houver.
   */
  scan() {
    const P = this.g.streamer.places;
    if (!this._c) { const [x, z] = this.g.proj.toXZ(CENTRO_JUNDIAI.lon, CENTRO_JUNDIAI.lat); this._c = { x, z }; }
    for (; this._seen < P.length; this._seen++) {
      const p = P[this._seen];
      if (!p.name) continue;
      for (const l of LUGARES) {
        if (!l.re.test(p.name)) continue;
        const dc = hyp(p.x - this._c.x, p.z - this._c.z);
        if ((l.raio_km && dc > l.raio_km * 1000) || (l.raio_min_km && dc < l.raio_min_km * 1000)) continue; // homônimo fora da faixa (dado errado)
        const cur = this.pos.get(l.id);
        if (!cur || cur.fonte !== 'mapa' || p.name.length < cur.nomeLen) this.pos.set(l.id, { x: p.x, z: p.z, fonte: 'mapa', nomeLen: p.name.length, nomeMapa: p.name });
      }
    }
  }

  /** Posição do lugar: do mapa, senão pergunta ao geocodificador (internet, com cache). */
  async locate(l) {
    this.scan();
    if (this.pos.has(l.id)) return this.pos.get(l.id);
    const r = await geocode(l.consultas || [l.nome + ', Jundiaí']);
    if (!r) return null;
    const [x, z] = this.g.proj.toXZ(r.lon, r.lat);
    const p = { x, z, fonte: 'busca' };
    this.pos.set(l.id, p);
    return p;
  }

  /** Marca o lugar no GPS (minimapa + coluna de luz laranja). */
  async gps(l) {
    const p = await this.locate(l);
    if (!p) { this.g.hud.toast(`Não achei "${l.nome}" agora (sem internet?)`, '#ff8080'); return false; }
    this.target = l;
    this.g.hud.toast(`📍 GPS: ${l.nome} (${(hyp(p.x - this.g.player.pos.x, p.z - this.g.player.pos.z) / 1000).toFixed(1)} km)`, '#ffb347');
    return true;
  }

  visit(l) {
    if (this.visited.has(l.id)) return;
    this.visited.add(l.id);
    try { localStorage.setItem(KEY, JSON.stringify([...this.visited])); } catch { /* sem armazenamento */ }
    this.g.sound?.cash();
    this.g.hud.call(`📍 ${l.nome}`, `${l.texto}  (${this.visited.size}/${this.total} lugares de Jundiaí visitados)`);
    if (this.visited.size === this.total) this.g.hud.toast('🏆 Você conheceu todos os lugares importantes de Jundiaí!', '#ffd400');
  }

  /** 2×/s: novos lugares do mapa, chegada nos lugares e no destino do GPS. Sem alocação no caminho comum. */
  update(dt) {
    if ((this._t -= dt) > 0) return;
    this._t = 0.5;
    this.scan();
    const P = this.g.player.pos;
    for (let i = 0; i < LUGARES.length; i++) {
      const l = LUGARES[i], p = this.pos.get(l.id);
      if (!p || this.visited.has(l.id)) continue;
      if (hyp(p.x - P.x, p.z - P.z) < VISIT_R) this.visit(l);
    }
    const t = this.target, tp = t && this.pos.get(t.id);
    if (tp) {
      this.beacon.at(tp.x, tp.z);
      if (hyp(tp.x - P.x, tp.z - P.z) < VISIT_R) { this.g.hud.toast(`📍 Chegou: ${t.nome}`, '#7dff7d'); this.target = null; this.beacon.hide(); }
    } else this.beacon.hide();
  }

  get marker() {
    const tp = this.target && this.pos.get(this.target.id);
    return tp ? { x: tp.x, z: tp.z, color: '#ff8c1a', r: 9, edge: true } : null;
  }

  /** Um lugar importante já localizado entre rmin e rmax metros de (x,z) (destino de corrida de táxi). */
  pickNear(x, z, rmin, rmax, avoid = null) {
    this.scan();
    let pick = null, n = 0;
    for (const l of LUGARES) {
      const p = this.pos.get(l.id);
      if (!p || l === avoid) continue;
      const d = hyp(p.x - x, p.z - z);
      if (d >= rmin && d <= rmax && Math.random() < 1 / ++n) pick = l; // sorteio uniforme sem montar lista
    }
    return pick ? { lugar: pick, ...this.pos.get(pick.id) } : null;
  }
}
