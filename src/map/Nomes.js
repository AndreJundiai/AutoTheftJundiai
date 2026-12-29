import DADOS from '../../cpp/data/fofoca/nomes.json';

/**
 * Nomes fictícios dos comércios, com a mesma lista e a mesma conta do jogo C++ (cpp/src/map/Nomes.cpp).
 * O mapa real só diz onde há uma farmácia; a placa, o GPS, as missões e as falas mostram o nome inventado.
 * Lugar público (praça, parque, estação) fica com o nome de verdade.
 */
const semAcento = (s) => s.normalize('NFD').replace(/[\u0300-\u036f]/g, '').toLowerCase();
const inteira = (t, p) => new RegExp(`(^|[^a-z0-9])${p}([^a-z0-9]|$)`).test(t);
function semente(s) {
  let h = 2166136261;
  for (const b of new TextEncoder().encode(s)) h = Math.imul(h ^ b, 16777619) >>> 0;
  h ^= h >>> 15; h = Math.imul(h, 0x85ebca6b) >>> 0;
  return (h ^ (h >>> 13)) >>> 0;
}

/** Nome que o jogador vê para o lugar `real` da categoria `tipo`. */
export function nomeNaTela(real, tipo = '') {
  const cat = semAcento(tipo), r = semAcento(real);
  if (DADOS.publicos.some((p) => inteira(cat, p))) return real;
  const t = cat + ' ' + r;
  const g = DADOS.grupos.find((x) => x.prefixos.length && x.palavras.some((p) => (x.inteira ? inteira(t, p) : t.includes(p))));
  const pre = g ? g.prefixos : DADOS.padrao, h = semente(r);
  return pre[h % pre.length] + ' ' + DADOS.apelidos[(h >>> 8) % DADOS.apelidos.length];
}
