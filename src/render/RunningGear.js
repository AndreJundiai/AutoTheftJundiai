import * as THREE from 'three';

// Um conjunto reutilizável por modelo. Só o carro dirigido separa as rodas
// da carroceria. Os demais continuam usando a geometria inteira em lote.
const rigs = new Map();
const pose = new THREE.Object3D();

export function runningGear(type, radius, geometry, material) {
  if (rigs.has(type)) return rigs.get(type);
  const wheels = new THREE.InstancedMesh(geometry, material, 4);
  wheels.castShadow = true;
  wheels.instanceMatrix.setUsage(THREE.DynamicDrawUsage);
  wheels.boundingSphere = new THREE.Sphere(new THREE.Vector3(), 2.5);
  const rig = { wheels, radius, front: 0, rear: 0 };
  rigs.set(type, rig);
  return rig;
}

export function rollWheels(rig, distance, steer, locked) {
  rig.front = (rig.front + distance / rig.radius) % (2 * Math.PI);
  if (!locked) rig.rear = (rig.rear + distance / rig.radius) % (2 * Math.PI);
  for (let i = 0; i < 4; i++) {
    const front = i < 2, left = i % 2 === 0;
    const angle = front ? steer : 0;
    pose.position.set(left ? 0.82 : -0.82, rig.radius, front ? 1.35 : -1.35);
    const spin = front ? rig.front : rig.rear;
    pose.rotation.set(left ? spin : -spin, angle + (left ? 0 : Math.PI), 0, 'YXZ');
    pose.updateMatrix();
    rig.wheels.setMatrixAt(i, pose.matrix);
  }
  rig.wheels.instanceMatrix.needsUpdate = true;
}
