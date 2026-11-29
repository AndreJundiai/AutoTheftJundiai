/**
 * Gerador de NPCs com nome, profissão e fala (puro: sem three.js, roda nos testes).
 *
 * Cada lugar real do mapa (padaria, posto, farmácia, bar...) ganha um funcionário: nome brasileiro, profissão
 * do lugar, uniforme, turno (dia ou noite) e falas próprias. É sempre o MESMO NPC no mesmo lugar (semente
 * pelo id do lugar), então o "Seu Zé da padaria" continua lá quando você volta.
 * NPCs feitos à mão ficam em `npcs.json` (mesma estrutura; veja `docs/NPCS.md`) e têm prioridade.
 */

const M = ['José', 'João', 'Antônio', 'Francisco', 'Carlos', 'Paulo', 'Pedro', 'Lucas', 'Marcos', 'Luiz', 'Gabriel', 'Rafael', 'Daniel', 'Marcelo', 'Bruno', 'Eduardo', 'Felipe', 'Rodrigo', 'Gustavo', 'Thiago', 'Sérgio', 'Roberto', 'Wagner', 'Valdir', 'Cláudio', 'Fábio', 'Renato', 'Leandro', 'Diego', 'Matheus', 'Benedito', 'Osvaldo', 'Juninho', 'Edson', 'Reginaldo', 'Anderson'];
const F = ['Maria', 'Ana', 'Francisca', 'Antônia', 'Adriana', 'Juliana', 'Márcia', 'Fernanda', 'Patrícia', 'Aline', 'Sandra', 'Camila', 'Amanda', 'Bruna', 'Jéssica', 'Letícia', 'Vanessa', 'Cristina', 'Simone', 'Débora', 'Tatiane', 'Rosângela', 'Luciana', 'Neide', 'Cida', 'Solange', 'Larissa', 'Beatriz', 'Vera', 'Rita', 'Kelly', 'Elaine'];
const SOBRENOMES = ['Silva', 'Santos', 'Oliveira', 'Souza', 'Rodrigues', 'Ferreira', 'Alves', 'Pereira', 'Lima', 'Gomes', 'Ribeiro', 'Carvalho', 'Almeida', 'Lopes', 'Barbosa', 'Martins', 'Rocha', 'Moreira', 'Bertoni', 'Pellicciari', 'Mazzola', 'Fontana', 'Bonfiglioli', 'Zambon', 'Carletti', 'Marchi'];

/**
 * Profissão por tipo de lugar. `look`: uniforme (cores 0xRRGGBB). `turno`: 'dia' (7h–19h), 'noite' (17h–2h) ou 'sempre'.
 * `falas`: frases da profissão; {local}, {rua}, {nome} e {jogador} são trocados na hora.
 */
export const PROFISSOES = {
  padeiro: { m: 'padeiro', f: 'padeira', turno: 'dia', look: { shirt: 0xf4f1ea, pants: 0xf4f1ea, longSleeve: false }, falas: [
    'O pão francês sai quentinho às seis e às quatro da tarde, {jogador}.', 'Quer um pingado? Aqui na {local} é o melhor da {rua}.', 'Acordo às três da manhã pra sovar a massa. Jundiaí acorda cedo!', 'Leva um sonho de creme, saiu agora.'] },
  caixa: { m: 'operador de caixa', f: 'operadora de caixa', turno: 'dia', look: { shirt: 0xc62828, pants: 0x1c1c1c }, falas: [
    'Vai querer CPF na nota?', 'Fila tá grande hoje, dia de pagamento.', 'O {local} tá com promoção de uva Niágara, aproveita.', 'Passa no débito ou no crédito?'] },
  frentista: { m: 'frentista', f: 'frentista', turno: 'sempre', look: { shirt: 0xef6c00, pants: 0x283593 }, falas: [
    'Completa? Gasolina ou etanol?', 'Cuidado na Anhanguera, {jogador}, a polícia tá parando todo mundo.', 'Calibro o pneu pra você, é rapidinho.', 'Já viu o preço do combustível hoje? Tá de chorar.'] },
  farmaceutico: { m: 'farmacêutico', f: 'farmacêutica', turno: 'sempre', look: { shirt: 0xffffff, pants: 0x37474f, longSleeve: true }, falas: [
    'Precisa de receita pra esse aí, viu?', 'Tem genérico mais barato, quer?', 'Tá com cara de quem dormiu pouco, {jogador}.', 'Aferição de pressão é de graça aqui na {local}.'] },
  garcom: { m: 'garçom', f: 'garçonete', turno: 'noite', look: { shirt: 0x111111, pants: 0x111111, longSleeve: true }, falas: [
    'Mesa pra um? Senta aí que eu já trago o cardápio.', 'O torresmo da casa é famoso na {rua}.', 'Hoje tem jogo, vai lotar mais tarde.', 'Uma gelada pra acompanhar?'] },
  seguranca: { m: 'segurança', f: 'segurança', turno: 'dia', look: { shirt: 0x263238, pants: 0x111111, longSleeve: true }, falas: [
    'Circulando, por favor.', 'Tô de olho em você, rapaz.', 'Agência abre às dez.', 'Sem capacete aqui dentro, tá?'] },
  enfermeiro: { m: 'enfermeiro', f: 'enfermeira', turno: 'sempre', look: { shirt: 0x80cbc4, pants: 0x80cbc4 }, falas: [
    'Plantão de doze horas, tô morto.', 'Se machucou? Aguarda a triagem.', 'Dirige com cuidado, a gente vê cada coisa aqui...', 'Lava a mão, {jogador}!'] },
  policial: { m: 'policial', f: 'policial', turno: 'sempre', look: { shirt: 0x37474f, pants: 0x263238, longSleeve: true }, falas: [
    'Documento, por favor.', 'Tudo tranquilo por aqui, cidadão?', 'Tem muito carro sendo roubado na {rua}. Fica esperto.', 'Não me dá motivo, hein.'] },
  vendedor: { m: 'vendedor', f: 'vendedora', turno: 'dia', look: { shirt: 0x1565c0, pants: 0x212121 }, falas: [
    'Posso ajudar? Tá tudo em promoção na {local}.', 'Parcelo em dez vezes sem juros.', 'Chegou coisa nova ontem, dá uma olhada.', 'Movimento tá fraco hoje, viu.'] },
  cozinheiro: { m: 'cozinheiro', f: 'cozinheira', turno: 'noite', look: { shirt: 0xfafafa, pants: 0x424242 }, falas: [
    'Hoje tem virado à paulista.', 'A cozinha da {local} fecha às onze.', 'Prova esse molho aqui, receita da nonna.', 'Sem tempo pra conversa, pedido saindo!'] },
  professor: { m: 'professor', f: 'professora', turno: 'dia', look: { shirt: 0x6d4c41, pants: 0x3e2723, longSleeve: true }, falas: [
    'Os alunos tão impossíveis hoje.', 'Estudou, {jogador}? Nunca é tarde.', 'Reunião de pais às sete.', 'A biblioteca da {local} tá aberta pra comunidade.'] },
  zelador: { m: 'zelador', f: 'zeladora', turno: 'dia', look: { shirt: 0x558b2f, pants: 0x33691e }, falas: [
    'Cuidado que o chão tá molhado.', 'Ninguém respeita o horário do lixo.', 'O síndico vive reclamando de mim.', 'Já viu a vista lá de cima da Serra do Japi?'] },
  aposentado: { m: 'aposentado', f: 'aposentada', turno: 'dia', look: { shirt: 0xbcaaa4, pants: 0x5d4037 }, falas: [
    'No meu tempo Jundiaí era só parreira de uva.', 'Já jogou dominó na praça? Senta aí.', 'Esses jovens dirigem que nem loucos.', 'A Festa da Uva de antigamente era outra coisa.'] },
  mecanico: { m: 'mecânico', f: 'mecânica', turno: 'dia', look: { shirt: 0x1a237e, pants: 0x1a237e, longSleeve: true }, falas: [
    'Esse barulho aí é a suspensão, {jogador}.', 'Traz que eu dou uma olhada, sem compromisso.', 'Peça tá cara, viu.', 'Carro roubado eu não mexo, nem vem.'] },
  barbeiro: { m: 'barbeiro', f: 'cabeleireira', turno: 'dia', look: { shirt: 0x212121, pants: 0x212121 }, falas: [
    'Degradê ou na tesoura?', 'Senta que é sua vez.', 'Ouvi falar que tem uma blitz na avenida.', 'Barba feita, vida nova.'] },
};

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
  if (/bar|pub|nightclub|choperia|boteco/.test(k + ' ' + n)) return 'garcom';
  if (/restaurant|cafe|fast_food|food|pizz|lanch|cantina/.test(k + ' ' + n)) return /restaurant|pizz|cantina/.test(k + ' ' + n) ? 'cozinheiro' : 'garcom';
  if (/school|college|university|escola|emeb|colegio|faculdade/.test(k + ' ' + n)) return 'professor';
  if (/car_repair|automotive|mecanica|auto ?center|borracharia/.test(k + ' ' + n)) return 'mecanico';
  if (/hairdresser|barber|beauty|salao|barbearia/.test(k + ' ' + n)) return 'barbeiro';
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
