import { makeHuman, animateHuman, ANDRE_LOOK } from '../entities/Human.js';
import { makeRealHuman, animateRealHuman, realHumanReady } from '../entities/RealHuman.js';
import { driveArcade } from './Vehicle.js';
import { lerpAngle, hyp, angleDiff, clamp } from '../core/math.js';

// André: anda a pé (character controller Rapier) ou dirige um Vehicle.
export class Player {
  constructor(scene, phys, x, z) {
    this.phys = phys;
    const R = phys.R;
    // André realista (modelo escaneado); se não carregar, usa o boneco simples
    this.real = realHumanReady() ? makeRealHuman(null) : null;
    this.mesh = this.real ? this.real.root : makeHuman(ANDRE_LOOK, true);
    this.mesh.rotation.order = 'YXZ';
    this.baseHeight = this.mesh.scale.y;
    this.mesh.position.set(x, 0.05, z);
    scene.add(this.mesh);
    this.body = phys.world.createRigidBody(R.RigidBodyDesc.kinematicPositionBased().setTranslation(x, 0.05, z));
    this.collider = phys.world.createCollider(R.ColliderDesc.capsule(0.6, 0.3).setTranslation(0, 0.9, 0), this.body);
    this.ctrl = phys.world.createCharacterController(0.02);
    this.ctrl.enableSnapToGround(0.4);
    this.vx = this.vz = this.vy = this.gait = 0;
    this.grounded = true;
    this.jumpBuffer = this.landing = this.lean = 0;
    this.health = 100;
    this.vehicle = null;
    this.phase = 0;
    this.heading = 0;
    this.footSpeed = 0;
    this.hasBriefcase = false;
    this.hasGroceries = false;
    this.money = 150;
  }
  get pos() { return this.vehicle ? this.vehicle.pos : this.mesh.position; }
  get speed() { return this.vehicle ? Math.abs(this.vehicle.speed) : this.footSpeed; }

  teleport(x, z) {
    if (this.vehicle) this.exitVehicle();
    this.phys.teleport(this.body, x, 0.05, z);
    this.mesh.position.set(x, 0.05, z);
    this.vx = this.vz = this.vy = this.gait = 0;
    this.grounded = true;
    this.jumpBuffer = this.landing = this.lean = 0;
  }

  updateFoot(dt, input, yaw) {
    const fx = -Math.sin(yaw), fz = -Math.cos(yaw), rx = -fz, rz = fx;
    const ax = input.axis;
    // joystick analógico (celular) ou teclas; o quanto empurra decide andar ou correr
    const fw = ax.active ? -ax.y : (input.down('KeyW', 'ArrowUp') ? 1 : 0) - (input.down('KeyS', 'ArrowDown') ? 1 : 0);
    const st = ax.active ? ax.x : (input.down('KeyD', 'ArrowRight') ? 1 : 0) - (input.down('KeyA', 'ArrowLeft') ? 1 : 0);
    let mx = fx * fw + rx * st, mz = fz * fw + rz * st;
    const l = hyp(mx, mz);
    if (l > 1) { mx /= l; mz /= l; }
    const push = Math.min(1, l);
    const sp = ax.active ? (push > 0.9 ? 6 : 1.2 + push * 2.4) : input.down('ShiftLeft', 'ShiftRight') ? 6 : 3.2;
    // aceleração suave (sem ir de 0 a 100% num quadro)
    const response = 1 - Math.exp(-(this.grounded ? (push ? 11 : 16) : 3) * dt);
    this.vx += (mx * sp - this.vx) * response;
    this.vz += (mz * sp - this.vz) * response;
    // Memoriza um salto apertado pouco antes do contato com o chão.
    this.jumpBuffer = input.hit('Space') ? 0.13 : Math.max(0, this.jumpBuffer - dt);
    const wasGrounded = this.grounded;
    if (this.grounded && this.jumpBuffer > 0) {
      this.vy = 6;
      this.jumpBuffer = 0;
    }
    else if (!this.grounded) this.vy -= 20 * dt;
    else this.vy = Math.min(this.vy, -1);
    const D = (this._d ??= { x: 0, y: 0, z: 0 }); // deslocamento do quadro, reaproveitado
    D.x = this.vx * dt; D.y = this.vy * dt; D.z = this.vz * dt;
    const res = this.phys.move(this.ctrl, this.body, this.collider, D, null, this.mesh.position);
    this.grounded = res.grounded;
    if (res.pos.y < 0.02) { // não afunda no chão
      res.pos.y = 0.02;
      this.body.setNextKinematicTranslation(res.pos);
      this.grounded = true;
    }
    this.mesh.position.set(res.pos.x, res.pos.y, res.pos.z);
    // Passos seguem a distância realmente percorrida após deslizar nas paredes.
    const distance = hyp(res.moved.x, res.moved.z);
    this.footSpeed = dt > 0 ? Math.min(6, distance / dt) : 0;
    if (!wasGrounded && this.grounded && this.vy < -2) this.landing = Math.min(1, -this.vy / 7);
    this.landing *= Math.exp(-9 * dt);
    const prevHeading = this.heading;
    if (this.footSpeed > 0.15) {
      this.heading = lerpAngle(this.heading, Math.atan2(res.moved.x, res.moved.z), 1 - Math.exp(-13 * dt));
    }
    const turn = angleDiff(prevHeading, this.heading) / Math.max(0.001, dt);
    const lean = clamp(-turn * this.footSpeed * 0.005, -0.13, 0.13);
    this.lean += (lean - this.lean) * (1 - Math.exp(-10 * dt));
    this.mesh.rotation.set(0.015 * this.gait + 0.12 * this.landing, this.heading, this.lean);
    this.mesh.scale.y = this.baseHeight * (1 - 0.055 * this.landing);
    const walk = this.grounded ? this.footSpeed : 0;
    this.gait += (walk - this.gait) * (1 - Math.exp(-14 * dt));
    this.phase += walk * dt * 1.7;
    if (this.real) animateRealHuman(this.real, dt, this.gait);
    else animateHuman(this.mesh, this.phase, Math.min(1, this.gait * 0.19));
  }

  enterVehicle(v) {
    v.setDriver(true);
    this.vehicle = v;
    this.mesh.visible = false;
    this.collider.setEnabled(false);
    this.phys.teleport(this.phys.carBody, v.pos.x, 0, v.pos.z, v.heading);
  }

  exitVehicle(insideBuilding = () => false) {
    const v = this.vehicle;
    const fx = Math.sin(v.heading), fz = Math.cos(v.heading);
    const spots = [[-fz * 2.2, fx * 2.2], [fz * 2.2, -fx * 2.2], [-fx * 3.4, -fz * 3.4], [fx * 3.4, fz * 3.4]];
    const [ox, oz] = spots.find(([a, b]) => !insideBuilding(v.pos.x + a, v.pos.z + b)) || spots[0];
    this.vehicle = null;
    v.speed = v.lat = v.vx = v.vz = 0;
    v.setDriver(false);
    v.resetDynamics();
    this.mesh.visible = true;
    this.collider.setEnabled(true);
    this.teleport(v.pos.x + ox, v.pos.z + oz);
    this.heading = v.heading;
    return v;
  }

  updateCar(dt, input) { return driveArcade(this.vehicle, dt, input, this.phys); }
}
