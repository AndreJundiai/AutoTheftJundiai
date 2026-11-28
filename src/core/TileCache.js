/**
 * Cache local PERMANENTE dos dados de mapa baixados em tempo de execução (IndexedDB do aparelho:
 * navegador, APK e versão PC). Indexado pela fonte + tile (z/x/y) ou pela caixa do bloco.
 * Área já visitada abre sem internet; nada é baixado duas vezes.
 */
const DB = 'atj-tiles', STORE = 'tiles';
let dbp = null;
function db() {
  dbp ??= new Promise((ok, fail) => {
    if (typeof indexedDB === 'undefined') return fail(new Error('sem IndexedDB'));
    const r = indexedDB.open(DB, 1);
    r.onupgradeneeded = () => r.result.createObjectStore(STORE);
    r.onsuccess = () => ok(r.result);
    r.onerror = () => fail(r.error);
  });
  return dbp;
}
export async function cacheGet(key) {
  try { const d = await db(); return await new Promise((ok) => { const q = d.transaction(STORE).objectStore(STORE).get(key); q.onsuccess = () => ok(q.result ?? null); q.onerror = () => ok(null); }); } catch { return null; }
}
export async function cachePut(key, value) {
  try { const d = await db(); await new Promise((ok) => { const t = d.transaction(STORE, 'readwrite'); t.objectStore(STORE).put(value, key); t.oncomplete = ok; t.onerror = ok; }); } catch { /* sem armazenamento: segue sem cache */ }
}
/** Busca no cache; se faltar, baixa com `fetcher()` e guarda. */
export async function cached(key, fetcher) {
  const hit = await cacheGet(key);
  if (hit != null) return { value: hit, fromCache: true };
  const value = await fetcher();
  if (value != null) cachePut(key, value);
  return { value, fromCache: false };
}
