import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { npcForPlace, professionFor, nextLine, onShift, normalizeCustom, displayName, roleLine, PROFISSOES } from '../../src/npcs/NpcGenerator.js';

const padaria = { id: 'poi_padaria_pirapora', name: 'Padaria Pirapora', kind: 'bakery', cat: 'comercio', x: 10, z: 20 };

test('mesmo lugar, mesmo NPC (nome, gênero e idade não mudam)', () => {
  assert.deepEqual(npcForPlace(padaria), npcForPlace(padaria));
  assert.equal(npcForPlace(padaria).profissao, 'padeiro');
});

test('profissão pelo tipo de lugar', () => {
  assert.equal(professionFor('fuel', 'comercio', 'Posto Cockpit'), 'frentista');
  assert.equal(professionFor('supermarket', 'comercio', 'Pão de Açúcar'), 'caixa');
  assert.equal(professionFor('pharmacy', 'farmacia', 'Drogasil'), 'farmaceutico');
  assert.equal(professionFor('bank', 'banco', 'Itaú'), 'seguranca');
  assert.equal(professionFor('building', null, 'Casa'), null);
  // regressão: "barbearia" contém "bar" e "Barbosa" também — não são bar
  assert.equal(professionFor('hairdresser', 'comercio', 'Barbearia do Zé'), 'barbeiro');
  assert.equal(professionFor('', 'comercio', 'Barbearia Central'), 'barbeiro');
  assert.equal(professionFor('clothes', 'comercio', 'Loja Barbosa'), 'vendedor');
  assert.equal(professionFor('bar', 'comercio', 'Bar do Alemão'), 'garcom');
});

test('centenas de lugares geram centenas de NPCs diferentes', () => {
  const nomes = new Set();
  for (let i = 0; i < 400; i++) { const n = npcForPlace({ ...padaria, id: 'poi_' + i, name: 'Loja ' + i, kind: 'clothes' }); nomes.add(displayName(n) + roleLine(n)); }
  assert.ok(nomes.size > 300, `só ${nomes.size} combinações`);
});

test('fala: apresentação na primeira conversa, depois muda; polícia muda o tom', () => {
  const n = npcForPlace(padaria);
  const a = nextLine(n, { vez: 0 }), b = nextLine(n, { vez: 1 }), c = nextLine(n, { vez: 2 });
  assert.match(a, /Sou /);
  assert.notEqual(b, c);
  assert.ok(!/\{/.test(a + b + c), 'sobrou {marcador} sem trocar');
  assert.match(nextLine(n, { procurado: 3 }), /polícia|confusão|rádio/);
});

test('turnos', () => {
  const n = npcForPlace(padaria);
  assert.ok(onShift(n, 9) && !onShift(n, 23));
  assert.ok(onShift({ profissao: 'garcom' }, 22) && !onShift({ profissao: 'garcom' }, 10));
});

test('npcs.json do jogo é válido e toda profissão existe', () => {
  const raw = JSON.parse(readFileSync(new URL('../../src/npcs/npcs.json', import.meta.url)));
  const list = normalizeCustom(raw.npcs);
  assert.equal(list.length, raw.npcs.length);
  for (const n of list) assert.ok(PROFISSOES[n.profissao], `profissão ${n.profissao}`);
  assert.equal(normalizeCustom([{ nome: 'Sem lugar' }]).length, 0);
});
