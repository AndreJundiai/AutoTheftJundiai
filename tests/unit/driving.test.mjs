import test from 'node:test';
import assert from 'node:assert/strict';
import { PerspectiveCamera } from 'three';
import { Physics } from '../../src/physics/Physics.js';
import { CameraRig } from '../../src/player/CameraRig.js';
import { sampleRoad, stepCar } from '../../src/physics/VehicleDynamics.js';

function car(speed = 0) {
  return { speed, heading: 0, grade: 0, bank: 0, load: 0, lat: 0, steer: 0,
    spring: 0, springSpeed: 0, roadSpeed: 0 };
}

test('quatro pneus projetam gravidade e freio de mão segura em rampa', () => {
  const v = car();
  sampleRoad(v, 10, -2, (x, z) => 0.2 * z - 0.1 * x);
  assert.ok(Math.abs(v.grade - 0.2) < 1e-9 && Math.abs(v.bank - 0.1) < 1e-9);
  for (let i = 0; i < 120; i++) stepCar(v, 1/120, 0, 0, 0, true, 1);
  assert.equal(v.speed, 0);
  assert.equal(v.lat, 0);
  for (let i = 0; i < 120; i++) stepCar(v, 1/120, 0, 0, 0, false, 0);
  assert.ok(v.speed < -1);
});

test('chuva aumenta a distância de frenagem e a suspensão estabiliza após a crista', () => {
  const dry = car(20), wet = car(20);
  for (let i = 0; i < 60; i++) {
    stepCar(dry, 1/120, 0, 1, 0, false, 0);
    stepCar(wet, 1/120, 0, 1, 0, false, 1);
  }
  assert.ok(wet.speed > dry.speed && dry.speed > 0);
  dry.grade = 0.3;
  stepCar(dry, 1/120, 0, 0, 0, false, 0);
  assert.ok(dry.spring < 0);
  dry.grade = 0;
  for (let i = 0; i < 120; i++) stepCar(dry, 1/120, 0, 0, 0, false, 0);
  assert.ok(Math.abs(dry.spring) < 0.0001);
});

test('esfera da câmera detecta quina fora do raio central no Rapier', async () => {
  const phys = await Physics.create();
  try {
    phys.world.createCollider(phys.R.ColliderDesc.cuboid(0.2, 2, 0.1).setTranslation(0.32, 1, 2));
    phys.step(1/60);
    const d = phys.cameraDistance({ x: 0, y: 1, z: 0 }, { x: 0, y: 0, z: 1 }, 5);
    assert.ok(d > 1.5 && d < 1.9);
  } finally { phys.world.free(); }
});

test('câmera recolhe antes da elevação e volta sem salto', () => {
  const rig = new CameraRig(new PerspectiveCamera(), { cameraDistance: (_, __, max) => max });
  const player = { pos: { x: 0, y: 0, z: 0 } };
  rig.heightAt = (x, z) => z < -1 ? 4 : 0;
  rig.update(1/60, {}, player);
  const near = rig.clear;
  assert.ok(near < 1);
  rig.heightAt = () => 0;
  rig.update(1/60, {}, player);
  assert.ok(rig.clear > near && rig.clear < near + 0.5);
});
