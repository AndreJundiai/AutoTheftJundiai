import test from 'node:test';
import assert from 'node:assert/strict';
import { Scene } from 'three';
import { Vehicle, CAR_TYPES } from '../../src/player/Vehicle.js';
import { stepCar } from '../../src/physics/VehicleDynamics.js';
import { transmission } from '../../src/physics/Powertrain.js';
import { Physics } from '../../src/physics/Physics.js';
import { WantedSystem } from '../../src/systems/WantedSystem.js';
import { vehicleImpulse, vehicleClearance } from '../../src/systems/Collisions.js';
import { TyreTracks } from '../../src/render/TyreTracks.js';
import { rollWheels } from '../../src/render/RunningGear.js';

test('modelos têm velocidades distintas e o câmbio não oscila no limiar', () => {
  const speed = {};
  for (const type of CAR_TYPES) {
    const v = new Vehicle(0xffffff, false, type);
    v.grade = v.bank = 0;
    for (let i = 0; i < 360; i++) stepCar(v, 1/120, 1, 0, 0, false, 0);
    speed[type] = v.speed;
    assert.ok(v.gear >= 2 && v.rpm <= 6800 && v.rpm > 850);
  }
  assert.ok(speed.coupe > speed.sedan && speed.sedan > speed.van);
  const v = { type: 'sedan', speed: 10, gear: 1 };
  transmission(v, 1/120, 1);
  assert.equal(v.gear, 2);
  v.speed = 9;
  for (let i = 0; i < 60; i++) transmission(v, 1/120, 1);
  assert.equal(v.gear, 2);
  v.speed = -2;
  transmission(v, 1/120, 0);
  assert.equal(v.gear, -1);
});

test('rodas do motorista giram sem alterar a geometria de outro carro e travam atrás', () => {
  const a = new Vehicle(), b = new Vehicle();
  const original = b.mesh.userData.body.geometry;
  a.setDriver(true);
  assert.notEqual(a.mesh.userData.body.geometry, original);
  assert.equal(b.mesh.userData.body.geometry, original);
  const rear = a.rig.rear;
  rollWheels(a.rig, 0.5, 0.3, true);
  assert.equal(a.rig.rear, rear);
  assert.notEqual(a.rig.front, rear);
  a.setDriver(false);
  assert.equal(a.mesh.userData.body.geometry, original);
  assert.equal(a.mesh.children.length, 2);
});

test('raspada conserva a velocidade tangencial e afastamento não repete o impacto', () => {
  const a = { type: 'hatch', heading: 0, vx: -4, vz: 12 }, b = { vx: 0, vz: 0 };
  assert.equal(vehicleImpulse(a, b, 1, 0, false), 4);
  assert.equal(a.speed, 12);
  assert.ok(a.vx > 0);
  assert.equal(vehicleImpulse(a, b, 1, 0, false), 0);
});

test('a câmera detecta ônibus de lado e libera a vista acima dele', () => {
  const bus = { pos: { x: 0, z: 5 }, heading: Math.PI/2, roof: 3.2, halfLen: 4.6, radius: 1.25 };
  const origin = { x: 3, y: 1.7, z: 0 }, dir = { x: 0, y: 0, z: 1 };
  const hit = vehicleClearance(origin, dir, 9, bus);
  assert.ok(hit > 3 && hit < 4);
  origin.y = 4;
  assert.equal(vehicleClearance(origin, dir, 9, bus), 9);
});

test('uma parede corta visão, impede prisão e preserva o último ponto conhecido', async () => {
  const phys = await Physics.create();
  try {
    const w = new WantedSystem({ toast() {} }, phys);
    const patrol = [{ active: true, spawned: true, v: { pos: {x:0, z:0}, heading:0 } }];
    const wall = phys.world.createCollider(phys.R.ColliderDesc.cuboid(1, 2, 0.1).setTranslation(0, 1, 3));
    phys.step(1/60);
    w.add(1, 'teste');
    w.update(0.15, 0, 2, patrol);
    assert.ok(w.seen && w.close);
    w.update(0.15, 0, 5, patrol);
    assert.ok(!w.seen && !w.close && w.hide > 0);
    assert.equal(w.lastZ, 2);
    phys.world.removeCollider(wall, false);
    phys.step(1/60);
    w.update(0.15, 0, 5, patrol);
    assert.ok(w.seen && w.hide === 0);
    w.update(13, 0, 100, patrol);
    assert.equal(w.level, 0);
  } finally { phys.world.free(); }
});

test('rastros respeitam o limite do buffer, teleporte e expiração', () => {
  const marks = new TyreTracks(new Scene(), 8);
  const v = { pos: {x:0, z:0}, heading:0, speed:10 };
  for (let i = 0; i < 15; i++) { v.pos.z++; marks.update(0.1, v, 1); }
  assert.equal(marks.count, 8);
  const cursor = marks.cursor;
  v.pos.z += 50;
  marks.update(0.1, v, 1);
  assert.equal(marks.cursor, cursor);
  marks.update(14, null, 0);
  assert.equal(marks.mesh.visible, false);
});
