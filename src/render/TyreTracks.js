import * as THREE from 'three';

// Um buffer circular para os dois pneus. A altura local passa pelo mesmo
// shader de terreno da rua. Cada segmento é independente, inclusive nas curvas.
export class TyreTracks {
  constructor(scene, capacity = 256) {
    this.capacity = capacity;
    this.cursor = this.count = this.time = 0;
    this.previous = null;
    this.points = new Float32Array(8);
    const geo = new THREE.BufferGeometry();
    this.pos = new THREE.BufferAttribute(new Float32Array(capacity * 12), 3).setUsage(THREE.DynamicDrawUsage);
    this.born = new THREE.BufferAttribute(new Float32Array(capacity * 4), 1).setUsage(THREE.DynamicDrawUsage);
    geo.setAttribute('position', this.pos);
    geo.setAttribute('born', this.born);
    const idx = [];
    for (let i = 0; i < capacity * 4; i += 4) idx.push(i, i+1, i+2, i+2, i+1, i+3);
    geo.setIndex(idx);
    geo.setDrawRange(0, 0);
    const mat = new THREE.MeshBasicMaterial({
      color: 0x110f0d, transparent: true, opacity: 0.55, depthWrite: false,
      side: THREE.DoubleSide, forceSinglePass: true, polygonOffset: true, polygonOffsetFactor: -2,
    });
    this.clock = { value: 0 };
    mat.onBeforeCompile = sh => {
      sh.uniforms.trackTime = this.clock;
      sh.vertexShader = 'attribute float born; varying float strength; uniform float trackTime;\n' +
        sh.vertexShader.replace('#include <begin_vertex>', '#include <begin_vertex>\nstrength = 1.0 - smoothstep(7.0, 13.0, trackTime - born);');
      sh.fragmentShader = 'varying float strength;\n' +
        sh.fragmentShader.replace('#include <color_fragment>', '#include <color_fragment>\ndiffuseColor.a *= strength;');
    };
    this.mesh = new THREE.Mesh(geo, mat);
    this.mesh.visible = this.mesh.frustumCulled = false;
    scene.add(this.mesh);
  }

  update(dt, car, slip) {
    this.clock.value += dt;
    if (this.clock.value - this.time > 13) this.mesh.visible = false;
    if (!car || slip < 0.35 || Math.abs(car.speed) < 3) {
      this.previous = null;
      return;
    }
    const fx = Math.sin(car.heading), fz = Math.cos(car.heading);
    const x = car.pos.x - 1.35 * fx, z = car.pos.z - 1.35 * fz;
    const d2 = (x - this.x) ** 2 + (z - this.z) ** 2;
    const connect = car === this.previous && d2 < 9;
    if (connect && d2 < 0.04) return;
    this.x = x; this.z = z; this.previous = car;
    for (let side = 0; side < 2; side++) {
      const i = this.cursor * 4;
      for (let edge = 0; edge < 2; edge++) {
        const offset = (side ? 0.82 : -0.82) + (edge ? 0.1 : -0.1);
        const px = x + offset * fz, pz = z - offset * fx;
        const k = side * 4 + edge * 2;
        if (connect) {
          this.pos.setXYZ(i + edge, this.points[k], 0.082, this.points[k + 1]);
          this.pos.setXYZ(i + edge + 2, px, 0.082, pz);
        }
        this.points[k] = px; this.points[k + 1] = pz;
      }
      if (connect) {
        this.born.array.fill(this.clock.value, i, i + 4);
        this.cursor = (this.cursor + 1) % this.capacity;
        this.count = Math.min(this.capacity, this.count + 1);
      }
    }
    if (connect) {
      this.time = this.clock.value;
      this.mesh.geometry.setDrawRange(0, this.count * 6);
      this.pos.needsUpdate = this.born.needsUpdate = this.mesh.visible = true;
    }
  }
}
