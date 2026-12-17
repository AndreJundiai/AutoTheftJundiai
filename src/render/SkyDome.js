import * as THREE from 'three';

// Uma textura de ruído de 16 KiB compartilhada pelo céu e pela captura de reflexos.
function cloudNoise() {
  const data = new Uint8Array(128 * 128);
  let seed = 1367;
  for (let i = 0; i < data.length; i++) {
    seed = (Math.imul(1664525, seed) + 1013904223) >>> 0;
    data[i] = seed >>> 24;
  }
  const t = new THREE.DataTexture(data, 128, 128, THREE.RedFormat);
  t.wrapS = t.wrapT = THREE.RepeatWrapping;
  t.magFilter = THREE.LinearFilter;
  t.minFilter = THREE.LinearMipmapLinearFilter;
  t.generateMipmaps = t.needsUpdate = true;
  return t;
}
const noise = cloudNoise();
export class SkyDome {
  constructor(colors, sunDir) {
    this.material = new THREE.ShaderMaterial({
      side: THREE.BackSide,
      depthWrite: false,
      fog: false,
      uniforms: {
        uCloud: { value: noise },
        uWind: { value: 0 },
        uRain: { value: 0 },
        uTop: { value: colors.skyTop },
        uHorizon: { value: colors.horizon },
        uSun: { value: colors.sun },
        uSunDir: { value: sunDir },
        uNight: { value: colors.night },
      },
      vertexShader: `varying vec3 vDir;
        void main(){ vDir = normalize(position); vec4 p = projectionMatrix * modelViewMatrix * vec4(position,1.0); gl_Position = p.xyww; }`,
      fragmentShader: `uniform vec3 uTop, uHorizon, uSun, uSunDir; uniform float uNight, uWind, uRain; uniform sampler2D uCloud; varying vec3 vDir;
        void main(){
          float y = max(vDir.y, 0.0);
          vec3 c = mix(uHorizon, uTop, pow(y, 0.55));
          float s = max(dot(normalize(vDir), normalize(uSunDir)), 0.0);
          c += uSun * (pow(s, 600.0) * 4.0 + pow(s, 12.0) * 0.35) * (1.0 - uNight * 0.7); // sun disc + halo
          vec2 uv = vDir.xz * 0.031 / (y + 0.075) + vec2(uWind, uWind * 0.36);
          float density = texture2D(uCloud, uv).r * 0.56
                        + texture2D(uCloud, uv * 2.7).r * 0.29
                        + texture2D(uCloud, uv * 6.4).r * 0.15;
          float cover = smoothstep(0.45, 0.68, density + 0.22 * uRain) * smoothstep(0.0, 0.13, y);
          vec3 cloud = mix(uHorizon, uTop, 0.27) * (1.28 - 0.62 * uRain - 0.25 * density);
          cloud += uSun * (0.05 + pow(s, 10.0) * 0.26) * (1.0 - uNight);
          c = mix(c, cloud, 0.85 * cover);
          gl_FragColor = vec4(c, 1.0);
          #include <colorspace_fragment>
        }`,
    });
    this.mesh = new THREE.Mesh(new THREE.SphereGeometry(1, 24, 12), this.material);
    this.mesh.scale.setScalar(1000);
    this.mesh.renderOrder = -1;
    this.mesh.frustumCulled = false;
  }
  follow(camera) { this.mesh.position.copy(camera.position); }
}
