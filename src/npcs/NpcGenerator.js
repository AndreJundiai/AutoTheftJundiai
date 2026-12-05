/**
 * Gerador de NPCs com nome, profissão e fala (puro: sem three.js, roda nos testes).
 *
 * Cada lugar real do mapa (padaria, posto, farmácia, bar...) ganha um funcionário: nome brasileiro, profissão
 * do lugar, uniforme, turno (dia ou noite) e falas próprias. É sempre o MESMO NPC no mesmo lugar (semente
 * pelo id do lugar), então o "Seu Zé da padaria" continua lá quando você volta.
 * NPCs feitos à mão ficam em `npcs.json` (mesma estrutura; veja `docs/NPCS.md`) e têm prioridade.
 */

import DADOS from './profissoes.json' with { type: 'json' };

// Nomes e profissões ficam em dados (profissoes.json), lidos também pela versão C++ (cpp/src/game/NamedNpcs.cpp).
const M = DADOS.nomes.m;
const F = DADOS.nomes.f;
const SOBRENOMES = DADOS.nomes.sobrenomes;

/**
 * Profissão por tipo de lugar (de profissoes.json). `look`: uniforme (cores 0xRRGGBB; no JSON "#RRGGBB").
 * `turno`: 'dia' (7h–19h), 'noite' (17h–2h) ou 'sempre'. `falas`: frases da profissão; {local}, {rua}, {nome} e
 * {jogador} são trocados na hora.
 */
const cor = (c) => (typeof c === 'string' ? parseInt(c.replace('#', ''), 16) : c);
export const PROFISSOES = Object.fromEntries(Object.entries(DADOS.profissoes).map(([k, p]) =>
  [k, { ...p, look: { ...p.look, shirt: cor(p.look.shirt), pants: cor(p.look.pants) } }]));

/** Profissão pela categoria/tipo do lugar (etiquetas do OSM ou do Overture). */
export function professionFor(kind = '', cat = '', name = '') {
  const k = String(kind).toLowerCase(), n = String(name).toLowerCase();
  if (/bakery|padaria|panifica/.test(k + ' ' + n)) return 'padeiro';
  if (/supermarket|grocery|wholesale|convenience|mercado|atacad/.test(k + ' ' + n)) return 'caixa';
  if (/fuel|posto|gas_station/.test(k + ' ' + n)) return 'frentista';
  if (cat === 'farmacia' || /pharmacy|chemist/.test(k)) return 'farmaceutico';
  if (cat === 'hospital' || /clinic|dentist|doctor|hospital/.test(k)) return 'enfermeiro';
  if (cat === 'delegacia' || /police/.test(k)) return 'policial';
  if (cat === 'banco' || /bank|atm/.test(k)) return 'seguranca';
  if (/hairdresser|barber|beauty|salao|barbearia/.test(k + ' ' + n)) return 'barbeiro'; // antes do bar ("barbearia" contém "bar")
  if (/\bbar\b|pub|nightclub|choperia|boteco/.test(k + ' ' + n)) return 'garcom'; // palavra inteira: "Barbosa" não é bar
  if (/restaurant|cafe|fast_food|food|pizz|lanch|cantina/.test(k + ' ' + n)) return /restaurant|pizz|cantina/.test(k + ' ' + n) ? 'cozinheiro' : 'garcom';
  if (/school|college|university|escola|emeb|colegio|faculdade/.test(k + ' ' + n)) return 'professor';
  if (/car_repair|automotive|mecanica|auto ?center|borracharia/.test(k + ' ' + n)) return 'mecanico';
  if (cat === 'parque' || cat === 'praca' || cat === 'monumento') return 'aposentado';
  if (cat === 'industria' || cat === 'armazem') return 'zelador';
  if (cat === 'comercio' || /shop|store|clothes|shoes|electronics|hardware|furniture/.test(k)) return 'vendedor';
  return null;
}

const hashStr = (s) => { let h = 2166136261; for (let i = 0; i < s.length; i++) { h ^= s.charCodeAt(i); h = Math.imul(h, 16777619); } return h >>> 0; };
const rng = (seed) => () => { seed = (seed + 0x6d2b79f5) | 0; let t = Math.imul(seed ^ (seed >>> 15), 1 | seed); t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t; return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
const pickOf = (a, r) => a[Math.floor(r() * a.length)];

/**
 * NPC do lugar (sempre o mesmo para o mesmo lugar) ou null se o lugar não tem profissão.
 * @param {{id:string, name:string, kind?:string, cat?:string, x:number, z:number}} place
 */
export function npcForPlace(place) {
  const prof = professionFor(place.kind, place.cat, place.name);
  if (!prof) return null;
  const seed = hashStr(place.id || place.name), r = rng(seed);
  const genero = r() < 0.5 ? 'f' : 'm';
  const nome = pickOf(genero === 'f' ? F : M, r), sobrenome = pickOf(SOBRENOMES, r);
  const idade = prof === 'aposentado' ? 62 + Math.floor(r() * 20) : 19 + Math.floor(r() * 42);
  const trat = idade >= 50 ? (genero === 'f' ? 'Dona' : 'Seu') : '';
  return { id: 'npc_' + (place.id || hashStr(place.name)), nome, sobrenome, tratamento: trat, genero, idade, profissao: prof, local: place.name, x: place.x, z: place.z, seed, falas: [] };
}

/** Nome para mostrar: "Seu José", "Juliana Rocha". */
export const displayName = (n) => (n.tratamento ? `${n.tratamento} ${n.nome}` : `${n.nome} ${n.sobrenome || ''}`).trim();
/** "padeira da Padaria Pirapora" */
export function roleLine(n) {
  const P = PROFISSOES[n.profissao];
  const cargo = P ? P[n.genero] || P.m : n.profissao || '';
  return n.local ? `${cargo} · ${n.local}` : cargo;
}

/** O NPC trabalha a esta hora? */
export function onShift(n, hora) {
  const t = n.turno || PROFISSOES[n.profissao]?.turno || 'dia';
  if (t === 'sempre') return true;
  if (t === 'noite') return hora >= 17 || hora < 2;
  return hora >= 7 && hora < 19;
}

const GERAIS = {
  manha: ['Bom dia! Já tomou café?', 'Que frio hoje cedo, hein.'],
  tarde: ['Boa tarde! Calor danado.', 'Essa hora o trânsito na Nove de Julho para.'],
  noite: ['Boa noite. Cuidado andando por aí a essa hora.', 'Já tô quase fechando.'],
  chuva: ['Que chuvarada! Tá tudo alagado perto da ponte.', 'Molhou tudo, né?'],
  procurado: ['Ih, tá todo mundo falando de você na rádio...', 'Sai daqui, a polícia tá atrás de você!', 'Não quero confusão no meu trabalho.'],
};

/**
 * Próxima fala do NPC. Alterna entre as falas da profissão, as do próprio NPC (npcs.json) e as do momento
 * (hora, chuva, polícia atrás do jogador). `vez` = quantas vezes já conversou (a fala muda a cada conversa).
 */
export function nextLine(n, { hora = 12, chuva = false, procurado = 0, rua = 'rua', jogador = 'André', vez = 0 } = {}) {
  if (procurado >= 2) return fill(GERAIS.procurado[vez % GERAIS.procurado.length], n, rua, jogador);
  const proprias = n.falas?.length ? n.falas : [];
  const prof = PROFISSOES[n.profissao]?.falas || [];
  const momento = chuva ? GERAIS.chuva : hora < 12 ? GERAIS.manha : hora < 18 ? GERAIS.tarde : GERAIS.noite;
  // primeira conversa: cumprimento + apresentação; depois: falas próprias, da profissão e do momento
  if (vez === 0) { const cargo = roleLine(n).split(' · ')[0]; return fill(`${momento[n.seed % momento.length]} Sou ${displayName(n)}, ${cargo}${n.local ? ` aqui em ${n.local}` : ''}.`, n, rua, jogador); }
  const pool = [...proprias, ...proprias, ...prof, momento[(n.seed + vez) % momento.length]];
  return fill(pool[(n.seed + vez) % pool.length], n, rua, jogador);
}

function fill(s, n, rua, jogador) {
  return s.replaceAll('{local}', n.local || 'aqui').replaceAll('{rua}', rua || 'rua').replaceAll('{nome}', displayName(n)).replaceAll('{jogador}', jogador);
}

/**
 * NPCs feitos à mão (npcs.json) → mesmo formato dos gerados. Cada um precisa de `nome` e de onde fica:
 * `lat`/`lon` OU `perto_de` (parte do nome de um lugar real carregado no mapa).
 */
export function normalizeCustom(list = []) {
  return list.filter((c) => c && c.nome && ((c.lat != null && c.lon != null) || c.perto_de)).map((c, i) => ({
    id: 'npc_custom_' + (c.id || i), custom: true,
    nome: c.nome, sobrenome: c.sobrenome || '', tratamento: c.tratamento || '', genero: c.genero === 'f' ? 'f' : 'm',
    idade: c.idade || 35, profissao: c.profissao || 'vendedor', local: c.local || c.perto_de || '', turno: c.turno || 'sempre',
    lat: c.lat, lon: c.lon, perto_de: c.perto_de, falas: Array.isArray(c.falas) ? c.falas : [], roupa: c.roupa || null,
    seed: hashStr(c.nome + i),
  }));
}
