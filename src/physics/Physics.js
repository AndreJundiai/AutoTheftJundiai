import RAPIER from '@dimforge/rapier3d-compat';

// Mundo Rapier3D (WASM): chão, paredes dos prédios (trimesh) e o corpo do carro do jogador.
export class Physics {
  static async create() {
    await RAPIER.init();
    return new Physics();
  }
  constructor() {
    const R = (this.R = RAPIER);
    this.sight = new R.Ray({ x: 0, y: 1.35, z: 0 }, { x: 0, y: 0, z: 1 });
    this.cameraBall = new R.Ball(0.24);
    this.identity = { x: 0, y: 0, z: 0, w: 1 };
    this.world = new R.World({ x: 0, y: -9.81, z: 0 });
    this.world.createCollider(R.ColliderDesc.cuboid(5000, 0.5, 5000).setTranslation(0, -0.5, 0));
    // Um único corpo cinemático de carro, reaproveitado pelo veículo que o jogador dirige/estacionou.
    this.carBody = this.world.createRigidBody(R.RigidBodyDesc.kinematicPositionBased().setTranslation(0, -50, 0));
    this.carCollider = this.world.createCollider(R.ColliderDesc.cuboid(0.92, 0.55, 2.1).setTranslation(0, 0.75, 0), this.carBody);
    this.carCtrl = this.world.createCharacterController(0.05);
    this.carCtrl.setSlideEnabled(true);
  }
  addStatic(verts, idx) {
    return verts.length ? this.world.createCollider(this.R.ColliderDesc.trimesh(verts, idx)) : null;
  }
  removeStatic(c) { if (c) this.world.removeCollider(c, false); }
  // Move um corpo cinemático com o character controller (desliza nas paredes).
  // O resultado é um objeto REAPROVEITADO (um por chamador: jogador a pé e carro): use antes da próxima chamada.
  // (translation()/computedMovement() do Rapier ainda criam um vetor cada — vem da ligação com o WebAssembly.)
  // `cur`: posição atual do corpo, se o chamador já sabe (o jogo guarda a mesma posição no mesh/carro):
  // evita body.translation(), que cria vetores pela ligação com o WebAssembly.
  move(ctrl, body, collider, d, lockY = null, cur = null) {
    ctrl.computeColliderMovement(collider, d);
    const m = ctrl.computedMovement();
    const p = cur || body.translation();
    const r = (this._moveRes ??= new WeakMap()).get(body) || this._moveRes.set(body, { pos: { x: 0, y: 0, z: 0 }, moved: null, grounded: false }).get(body);
    const n = r.pos;
    n.x = p.x + m.x; n.y = lockY ?? p.y + m.y; n.z = p.z + m.z;
    body.setNextKinematicTranslation(n);
    r.moved = m; r.grounded = ctrl.computedGrounded();
    return r;
  }
  teleport(body, x, y, z, h = null) {
    body.setTranslation({ x, y, z }, true);
    body.setNextKinematicTranslation({ x, y, z });
    if (h !== null) {
      const q = { x: 0, y: Math.sin(h / 2), z: 0, w: Math.cos(h / 2) };
      body.setRotation(q, true);
      body.setNextKinematicRotation(q);
    }
  }
  // Varredura volumétrica protege também as bordas do plano próximo em quinas.
  cameraDistance(from, dir, max) {
    const hit = this.world.castShape(from, this.identity, dir, this.cameraBall,
      0, max, true, this.R.QueryFilterFlags.EXCLUDE_KINEMATIC);
    return hit ? Math.max(0.01, hit.time_of_impact - 0.04) : max;
  }
  clearSight(x, z, tx, tz) {
    const ray = this.sight;
    ray.origin.x = x; ray.origin.z = z;
    ray.dir.x = tx - x; ray.dir.z = tz - z;
    if (ray.dir.x ** 2 + ray.dir.z ** 2 < 0.001) return true;
    return !this.world.castRay(ray, 1, true, this.R.QueryFilterFlags.ONLY_FIXED);
  }
  step(dt) {
    this.world.timestep = Math.min(dt, 1 / 30);
    this.world.step();
  }
}
