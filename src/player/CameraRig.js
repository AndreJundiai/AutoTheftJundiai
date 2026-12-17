import { vehicleClearance } from '../systems/Collisions.js';
import { clamp, lerpAngle } from '../core/math.js';

// Câmera orbital em 3ª pessoa: mouse gira, alinha atrás do carro sozinha e não atravessa prédios.
export class CameraRig {
  constructor(camera, phys) {
    this.cam = camera;
    this.phys = phys;
    this.yaw = Math.PI;
    this.pitch = 0.35;
    this.dist = this.clear = 4.5;
    this.target = { x: 0, y: 1.55, z: 0 };
    this.dir = { x: 0, y: 0, z: 0 };
    this.idle = 0;
    this.kick = this.bank = 0;
  }
  impact(speed) {
    this.kick = Math.max(this.kick, Math.min(0.32, speed * 0.014));
  }
  update(dt, input, player, parked, cars) {
    if (input.dx || input.dy) {
      this.yaw -= input.dx * 0.0025;
      this.pitch = clamp(this.pitch + input.dy * 0.0025, -0.15, 1.2);
      this.idle = 0;
    } else this.idle += dt;
    const v = player.vehicle;
    if (v && this.idle > 1.0) {
      this.yaw = lerpAngle(this.yaw, v.heading + Math.PI + 0.16 * v.yawRate, 1 - Math.exp(-3.2 * dt));
      this.pitch += (0.28 - this.pitch) * (1 - Math.exp(-2 * dt));
    }
    this.kick *= Math.exp(-8 * dt);
    const wantD = v ? 6.6 + Math.abs(v.speed) * 0.1 : 4.2;
    this.dist += (wantD - this.dist) * (1 - Math.exp(-3 * dt));
    const p = player.pos;
    const target = this.target, dir = this.dir;
    target.x = p.x; target.z = p.z;
    target.y += ((v ? 1.7 : p.y + 1.55) - target.y) * (1 - Math.exp(-15 * dt));
    dir.x = Math.sin(this.yaw) * Math.cos(this.pitch);
    dir.y = Math.sin(this.pitch);
    dir.z = Math.cos(this.yaw) * Math.cos(this.pitch);
    const H = this.heightAt;
    const hp = H ? H(p.x, p.z) : 0;
    let limit = this.phys.cameraDistance(target, dir, this.dist - this.kick);
    if (parked) for (const other of parked) {
      if (other !== v && !other.riding) limit = vehicleClearance(target, dir, limit, other);
    }
    if (cars) for (const c of cars) {
      if (c.active && c.spawned && c.v !== v) limit = vehicleClearance(target, dir, limit, c.v);
    }
    // O Rapier usa coordenadas locais. Verifica também a linha de visão no relevo elevado.
    if (H) {
      for (let t = 0.4; t < limit; t += 0.4) {
        if (hp + target.y + dir.y * t < H(p.x + dir.x * t, p.z + dir.z * t) + 0.32) {
          limit = Math.max(0.05, t - 0.4);
          break;
        }
      }
    }
    // Recolhe imediatamente, afasta aos poucos quando a passagem abre.
    this.clear = Math.min(limit, this.clear + (limit - this.clear) * (1 - Math.exp(-6 * dt)));
    const d = this.clear, cx = target.x + dir.x * d, cz = target.z + dir.z * d;
    this.cam.position.set(cx, Math.max((H ? H(cx, cz) : 0) + 0.32, hp + target.y + dir.y * d), cz);
    this.cam.lookAt(target.x, target.y + hp, target.z);
    this.bank += ((v ? -0.35 * v.roll : 0) - this.bank) * (1 - Math.exp(-6 * dt));
    this.cam.rotateZ(this.bank);
    const fov = 68 + (v ? Math.abs(v.speed) * 0.32 : 0) + 10 * this.kick;
    if (Math.abs(this.cam.fov - fov) > 0.05) { this.cam.fov += (fov - this.cam.fov) * (1 - Math.exp(-3 * dt)); this.cam.updateProjectionMatrix(); }
  }
}
