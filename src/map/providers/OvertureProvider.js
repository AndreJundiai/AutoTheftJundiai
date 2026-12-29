import { VectorTile } from '@mapbox/vector-tile';
import Pbf from 'pbf';
import { PMTiles } from './PMTiles.js';
import { cached } from '../../core/TileCache.js';
import { nodeId, toGeo, intersects, tileBoxZ, clipPolygon, clipLine } from '../VectorTileSource.js';

/**
 * Adaptador OVERTURE MAPS (Meta, Microsoft, Amazon, TomTom — dados abertos, sem chave).
 * Lê em tempo de execução os PMTiles oficiais (S3 da AWS, CORS liberado), só os tiles da área do bloco,
 * por HTTP Range, e converte para o formato de elementos que o resto do jogo usa (o mesmo do Overpass):
 *  - buildings: prédios com altura / andares / tipo (inclui o Google Open Buildings);
 *  - transportation: ruas com nome e tipo, calçadas e trilhos;
 *  - places: lugares com nome e categoria (vira ponto de interesse para as missões);
 *  - base: parques, gramados e água.
 * Cada tile baixado fica no cache local (TileCache): não baixa duas vezes e funciona offline depois.
 */
export const OVERTURE_RELEASE = '2026-11-18.0'; // reserva: versão conhecida quando não dá para consultar a lista
const BUCKET = 'https://overturemaps-extras-us-west-2.s3.amazonaws.com/';
const THEMES = ['buildings', 'transportation', 'places', 'base'];
const files = new Map();
let release = OVERTURE_RELEASE;
const pm = (theme) => files.get(theme) || files.set(theme, new PMTiles(`${BUCKET}tiles/${release}/${theme}.pmtiles`)).get(theme);

/** Maior versão "AAAA-MM-DD.N" da listagem do S3 do Overture (XML), ou null. */
export function newestRelease(xml) {
  const v = [...String(xml).matchAll(/<Prefix>tiles\/(\d{4}-\d{2}-\d{2}\.\d+)\/<\/Prefix>/g)].map((m) => m[1]);
  return v.sort((a, b) => { const [da, na] = a.split('.'), [db, nb] = b.split('.'); return da < db ? -1 : da > db ? 1 : na - nb; }).pop() || null;
}

const LS = (k, v) => { try { if (v === undefined) return localStorage.getItem(k); localStorage.setItem(k, v); } catch { return null; } return null; };
let releaseP = null;
/**
 * Versão mais nova dos mapas do Overture (sai uma por mês, com prédios e lugares atualizados).
 * Consulta a lista do S3 no máximo uma vez por dia; sem internet usa a última conhecida.
 * @returns {Promise<{atual:string, anterior:string|null}>}
 */
export function overtureRelease() {
  releaseP ??= (async () => {
    const saved = LS('ov-release'), prev = LS('ov-release-prev'), t = +LS('ov-release-t') || 0;
    let atual = saved || OVERTURE_RELEASE;
    if (Date.now() - t > 864e5 && typeof fetch === 'function') {
      try {
        const ctl = new AbortController(), to = setTimeout(() => ctl.abort(), 4000);
        const r = await fetch(`${BUCKET}?list-type=2&prefix=tiles/&delimiter=/`, { signal: ctl.signal });
        clearTimeout(to);
        const n = r.ok ? newestRelease(await r.text()) : null;
        if (n) { if (n !== atual && saved) LS('ov-release-prev', saved); atual = n; LS('ov-release', n); LS('ov-release-t', String(Date.now())); }
      } catch { /* sem internet: segue com a última versão conhecida */ }
    }
    if (atual !== release) { release = atual; files.clear(); decoded.clear(); }
    return { atual, anterior: LS('ov-release-prev') || prev || null };
  })();
  return releaseP;
}

const ROAD = { motorway: 'motorway', trunk: 'trunk', primary: 'primary', secondary: 'secondary', tertiary: 'tertiary', residential: 'residential',
  living_street: 'living_street', unclassified: 'unclassified', unknown: 'unclassified', service: 'service', track: 'service',
  pedestrian: 'pedestrian', footway: 'footway', sidewalk: 'footway', steps: 'steps', path: 'path', cycleway: 'cycleway', bridleway: 'path' };

// categoria do Overture → etiquetas no estilo OSM (letreiros, missões e "Empório da Resenha" continuam funcionando)
export function placeTags(cat = '', name = '') {
  const c = cat.toLowerCase(), t = { name };
  if (/supermarket|grocery|wholesale/.test(c)) t.shop = 'supermarket';
  else if (/pharmacy|drugstore/.test(c)) t.amenity = 'pharmacy';
  else if (/hospital|emergency|urgent_care/.test(c)) t.amenity = 'hospital';
  else if (/clinic|dental|doctor|health/.test(c)) t.amenity = 'clinic';
  else if (/bank|atm|financial/.test(c)) t.amenity = 'bank';
  else if (/police/.test(c)) t.amenity = 'police';
  else if (/fire_station|firefighter/.test(c)) t.amenity = 'fire_station';
  else if (/bus_station|train_station|transit|railway|subway/.test(c)) t.amenity = 'bus_station';
  else if (/park|garden|plaza|square|playground/.test(c)) t.leisure = 'park';
  else if (/monument|memorial|landmark|museum|historic/.test(c)) t.historic = 'monument';
  else if (/church|religious|temple|place_of_worship/.test(c)) t.amenity = 'place_of_worship';
  else if (/factory|industrial|warehouse|manufactur/.test(c)) t.industrial = 'yes';
  else if (/jewel/.test(c)) t.shop = 'jewelry';
  else if (/restaurant|eatery|cafe|bakery|bar|food/.test(c)) t.amenity = 'restaurant';
  else t.shop = c || 'yes';
  t._cat = c;
  return t;
}
const jparse = (s) => { try { return typeof s === 'string' ? JSON.parse(s) : s; } catch { return null; } };

function tilesFor([s, w, n, e], z) {
  const N = 2 ** z, lx = (lon) => Math.floor(((lon + 180) / 360) * N), ly = (lat) => { const r = (lat * Math.PI) / 180; return Math.floor(((1 - Math.log(Math.tan(r) + 1 / Math.cos(r)) / Math.PI) / 2) * N); };
  const out = [];
  for (let x = lx(w); x <= lx(e); x++) for (let y = ly(n); y <= ly(s); y++) out.push([z, x, y]);
  return out;
}

// tile decodificado em memória (os dos blocos vizinhos são os mesmos: decodifica uma vez só)
const decoded = new Map();
async function tile(theme, z, x, y, signal) {
  const key = `ov/${release}/${theme}/${z}/${x}/${y}`;
  if (decoded.has(key)) return decoded.get(key);
  const { value } = await cached(key, async () => { if (signal?.aborted) throw new Error('cancelado'); return (await pm(theme).tile(z, x, y)) || new Uint8Array(0); });
  const vt = value?.length ? new VectorTile(new Pbf(value)) : null;
  decoded.set(key, vt);
  if (decoded.size > 12) decoded.delete(decoded.keys().next().value);
  return vt;
}

/** Elementos (formato Overpass) do bloco [sul, oeste, norte, leste]. */
export async function loadFromOverture(bounds, signal, onStep = () => {}) {
  await overtureRelease();
  const els = [];
  let step = 0;
  for (const theme of THEMES) {
    const z = theme === 'base' ? 13 : 14;
    for (const [tz, x, y] of tilesFor(bounds, z)) {
      const vt = await tile(theme, tz, x, y, signal);
      if (vt) convert(theme, vt, tz, x, y, bounds, els);
    }
    onStep(++step / THEMES.length, theme);
  }
  return { elements: els };
}

function polys(geom) { return geom.type === 'Polygon' ? [geom.coordinates] : geom.type === 'MultiPolygon' ? geom.coordinates : []; }
function lines(geom) { return geom.type === 'LineString' ? [geom.coordinates] : geom.type === 'MultiLineString' ? geom.coordinates : []; }

function convert(theme, vt, z, x, y, bounds, els) {
  const tb = tileBoxZ(x, y, z), sfx = `@${z}/${x}/${y}`;
  const each = (layer, fn) => { const L = vt.layers[layer]; if (L) for (let i = 0; i < L.length; i++) fn(L.feature(i).toGeoJSON(x, y, z)); };
  const area = (f, tags, idp) => {
    polys(f.geometry).forEach((poly, k) => {
      const ring = poly[0]?.length >= 4 ? clipPolygon(poly[0], tb) : null;
      if (!ring || ring.length < 4 || !intersects(ring, bounds)) return;
      els.push({ type: 'way', id: `${idp}${f.properties.id || ''}${k}${sfx}`, tags, geometry: toGeo(ring) });
    });
  };
  if (theme === 'buildings') each('building', (f) => {
    const p = f.properties;
    if (p.is_underground === true || p.class === 'roof') return; // marquises de posto etc. não são prédios
    const tags = { building: p.class || p.subtype || 'yes' };
    if (p.height) tags.height = String(p.height);
    if (p.num_floors) tags['building:levels'] = String(p.num_floors);
    if (p['@name']) tags.name = p['@name'];
    // aparência real quando o Overture tem (vem do OSM e de levantamentos): cor da fachada e do telhado, formato do telhado
    if (p.facade_color) tags['building:colour'] = p.facade_color;
    if (p.roof_color) tags['roof:colour'] = p.roof_color;
    if (p.roof_shape) tags['roof:shape'] = p.roof_shape;
    if (p.facade_material) tags['building:material'] = p.facade_material;
    if (p.id) tags._sid = p.id; // mesmo prédio cortado em dois tiles = mesma altura
    if (p.subtype === 'industrial') tags._zone = 'industrial';
    else if (p.subtype === 'commercial') tags._zone = 'commercial';
    area(f, tags, 'ovb');
  });
  if (theme === 'transportation') each('segment', (f) => {
    const p = f.properties;
    const rail = p.subtype === 'rail';
    const hw = rail ? null : ROAD[p.subclass === 'sidewalk' || p.subclass === 'crosswalk' ? 'sidewalk' : p.class];
    if (!rail && !hw) return;
    for (const line of lines(f.geometry).flatMap((l) => clipLine(l, tb))) {
      if (line.length < 2 || !intersects(line, bounds)) continue;
      const tags = rail ? { railway: 'rail' } : { highway: hw };
      if (p['@name']) tags.name = p['@name'];
      els.push({ type: 'way', id: `ovs${p.id || ''}${sfx}${line.length}`, tags, nodes: line.map(nodeId), geometry: toGeo(line) });
    }
  });
  if (theme === 'places') each('place', (f) => {
    const p = f.properties;
    if (f.geometry.type !== 'Point' || !p['@name'] || (p.confidence ?? 1) < 0.4) return;
    const [lon, lat] = f.geometry.coordinates;
    if (!intersects([[lon, lat]], bounds)) return;
    const tax = jparse(p.taxonomy);
    els.push({ type: 'node', id: `ovp${p.id || nodeId([lon, lat])}`, lat, lon, tags: placeTags(tax?.primary || p.basic_category || '', p['@name']) });
  });
  if (theme === 'base') {
    each('land_use', (f) => { const c = f.properties.subtype + '/' + f.properties.class; if (/park|managed\/grass|recreation|cemetery\/|garden/.test(c)) area(f, { leisure: 'park' }, 'ovl'); });
    each('water', (f) => { if (f.geometry.type !== 'LineString' && f.geometry.type !== 'MultiLineString') area(f, { natural: 'water' }, 'ovw'); });
  }
}
