import { hyp } from '../core/math.js';
/**
 * GERADOR DE MISSÕES ancoradas em lugares reais (skill runtime-world-and-quest-generator, seção 4).
 *
 * Entrada: o payload do mapa carregado (POIs reais com nome, categoria e coordenadas).
 * Saída: uma missão no formato JSON da skill, pronta para o motor (QuestRunner).
 *
 * Regras garantidas (e verificadas por `validateQuest`):
 *  - ancoragem estrita: toda etapa aponta para um `poi_id` que existe no payload — nada inventado;
 *  - tema pela categoria do POI (hospital → resgate, banco → escolta, praça → encontro, estação → fuga...);
 *  - chuva / neblina / noite priorizam furtividade, infiltração e perseguição;
 *  - estrutura: 1 gatilho + 1 a 3 etapas em POIs distintos + 1 extração;
 *  - etapas consecutivas a no máximo `raio` metros (o mapa carregado em memória).
 * O jogo não tem armas: os tipos `eliminar` e a categoria `combate` existem no formato, mas o gerador
 * não os usa (a "ameaça" é a polícia atrás do jogador, pelo nível de procurado).
 *
 * Função pura: sem three.js, sem rede — o mesmo payload e a mesma semente geram a mesma missão.
 */

export const CATEGORIAS = ['hospital', 'farmacia', 'banco', 'joalheria', 'comercio', 'parque', 'praca', 'monumento', 'delegacia', 'quartel', 'estacao', 'rodovia', 'ponte', 'industria', 'armazem'];
const FURTIVAS = new Set(['infiltracao', 'investigacao', 'corrida']);

// Temas por categoria (seção 4.2 da skill). Cada tema: categoria da missão, etapas intermediárias e texto.
const TEMAS = {
  hospital: [
    { cat: 'resgate', titulo: 'Plantão no {A}', sinopse: 'Um paciente precisa de remédios que estão em falta no {A}. Busque os suprimentos e leve até lá antes que seja tarde.', etapas: ['coletar', 'ir_para'], entidades: { coletar: ['item_missao'] } },
    { cat: 'transporte', titulo: 'Suprimentos para o {A}', sinopse: 'O {A} pediu ajuda: uma carga de material médico parou no caminho. Pegue e entregue sem atrasos.', etapas: ['interagir', 'defender'], entidades: { interagir: ['veiculo'] } },
  ],
  farmacia: [{ cat: 'resgate', titulo: 'Remédio Urgente', sinopse: 'Uma senhora do bairro precisa do remédio da {A} ainda hoje. Compre e leve até ela.', etapas: ['coletar', 'interagir'], entidades: { coletar: ['item_missao'], interagir: ['npc_aliado'] } }],
  banco: [
    { cat: 'transporte', titulo: 'Escolta de Valores', sinopse: 'Um malote saiu do {A} sem escolta. Acompanhe o carro-forte e garanta a entrega.', etapas: ['interagir', 'defender'], entidades: { interagir: ['veiculo'] } },
    { cat: 'infiltracao', titulo: 'Documentos do {A}', sinopse: 'Um contato diz que há papéis comprometedores no {A}. Entre discretamente, pegue e suma.', etapas: ['interagir', 'coletar'], entidades: { coletar: ['item_missao', 'inimigo'] } },
  ],
  joalheria: [{ cat: 'investigacao', titulo: 'A Carga Roubada', sinopse: 'Joias roubadas da {A} estão escondidas por perto. Encontre a carga e devolva.', etapas: ['coletar', 'ir_para'], entidades: { coletar: ['item_missao', 'inimigo'] } }],
  comercio: [
    { cat: 'transporte', titulo: 'Entrega no {A}', sinopse: 'O {A} ficou sem estoque e o caminhão quebrou. Pegue a encomenda e faça a entrega rapidinho.', etapas: ['coletar', 'interagir'], entidades: { coletar: ['item_missao'] } },
    { cat: 'investigacao', titulo: 'Mercadoria Desviada', sinopse: 'Alguém está desviando mercadoria do {A}. Siga as pistas pela região e recupere a carga.', etapas: ['ir_para', 'coletar'], entidades: { coletar: ['item_missao', 'inimigo'] } },
  ],
  parque: [{ cat: 'investigacao', titulo: 'Encontro no {A}', sinopse: 'Um informante marcou encontro no {A}. Vá sem chamar atenção, ouça o que ele sabe e saia de lá.', etapas: ['interagir', 'ir_para'], entidades: { interagir: ['npc_aliado'] } }],
  praca: [{ cat: 'investigacao', titulo: 'O Recado da Praça', sinopse: 'Um recado foi deixado na {A}. Pegue antes que alguém chegue primeiro.', etapas: ['coletar', 'escapar'], entidades: { coletar: ['item_missao', 'inimigo'] } }],
  monumento: [{ cat: 'infiltracao', titulo: 'Sombras no {A}', sinopse: 'Um rastreador foi escondido no {A}. Recupere sem ser visto e despiste quem estiver de olho.', etapas: ['coletar', 'escapar'], entidades: { coletar: ['item_missao', 'inimigo'] } }],
  delegacia: [{ cat: 'infiltracao', titulo: 'Arquivo Perdido', sinopse: 'Um amigo foi acusado injustamente; a prova está perto da {A}. Pegue os papéis e fuja sem ser pego.', etapas: ['interagir', 'escapar'], entidades: { interagir: ['inimigo'] } }],
  quartel: [{ cat: 'infiltracao', titulo: 'Perímetro Fechado', sinopse: 'Uma encomenda ficou presa perto do {A}. Busque e saia da área antes da ronda.', etapas: ['coletar', 'escapar'], entidades: { coletar: ['item_missao', 'inimigo'] } }],
  estacao: [
    { cat: 'corrida', titulo: 'Último Trem', sinopse: 'Um passageiro esqueceu uma maleta na {A}. Pegue e leve até o destino contra o relógio.', etapas: ['coletar', 'ir_para'], entidades: { coletar: ['item_missao'] } },
    { cat: 'corrida', titulo: 'Fuga pela {A}', sinopse: 'A polícia fechou o centro. Saia pela {A} e chegue ao ponto seguro.', etapas: ['escapar', 'ir_para'], entidades: { escapar: ['inimigo'] } },
  ],
  rodovia: [{ cat: 'corrida', titulo: 'Interceptação na Pista', sinopse: 'Um comboio vai passar pela {A}. Chegue antes e feche a passagem.', etapas: ['ir_para', 'defender'], entidades: { ir_para: ['veiculo'] } }],
  ponte: [{ cat: 'corrida', titulo: 'Bloqueio na {A}', sinopse: 'Vão tentar atravessar a {A} com uma carga roubada. Segure a posição até a polícia chegar.', etapas: ['ir_para', 'defender'], entidades: {} }],
  industria: [{ cat: 'investigacao', titulo: 'Peças Raras', sinopse: 'Uma peça rara sumiu do galpão {A}. Procure pela área e leve ao comprador.', etapas: ['coletar', 'ir_para'], entidades: { coletar: ['item_missao'] } }],
  armazem: [{ cat: 'investigacao', titulo: 'O Armazém {A}', sinopse: 'Há uma carga esquecida no {A}. Pegue e entregue antes que o dono volte.', etapas: ['coletar', 'escapar'], entidades: { coletar: ['item_missao', 'inimigo'] } }],
};
const HUD = {
  ir_para: (n) => `Vá até ${n}`,
  interagir: (n) => `Fale com o contato em ${n} (E)`,
  coletar: (n) => `Pegue o item em ${n} (E)`,
  defender: (n) => `Segure a posição em ${n}`,
  escapar: (n) => `Despiste a polícia e chegue a ${n}`,
};

// ---------- utilitários ----------
function rng(seed) { // mulberry32 a partir de uma string
  let a = 0; for (const ch of String(seed)) a = (Math.imul(a ^ ch.charCodeAt(0), 2654435761) + 1) | 0;
  return () => { a = (a + 0x6d2b79f5) | 0; let t = Math.imul(a ^ (a >>> 15), 1 | a); t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t; return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
}
export function metros(a, b) { // distância aproximada (equiretangular — o mapa carregado tem poucos km)
  const k = Math.PI / 180, x = (b.lon - a.lon) * k * Math.cos(((a.lat + b.lat) / 2) * k), y = (b.lat - a.lat) * k;
  return hyp(x, y) * 6371000;
}
const fill = (s, A) => s.replaceAll('{A}', A);

/**
 * Gera uma missão. Retorna null se não houver lugares reais suficientes para respeitar as regras.
 * @param payload  { sessao_id, player_spawn{lat,lon}, clima_atual, pois_disponiveis[], vias_proximas[] }
 * @param opts     { seed, raio (m) = 1500, n (número da missão) = 1 }
 */
export function generateQuest(payload, { seed = payload.sessao_id, raio = 1500, n = 1 } = {}) {
  const R = rng(`${seed}#${n}`), pois = (payload.pois_disponiveis || []).filter((p) => p && p.poi_id && CATEGORIAS.includes(p.categoria));
  if (pois.length < 3) return null;
  const furtivo = ['chuva', 'neblina', 'noite'].includes(payload.clima_atual);
  // POI âncora (gatilho): sorteado entre os que têm tema, mais chance para os perto do jogador
  const peso = (p) => 1 / (1 + (p.distancia_metros ?? metros(payload.player_spawn, p)) / 500);
  for (let tentativa = 0; tentativa < 12; tentativa++) {
    const ancora = pick(pois, R, peso);
    let temas = TEMAS[ancora.categoria];
    if (furtivo) { const f = temas.filter((t) => FURTIVAS.has(t.cat)); if (f.length) temas = f; } // chuva/noite: furtividade
    const tema = temas[Math.floor(R() * temas.length)];
    // etapas intermediárias: POIs distintos, cada um a no máximo `raio` do anterior
    const usados = new Set([ancora.poi_id]), cadeia = [ancora];
    for (let i = 0; i < tema.etapas.length; i++) {
      const prev = cadeia[cadeia.length - 1];
      const ok = pois.filter((p) => !usados.has(p.poi_id) && metros(prev, p) <= raio && metros(prev, p) >= 60);
      if (!ok.length) break;
      const p = pick(ok, R, (q) => 1 / (1 + Math.abs(metros(prev, q) - 400) / 300)); // preferência por ~400 m
      usados.add(p.poi_id); cadeia.push(p);
    }
    if (cadeia.length < 2) continue;
    // extração: outro POI real ao alcance do último
    const last = cadeia[cadeia.length - 1];
    const ext = pois.filter((p) => !usados.has(p.poi_id) && metros(last, p) <= raio && metros(last, p) >= 60);
    if (!ext.length) continue;
    const extracao = pick(ext, R, () => 1);
    const nivel = Math.min(5, 1 + (furtivo ? 1 : 0) + (tema.entidades && Object.values(tema.entidades).flat().includes('inimigo') ? 1 : 0) + Math.floor(R() * 2));
    const etapas = [];
    const step = (tipo, p, entidades = []) => etapas.push({
      ordem: etapas.length + 1, tipo_objetivo: tipo, poi_id_alvo: p.poi_id, nome_local: p.nome,
      coordenadas_alvo: { lat: p.lat, lon: p.lon }, raio_ativacao_metros: tipo === 'defender' ? 25 : 15, texto_hud: HUD[tipo](p.nome),
      spawn_entidades: entidades.map((tipoE) => ({
        tipo: tipoE, quantidade: tipoE === 'inimigo' ? nivel : 1,
        comportamento: tipoE === 'inimigo' ? 'patrulha' : tipoE === 'npc_aliado' ? 'parado' : tipoE === 'veiculo' ? 'parado' : 'parado',
      })),
    });
    step('ir_para', ancora); // gatilho
    cadeia.slice(1).forEach((p, i) => step(tema.etapas[i], p, tema.entidades?.[tema.etapas[i]] || []));
    step(etapas.some((e) => e.spawn_entidades.some((s) => s.tipo === 'inimigo')) ? 'escapar' : 'ir_para', extracao); // extração
    const total = etapas.slice(1).reduce((a, e, i) => a + metros(etapas[i].coordenadas_alvo, e.coordenadas_alvo), 0);
    const tempo = tema.cat === 'corrida' ? Math.round(total / 11 + 40) : furtivo ? 0 : Math.round(total / 7 + 90);
    return {
      quest_id: `qst_${String(n).padStart(3, '0')}_${Math.floor(R() * 1e6).toString(36)}`,
      titulo: fill(tema.titulo, ancora.nome).slice(0, 48),
      sinopse: fill(tema.sinopse, ancora.nome),
      categoria_missao: tema.cat,
      nivel_ameaca: nivel,
      tempo_limite_segundos: tempo,
      etapas,
      recompensas: { xp: Math.round(100 + total / 6 + nivel * 40), moeda: Math.round(60 + total / 12 + nivel * 25), itens_ids: tema.cat === 'investigacao' ? [`pista_${ancora.categoria}`] : [] },
    };
  }
  return null;
}

function pick(list, R, weight) {
  const w = list.map(weight), sum = w.reduce((a, b) => a + b, 0);
  let r = R() * sum;
  for (let i = 0; i < list.length; i++) { r -= w[i]; if (r <= 0) return list[i]; }
  return list[list.length - 1];
}

const TIPOS = new Set(['ir_para', 'interagir', 'eliminar', 'defender', 'coletar', 'escapar']);
const CATS_MISSAO = new Set(['resgate', 'infiltracao', 'transporte', 'combate', 'investigacao', 'corrida']);
/** Confere uma missão contra as regras da skill. Retorna a lista de problemas (vazia = válida). */
export function validateQuest(q, payload, raio = 1500) {
  const err = [], byId = new Map((payload.pois_disponiveis || []).map((p) => [p.poi_id, p]));
  if (!q) return ['missão nula'];
  for (const k of ['quest_id', 'titulo', 'sinopse', 'categoria_missao', 'nivel_ameaca', 'tempo_limite_segundos', 'etapas', 'recompensas']) if (!(k in q)) err.push(`falta ${k}`);
  if (!CATS_MISSAO.has(q.categoria_missao)) err.push(`categoria ${q.categoria_missao}`);
  if (!(q.etapas?.length >= 3 && q.etapas.length <= 5)) err.push(`etapas: ${q.etapas?.length} (gatilho + 1–3 + extração)`);
  const ids = new Set();
  q.etapas?.forEach((e, i) => {
    const p = byId.get(e.poi_id_alvo);
    if (!p) err.push(`etapa ${i + 1}: POI inventado ${e.poi_id_alvo}`);
    else if (p.nome !== e.nome_local || p.lat !== e.coordenadas_alvo.lat || p.lon !== e.coordenadas_alvo.lon) err.push(`etapa ${i + 1}: dados não batem com o POI`);
    if (ids.has(e.poi_id_alvo)) err.push(`etapa ${i + 1}: POI repetido`);
    ids.add(e.poi_id_alvo);
    if (!TIPOS.has(e.tipo_objetivo)) err.push(`etapa ${i + 1}: tipo ${e.tipo_objetivo}`);
    if (e.ordem !== i + 1) err.push(`etapa ${i + 1}: ordem ${e.ordem}`);
    if (i > 0 && metros(q.etapas[i - 1].coordenadas_alvo, e.coordenadas_alvo) > raio) err.push(`etapa ${i + 1}: longe demais da anterior`);
  });
  return err;
}
