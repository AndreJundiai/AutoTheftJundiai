import multiavatar from '@multiavatar/multiavatar/esm';

/**
 * Rosto de cada NPC gerado pelo Multiavatar (Avatars by Multiavatar.com): um desenho único a partir do id
 * do NPC, sempre o mesmo para o mesmo NPC, sem baixar nenhuma imagem. Bilhões de combinações.
 * Só é gerado quando aparece na tela (conversa, galeria) e fica guardado num cache pequeno.
 */
const cache = new Map();
const MAX = 200;

/** Imagem (data URL SVG) do rosto do NPC. */
export function portraitURL(id) {
  let u = cache.get(id);
  if (u) { cache.delete(id); cache.set(id, u); return u; }
  u = 'data:image/svg+xml;charset=utf-8,' + encodeURIComponent(multiavatar(String(id)));
  cache.set(id, u);
  if (cache.size > MAX) cache.delete(cache.keys().next().value);
  return u;
}

// ---- cores do rosto → aparência do boneco 3D (para o NPC combinar com o retrato) ----
// Pontos no desenho de 231×231 do Multiavatar: pescoço = pele, parte de baixo = roupa, topo = cabelo/chapéu.
const PTS = { pele: [[115, 182], [115, 176]], roupa: [[85, 212], [146, 212], [100, 205], [131, 205], [115, 222]], cabelo: [[115, 38], [80, 55], [150, 55]], fundo: [[200, 30], [31, 30], [12, 115]] };
const looks = new Map(), waiting = new Set();

const toHex = ([r, g, b]) => (r << 16) | (g << 8) | b;
const near = (a, b, t = 40) => a && b && Math.abs(a[0] - b[0]) + Math.abs(a[1] - b[1]) + Math.abs(a[2] - b[2]) < t;
/** Cor mais frequente da lista (amostras parecidas contam juntas). */
export function dominant(list) {
  let best = null, bn = 0;
  for (const c of list) { const n = list.filter((o) => near(c, o)).length; if (n > bn) { bn = n; best = c; } }
  return best;
}
/** Pele de gente: se o desenho tiver pele de outra cor (verde, azul...), usa o tom humano mais parecido em brilho. */
const SKIN_TONES = [[255, 224, 196], [241, 194, 158], [224, 172, 128], [198, 134, 90], [160, 102, 64], [120, 74, 44], [86, 52, 32]];
export function humanSkin(c) {
  if (c && c[0] >= c[1] - 4 && c[1] >= c[2] - 10 && c[0] - c[2] > 10) return c;
  const L = c ? (c[0] + c[1] + c[2]) / 3 : 170;
  return SKIN_TONES.reduce((a, b) => (Math.abs((b[0] + b[1] + b[2]) / 3 - L) < Math.abs((a[0] + a[1] + a[2]) / 3 - L) ? b : a));
}

/**
 * Cores do rosto do NPC { skin, shirt, hair } (0xRRGGBB) ou null enquanto não ficaram prontas.
 * A primeira chamada desenha o rosto num canvas pequeno e lê as cores (alguns ms, uma vez por NPC).
 */
export function avatarLook(id) {
  if (looks.has(id)) return looks.get(id);
  if (!waiting.has(id) && typeof Image !== 'undefined' && typeof document !== 'undefined') {
    waiting.add(id);
    const img = new Image();
    img.onload = () => {
      try {
        const c = document.createElement('canvas'); c.width = c.height = 231;
        const x = c.getContext('2d', { willReadFrequently: true }); x.drawImage(img, 0, 0);
        const px = (u, v) => { const d = x.getImageData(u, v, 1, 1).data; return d[3] < 200 ? null : [d[0], d[1], d[2]]; }; // fora do círculo = transparente
        const get = (k) => PTS[k].map(([u, v]) => px(u, v)).filter(Boolean);
        const fundo = dominant(get('fundo')), pele = humanSkin(dominant(get('pele')));
        const roupa = dominant(get('roupa').filter((c) => !near(c, pele, 60) && !near(c, fundo)));
        const cabelo = dominant(get('cabelo').filter((c) => !near(c, fundo)));
        looks.set(id, { skin: toHex(pele), shirt: roupa ? toHex(roupa) : null, hair: cabelo && !near(cabelo, pele, 60) ? toHex(cabelo) : null, bald: !cabelo });
      } catch { looks.set(id, null); }
      waiting.delete(id);
    };
    img.onerror = () => { looks.set(id, null); waiting.delete(id); };
    img.src = portraitURL(id);
  }
  return undefined;
}
