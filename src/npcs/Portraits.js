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
