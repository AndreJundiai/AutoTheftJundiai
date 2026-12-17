import { handling } from '../physics/Powertrain.js';
import { hyp } from '../core/math.js';
// Colisões leves (sem física) entre o jogador e o que não tem colisor no Rapier:
// carros do trânsito, viaturas, carros estacionados e pedestres.
// Carro = cápsula (segmento ao longo do carro, raio = meia largura); pessoa = círculo.
const HALF = 1.25, R_CAR = 0.95, R_PERSON = 0.35;

// Rascunhos do módulo (zero alocação por quadro): segmentos, ponto mais próximo e resultado do teste.
// Quem chama usa o resultado na hora (antes do próximo teste), como um registrador.
const SA = new Float64Array(4), SB = new Float64Array(4), Q = new Float64Array(2);
const HIT = { d: 0, nx: 0, nz: 0 }, PC = { d: 0, nx: 0, nz: 0 }, TR = { x: 0, y: 0, z: 0 };

function segOf(v, out) {
  const fx = Math.sin(v.heading), fz = Math.cos(v.heading), h = v.halfLen ?? HALF; // ônibus é mais comprido
  out[0] = v.pos.x - fx * h; out[1] = v.pos.z - fz * h; out[2] = v.pos.x + fx * h; out[3] = v.pos.z + fz * h;
  return out;
}
function closestOnSeg(px, pz, s) {
  const dx = s[2] - s[0], dz = s[3] - s[1], L2 = dx * dx + dz * dz || 1;
  const t = Math.max(0, Math.min(1, ((px - s[0]) * dx + (pz - s[1]) * dz) / L2));
  Q[0] = s[0] + dx * t; Q[1] = s[1] + dz * t;
  return Q;
}
// um dos 6 testes de ponta contra segmento; guarda o melhor em HIT
function tip(px, pz, S, sign, first) {
  closestOnSeg(px, pz, S);
  const qx = Q[0], qz = Q[1], d = hyp(px - qx, pz - qz);
  if (first || d < HIT.d) { HIT.d = d; HIT.nx = ((px - qx) / (d || 1)) * sign; HIT.nz = ((pz - qz) / (d || 1)) * sign; }
}

/** Distância entre duas cápsulas de carro → { d (folga, <0 = encostado), nx, nz (de b para a) }. Objeto reaproveitado. */
export function carVsCar(a, b) {
  const A = segOf(a, SA), B = segOf(b, SB);
  // aproximação boa para segmentos curtos: testa as pontas de cada um contra o outro (e os centros)
  tip(A[0], A[1], B, 1, true); tip(A[2], A[3], B, 1, false);
  tip(B[0], B[1], A, -1, false); tip(B[2], B[3], A, -1, false);
  tip(a.pos.x, a.pos.z, B, 1, false); tip(b.pos.x, b.pos.z, A, -1, false);
  HIT.d -= (a.radius ?? R_CAR) + (b.radius ?? R_CAR);
  return HIT;
}

/** Pessoa (círculo) contra carro (cápsula) → { d, nx, nz }. Objeto reaproveitado. */
export function personVsCar(px, pz, v) {
  closestOnSeg(px, pz, segOf(v, SA));
  const qx = Q[0], qz = Q[1], d = hyp(px - qx, pz - qz);
  PC.d = d - (v.radius ?? R_CAR) - R_PERSON; PC.nx = (px - qx) / (d || 1); PC.nz = (pz - qz) / (d || 1);
  return PC;
}

// André a pé contra carros e pedestres: empurra para fora (nada de atravessar)
export function resolveOnFoot(g) {
  const P = g.player;
  if (P.vehicle) return;
  let x = P.pos.x, z = P.pos.z, moved = false;
  // estacionados, carros dos eventos/ônibus e trânsito, percorridos direto (sem montar lista nova por quadro)
  const L = g.parked, E = g.extraCarList, T = g.traffic.cars, nL = L.length, nE = E.length, n = nL + nE + T.length;
  for (let i = 0; i < n; i++) {
    let v;
    if (i < nL) v = L[i];
    else if (i < nL + nE) v = E[i - nL];
    else { const c = T[i - nL - nE]; if (!c.active || !c.spawned) continue; v = c.v; }
    if (Math.abs(v.pos.x - x) > 7 || Math.abs(v.pos.z - z) > 7) continue;
    const r = personVsCar(x, z, v);
    if (r.d < 0) { x -= r.nx * r.d; z -= r.nz * r.d; moved = true; }
  }
  for (let i = 0; i < g.npc.active; i++) {
    const q = g.npc.peds[i];
    if (!q.spawned || q.state === 'CAIDO') continue;
    const dx = x - q.pos.x, dz = z - q.pos.z, d = hyp(dx, dz);
    if (d > 0.01 && d < R_PERSON * 2) { const k = (R_PERSON * 2 - d) / d; x += dx * k * 0.6; z += dz * k * 0.6; q.pos.x -= dx * k * 0.4; q.pos.z -= dz * k * 0.4; moved = true; }
  }
  if (moved) {
    P.mesh.position.x = x; P.mesh.position.z = z;
    TR.x = x; TR.y = P.mesh.position.y; TR.z = z;
    P.body.setTranslation(TR, true);
  }
}

// Impulso só na direção de aproximação. Uma raspada conserva a velocidade tangencial.
export function vehicleImpulse(a, b, nx, nz, moving) {
  const approach = (b.vx - a.vx) * nx + (b.vz - a.vz) * nz;
  if (!(approach > 0)) return 0;
  const ma = handling[a.type].mass, mb = moving ? handling[b.type].mass : 0;
  const delta = 1.12 * approach * (moving ? mb / (ma + mb) : 1);
  a.vx += nx * delta;
  a.vz += nz * delta;
  const fx = Math.sin(a.heading), fz = Math.cos(a.heading);
  a.speed = a.vx * fx + a.vz * fz;
  a.lat = -a.vx * fz + a.vz * fx;
  if (moving) {
    const transfer = delta * ma / mb;
    b.vx -= nx * transfer;
    b.vz -= nz * transfer;
    b.speed = Math.max(0, b.vx * Math.sin(b.heading) + b.vz * Math.cos(b.heading));
  }
  return approach;
}

// Carro do André contra carros estacionados (o trânsito é tratado no TrafficController)
export function resolveParked(g) {
  const pv = g.player.vehicle;
  if (!pv) return 0;
  let impact = 0;
  const L = g.parked, E = g.extraCarList, nL = L.length, n = nL + E.length;
  for (let i = 0; i < n; i++) {
    const v = i < nL ? L[i] : E[i - nL];
    if (v === pv || Math.abs(v.pos.x - pv.pos.x) > 9 || Math.abs(v.pos.z - pv.pos.z) > 9) continue;
    const r = carVsCar(pv, v);
    if (r.d >= 0) continue;
    pv.pos.x -= r.nx * r.d; pv.pos.z -= r.nz * r.d;
    TR.x = pv.pos.x; TR.y = 0; TR.z = pv.pos.z;
    g.phys.carBody.setTranslation(TR, true);
    const rel = vehicleImpulse(pv, v, r.nx, r.nz, false);
    if (rel > 1.5) impact = Math.max(impact, rel);
  }
  return impact;
}

// Interseção do braço da câmera com caixas orientadas dilatadas pela margem da lente.
// Teste em coordenadas locais, sem criar colisores no mundo para os carros da IA.
export function vehicleClearance(origin, dir, max, v) {
  const dx = origin.x - v.pos.x, dz = origin.z - v.pos.z;
  if (Math.abs(dx) > max + 7 || Math.abs(dz) > max + 7) return max;
  const fx = Math.sin(v.heading), fz = Math.cos(v.heading);
  const width = (v.radius ?? R_CAR) + 0.2;
  const length = (v.halfLen ?? HALF) + width;
  const height = (v.roof ?? 1.65) + 0.2;
  let near = 0, far = max;
  for (let axis = 0; axis < 3; axis++) {
    const p = axis === 0 ? dx * fz - dz * fx : axis === 1 ? dx * fx + dz * fz : origin.y - height / 2;
    const d = axis === 0 ? dir.x * fz - dir.z * fx : axis === 1 ? dir.x * fx + dir.z * fz : dir.y;
    const size = axis === 0 ? width : axis === 1 ? length : height / 2;
    if (Math.abs(d) < 1e-6) {
      if (Math.abs(p) > size) return max;
      continue;
    }
    const a = (-size - p) / d, b = (size - p) / d;
    near = Math.max(near, Math.min(a, b));
    far = Math.min(far, Math.max(a, b));
    if (far < near) return max;
  }
  return near > 0 ? Math.max(0.05, near - 0.04) : max;
}
