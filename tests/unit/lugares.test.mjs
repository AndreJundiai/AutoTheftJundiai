import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

const D = JSON.parse(readFileSync(new URL('../../src/map/LugaresJundiai.json', import.meta.url)));

test('lugares de Jundiaí: campos obrigatórios, ids únicos e busca válida', () => {
  const ids = new Set();
  for (const l of D.lugares) {
    assert.ok(l.id && !ids.has(l.id), `id repetido/ausente: ${l.id}`); ids.add(l.id);
    for (const k of ['nome', 'categoria', 'busca', 'texto']) assert.ok(l[k], `${l.id} sem ${k}`);
    assert.doesNotThrow(() => new RegExp(l.busca, 'i'), `${l.id}: busca inválida`);
    assert.ok(new RegExp(l.busca, 'i').test(l.nome) || l.consultas?.length, `${l.id}: busca não acha o próprio nome e não há consulta`);
  }
  assert.ok(D.lugares.length >= 20);
});

test('regra do projeto: nenhuma coordenada embutida (posição só em tempo de execução)', () => {
  const txt = JSON.stringify(D);
  assert.ok(!/"(lat|lon|lng|x|z|coordenadas?)"\s*:/.test(txt), 'há coordenada no arquivo de lugares');
  assert.ok(!/-2[23]\.\d{3,}|-4[67]\.\d{3,}/.test(txt), 'parece haver latitude/longitude de Jundiaí no arquivo');
});
