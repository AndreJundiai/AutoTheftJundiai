/**
 * Leitor mínimo de PMTiles v3 (o formato dos mapas do Overture Maps): lê só os pedaços do arquivo que
 * interessam, por HTTP Range, sem baixar o arquivo inteiro (o de prédios do mundo tem 180 GB).
 * Especificação: github.com/protomaps/PMTiles/blob/main/spec/v3/spec.md
 */
const enc = { 1: 'none', 2: 'gzip' };

async function inflate(buf, compression) {
  if (compression !== 2) return new Uint8Array(buf);
  const ds = new Blob([buf]).stream().pipeThrough(new DecompressionStream('gzip'));
  return new Uint8Array(await new Response(ds).arrayBuffer());
}

function readVarint(p) {
  let v = 0, shift = 0, b;
  do { b = p.buf[p.pos++]; v += (b & 0x7f) * 2 ** shift; shift += 7; } while (b & 0x80);
  return v;
}

function parseDirectory(buf) {
  const p = { buf, pos: 0 }, n = readVarint(p), E = [];
  let last = 0;
  for (let i = 0; i < n; i++) { last += readVarint(p); E.push({ tileId: last, offset: 0, length: 0, runLength: 1 }); }
  for (let i = 0; i < n; i++) E[i].runLength = readVarint(p);
  for (let i = 0; i < n; i++) E[i].length = readVarint(p);
  for (let i = 0; i < n; i++) { const v = readVarint(p); E[i].offset = v === 0 && i > 0 ? E[i - 1].offset + E[i - 1].length : v - 1; }
  return E;
}

// z/x/y → número do tile na curva de Hilbert do PMTiles
export function zxyToTileId(z, x, y) {
  let acc = 0;
  for (let t = 0; t < z; t++) acc += 4 ** t;
  const n = 2 ** z;
  let rx, ry, d = 0, tx = x, ty = y;
  for (let s = n / 2; s >= 1; s /= 2) {
    rx = (tx & s) > 0 ? 1 : 0; ry = (ty & s) > 0 ? 1 : 0;
    d += s * s * ((3 * rx) ^ ry);
    if (ry === 0) { if (rx === 1) { tx = s - 1 - tx; ty = s - 1 - ty; } [tx, ty] = [ty, tx]; }
  }
  return acc + d;
}

function findEntry(E, id) {
  let lo = 0, hi = E.length - 1;
  while (lo <= hi) {
    const m = (lo + hi) >> 1, c = id - E[m].tileId;
    if (c > 0) lo = m + 1; else if (c < 0) hi = m - 1; else return E[m];
  }
  if (hi >= 0) { const e = E[hi]; if (e.runLength === 0) return e; if (id - e.tileId < e.runLength) return e; }
  return null;
}

export class PMTiles {
  constructor(url, { timeout = 20000 } = {}) { this.url = url; this.timeout = timeout; this.dirs = new Map(); }
  async _range(offset, length) {
    const r = await fetch(this.url, { headers: { Range: `bytes=${offset}-${offset + length - 1}` }, signal: AbortSignal.timeout(this.timeout) });
    if (r.status !== 206 && r.status !== 200) throw new Error('pmtiles HTTP ' + r.status);
    return new Uint8Array(await r.arrayBuffer());
  }
  async header() {
    if (this.h) return this.h;
    const b = await this._range(0, 16384), v = new DataView(b.buffer);
    if (String.fromCharCode(...b.slice(0, 7)) !== 'PMTiles' || b[7] !== 3) throw new Error('não é PMTiles v3');
    const u64 = (o) => Number(v.getBigUint64(o, true));
    this.h = { rootOff: u64(8), rootLen: u64(16), metaOff: u64(24), metaLen: u64(32), leafOff: u64(40), leafLen: u64(48), dataOff: u64(56), dataLen: u64(64),
      internalCompression: b[97], tileCompression: b[98], tileType: b[99], minZoom: b[100], maxZoom: b[101], first16k: b };
    return this.h;
  }
  async _dir(offset, length) {
    const k = offset + ':' + length;
    if (!this.dirs.has(k)) {
      const h = await this.header();
      const raw = offset + length <= 16384 ? h.first16k.slice(offset, offset + length) : await this._range(offset, length);
      this.dirs.set(k, parseDirectory(await inflate(raw, h.internalCompression)));
    }
    return this.dirs.get(k);
  }
  /** Bytes (já descomprimidos) do tile z/x/y, ou null se não existir. */
  async tile(z, x, y) {
    const h = await this.header(), id = zxyToTileId(z, x, y);
    let off = h.rootOff, len = h.rootLen;
    for (let depth = 0; depth < 4; depth++) {
      const e = findEntry(await this._dir(off, len), id);
      if (!e) return null;
      if (e.runLength > 0) return inflate(await this._range(h.dataOff + e.offset, e.length), h.tileCompression);
      off = h.leafOff + e.offset; len = e.length; // diretório-folha
    }
    return null;
  }
}
export const compressionName = (c) => enc[c] || 'outro';
