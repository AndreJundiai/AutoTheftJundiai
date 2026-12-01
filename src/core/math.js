export const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
export const angleDiff = (a, b) => ((((b - a + Math.PI) % (Math.PI * 2)) + Math.PI * 2) % (Math.PI * 2)) - Math.PI;
export const lerpAngle = (a, b, t) => a + angleDiff(a, b) * Math.min(1, t);
export const dist2 = (ax, az, bx, bz) => { const dx = ax - bx, dz = az - bz; return Math.sqrt(dx * dx + dz * dz); };
/** Quaternion de giro em Y. `out` opcional para reaproveitar (caminho quente). */
export const quatY = (h, out = { x: 0, y: 0, z: 0, w: 1 }) => { out.x = 0; out.y = Math.sin(h / 2); out.z = 0; out.w = Math.cos(h / 2); return out; };
export const nextFrame = () => new Promise((r) => requestAnimationFrame(() => r()));

/**
 * Distância/comprimento: sqrt(x² + y² + z²). Use no lugar de Math.hypot: o Math.hypot do V8 não é
 * embutido pelo compilador e cria ~36 bytes de lixo por chamada (medido); esta versão não cria nada.
 * (Sem a proteção contra estouro do Math.hypot — irrelevante para distâncias do jogo.)
 */
export const hyp = (x, y, z = 0) => Math.sqrt(x * x + y * y + z * z);
