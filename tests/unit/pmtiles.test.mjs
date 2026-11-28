// Teste de unidade do leitor de PMTiles (número do tile na curva de Hilbert — especificação v3).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { zxyToTileId } from '../../src/map/providers/PMTiles.js';

test('zxyToTileId segue a especificação do PMTiles v3', () => {
  assert.equal(zxyToTileId(0, 0, 0), 0);
  assert.equal(zxyToTileId(1, 0, 0), 1);
  assert.equal(zxyToTileId(1, 0, 1), 2);
  assert.equal(zxyToTileId(1, 1, 1), 3);
  assert.equal(zxyToTileId(1, 1, 0), 4);
  assert.equal(zxyToTileId(2, 0, 0), 5);
});

test('zxyToTileId dá um número diferente para cada tile do zoom 6', () => {
  const ids = new Set();
  for (let x = 0; x < 64; x++) for (let y = 0; y < 64; y++) ids.add(zxyToTileId(6, x, y));
  assert.equal(ids.size, 64 * 64);
});
