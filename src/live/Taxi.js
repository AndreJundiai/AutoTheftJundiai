import { makeBeacon, brl } from './util.js';
import { hyp } from '../core/math.js';
import { randomLook } from '../entities/Human.js';
import { npcForPlace, displayName } from '../npcs/NpcGenerator.js';
import { portraitURL } from '../npcs/Portraits.js';

/**
 * Trabalho de TAXISTA. Dentro de um táxi, a tecla T (🚕 no celular) liga/desliga o taxímetro.
 * Com o taxímetro ligado aparece um passageiro na calçada (nome e rosto do Multiavatar); pare do lado dele,
 * ele entra e pede para ir a um lugar importante de Jundiaí (Guia) ou a um comércio real do mapa.
 * O taxímetro cobra bandeirada + km rodado (bandeira 2 à noite e aos domingos); chegar rápido e sem bater
 * dá gorjeta; batida forte deixa o passageiro bravo; com polícia atrás (estrelas) ele desce sem pagar.
 *
 * Máquina de estados orientada a eventos, separada do desenho; no quadro só faz contas com números
 * (sem criar objetos). Valores em TAXI_TUNING (dados, fáceis de ajustar).
 */
export const TAXI_TUNING = {
  // Tarifas: Prefeitura de Jundiaí (página de Mobilidade/Táxi) cita Bandeira II = R$ 5,04/km.
  // Bandeira I e bandeirada atuais não estavam publicadas na página: valores estimados (I ≈ II − 20%).
  bandeirada: 6.0,
  kmBandeira1: 4.2,
  kmBandeira2: 5.04,
  // 1 km no jogo vale bem menos que na vida real (cidade inteira em minutos): multiplicador do km rodado
  kmJogo: 3,
  embarque: { raio: 7, velMax: 2.2 }, // m e m/s para o passageiro entrar
  chegada: { raio: 16, velMax: 2.5 },
  passageiroDist: [140, 420], // m do jogador até o passageiro
  corridaDist: [500, 2600], // m até o destino
  prazoBase: 35, mps: 10, // prazo para gorjeta: base + distância / velocidade média
  gorjetaMax: 0.35, // fração da corrida
  batidaForte: 8, // velocidade de impacto que assusta o passageiro
  proximaCorrida: [6, 14], // s até o próximo passageiro
};

const FALAS_EMBARQUE = ['Boa! Me leva até {d}, por favor.', 'Até {d}, rapidinho que tô atrasado!', 'Oi, moço! {d}, pode ser?', 'Corre pra {d} que eu pago a gorjeta!', 'Me deixa em {d}. Sem pressa, tá?'];
const FALAS_BATIDA = ['Ei! Cuidado aí!', 'Tá louco? Quase morri!', 'Vou dar uma estrela só, hein!', 'Calma, motorista!'];
const FALAS_POLICIA = ['Polícia?! Me deixa aqui, tô fora!', 'Não quero confusão, vou descer!'];

export class Taxi {
  constructor(g) {
    this.g = g;
    this.on = false; // taxímetro ligado (de serviço)
    this.state = 'livre'; // livre → buscando → levando
    this.wait = 0;
    this.pax = null; // { def, ped, from, dest, prazo, t, metros, batidas, valor }
    this.done = 0;
    this.ganhos = 0;
    this.beacon = makeBeacon(g.scene, 0xffd400);
    this._lx = 0; this._lz = 0; // última posição (odômetro)
  }

  get inTaxi() { return this.g.player.vehicle?.type === 'taxi'; }

  toggle() {
    const g = this.g;
    if (!this.inTaxi) { g.hud.toast('Entre num táxi (carro branco com placa TÁXI) para trabalhar de taxista', '#ffd400'); return; }
    this.on = !this.on;
    if (this.on) { this.state = 'livre'; this.wait = 1.5; g.hud.toast('🚕 Taxímetro LIGADO — procure o passageiro (🙋 amarelo no mapa)', '#ffd400'); }
    else this._fim('Taxímetro desligado', false);
  }

  /** Bandeira 2 à noite (20h–6h) e aos domingos (dia 7, 14, ... do jogo). */
  get bandeira2() { const h = this.g.clock?.hour ?? 12, d = this.g.clock?.day ?? 1; return h >= 20 || h < 6 || d % 7 === 0; }

  _novoPassageiro() {
    const g = this.g, P = g.player.pos, T = TAXI_TUNING;
    const n = g.carGraph.randomInRing(P.x, P.z, T.passageiroDist[0], T.passageiroDist[1]);
    if (!n) return false;
    const s = g.pedGraph.nearest(n.x, n.z) || n;
    // destino: lugar importante de Jundiaí (preferência) ou comércio real do mapa
    let dest = g.places?.pickNear(s.x, s.z, T.corridaDist[0], T.corridaDist[1]);
    if (dest) dest = { x: dest.x, z: dest.z, nome: dest.lugar.nome, lugar: dest.lugar };
    else {
      const L = g.streamer.places;
      for (let k = 0; k < 30 && !dest; k++) {
        const p = L[Math.floor(Math.random() * L.length)];
        const d = p && hyp(p.x - s.x, p.z - s.z);
        if (p?.name && d > T.corridaDist[0] && d < T.corridaDist[1]) dest = { x: p.x, z: p.z, nome: p.name };
      }
    }
    if (!dest) return false;
    const seed = Math.floor(Math.random() * 1e9);
    const def = npcForPlace({ id: 'pax_' + seed, name: 'passageiro', kind: 'shop', cat: 'comercio', x: s.x, z: s.z }) || { nome: 'Passageiro', sobrenome: '', id: 'pax_' + seed, seed };
    def.id = 'pax_' + seed;
    const ped = g.npc.spawnStatic(s.x, s.z, randomLook(seed % 100000));
    ped.bubble = '🙋 Táxi!'; ped.bubbleT = 9999;
    const dist = hyp(dest.x - s.x, dest.z - s.z);
    this.pax = { def, ped, from: { x: s.x, z: s.z }, dest, dist, prazo: T.prazoBase + (dist * 1.35) / T.mps, t: 0, metros: 0, batidas: 0, bravo: false };
    this.state = 'buscando';
    g.hud.toast(`🙋 Passageiro esperando a ${Math.round(hyp(s.x - P.x, s.z - P.z))} m`, '#ffd400');
    return true;
  }

  /** Valor no taxímetro agora. */
  get valor() {
    const T = TAXI_TUNING, x = this.pax;
    if (!x || this.state !== 'levando') return 0;
    return T.bandeirada + (x.metros / 1000) * T.kmJogo * (this.bandeira2 ? T.kmBandeira2 : T.kmBandeira1);
  }

  /** Chamado pelo jogo quando o carro do jogador bate (velocidade do impacto). */
  crash(imp) {
    const x = this.pax;
    if (!this.on || !x || this.state !== 'levando' || imp < TAXI_TUNING.batidaForte) return;
    x.batidas++; x.bravo = true;
    this.g.hud.call(`${displayName(x.def)} (passageiro)`, FALAS_BATIDA[x.batidas % FALAS_BATIDA.length], true, portraitURL(x.def.id));
  }

  update(dt) {
    const g = this.g, T = TAXI_TUNING;
    if (g.input.hit('KeyT')) this.toggle();
    if (!this.on) { this.beacon.hide(); return; }
    if (!this.inTaxi) { this._fim('Você saiu do táxi — taxímetro desligado', false); return; }
    const P = g.player.pos, v = g.player.vehicle, spd = Math.abs(v.speed), x = this.pax;
    if (this.state === 'livre') {
      this.beacon.hide();
      if ((this.wait -= dt) <= 0 && !this._novoPassageiro()) this.wait = 2;
      return;
    }
    if (this.state === 'buscando') {
      this.beacon.at(x.from.x, x.from.z);
      if (hyp(x.from.x - P.x, x.from.z - P.z) < T.embarque.raio && spd < T.embarque.velMax) {
        g.npc.removeStatic(x.ped); x.ped = null; // entrou no carro
        this.state = 'levando'; x.t = 0; x.metros = 0; this._lx = P.x; this._lz = P.z;
        const fala = FALAS_EMBARQUE[x.def.seed % FALAS_EMBARQUE.length].replace('{d}', x.dest.nome);
        g.hud.call(`${displayName(x.def)} (passageiro)`, fala, true, portraitURL(x.def.id));
        g.sound?.cash();
      }
      return;
    }
    // levando: odômetro, prazo, polícia e chegada
    x.t += dt;
    x.metros += hyp(P.x - this._lx, P.z - this._lz); this._lx = P.x; this._lz = P.z;
    this.beacon.at(x.dest.x, x.dest.z);
    if (g.wanted.level > 0) {
      g.hud.call(`${displayName(x.def)} (passageiro)`, FALAS_POLICIA[x.def.seed % FALAS_POLICIA.length], true, portraitURL(x.def.id));
      return this._fim('Passageiro desceu sem pagar (polícia atrás de você)', false);
    }
    if (hyp(x.dest.x - P.x, x.dest.z - P.z) < T.chegada.raio && spd < T.chegada.velMax) this._pagar();
  }

  _pagar() {
    const g = this.g, x = this.pax, T = TAXI_TUNING;
    const corrida = this.valor, rapido = x.t <= x.prazo;
    const gorjeta = !x.bravo && rapido ? corrida * T.gorjetaMax * (1 - x.t / x.prazo * 0.5) : 0;
    const total = Math.round((corrida + gorjeta) * 100) / 100;
    const estrelas = x.batidas >= 2 ? 1 : x.bravo ? 3 : rapido ? 5 : 4;
    g.player.money += total;
    this.ganhos += total; this.done++;
    g.sound?.missionDone?.();
    g.hud.toast(`🚕 Corrida: ${brl(corrida)}${gorjeta ? ` + gorjeta ${brl(gorjeta)}` : ''} · ${'★'.repeat(estrelas)}${'☆'.repeat(5 - estrelas)}`, '#7dff7d');
    if (x.dest.lugar) g.places?.visit(x.dest.lugar); // levou até um ponto famoso: conta como visitado no Guia
    this.pax = null; this.state = 'livre';
    this.wait = T.proximaCorrida[0] + Math.random() * (T.proximaCorrida[1] - T.proximaCorrida[0]);
    g.save?.();
  }

  _fim(msg, ok) {
    const x = this.pax;
    if (x?.ped) this.g.npc.removeStatic(x.ped);
    this.pax = null; this.state = 'livre'; this.on = false;
    this.beacon.hide();
    this.g.hud.toast(`🚕 ${msg}`, ok ? '#7dff7d' : '#ffb347');
  }

  /** Linha do HUD (o jogo monta 10×/s). */
  get line() {
    if (!this.on) return this.inTaxi ? '🚕 Táxi: aperte T (🚕) para ligar o taxímetro' : '';
    const x = this.pax, P = this.g.player.pos;
    if (this.state === 'livre' || !x) return `🚕 Taxímetro ligado · ${this.done} corridas · ${brl(this.ganhos)}`;
    if (this.state === 'buscando') return `🚕 Pegue o passageiro 🙋 (${Math.round(hyp(x.from.x - P.x, x.from.z - P.z))} m) e pare do lado`;
    const resta = Math.max(0, Math.ceil(x.prazo - x.t));
    return `🚕 Leve para ${x.dest.nome} (${Math.round(hyp(x.dest.x - P.x, x.dest.z - P.z))} m) · ${brl(this.valor)}${this.bandeira2 ? ' (bandeira 2)' : ''} · gorjeta: ${resta} s`;
  }

  get marker() {
    if (!this.on || !this.pax) return null;
    const m = this.state === 'buscando' ? this.pax.from : this.pax.dest;
    return { x: m.x, z: m.z, color: '#ffd400', r: 9, edge: true };
  }
}
