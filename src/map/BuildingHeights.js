/**
 * Altura e aparência dos prédios a partir dos DADOS REAIS do mapa (Overture / OpenStreetMap), com uma
 * estimativa só quando o dado não existe. Puro (sem three.js): roda no worker do mapa e nos testes.
 *
 * Ordem de confiança:
 *  1. altura em metros (`height`) ou número de andares (`building:levels`, `num_floors` do Overture) → usa;
 *  2. um lugar real dentro da planta chamado "Edifício…", "Condomínio Edifício…", "Residencial…", "Torre…"
 *     (Overture places / OSM) → é prédio de apartamentos: torre de 8 a 22 andares, maior se a planta é grande;
 *  3. tipo do prédio (`apartments`, `house`, `industrial`, `church`…) + tamanho da planta + distância do Centro
 *     → perfil típico de Jundiaí: casas de 1–2 andares nos bairros, sobrados e prédios baixos perto do Centro,
 *     galpões baixos e largos nas plantas enormes fora do Centro.
 * A escolha "aleatória" é sempre a mesma para o mesmo prédio (semente pela posição), então não muda entre visitas.
 */

/** Centro de Jundiaí (Catedral do Desterro), lon/lat. */
export const CENTRO_JUNDIAI = { lon: -46.8845, lat: -23.1866 };

const MARCA_PREDIO = /^(?:condom[ií]nio\s+)?(?:edif[ií]cio|ed\.)\s|^(?:condom[ií]nio\s+)?residencial\s|^torre\s|\bapartamentos\b|\bflat\b/i;
// "Administração de Condomínios", "Condomínio Express (limpeza)" etc. não são o prédio em si
const NAO_E_PREDIO = /service|management|cleaning|b2b|repair|store|agency|shop|salon|clinic|restaurant|school/i;

/** O lugar (nome + categoria) indica um prédio de apartamentos real? */
export function isTowerMarker(name = '', cat = '') {
  if (/condominium|apartment|residential_building/i.test(cat)) return true;
  return MARCA_PREDIO.test(name.trim()) && !NAO_E_PREDIO.test(cat);
}

const hash = (s) => { const x = Math.sin(s * 127.1 + 311.7) * 43758.5453; return x - Math.floor(x); };
/** Semente estável pela posição do prédio (a mesma em qualquer bloco ou visita). */
export const seedAt = (x, z) => Math.round(x * 0.37) * 7919 + Math.round(z * 0.37) * 104729;

const RES = new Set(['house', 'residential', 'detached', 'terrace', 'semidetached_house', 'bungalow', 'farm']);
const IND = new Set(['industrial', 'warehouse', 'factory', 'shed', 'manufacture', 'hangar', 'storage_tank', 'barn']);
const LOW = new Set(['garage', 'garages', 'carport', 'kiosk', 'outbuilding', 'service', 'hut', 'cabin', 'toilets', 'transformer_tower']);

/**
 * Andares e altura (m) do prédio.
 * @param {object} t etiquetas (OSM ou convertidas do Overture)
 * @param {{area:number, dCentro:number, seed:number, tower?:boolean}} o planta (m²), distância do Centro (m),
 *   semente e se um lugar "Edifício…" real está dentro da planta
 * @returns {{lv:number, h:number, fonte:'real'|'lugar'|'estimado', industrial:boolean}}
 */
export function buildingLevels(t, { area, dCentro, seed, tower = false }) {
  const r = (k) => hash(seed + k);
  const b = t.building || 'yes';
  let lv = parseFloat(t['building:levels']) || 0, h = parseFloat(t.height) || 0;
  if (h || lv) {
    if (!lv) lv = Math.max(1, Math.round((h - 0.6) / 3.2));
    if (!h) h = lv * 3.2 + 0.6;
    return { lv, h, fonte: 'real', industrial: IND.has(b) };
  }
  if (tower && area > 150) {
    const base = area > 600 ? 12 : 8;
    lv = base + Math.floor(r(1) * (area > 600 ? 11 : 9));
    return { lv, h: lv * 2.95 + 1.5, fonte: 'lugar', industrial: false };
  }
  const centro = dCentro < 900, perto = dCentro < 1800;
  if (LOW.has(b) || area < 18) lv = 1;
  else if (IND.has(b) || (area > 1500 && !perto && !RES.has(b) && b !== 'apartments')) {
    h = 6.5 + r(9) * 4;
    return { lv: 2, h, fonte: 'estimado', industrial: true };
  } else if (b === 'apartments') lv = area > 250 ? (centro ? 6 : 4) + Math.floor(r(2) * (centro ? 9 : 6)) : 3 + Math.floor(r(2) * 2);
  else if (b === 'church' || b === 'cathedral' || b === 'chapel') lv = 2;
  else if (RES.has(b) || area < 300) lv = 1 + (r(3) < (centro ? 0.65 : perto ? 0.42 : 0.3) ? 1 : 0);
  else if (centro) lv = 2 + Math.floor(r(4) * 4); // Centro: sobrados comerciais e prédios baixos
  else if (perto) lv = 1 + Math.floor(r(4) * 3);
  else lv = 1 + (r(4) < 0.35 ? 1 : 0);
  return { lv, h: lv * 3.2 + 0.6, fonte: 'estimado', industrial: false };
}

/** Cor "#rrggbb" válida ou null (facade_color / roof_color do Overture, building:colour do OSM). */
export function realColor(c) {
  if (typeof c !== 'string') return null;
  const m = c.trim().match(/^#?([0-9a-f]{6})$/i);
  return m ? parseInt(m[1], 16) : null;
}
