// A central transmite o último ponto observado. O rastreamento visual roda a 8 Hz.
export class WantedSystem {
  constructor(hud, physics) {
    this.hud = hud;
    this.physics = physics;
    this.lastX = this.lastZ = 0;
    this.clear();
  }
  get hideNeeded() { return 8 + this.level * 4; }
  add(n, reason) {
    const before = this.level;
    this.level = Math.min(3, this.level + n);
    this.hide = this.scan = 0;
    this.report = true;
    if (this.level > before) this.hud.toast(`★ PROCURADO — ${reason}`, '#ff5050');
  }
  set(n, reason) { if (n > this.level) this.add(n - this.level, reason); }
  clear() {
    this.level = this.hide = this.scan = 0;
    this.report = this.seen = this.close = false;
  }
  update(dt, px, pz, police, rain = 0, night = false) {
    if (!this.level) return;
    if (this.report) {
      this.lastX = px; this.lastZ = pz;
      this.report = false;
    }
    this.scan -= dt;
    if (this.scan <= 0) {
      this.scan = 0.125;
      this.seen = this.close = false;
      const range = 75 - 15 * rain - (night ? 10 : 0);
      for (const c of police) {
        if (!c.active || !c.spawned) continue;
        const v = c.v, dx = px - v.pos.x, dz = pz - v.pos.z;
        const d2 = dx * dx + dz * dz;
        if (d2 > range * range) continue;
        if (d2 > 18 * 18 && dx * Math.sin(v.heading) + dz * Math.cos(v.heading) < 0) continue;
        if (!this.physics.clearSight(v.pos.x, v.pos.z, px, pz)) continue;
        this.seen = true;
        if (d2 < 36) this.close = true;
        this.lastX = px; this.lastZ = pz;
      }
    }
    if (this.seen) { this.hide = 0; return; }
    this.hide += dt;
    if (this.hide >= this.hideNeeded) {
      this.level--;
      this.hide = 0;
      this.hud.toast(this.level ? 'Nível de procurado caiu' : 'Você despistou a polícia!', '#7dff7d');
    }
  }
}
