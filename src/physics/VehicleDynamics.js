import { transmission } from './Powertrain.js';
import { clamp } from '../core/math.js';

// Eixos locais +Z (frente) e -X (lateral). Mesmas medidas dos quatro pneus da malha.
export function sampleRoad(v, x, z, height) {
  const fx = Math.sin(v.heading), fz = Math.cos(v.heading);
  const ax = fx * 1.35, az = fz * 1.35, lx = -fz * 0.82, lz = fx * 0.82;
  const fl = height(x + ax + lx, z + az + lz), fr = height(x + ax - lx, z + az - lz);
  const bl = height(x - ax + lx, z - az + lz), br = height(x - ax - lx, z - az - lz);
  v.grade = clamp((fl + fr - bl - br) / 5.4, -0.6, 0.6);
  v.bank = clamp((fl + bl - fr - br) / 3.28, -0.6, 0.6);
}

function brake(speed, delta) {
  return speed - Math.sign(speed) * Math.min(Math.abs(speed), delta);
}

export function stepCar(v, dt, thr, brk, steerIn, hand, wet) {
  const normal = 1 / Math.sqrt(1 + v.grade ** 2 + v.bank ** 2);
  const grip = normal * (1 - 0.38 * wet);
  const before = v.speed;
  const setup = transmission(v, dt, thr);
  const torque = setup.accel * (1 - 0.8 * Math.max(0, before) / setup.top);
  const cut = v.shiftTime > 0 ? 0.35 : 1;
  const braking = (thr && before < -0.1) || (brk && before > 0.1);
  const drive = braking ? 0 : thr * torque * cut - brk * 7;
  v.speed += (drive * grip - 9.81 * normal * v.grade) * dt;
  const resistance = 0.45 + before * before * 0.0015;
  const decel = braking ? setup.brake * Math.max(thr, brk) : 0;
  v.speed = clamp(brake(v.speed, dt * (resistance + grip * Math.max(decel, hand ? 12 : 0))), -9, setup.top);

  const acc = (v.speed - before) / dt;
  v.load += (clamp(acc / 18, -1, 1) - v.load) * 6 * dt;
  v.steer += (steerIn - v.steer) * (steerIn === 0 ? 7 : 4.5) * dt;
  const speed = Math.abs(v.speed);
  const turn = clamp(v.speed / 6, -1, 1) / ((1 + speed * 0.025) * (1 + speed * 0.012));
  const desiredYaw = setup.agility * v.steer * 1.7 * turn * grip * (hand ? 1.5 : 1) * (1 - 0.22 * v.load);
  // A carroceria demora a acompanhar o volante. A transferência de carga
  // reduz a reserva de aderência lateral em frenagens e curvas rápidas.
  const response = 12 * 1440 / setup.mass;
  const yawRate = v.yawRate = (v.yawRate || 0) + (desiredYaw - (v.yawRate || 0)) * response * dt;
  v.heading += yawRate * dt;
  const lateralG = yawRate * v.speed;
  const saturation = clamp(Math.abs(lateralG) / (10 * grip) + 0.35 * Math.abs(v.load) - 0.8, 0, 1);
  const lateral = lateralG * (hand ? 0.5 : 0.12 + 0.22 * saturation) - 9.81 * normal * v.bank;
  v.lat = brake(v.lat + lateral * dt, (hand ? 0.1 : 1.8) * grip * dt);
  v.lat *= Math.exp(-(hand ? 1.2 : 6) * grip * (1 - 0.48 * saturation) * (1 - 0.3 * Math.max(0, v.load)) * dt);
  if (hand && !drive && !v.speed) v.lat = brake(v.lat, 9.81 * dt);

  // Dois eixos amortecidos independentes, em radianos.
  const pitchTarget = clamp(-acc * 0.005 * setup.roll, -0.055, 0.065);
  const rollTarget = clamp(lateralG * 0.006 * setup.roll, -0.09, 0.09);
  v.pitchSpeed = (v.pitchSpeed || 0) + (130 * (pitchTarget - (v.pitch || 0)) - 15 * (v.pitchSpeed || 0)) * dt;
  v.rollSpeed = (v.rollSpeed || 0) + (105 * (rollTarget - (v.roll || 0)) - 13 * (v.rollSpeed || 0)) * dt;
  v.pitch = (v.pitch || 0) + v.pitchSpeed * dt;
  v.roll = (v.roll || 0) + v.rollSpeed * dt;

  // Mola amortecida relativa ao piso. O shader já aplica a altitude absoluta.
  const vertical = v.speed * v.grade + v.lat * v.bank;
  v.springSpeed += v.roadSpeed - vertical;
  v.roadSpeed = vertical;
  v.springSpeed -= (360 * v.spring + 30 * v.springSpeed) * dt;
  v.spring = clamp(v.spring + v.springSpeed * dt, -0.065, 0.065);
  const fx = Math.sin(v.heading), fz = Math.cos(v.heading);
  const forward = v.speed / Math.sqrt(1 + v.grade ** 2);
  v.vx = fx * forward - fz * v.lat;
  v.vz = fz * forward + fx * v.lat;

}
