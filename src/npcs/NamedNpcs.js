import { randomLook } from '../entities/Human.js';
import { npcForPlace, normalizeCustom, displayName, roleLine, nextLine, onShift, PROFISSOES } from './NpcGenerator.js';
import CUSTOM from './npcs.json';
import { portraitURL, avatarLook } from './Portraits.js';
import { hyp } from '../core/math.js';

const MET_KEY = 'atj-conhecidos';
const loadMet = () => { try { return JSON.parse(localStorage.getItem(MET_KEY)) || []; } catch { return []; } };

/**
 * NPCs com nome e fala no mapa real. Cada lugar com nome (padaria, posto, farmácia...) tem o seu funcionário;
 * NPCs feitos à mão vêm de `npcs.json`. Para não pesar:
 *  - só existem no máximo MAX ao mesmo tempo, os mais perto do jogador (até R m);
 *  - cria/remove no máximo um por verificação (a cada 0,5 s), nunca vários no mesmo quadro;
 *  - usam o mesmo desenho em lote dos pedestres (CrowdRenderer): nenhuma chamada de desenho a mais.
 * Tecla E perto de um deles: conversa (balão + nome e profissão na tela). Cada conversa traz uma fala nova.
 */
export const NPC_TUNING = { MAX: 8, R: 90, R_OUT: 130, TALK: 2.8, CHECK: 0.5 };

export class NamedNpcs {
  constructor(game) {
    this.g = game;
    this.live = new Map(); // id → { def, ped }
    this.defs = new Map(); // id → definição (gerada ou do npcs.json)
    this.talks = new Map(); // id → quantas conversas
    this.custom = normalizeCustom(CUSTOM.npcs);
    this.t = 0;
    this.near = null;
    this.known = loadMet(); // pessoas com quem já conversou (galeria no menu de pausa), salvas no aparelho
    for (const k of this.known) this.talks.set(k.id, k.vez || 1);
  }

  get met() { return this.known.length; }

  _remember(d, vez) {
    const i = this.known.findIndex((k) => k.id === d.id);
    const k = i >= 0 ? this.known.splice(i, 1)[0] : { id: d.id, nome: displayName(d), papel: roleLine(d) };
    k.vez = vez; this.known.unshift(k); // mais recente primeiro
    if (this.known.length > 500) this.known.length = 500;
    try { localStorage.setItem(MET_KEY, JSON.stringify(this.known)); } catch { /* sem armazenamento */ }
  }

  /** Todas as definições de NPC conhecidas até agora (lugares carregados + npcs.json). */
  get all() { return [...this.defs.values()]; }

  _defsUpdate() {
    const g = this.g;
    for (const pl of g.streamer.places) {
      if (this.defs.has('npc_' + pl.id)) continue;
      const d = npcForPlace(pl);
      this.defs.set('npc_' + pl.id, d || { id: 'npc_' + pl.id, none: true });
    }
    for (const c of this.custom) {
      if (this.defs.has(c.id) && !this.defs.get(c.id).none) continue;
      let x, z;
      if (c.lat != null) [x, z] = g.proj.toXZ(c.lon, c.lat);
      else { const pl = g.streamer.places.find((p) => p.name?.toLowerCase().includes(c.perto_de.toLowerCase())); if (!pl) continue; x = pl.x; z = pl.z; c.local ||= pl.name; }
      this.defs.set(c.id, { ...c, x, z });
    }
  }

  update(dt) {
    const g = this.g, P = g.player.pos;
    if ((this.t -= dt) <= 0) {
      this.t = NPC_TUNING.CHECK;
      this._defsUpdate();
      const hora = g.clock?.hour ?? 12;
      // sai quem ficou longe ou terminou o turno (um por vez)
      for (const [id, L] of this.live) {
        if (hyp(L.def.x - P.x, L.def.z - P.z) > NPC_TUNING.R_OUT || !onShift(L.def, hora)) { this._remove(id); break; }
      }
      // entra o mais perto que ainda não está no mapa (um por vez)
      if (this.live.size < NPC_TUNING.MAX) {
        let best = null, bd = NPC_TUNING.R;
        for (const d of this.defs.values()) {
          if (d.none || this.live.has(d.id) || !onShift(d, hora)) continue;
          const dd = hyp(d.x - P.x, d.z - P.z);
          if (dd < bd) { bd = dd; best = d; }
        }
        // espera as cores do rosto (lidas uma vez, em segundo plano) para o boneco já nascer igual ao retrato
        if (best && avatarLook(best.id) !== undefined) this._spawn(best);
      }
    }
    // quem está perto o bastante para conversar (a pé)
    this.near = null;
    if (!g.player.vehicle) {
      let bd = NPC_TUNING.TALK;
      for (const L of this.live.values()) { const d = hyp(L.ped.pos.x - P.x, L.ped.pos.z - P.z); if (d < bd) { bd = d; this.near = L; } }
    }
  }

  _spawn(d) {
    const g = this.g;
    // na calçada em frente ao lugar (rede de pedestres), um pouco de lado para não bloquear a porta
    let x = d.x, z = d.z;
    const s = g.pedGraph?.nearest(d.x, d.z);
    if (s && hyp(s.x - d.x, s.z - d.z) < 30) { x = s.x + ((d.seed % 7) - 3) * 0.35; z = s.z + (((d.seed >> 3) % 7) - 3) * 0.35; }
    if (g.streamer.insideBuilding?.(x, z) && s) { x = s.x; z = s.z; }
    // vários lugares no mesmo prédio: cada funcionário fica no seu canto (pelo menos 1,6 m um do outro)
    const busy = (px, pz) => [...this.live.values()].some((L) => hyp(L.ped.pos.x - px, L.ped.pos.z - pz) < 1.6);
    if (busy(x, z)) {
      const x0 = x, z0 = z;
      search: for (const r of [1.8, 2.8, 3.8]) for (let k = 0; k < 8; k++) {
        const a = (k / 8) * Math.PI * 2 + d.seed, nx = x0 + Math.cos(a) * r, nz = z0 + Math.sin(a) * r;
        if (!busy(nx, nz) && !g.streamer.insideBuilding?.(nx, nz)) { x = nx; z = nz; break search; }
      }
    }
    const look = this.lookOf(d);
    const ped = g.npc.spawnStatic(x, z, look);
    // homem com nome: perto do jogador é desenhado com o modelo Nathan, na roupa e na pele do retrato
    if (d.genero !== 'f') ped.realVariant = { shirt: look.shirt, pants: look.pants, skin: look.skin };
    ped.mesh.rotation.y = ((d.seed % 628) / 100);
    ped.named = d;
    this.live.set(d.id, { def: d, ped });
  }

  _remove(id) {
    const L = this.live.get(id);
    if (!L) return;
    this.g.npc.removeStatic(L.ped);
    this.live.delete(id);
  }

  /** Aparência: pessoa comum da mesma semente + uniforme da profissão (ou roupa do npcs.json). */
  lookOf(d) {
    const base = randomLook(d.seed % 100000);
    const uni = PROFISSOES[d.profissao]?.look || {};
    const hex = (c) => (typeof c === 'string' ? parseInt(c.replace('#', ''), 16) : c);
    const roupa = d.roupa ? Object.fromEntries(Object.entries({ shirt: d.roupa.camisa, pants: d.roupa.calca, hair: d.roupa.cabelo, skin: d.roupa.pele }).filter(([, v]) => v != null).map(([k, v]) => [k, hex(v)])) : {};
    // cores do rosto do Multiavatar: pele, camisa e cabelo iguais ao retrato (a calça vem do uniforme)
    const av = avatarLook(d.id) || {};
    const fromFace = Object.fromEntries(Object.entries({ skin: av.skin, shirt: av.shirt, hair: av.hair }).filter(([, v]) => v != null));
    if (av.bald) fromFace.hairStyle = 'none';
    const look = { ...base, ...uni, ...fromFace, ...roupa, body: d.genero === 'f' ? 'f' : 'm', dress: undefined, bag: null, kind: 'npc' };
    if (d.genero === 'f' && base.body !== 'f') { look.h = base.h * 0.94; look.hairStyle = 'hairLong'; }
    if (d.genero === 'm' && base.body === 'f') { look.h = base.h / 0.94; look.hairStyle = 'hairShort'; }
    if (d.idade >= 60 && av.hair == null) look.hair = 0xb8b8b8;
    return look;
  }

  prompt() {
    if (!this.near) return '';
    return `[E] Falar com ${displayName(this.near.def)} (${roleLine(this.near.def)})`;
  }

  interact() {
    const L = this.near;
    if (!L) return false;
    const g = this.g, d = L.def, P = g.player.pos;
    const vez = this.talks.get(d.id) || 0;
    this.talks.set(d.id, vez + 1);
    this._remember(d, vez + 1);
    const line = nextLine(d, { hora: g.clock?.hour ?? 12, chuva: (g.clock?.rain || 0) > 0.3, procurado: g.wanted?.level || 0, rua: g.carGraph?.streetName?.(P.x, P.z) || 'rua', vez });
    L.ped.mesh.rotation.y = Math.atan2(P.x - L.ped.pos.x, P.z - L.ped.pos.z); // vira para o jogador
    L.ped.bubble = line.length > 46 ? line.slice(0, 44) + '…' : line;
    L.ped.bubbleT = 4;
    g.hud.call(`${displayName(d)} · ${roleLine(d)}`, line, true, portraitURL(d.id));
    return true;
  }
}
