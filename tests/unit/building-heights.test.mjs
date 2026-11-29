import test from 'node:test';
import assert from 'node:assert/strict';
import { buildingLevels, isTowerMarker, realColor, seedAt } from '../../src/map/BuildingHeights.js';
import { newestRelease } from '../../src/map/providers/OvertureProvider.js';

const CENTRO = 300, BAIRRO = 4000; // m do Centro

test('dado real de andares ou altura sempre vence a estimativa', () => {
  assert.deepEqual(buildingLevels({ building: 'yes', 'building:levels': '25' }, { area: 500, dCentro: BAIRRO, seed: 1 }).lv, 25);
  const h = buildingLevels({ building: 'yes', height: '40' }, { area: 500, dCentro: BAIRRO, seed: 1 });
  assert.equal(h.h, 40);
  assert.equal(h.fonte, 'real');
  assert.equal(buildingLevels({ building: 'yes', 'building:levels': '3' }, { area: 900, dCentro: BAIRRO, seed: 1, tower: true }).lv, 3);
});

test('lugar "Edifício…" dentro da planta vira torre de apartamentos', () => {
  for (let s = 0; s < 50; s++) {
    const r = buildingLevels({ building: 'yes' }, { area: 400, dCentro: CENTRO, seed: s, tower: true });
    assert.equal(r.fonte, 'lugar');
    assert.ok(r.lv >= 8 && r.lv <= 22, `andares ${r.lv}`);
  }
});

test('casa nos bairros fica com 1 ou 2 andares; galpão enorme fora do Centro é baixo', () => {
  for (let s = 0; s < 50; s++) {
    const c = buildingLevels({ building: 'house' }, { area: 120, dCentro: BAIRRO, seed: s });
    assert.ok(c.lv >= 1 && c.lv <= 2);
    const g = buildingLevels({ building: 'yes' }, { area: 4000, dCentro: BAIRRO, seed: s });
    assert.ok(g.industrial && g.h < 11);
  }
});

test('mesma semente, mesmo prédio (não muda entre visitas)', () => {
  const s = seedAt(123.4, -567.8);
  assert.equal(s, seedAt(123.4, -567.8));
  assert.deepEqual(buildingLevels({ building: 'yes' }, { area: 600, dCentro: CENTRO, seed: s }), buildingLevels({ building: 'yes' }, { area: 600, dCentro: CENTRO, seed: s }));
});

test('marcadores de prédio: nomes reais sim, empresas de condomínio não', () => {
  assert.ok(isTowerMarker('Edifício Barão do Japy', 'historic_site'));
  assert.ok(isTowerMarker('Condomínio Edifício Las Palmas', 'historic_site'));
  assert.ok(isTowerMarker('Vista Park', 'condominium'));
  assert.ok(!isTowerMarker('Impacto Administração de Condomínios', 'b2b_business_management_service'));
  assert.ok(!isTowerMarker('Padaria Pirapora', 'bakery'));
});

test('cor real do Overture', () => {
  assert.equal(realColor('#FF8484'), 0xff8484);
  assert.equal(realColor('vermelho'), null);
});

test('versão mais nova da lista do Overture', () => {
  const xml = '<Prefix>tiles/</Prefix><Prefix>tiles/2026-10-21.0/</Prefix><Prefix>tiles/2026-11-18.1/</Prefix><Prefix>tiles/2026-11-18.0/</Prefix>';
  assert.equal(newestRelease(xml), '2026-11-18.1');
  assert.equal(newestRelease('<x/>'), null);
});
