import * as THREE from 'three';
import { mergeGeometries } from 'three/addons/utils/BufferGeometryUtils.js';
import { signTexture } from '../render/ProceduralTextures.js';
import { hyp } from '../core/math.js';
import { LUGARES } from './ImportantPlaces.js';

/**
 * Supermercados, atacadistas e pontos famosos de Jundiaí.
 * As POSIÇÕES vêm do OpenStreetMap (lojas com nome no mapa real); aqui só reconhecemos o nome e
 * erguemos um totem com letreiro INVENTADO (nome e cores nossos), pintado em Canvas 2D: o nome real, em `re`, só acha o lugar.
 * O letreiro usa a mesma textura como emissiveMap: à noite ele acende sozinho (o de 24 h, mais forte).
 * Nada é inventado: se uma loja não está no mapa do OSM daquele bloco, o totem dela não aparece.
 */
export const BRANDS = [
  { re: /\bboa\b.*(super|merc)|(super|merc).*\bboa\b|^boa$/i, text: 'SACOLA CHEIA', sub: 'SUPERMERCADOS', bg: '#2f6b4f', accent: '#f2b632' },
  { re: /tauste/i, text: 'BOM CARRINHO', sub: 'ABERTO 24 HORAS', bg: '#5a2f6b', accent: '#7fd1c7', glow: 1.7 },
  { re: /coopercica/i, text: 'TERRA DA UVA', sub: 'SUPERMERCADO', bg: '#6b2f5a', accent: '#c9e265' },
  { re: /s[ãa]o vicente/i, kind: /super|merc/i, text: 'CESTA DA SERRA', sub: 'SUPERMERCADO', bg: '#33566b', accent: '#f0a05a' },
  { re: /monte serrat/i, text: 'PRATELEIRA', sub: 'SUPERMERCADO', bg: '#7a4a1e', accent: '#f4f1ea' },
  { re: /rold[ãa]o/i, text: 'FARDO GRANDE', sub: 'ATACADO', bg: '#3d5a2a', accent: '#ffd97a' },
  { re: /\bassa[ií](?![a-z])/i, text: 'PALETE', sub: 'ATACADO', bg: '#7a3340', accent: '#a8d8f0' },
  { re: /atacad[ãa]o/i, text: 'CAIXA FECHADA', sub: 'ATACADO E VAREJO', bg: '#2a4a4f', accent: '#ff9f80' },
  { re: /\bfort\b/i, kind: /atacad/i, text: 'PESO PESADO', sub: 'ATACADO', bg: '#4a4238', accent: '#9fe0a0' },
  { re: /ricoy/i, text: 'COMPRA CERTA', sub: 'SUPERMERCADOS', bg: '#8a5a2b', accent: '#ffffff' },
  { re: /millen+ium/i, text: 'MIL SABORES', sub: 'SUPERMERCADO', bg: '#40356b', accent: '#ffc9de' },
  { re: /tarum[ãa]/i, kind: /super|merc/i, text: 'CAJU', sub: 'SUPERMERCADO', bg: '#20606b', accent: '#ffcf5c' },
  { re: /mercad[ãa]o/i, text: 'MERCADÃO', sub: 'VILA ARENS', bg: '#6d4c41', accent: '#ffc107' },
  { re: /jundia[ií] ?shopping/i, text: 'JUNDIAQUI', sub: 'SHOPPING', bg: '#164a48', accent: '#ffe9c4', glow: 1.3, tall: 1.5 },
  { re: /maxi shopping/i, text: 'MÍNI SHOPPING', sub: 'PEQUENO SÓ NO NOME', bg: '#c42c70', accent: '#26a4aa', glow: 1.3, tall: 1.5 },
];

// Pontos turísticos e prédios públicos: placa marrom de turismo (padrão brasileiro).
export const LANDMARKS = [
  { re: /catedral|desterro/i, text: 'CATEDRAL', sub: 'N. SRA. DO DESTERRO' },
  { re: /pa[çc]o municipal|prefeitura de jundia/i, text: 'PAÇO MUNICIPAL', sub: 'PREFEITURA' },
  { re: /terminal (central|vila arens|eloy|hortol|rami|colonia)/i, text: 'TERMINAL', sub: '' },
  { re: /fepasa/i, text: 'COMPLEXO FEPASA', sub: 'PATRIMÔNIO FERROVIÁRIO' },
  { re: /ponte torta/i, text: 'PONTE TORTA', sub: 'PATRIMÔNIO HISTÓRICO' },
  { re: /parque da cidade/i, text: 'PARQUE DA CIDADE', sub: '' },
  { re: /jardim bot[âa]nico/i, text: 'JARDIM BOTÂNICO', sub: '' },
  { re: /serra do japi/i, text: 'SERRA DO JAPI', sub: 'RESERVA BIOLÓGICA' },
];

// + todos os lugares importantes do Guia de Jundiaí (LugaresJundiai.json) ganham placa marrom de turismo
for (const l of LUGARES) if (l.placa && !LANDMARKS.some((m) => m.re.source === l.re.source)) LANDMARKS.push({ re: l.re, text: l.placa[0], sub: l.placa[1] || '' });
const SUPER = /supermarket|wholesale|convenience|greengrocer|mall|department_store/;

function match(place) {
  if (/dom ol[ií]vio/i.test(place.real)) return null; // o Empório da Resenha tem prédio modelado (src/map/Emporio.js), sem totem
  for (const b of BRANDS) if (b.re.test(place.real) && (!b.kind || b.kind.test(place.real) || SUPER.test(place.kind))) return { ...b, brand: true, sub: b.kind && !b.sub ? '' : b.sub };
  for (const l of LANDMARKS) if (l.re.test(place.real)) return { ...l, bg: '#6b3e1f', accent: '#ffffff', fg: '#ffffff', tourist: true };
  if (SUPER.test(place.kind)) { // outro mercado do mapa: letreiro com o nome inventado dele
    const hue = [...place.name].reduce((a, c) => a + c.charCodeAt(0), 0) % 360;
    return { text: place.name.toUpperCase().slice(0, 22), sub: place.kind === 'wholesale' ? 'ATACADO' : 'SUPERMERCADO', bg: `hsl(${hue},60%,34%)`, accent: '#ffd400', brand: true };
  }
  return null;
}

const POLE_MAT = new THREE.MeshLambertMaterial({ color: 0x5c6066 });
const poleCache = new Map();
function poles(W, H) { // dois postes numa geometria só
  const k = W + '|' + H;
  if (!poleCache.has(k)) poleCache.set(k, mergeGeometries([-0.35, 0.35].map((x) => new THREE.CylinderGeometry(0.16, 0.2, H, 8).translate(x * W, H / 2, 0))));
  return poleCache.get(k);
}
// Caixa do letreiro com UM material: frente e verso mostram o letreiro; as laterais pegam a cor de fundo
// da própria textura (um texel da borda). 1 draw call em vez de 6 (um por face).
function signBox(W, SH) {
  const g = new THREE.BoxGeometry(W, SH, 0.35), uv = g.attributes.uv;
  for (let face = 0; face < 4; face++) for (let i = 0; i < 4; i++) uv.setXY(face * 4 + i, 0.006, 0.5);
  g.clearGroups();
  return g;
}

export class Landmarks {
  constructor(game) {
    this.g = game;
    this.done = new Set();
    this.list = []; // { x, z, group, face, glow, color, name }
    this.night = 0;
  }

  /** Procura lojas/pontos novos (chamado depois de cada bloco do mapa montado). */
  scan() {
    const g = this.g;
    for (const p of g.streamer.places) {
      const key = p.name + '|' + Math.round(p.x / 25) + ',' + Math.round(p.z / 25);
      if (this.done.has(key)) continue;
      this.done.add(key);
      const m = match(p);
      if (m) this._totem(p, m);
    }
  }

  // Totem ao lado da rua mais próxima, perpendicular à via (visível nos dois sentidos).
  _totem(p, m) {
    const g = this.g, node = g.carGraph.nearest(p.x, p.z);
    let x = p.x, z = p.z, h = 0;
    if (node && hyp(node.x - p.x, node.z - p.z) < 120) {
      const dx = p.x - node.x, dz = p.z - node.z, d = hyp(dx, dz) || 1;
      // anda do centro da rua em direção à loja até sair da pista e da calçada (e de dentro de prédios)
      let k = Math.min(d, 9);
      x = node.x + (dx / d) * k; z = node.z + (dz / d) * k;
      for (let i = 0; i < 8 && g.streamer.insideBuilding(x, z); i++) { k -= 1; x = node.x + (dx / d) * k; z = node.z + (dz / d) * k; }
      const e = node.edges[0];
      if (e) { const o = g.carGraph.nodes.get(e.to); if (o) h = Math.atan2(o.x - node.x, o.z - node.z); }
    }
    const tall = m.tall || 1, H = (m.tourist ? 3.2 : 6.5) * tall, W = (m.tourist ? 3.6 : 5.2) * tall, SH = W * (192 / 512);
    const tex = signTexture(m.text, m.sub || '', m.bg, m.fg || '#ffffff', m.accent || '#ffd400');
    const face = new THREE.MeshLambertMaterial({ map: tex, emissiveMap: tex, emissive: 0xffffff, emissiveIntensity: 0.15 });
    const grp = new THREE.Group();
    const pole = new THREE.Mesh(poles(W, H), POLE_MAT);
    pole.castShadow = true;
    grp.add(pole);
    const box = new THREE.Mesh(signBox(W, SH), face);
    box.position.y = H + SH / 2;
    box.castShadow = true;
    grp.add(box);
    grp.position.set(x, 0, z);
    grp.rotation.y = h; // placa de frente para quem vem pela rua
    g.scene.add(grp);
    this.list.push({ x, z, group: grp, face, glow: m.glow || 1, color: m.accent && m.brand ? m.bg : '#8d5a2b', name: p.name, brand: !!m.brand, text: m.text });
  }

  /** Letreiros acendem à noite (o 24 h brilha mais). */
  setNight(k) {
    this.night = k;
    for (const s of this.list) s.face.emissiveIntensity = 0.12 + k * 0.95 * s.glow;
  }

  /** Só desenha os totens perto (o resto fica na névoa). */
  update(px, pz) {
    for (const s of this.list) s.group.visible = hyp(s.x - px, s.z - pz) < 520;
  }

  /** Marcadores do minimapa: mercados e pontos turísticos próximos. */
  markers(px, pz) {
    const out = [];
    for (const s of this.list) if (hyp(s.x - px, s.z - pz) < 450) out.push({ x: s.x, z: s.z, color: s.brand ? s.color : '#a0632f', r: 5 });
    return out;
  }
}
