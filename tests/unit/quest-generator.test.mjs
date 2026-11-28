// Testes de unidade do gerador de missões (regras da skill runtime-world-and-quest-generator).
// Uso: npm test   (node:test, sem dependências; nada de rede)
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { generateQuest, validateQuest, metros } from '../../src/quests/QuestGenerator.js';

// Fixture: lugares reais do Centro de Jundiaí (coordenadas aproximadas)
const POIS = [
  ['hsv', 'Hospital São Vicente', 'hospital', -23.1879, -46.8870], ['drogasil', 'Drogasil', 'farmacia', -23.1861, -46.8852],
  ['bb', 'Banco do Brasil', 'banco', -23.1871, -46.8838], ['catedral', 'Catedral Nossa Senhora do Desterro', 'monumento', -23.1866, -46.8845],
  ['praca', 'Praça Governador Pedro de Toledo', 'praca', -23.1870, -46.8848], ['terminal', 'Terminal Central', 'estacao', -23.1890, -46.8820],
  ['dp', 'Delegacia Seccional', 'delegacia', -23.1840, -46.8900], ['parque', 'Parque da Cidade', 'parque', -23.1980, -46.9010],
  ['boa', 'Boa Supermercados', 'comercio', -23.1833, -46.8790], ['fepasa', 'Complexo FEPASA', 'monumento', -23.1905, -46.8790],
  ['galpao', 'Metalúrgica Jundiaí', 'industria', -23.2050, -46.8700],
].map(([poi_id, nome, categoria, lat, lon]) => ({ poi_id, nome, categoria, lat, lon }));
const payload = (clima = 'limpo', pois = POIS) => ({ sessao_id: 'teste', player_spawn: { lat: -23.1866, lon: -46.8845 }, clima_atual: clima, pois_disponiveis: pois, vias_proximas: ['avenida'] });

test('toda missão gerada passa nas regras da skill (ancoragem, estrutura, raio)', () => {
  for (let n = 1; n <= 300; n++) {
    const q = generateQuest(payload(), { seed: 'a', n, raio: 1500 });
    assert.ok(q, `missão ${n} não foi gerada`);
    assert.deepEqual(validateQuest(q, payload(), 1500), [], `missão ${n}: ${JSON.stringify(q.etapas.map((e) => e.poi_id_alvo))}`);
  }
});

test('nenhuma etapa aponta para um lugar que não está no payload', () => {
  const ids = new Set(POIS.map((p) => p.poi_id));
  for (let n = 1; n <= 200; n++) for (const e of generateQuest(payload(), { seed: 'b', n }).etapas) assert.ok(ids.has(e.poi_id_alvo), e.poi_id_alvo);
});

test('estrutura: 1 gatilho + 1 a 3 etapas + 1 extração (3 a 5 etapas, POIs distintos)', () => {
  for (let n = 1; n <= 200; n++) {
    const E = generateQuest(payload(), { seed: 'c', n }).etapas;
    assert.ok(E.length >= 3 && E.length <= 5, `${E.length} etapas`);
    assert.equal(new Set(E.map((e) => e.poi_id_alvo)).size, E.length);
    assert.equal(E[0].tipo_objetivo, 'ir_para'); // gatilho
  }
});

test('etapas seguidas nunca passam do raio do mapa carregado', () => {
  const raio = 900;
  for (let n = 1; n <= 200; n++) {
    const q = generateQuest(payload(), { seed: 'd', n, raio });
    if (!q) continue;
    q.etapas.slice(1).forEach((e, i) => assert.ok(metros(q.etapas[i].coordenadas_alvo, e.coordenadas_alvo) <= raio));
  }
});

test('chuva e noite geram principalmente missões de furtividade, infiltração ou perseguição', () => {
  const furtiva = (q) => ['infiltracao', 'investigacao', 'corrida'].includes(q.categoria_missao);
  for (const clima of ['chuva', 'noite']) {
    const f = Array.from({ length: 200 }, (_, n) => generateQuest(payload(clima), { seed: 'f', n: n + 1 })).filter(furtiva).length;
    const dia = Array.from({ length: 200 }, (_, n) => generateQuest(payload('limpo'), { seed: 'f', n: n + 1 })).filter(furtiva).length;
    assert.ok(f / 200 > 0.6, `${clima}: ${f}/200 furtivas`);
    assert.ok(f > dia, `${clima} (${f}) deveria ter mais missões furtivas que o dia limpo (${dia})`);
  }
});

test('o jogo não tem armas: o gerador nunca pede para eliminar nem cria combate', () => {
  for (let n = 1; n <= 300; n++) {
    const q = generateQuest(payload(), { seed: 'g', n });
    assert.notEqual(q.categoria_missao, 'combate');
    for (const e of q.etapas) assert.notEqual(e.tipo_objetivo, 'eliminar');
  }
});

test('mesma sessão e mesmo número geram a mesma missão', () => {
  assert.deepEqual(generateQuest(payload(), { seed: 'h', n: 7 }), generateQuest(payload(), { seed: 'h', n: 7 }));
});

test('com menos de 3 lugares reais, não inventa: devolve null', () => {
  assert.equal(generateQuest(payload('limpo', POIS.slice(0, 2)), { seed: 'i' }), null);
});

test('validateQuest acusa um lugar inventado', () => {
  const q = generateQuest(payload(), { seed: 'j' });
  q.etapas[1] = { ...q.etapas[1], poi_id_alvo: 'shopping_imaginario' };
  assert.ok(validateQuest(q, payload()).some((m) => m.includes('inventado')));
});
