import { makeRealHuman, animateRealHuman, realHumanReady, setRealVariant, REAL_VARIANTS } from '../entities/RealHuman.js';
import { hyp } from '../core/math.js';

/**
 * LOD for pedestrians: the N closest "casual male" NPCs are drawn with the realistic model;
 * everyone else (farther away, women, uniforms) stays on the cheap instanced low-poly crowd.
 */
const REAL_KINDS = new Set(['casual', 'jovem', 'turista', 'entregador']);

export class RealCrowd {
  constructor(scene) {
    this.scene = scene;
    this.pool = [];
    this.max = 0;
    this.range = 35; // LOD: realistas só bem perto (cada um tem ~21 mil triângulos)
  }

  setMax(n) { this.max = n; }

  eligible(p) {
    if (p.named) return !!p.realVariant; // NPC com nome (homem): Nathan com a roupa e a pele do rosto dele
    const l = p.look;
    return l && l.body !== 'f' && !l.dress && !l.skirt && REAL_KINDS.has(l.kind);
  }

  /**
   * Escolhe os pedestres mais perto para o modelo realista (Nathan). Sem alocação por quadro:
   * o conjunto devolvido, a lista dos escolhidos e as distâncias são reaproveitados; a seleção é
   * uma inserção ordenada num vetor de tamanho `max` (no máximo 4), sem sort/slice/map/filter.
   * Fontes: pedestres ativos (peds[0..nPeds)) e os fixos com nome (statics com .named).
   * Devolve o Set dos desenhados aqui (o desenho em lote pula esses).
   */
  update(dt, peds, nPeds, statics, px, pz) {
    const taken = (this._taken ??= new Set());
    taken.clear();
    if (!realHumanReady() || this.max === 0) { for (const h of this.pool) h.root.visible = false; return taken; }
    const max = this.max, ch = (this._ch ??= []), cd = (this._cd ??= new Float64Array(16));
    ch.length = 0;
    const n = nPeds + statics.length;
    for (let i = 0; i < n; i++) {
      const p = i < nPeds ? peds[i] : statics[i - nPeds];
      if (i >= nPeds && !p.named) continue;
      if ((!p.spawned && !p.named) || !p.mesh.visible || !this.eligible(p)) continue;
      const d0 = hyp(p.pos.x - px, p.pos.z - pz);
      if (d0 >= this.range) continue;
      const d = p.named ? d0 - 20 : d0; // quem tem nome ganha prioridade
      if (ch.length === max && d >= cd[max - 1]) continue;
      let k = ch.length < max ? ch.length : max - 1; // insere ordenado (o último sai se a lista está cheia)
      if (ch.length < max) ch.push(p);
      while (k > 0 && cd[k - 1] > d) { cd[k] = cd[k - 1]; ch[k] = ch[k - 1]; k--; }
      cd[k] = d; ch[k] = p;
    }
    while (this.pool.length < ch.length) {
      const v = REAL_VARIANTS[this.pool.length % REAL_VARIANTS.length], h = makeRealHuman(v);
      h.owner = null; h.baseVariant = h.variant = v;
      this.scene.add(h.root);
      this.pool.push(h);
    }
    // mantém o mesmo clone para o mesmo pedestre (a roupa não "pula" de um para outro)
    const pool = this.pool;
    for (let j = 0; j < pool.length; j++) { const h = pool[j]; if (h.owner && ch.indexOf(h.owner) < 0) h.owner = null; }
    for (let i = 0; i < ch.length; i++) {
      const p = ch[i];
      let h = null;
      for (let j = 0; j < pool.length; j++) if (pool[j].owner === p) { h = pool[j]; break; }
      if (!h) {
        for (let j = 0; j < pool.length; j++) if (!pool[j].owner) { h = pool[j]; break; }
        h.owner = p;
        const v = p.realVariant || h.baseVariant;
        if (h.variant !== v) setRealVariant(h, v);
      }
      const src = p.mesh;
      h.root.visible = true;
      h.root.position.copy(src.position);
      h.root.rotation.copy(src.rotation);
      h.root.scale.setScalar(src.scale.x);
      animateRealHuman(h, dt, p.curSpeed || 0);
      taken.add(p);
    }
    for (let j = 0; j < pool.length; j++) { const h = pool[j]; if (!h.owner) h.root.visible = false; }
    return taken;
  }
}
