import * as THREE from 'three';
import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js';
import * as SkeletonUtils from 'three/addons/utils/SkeletonUtils.js';

/**
 * Realistic human: "Nathan Animated 003 - Walking 3D Man" by Renderpeople (CC-BY-4.0, see
 * public/models/nathan/license.txt). Photo-scanned, ~21k triangles, baked in-place walk cycle.
 * One model, many people: a shader recolours the clothes (white T-shirt → shirt colour,
 * jeans → trousers colour) while keeping skin, hair and shoes, so every clone looks different.
 */
const URL = './models/nathan/scene.gltf';
const HEIGHT = 1.78;
const WALK_SPEED = 1.35; // m/s that matches the clip at timeScale 1
let base = null;

export async function loadRealHuman() {
  if (base) return base;
  const gltf = await new GLTFLoader().loadAsync(URL);
  const scene = gltf.scene;
  const box = new THREE.Box3().setFromObject(scene);
  const s = HEIGHT / (box.max.y - box.min.y);
  const root = new THREE.Group();
  scene.scale.setScalar(s);
  scene.position.y = -box.min.y * s;
  root.add(scene);
  let map = null;
  scene.traverse((o) => {
    if (o.isMesh) { map = o.material.map; o.frustumCulled = false; o.castShadow = false; }
  });
  base = { root, clip: gltf.animations[0], map };
  return base;
}

export const realHumanReady = () => !!base;

// variant: null = roupa original (André); { shirt, pants } = recolor
const mats = new Map();
function material(variant) {
  const key = variant ? `${variant.shirt}_${variant.pants}_${variant.skin ?? ''}` : 'orig';
  if (mats.has(key)) return mats.get(key);
  const m = new THREE.MeshLambertMaterial({ map: base.map });
  if (variant) {
    const shirt = new THREE.Color(variant.shirt), pants = new THREE.Color(variant.pants);
    // tom de pele: multiplica a pele da textura do Nathan para chegar na cor pedida (1,1,1 = pele original)
    const skinK = variant.skin != null ? new THREE.Color(variant.skin).multiply(skinInv()) : new THREE.Color(1, 1, 1);
    m.onBeforeCompile = (sh) => {
      sh.uniforms.uShirt = { value: shirt };
      sh.uniforms.uPants = { value: pants };
      sh.uniforms.uSkinK = { value: skinK };
      sh.fragmentShader = 'uniform vec3 uShirt;\nuniform vec3 uPants;\nuniform vec3 uSkinK;\n' + sh.fragmentShader.replace('#include <map_fragment>', `#include <map_fragment>
        {
          vec3 c = diffuseColor.rgb;
          float mx = max(c.r, max(c.g, c.b)), mn = min(c.r, min(c.g, c.b));
          float sat = mx > 0.0 ? (mx - mn) / mx : 0.0;
          // medido na textura do Nathan (espaço linear): camiseta azul-clara mx 0,46–0,69 · jeans mx 0,03–0,17
          float bright = smoothstep(0.22, 0.36, mx);
          float skin = step(c.b * 1.15, c.r) * step(0.15, sat) * step(0.1, mx); // pele (avermelhada)
          float blueish = step(c.r * 1.08, c.b) * (1.0 - bright);          // jeans: azul e escuro
          float whiteish = bright * step(c.r, c.b + 0.03);                 // camiseta: clara e azulada
          float shade = dot(c, vec3(0.333));
          diffuseColor.rgb = mix(c, uPants * (0.55 + shade * 2.0), blueish * (1.0 - skin));
          diffuseColor.rgb = mix(diffuseColor.rgb, uShirt * (0.4 + shade * 1.3), whiteish * (1.0 - skin) * (1.0 - blueish));
          diffuseColor.rgb = mix(diffuseColor.rgb, min(c * uSkinK, vec3(1.0)), skin * (1.0 - blueish));
        }`);
    };
    // UM shader para todas as roupas (as cores são uniforms de cada material). Antes cada combinação
    // de cores compilava um shader novo: o jogo travava toda vez que aparecia um pedestre de roupa nova.
    m.customProgramCacheKey = () => 'recolor';
  }
  mats.set(key, m);
  return m;
}

// Cor média da pele do Nathan medida na própria textura (uma vez), em espaço linear como no shader.
// O multiplicador de tom de pele é cor_pedida / esta média.
let SKIN_INV = null;
function skinInv() {
  if (SKIN_INV) return SKIN_INV;
  const avg = new THREE.Color(0.69, 0.48, 0.36);
  try {
    const im = base.map.image, c = document.createElement('canvas'); c.width = c.height = 64;
    const x = c.getContext('2d', { willReadFrequently: true }); x.drawImage(im, 0, 0, 64, 64);
    const d = x.getImageData(0, 0, 64, 64).data; let r = 0, g = 0, b = 0, n = 0;
    for (let i = 0; i < d.length; i += 4) {
      const R = d[i] / 255, G = d[i + 1] / 255, B = d[i + 2] / 255, mx = Math.max(R, G, B), sat = mx ? (mx - Math.min(R, G, B)) / mx : 0;
      if (R > B * 1.15 && sat > 0.15 && mx > 0.2) { r += R; g += G; b += B; n++; }
    }
    if (n > 20) avg.setRGB(r / n, g / n, b / n, THREE.SRGBColorSpace);
  } catch { /* sem canvas: média padrão */ }
  return (SKIN_INV = new THREE.Color(1 / Math.max(avg.r, 0.02), 1 / Math.max(avg.g, 0.02), 1 / Math.max(avg.b, 0.02)));
}

/** Troca a roupa/pele de um clone já criado (o mesmo shader para todos: não compila nada novo). */
export function setRealVariant(h, variant) {
  const mat = material(variant);
  h.root.traverse((o) => { if (o.isMesh) o.material = mat; });
  h.variant = variant;
}

/** Creates an animated clone. Returns { root, mixer, action }. */
export function makeRealHuman(variant = null) {
  const root = SkeletonUtils.clone(base.root);
  const mat = material(variant);
  root.traverse((o) => { if (o.isMesh) o.material = mat; });
  const mixer = new THREE.AnimationMixer(root);
  const action = mixer.clipAction(base.clip);
  action.play();
  return { root, mixer, action };
}

/** speed in m/s: 0 = standing (cycle frozen on a neutral frame), higher plays faster. */
export function animateRealHuman(h, dt, speed) {
  if (speed < 0.2) {
    h.action.timeScale = 0;
    // Retorna à pose neutra pelo caminho mais curto no ciclo.
    const duration = h.action.getClip().duration;
    const delta = 0.05 - h.action.time;
    h.action.time += (delta - duration * Math.round(delta / duration)) * (1 - Math.exp(-15 * dt));
  } else {
    h.action.timeScale = Math.min(3.6, speed / WALK_SPEED); // passo acompanha a velocidade (sem "patinar")
  }
  h.mixer.update(dt);
}

export const REAL_VARIANTS = [
  { shirt: 0xd94b4b, pants: 0x2c3e66 }, { shirt: 0x2e8b57, pants: 0x333333 }, { shirt: 0xf0b429, pants: 0x5b4a3a },
  { shirt: 0x3f7fd6, pants: 0x22252b }, { shirt: 0x6b4fa3, pants: 0x7a8691 }, { shirt: 0x222222, pants: 0x1d2a44 },
  { shirt: 0xe57aa1, pants: 0x3a4a6a }, { shirt: 0x8a6f4d, pants: 0x26334d }, { shirt: 0xf2f2f2, pants: 0x5a3a22 },
];
