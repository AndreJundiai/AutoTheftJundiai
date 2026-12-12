#pragma once
#include "raylib.h"
#include "raymath.h"
#include "render/Glsl.hpp"
/**
 * SHADER DO MUNDO (um só para mapa, carros, pessoas e árvores — compilado uma vez na abertura).
 * Porte para GLSL 330 dos materiais do jogo JS (src/map/WorldBuilder.js):
 *  - o material de cada vértice vem em texcoord2.x (ver Mat em render/MeshData.hpp) e as coordenadas em metros em texcoord;
 *  - fachadas por tipo de prédio (casa com porta/janela/garagem, comércio com vitrine e toldo, galpão com portão,
 *    tijolo aparente, pele de vidro, igreja com vitrais, muro), janelas acesas à noite;
 *  - telha cerâmica, laje, asfalto com faixas pintadas e faixa de pedestre, calçada (mosaico português no Centro),
 *    grama com manchas, água com reflexo do céu, trilho com dormentes;
 *  - luz: sol + céu/chão (hemisfério) com SOMBRA (mapa de sombra do sol, PCF 3×3) e cores da hora do dia (Timecyc);
 *  - névoa exponencial² com a cor do horizonte (esconde a borda dos blocos).
 * Material 0 = cor do vértice × textura (carros, o Nathan, árvores).
 */
namespace Fog {
inline const char *VS = R"(#version 330
in vec3 vertexPosition; in vec2 vertexTexCoord; in vec2 vertexTexCoord2; in vec3 vertexNormal; in vec4 vertexColor;
in vec4 vertexBoneIndices; in vec4 vertexBoneWeights; // pessoas da rua (render/Multidao): esqueleto animado na GPU
uniform mat4 mvp; uniform mat4 matModel;
uniform mat4 boneMatrices[24]; uniform float uSkin; // uSkin = 1 só enquanto a Multidao desenha
out vec2 fragTexCoord; out vec2 fragInf; out vec4 fragColor; out vec3 fragPos; out vec3 fragNormal;
void main() {
  fragTexCoord = vertexTexCoord; fragInf = vertexTexCoord2; fragColor = vertexColor;
  vec4 p = vec4(vertexPosition, 1.0); vec3 n = vertexNormal;
  if (uSkin > 0.5) {
    mat4 sk = vertexBoneWeights.x * boneMatrices[int(vertexBoneIndices.x)] + vertexBoneWeights.y * boneMatrices[int(vertexBoneIndices.y)]
            + vertexBoneWeights.z * boneMatrices[int(vertexBoneIndices.z)] + vertexBoneWeights.w * boneMatrices[int(vertexBoneIndices.w)];
    p = sk * p; n = mat3(sk) * n;
  }
  fragPos = (matModel * p).xyz;
  fragNormal = mat3(matModel) * n;
  gl_Position = mvp * p;
})";

inline const char *FS = R"(#version 330
in vec2 fragTexCoord; in vec2 fragInf; in vec4 fragColor; in vec3 fragPos; in vec3 fragNormal;
uniform sampler2D texture0; uniform vec4 colDiffuse;
uniform vec3 camPos; uniform vec3 fogColor; uniform float fogDensity;
uniform vec3 sunDir; uniform vec3 sunCol; uniform vec3 ambSky; uniform vec3 ambGround; uniform vec3 skyRefl;
uniform float night; uniform float time; uniform vec2 centro;
uniform mat4 lightVP; uniform sampler2D shadowMap; uniform float shadowOn; uniform float shadowTexel;
uniform vec4 uRecolor; uniform vec3 uShirt; uniform vec3 uPants; // gente de verdade (render/Gente): w = liga; xyz = tom de pele
out vec4 finalColor;

float hh(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
// step suavizado pela derivada na tela: faixas pintadas e juntas sem serrilhado (sobretudo vistas de lado)
float aas(float e, float x) { float w = (fwidth(x) + fwidth(e)) * 0.75 + 1e-4; return smoothstep(e - w, e + w, x); }
float vnoise(vec2 p) {
  vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
  return mix(mix(hh(i), hh(i + vec2(1.0, 0.0)), f.x), mix(hh(i + vec2(0.0, 1.0)), hh(i + vec2(1.0, 1.0)), f.x), f.y);
}
float sombra(vec3 p, vec3 n) {
  vec4 lp = lightVP * vec4(p + n * 0.12, 1.0);
  vec3 q = lp.xyz / lp.w * 0.5 + 0.5;
  if (q.x <= 0.0 || q.x >= 1.0 || q.y <= 0.0 || q.y >= 1.0 || q.z >= 1.0) return 1.0;
  float s = 0.0;
  for (int x = -1; x <= 1; x++) for (int y = -1; y <= 1; y++)
    s += (q.z - 0.0012 > texture(shadowMap, q.xy + vec2(x, y) * shadowTexel).r) ? 0.0 : 1.0;
  s /= 9.0;
  vec2 e = abs(q.xy - 0.5) * 2.0;
  return mix(s, 1.0, smoothstep(0.8, 1.0, max(e.x, e.y))); // some suave na borda da área com sombra
}

void main() {
  float m = floor(fragInf.x + 0.5);
  vec2 uv = fragTexCoord;
  vec3 P = fragPos, N = normalize(fragNormal);
  vec3 vc = fragColor.rgb;
  vec3 c; vec3 emis = vec3(0.0); float refl = 0.0;
  if (m < 0.5) {
    vec4 t = texture(texture0, fragTexCoord) * colDiffuse * fragColor;
    if (t.a < 0.05) discard;
    c = t.rgb;
    if (uRecolor.w > 0.5) { // Nathan recolorido (porte do shader do RealHuman.js; limiares medidos em espaço linear)
      vec3 L = pow(c, vec3(2.2));
      float mx = max(L.r, max(L.g, L.b)), mn = min(L.r, min(L.g, L.b));
      float sat = mx > 0.0 ? (mx - mn) / mx : 0.0;
      float bright = smoothstep(0.22, 0.36, mx);
      float skin = step(L.b * 1.15, L.r) * step(0.15, sat) * step(0.1, mx);
      float blueish = step(L.r * 1.08, L.b) * (1.0 - bright);
      float whiteish = bright * step(L.r, L.b + 0.03);
      float shade = dot(L, vec3(0.333));
      vec3 r = mix(L, uPants * (0.55 + shade * 2.0), blueish * (1.0 - skin));
      r = mix(r, uShirt * (0.4 + shade * 1.3), whiteish * (1.0 - skin) * (1.0 - blueish));
      r = mix(r, min(L * uRecolor.xyz, vec3(1.0)), skin * (1.0 - blueish));
      c = pow(max(r, vec3(0.0)), vec3(1.0 / 2.2));
    }
  } else if (m < 7.5) {
    // ---------------- FACHADAS (porte do wallMaterial do JS) ----------------
    float zn = m - 1.0, hTop = fragInf.y;
    vec2 cell = uv / 3.2; vec2 fw = fract(cell);
    float upper = step(3.2, uv.y) * step(uv.y, hTop - 0.7);
    float win = step(0.22, fw.x) * step(fw.x, 0.78) * step(0.3, fw.y) * step(fw.y, 0.82) * step(hh(floor(cell) + vc.rg * 17.0), 0.88) * upper;
    vec3 glass = mix(vec3(0.06, 0.09, 0.13), vec3(0.36, 0.46, 0.56), hh(floor(cell) + 3.1)) * (0.75 + 0.5 * fw.y);
    c = vc * (0.92 + 0.08 * vnoise(uv * 1.7)) * (0.95 + 0.05 * vnoise(uv * 0.21 + vc.rb * 9.0)); // reboco
    float shop = 0.0, holy = 0.0, curtain = 0.0;
    if (zn > 2.5 && zn < 3.5) { // tijolo aparente
      vec2 b = uv * vec2(1.0 / 0.24, 1.0 / 0.075); b.x += step(1.0, mod(b.y, 2.0)) * 0.5;
      float mortar = step(0.9, fract(b.x)) + step(0.82, fract(b.y));
      c = mix(vec3(0.55, 0.27, 0.18) * (0.8 + 0.35 * hh(floor(b))), vec3(0.62, 0.6, 0.55), clamp(mortar, 0.0, 1.0)) * (0.85 + 0.15 * vc.r);
    }
    if (zn > 5.5) { // muro: reboco + rufo escuro no topo
      c *= 1.0 - 0.35 * step(hTop - 0.1, uv.y);
      win = 0.0;
    } else if (zn > 3.5 && zn < 4.5) { // pele de vidro (Paço, escritórios)
      float mull = clamp(step(0.93, fract(uv.x / 1.6)) + step(0.9, fract(uv.y / 3.2)), 0.0, 1.0);
      vec3 gc = mix(vec3(0.1, 0.2, 0.24), vec3(0.42, 0.58, 0.66), hh(floor(cell) + 5.3) * 0.5 + fw.y * 0.4);
      c = mix(gc, vec3(0.22, 0.24, 0.26), mull);
      curtain = (1.0 - mull) * step(hh(floor(cell) + 9.1), 0.6);
      refl = (1.0 - mull) * 0.35;
      win = 0.0;
    } else if (zn > 4.5) { // igreja: janelas altas de vitral
      float cx = mod(uv.x, 4.5);
      holy = step(1.6, cx) * step(cx, 2.9) * step(2.4, uv.y) * step(uv.y, 7.5 + 0.6 * (1.0 - abs(cx - 2.25) / 0.65));
      vec3 vit = mix(vec3(0.15, 0.2, 0.55), vec3(0.6, 0.12, 0.12), step(0.5, fract(uv.y * 1.3 + cx)));
      c = mix(c, vit, holy);
      win = 0.0;
    } else if (uv.y < 3.2) {
      if (zn > 1.5) { // indústria: portão de enrolar
        float cx = mod(uv.x, 9.0);
        float gate = step(1.0, cx) * step(cx, 5.5) * step(uv.y, 2.9);
        c = mix(c, vec3(0.5, 0.53, 0.56) * (0.85 + 0.15 * step(0.5, fract(uv.y * 5.0))), gate);
      } else if (zn > 0.5) { // comércio: vitrine + toldo listrado
        float id = floor(uv.x / 5.0), cx = mod(uv.x, 5.0);
        shop = step(0.35, cx) * step(cx, 4.65) * step(0.3, uv.y) * step(uv.y, 2.55);
        vec3 inside = vec3(0.16, 0.18, 0.2) + vec3(0.25, 0.2, 0.12) * hh(vec2(id, 9.0));
        c = mix(c, inside, shop);
        float aw = step(2.62, uv.y) * step(uv.y, 3.05);
        vec3 awc = mix(vec3(0.72, 0.14, 0.1), mix(vec3(0.12, 0.38, 0.7), vec3(0.15, 0.55, 0.25), step(0.66, hh(vec2(id, 4.0)))), step(0.4, hh(vec2(id, 2.0))));
        c = mix(c, awc * (0.82 + 0.18 * step(0.5, fract(uv.x * 1.4))), aw);
      } else { // casa: porta, janela e portão de garagem
        float cx = mod(uv.x, 9.0);
        float door = step(1.2, cx) * step(cx, 2.2) * step(uv.y, 2.15);
        float gw = step(3.2, cx) * step(cx, 4.8) * step(1.0, uv.y) * step(uv.y, 2.2);
        float gar = step(5.6, cx) * step(cx, 8.4) * step(uv.y, 2.4) * step(0.45, hh(vec2(floor(uv.x / 9.0), vc.g * 13.0)));
        c = mix(c, vec3(0.36, 0.22, 0.12), door);
        c = mix(c, glass, gw);
        c = mix(c, vec3(0.62, 0.62, 0.6) * (0.8 + 0.2 * step(0.5, fract(uv.y * 4.0))), gar);
        win = max(win, gw);
      }
      c *= 1.0 - 0.3 * (1.0 - step(0.35, uv.y)); // rodapé
    }
    c = mix(c, glass, win);
    refl = max(refl, win * 0.25);
    if (zn < 3.5) c *= 1.0 - 0.28 * step(hTop - 0.45, uv.y); // platibanda no topo
    c *= 0.72 + 0.28 * smoothstep(-0.5, 3.0, uv.y);           // pé da parede mais escuro (oclusão)
    vec2 rc = floor(cell);
    vec3 room = mix(vec3(1.0, 0.78, 0.48), vec3(0.78, 0.86, 1.0), hh(rc + 7.7)) * step(hh(rc + 2.3), 0.5);
    emis = (room * (win + curtain * 0.8) + vec3(1.0, 0.8, 0.5) * shop * 0.7 + vec3(1.0, 0.75, 0.45) * holy * 0.5) * night * 0.8;
  } else if (m < 10.5) { // telha cerâmica: fiadas descendo a água do telhado
    vec2 t = vec2(uv.x / 0.24, uv.y / 0.36);
    t.x += step(1.0, mod(t.y, 2.0)) * 0.5;
    float row = fract(t.y), col = fract(t.x);
    float shade = 0.72 + 0.28 * smoothstep(0.0, 0.85, row) * (0.75 + 0.25 * sin(col * 3.1416));
    c = vc * shade * (0.86 + 0.24 * hh(floor(t))) * (0.85 + 0.2 * vnoise(uv * 0.4));
  } else if (m < 11.5) { // laje / zinco: manchas de chuva
    c = vc * (0.8 + 0.2 * vnoise(P.xz * 0.35)) * (0.94 + 0.06 * hh(floor(P.xz * 2.0)));
  } else if (m < 12.5) { // ASFALTO + faixas pintadas (uv.x = metros através da pista, uv.y = metros ao longo)
    float w = fragColor.a * 25.5 + 0.01;
    float fl = mod(fragInf.y, 16.0), len = floor(fragInf.y / 16.0);
    float flag = mod(fl, 4.0), crossA = step(0.5, mod(floor(fl / 4.0), 2.0)), crossB = step(0.5, floor(fl / 8.0));
    c = vec3(0.24, 0.245, 0.255) * (0.82 + 0.18 * vnoise(P.xz * 0.6)) * (0.9 + 0.2 * hh(floor(P.xz * 9.0)));
    c *= 1.0 - 0.18 * smoothstep(0.55, 0.85, vnoise(P.xz * 0.08)); // remendos
    float wear = step(0.22, hh(floor(P.xz * 7.0))) * (0.55 + 0.45 * hh(floor(P.xz * 1.3)));
    float a = uv.x / w, d = abs(a - 0.5);
    if (flag > 0.5) {
      float cc, lane = 0.0;
      if (flag > 1.5) {
        cc = aas(abs(d * w - 0.12), 0.06);                                  // eixo amarelo duplo contínuo
        lane = aas(abs(d - 0.25) * w, 0.07) * aas(0.5, fract(uv.y / 6.0)); // divisória branca tracejada (14 cm de largura)
      } else cc = aas(d * w, 0.07) * aas(0.45, fract(uv.y / 8.0));         // eixo amarelo tracejado
      float e = aas(w * 0.5 - 0.35, d * w) * aas(d * w, w * 0.5 - 0.22);   // bordas brancas contínuas
      float zebra = 0.0, zone = crossA * aas(4.6, uv.y) * aas(uv.y, 7.4) + crossB * aas(len - 7.4, uv.y) * aas(uv.y, len - 4.6); // zebra fora da rua que cruza
      zebra = clamp(zone, 0.0, 1.0) * aas(0.5, fract(uv.x / 0.9)) * aas(0.35, uv.x) * aas(uv.x, w - 0.35);
      cc *= 1.0 - clamp(zone, 0.0, 1.0); lane *= 1.0 - clamp(zone, 0.0, 1.0);
      c = mix(c, vec3(0.85, 0.62, 0.08), cc * wear);
      c = mix(c, vec3(0.84), max(max(e, lane), zebra) * wear);
    }
  } else if (m < 13.5) { // CALÇADA: placas de concreto; no Centro, mosaico português em ondas
    vec2 g = fract(P.xz / 1.2);
    float junta = aas(0.96, max(g.x, g.y));
    c = vec3(0.66, 0.64, 0.6) * (0.88 + 0.12 * hh(floor(P.xz / 1.2))) * (1.0 - 0.25 * junta) * (0.92 + 0.08 * vnoise(P.xz * 3.0));
    float centro2 = 1.0 - smoothstep(700.0, 900.0, distance(P.xz, centro));
    float stone = 0.82 + hh(floor(P.xz * 9.0)) * 0.18;
    float wave = aas(0.5, fract((P.x + sin(P.z * 0.55) * 1.4) * 0.28));
    c = mix(c, mix(vec3(0.08), vec3(0.88, 0.86, 0.82), wave) * stone, centro2);
  } else if (m < 14.5) { // GRAMA: manchas claras/secas e escuras
    float n1 = vnoise(P.xz * 0.045), n2 = vnoise(P.xz * 0.6), n3 = hh(floor(P.xz * 4.0));
    c = vc * (0.78 + 0.32 * n1) * (0.9 + 0.16 * n2) * (0.94 + 0.08 * n3);
    c = mix(c, vec3(0.62, 0.55, 0.32), smoothstep(0.62, 0.9, vnoise(P.xz * 0.02 + 7.0)) * 0.55); // capim seco
  } else if (m < 15.5) { // ÁGUA: escura, reflete o céu (mais olhando rasante) com ondinhas
    vec2 q = P.xz;
    vec3 n = normalize(vec3(0.05 * (sin(q.x * 1.7 + time * 1.3) + sin(q.y * 2.3 - time)), 1.0, 0.05 * (cos(q.y * 1.9 + time * 1.1) + sin(q.x * 2.9 + time * 0.7))));
    vec3 v = normalize(camPos - P);
    float fres = pow(1.0 - max(dot(v, n), 0.0), 3.0);
    c = mix(vec3(0.07, 0.17, 0.2), skyRefl, 0.25 + 0.65 * fres);
    emis = sunCol * pow(max(dot(reflect(-sunDir, n), v), 0.0), 120.0) * 0.8 * (1.0 - night);
    N = vec3(0.0, 1.0, 0.0);
  } else if (m < 16.5) { // TRILHO: brita, dormentes e dois trilhos
    float a = uv.x / max(fragColor.a * 25.5, 0.5);
    c = vec3(0.42, 0.38, 0.34) * (0.7 + 0.45 * hh(floor(P.xz * 6.0)));
    float sleeper = step(0.62, fract(uv.y / 0.6)) * step(abs(a - 0.5), 0.36);
    c = mix(c, vec3(0.32, 0.24, 0.18), sleeper);
    float rail = step(abs(abs(a - 0.5) - 0.16), 0.025);
    c = mix(c, vec3(0.55, 0.55, 0.58), rail);
  } else if (m < 17.5) { // luminária do poste: acende à noite
    c = vc; emis = vec3(1.0, 0.86, 0.6) * night * 2.2;
  } else if (m < 18.5) { // meio-fio
    c = vec3(0.72, 0.71, 0.68) * (0.9 + 0.1 * hh(floor(P.xz * 3.0)));
  } else { // INTERIOR (19) e lâmpada do teto (20): cor do vértice
    c = vc;
  }

  // ---------------- LUZ: sol (com sombra) + céu/chão ----------------
  float sh = shadowOn > 0.5 ? sombra(P, N) : 1.0;
  float nd = max(dot(N, sunDir), 0.0);
  vec3 amb = mix(ambGround, ambSky, N.y * 0.5 + 0.5);
  vec3 col = c * (amb + sunCol * nd * sh) + emis;
  if (m > 18.5) { // dentro dos prédios: luz branca-quente das lâmpadas, de cima, sem sol nem sombra do telhado
    col = m > 19.5 ? c * 1.35 : c * (vec3(1.0, 0.97, 0.9) * (0.72 + 0.28 * (N.y * 0.5 + 0.5)));
  }
  if (refl > 0.0) { vec3 v = normalize(camPos - P); float fr = pow(1.0 - max(dot(v, N), 0.0), 2.0); col = mix(col, skyRefl * 0.9, refl * (0.3 + 0.7 * fr)); }
  float d = length(P - camPos) * fogDensity;
  float f = clamp(1.0 - exp(-d * d), 0.0, 1.0);
  finalColor = vec4(mix(col, fogColor, f), m < 0.5 ? fragColor.a * colDiffuse.a : 1.0);
})";

/** Shader mínimo do mapa de sombra (só profundidade). */
inline const char *VS_DEPTH = R"(#version 330
in vec3 vertexPosition; uniform mat4 mvp;
void main() { gl_Position = mvp * vec4(vertexPosition, 1.0); })";
inline const char *FS_DEPTH = R"(#version 330
out vec4 finalColor; void main() { finalColor = vec4(1.0); })";

struct State {
  Shader sh{}, depth{};
  int locCam = -1, locFogCol = -1, locDensity = -1, locSun = -1, locSunCol = -1, locAmbSky = -1, locAmbGround = -1, locSkyRefl = -1;
  int locNight = -1, locTime = -1, locCentro = -1, locLightVP = -1, locShadowMap = -1, locShadowOn = -1, locTexel = -1;
  int locRecolor = -1, locShirt = -1, locPants = -1;
  // esqueleto na GPU: o raylib acha estes locais sozinho, mas eles ficam FORA de sh.locs (senão o Nathan, que usa
  // este shader com animação na CPU, deixaria de ser animado); a Multidao usa uma cópia dos locs com eles
  int locSkin = -1, locBoneIds = -1, locBoneWeights = -1, locBoneMatrices = -1;
};
inline State load(Color sky, float density) {
  State s; s.sh = LoadShaderFromMemory(Glsl::fonte(VS).c_str(), Glsl::fonte(FS).c_str());
  s.sh.locs[SHADER_LOC_MATRIX_MODEL] = GetShaderLocation(s.sh, "matModel");
  s.sh.locs[SHADER_LOC_VERTEX_TEXCOORD02] = GetShaderLocationAttrib(s.sh, "vertexTexCoord2");
  s.sh.locs[SHADER_LOC_VERTEX_NORMAL] = GetShaderLocationAttrib(s.sh, "vertexNormal");
  auto L = [&](const char *n) { return GetShaderLocation(s.sh, n); };
  s.locCam = L("camPos"); s.locFogCol = L("fogColor"); s.locDensity = L("fogDensity");
  s.locSun = L("sunDir"); s.locSunCol = L("sunCol"); s.locAmbSky = L("ambSky"); s.locAmbGround = L("ambGround"); s.locSkyRefl = L("skyRefl");
  s.locNight = L("night"); s.locTime = L("time"); s.locCentro = L("centro");
  s.locLightVP = L("lightVP"); s.locShadowMap = L("shadowMap"); s.locShadowOn = L("shadowOn"); s.locTexel = L("shadowTexel");
  s.locRecolor = L("uRecolor"); s.locShirt = L("uShirt"); s.locPants = L("uPants");
  s.locSkin = L("uSkin");
  s.locBoneIds = GetShaderLocationAttrib(s.sh, "vertexBoneIndices");
  s.locBoneWeights = GetShaderLocationAttrib(s.sh, "vertexBoneWeights");
  s.locBoneMatrices = L("boneMatrices");
  s.sh.locs[SHADER_LOC_VERTEX_BONEIDS] = -1; s.sh.locs[SHADER_LOC_VERTEX_BONEWEIGHTS] = -1; s.sh.locs[SHADER_LOC_MATRIX_BONETRANSFORMS] = -1;
  { const float z0 = 0; SetShaderValue(s.sh, s.locSkin, &z0, SHADER_UNIFORM_FLOAT); }
  { const float r0[4] = {1, 1, 1, 0}; SetShaderValue(s.sh, s.locRecolor, r0, SHADER_UNIFORM_VEC4); }
  const float c[3] = {sky.r / 255.f, sky.g / 255.f, sky.b / 255.f};
  SetShaderValue(s.sh, s.locFogCol, c, SHADER_UNIFORM_VEC3);
  SetShaderValue(s.sh, s.locDensity, &density, SHADER_UNIFORM_FLOAT);
  const float zero = 0; SetShaderValue(s.sh, s.locShadowOn, &zero, SHADER_UNIFORM_FLOAT);
  s.depth = LoadShaderFromMemory(Glsl::fonte(VS_DEPTH).c_str(), Glsl::fonte(FS_DEPTH).c_str());
  return s;
}
inline void vec3u(const Shader &sh, int loc, Vector3 v) { const float p[3] = {v.x, v.y, v.z}; SetShaderValue(sh, loc, p, SHADER_UNIFORM_VEC3); }
inline void floatu(const Shader &sh, int loc, float v) { SetShaderValue(sh, loc, &v, SHADER_UNIFORM_FLOAT); }
/** Todo quadro: posição da câmera (sem alocação). */
inline void frame(const State &s, Vector3 cam) { vec3u(s.sh, s.locCam, cam); }
}
