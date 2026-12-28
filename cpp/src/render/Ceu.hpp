#pragma once
#include "raylib.h"
#include "raymath.h"
#include "render/Fog.hpp"
#include "render/Glsl.hpp"
#include <cmath>
/**
 * CÉU: degradê do horizonte ao alto, disco e clarão do sol, nuvens que andam (com o lado do sol aceso), e à noite
 * lua e estrelas. Desenhado DEPOIS do que é opaco, no plano mais distante: só os pixels de céu pagam o custo.
 * No horizonte usa a mesma cor e o mesmo clarão da névoa do mundo (Fog::FS), por isso não há emenda.
 * `nuvens` = 0 desliga as nuvens; negativo: sem nuvens e com chuva (−1 = temporal) (qualidade baixa).
 */
namespace Ceu {
inline const char *VS = R"(#version 330
in vec3 vertexPosition; uniform vec3 uFrente; uniform vec3 uDireita; uniform vec3 uCima; out vec3 raio;
void main() { raio = uFrente + uDireita * vertexPosition.x + uCima * vertexPosition.y; gl_Position = vec4(vertexPosition.xy, 1.0, 1.0); })";
inline const char *FS = R"(#version 330
in vec3 raio; out vec4 finalColor;
uniform vec3 uAlto; uniform vec3 uHoriz; uniform vec3 uSol; uniform vec3 uSolCor; uniform float uClarao; uniform float uNoite; uniform float uTempo; uniform float uNuvens;
#ifdef AMBIENTE
uniform vec3 uChao; uniform float uFechado;
#endif
float hh(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float vn(vec2 p) { vec2 i = floor(p), f = p - i; f = f * f * (3.0 - 2.0 * f); // o mesmo ruído sem seno do Fog.hpp
  vec4 a = fract((i.x + vec4(0.0, 1.0, 0.0, 1.0)) * 0.1031), b = fract((i.y + vec4(0.0, 0.0, 1.0, 1.0)) * 0.1031);
  vec4 d = a * (b + 33.33) + b * (a + 33.33) + a * (a + 33.33), h = fract((a + b + 2.0 * d) * (a + d));
  return mix(mix(h.x, h.y, f.x), mix(h.z, h.w, f.x), f.y); }
float grosso(vec2 p) { return 0.5 * vn(p) + 0.25 * vn(p * 2.03 + vec2(17.0, 9.0)); }                                   // forma da nuvem
float fino(vec2 p) { p = p * 4.1209 + vec2(51.51, 27.27); return 0.125 * vn(p) + 0.0625 * vn(p * 2.03 + vec2(17.0, 9.0)); } // borda
void main() {
#ifdef AMBIENTE // mapa de reflexo (render/Ambiente): cada ponto da textura é uma direção; embaixo, o chão; guarda metade do valor, para caber o clarão
  float az = (raio.x - 0.5) * 6.2831853, el = (raio.y - 0.5) * 3.1415927; vec3 d = vec3(cos(az) * cos(el), sin(el), sin(az) * cos(el));
#else
  vec3 d = normalize(raio);
#endif
  float h = max(d.y, 0.0), c = max(dot(d, uSol), 0.0), c4 = c * c; c4 *= c4;
  vec3 col = mix(uHoriz, uAlto, 1.0 - pow(1.0 - min(h * 1.25, 1.0), 2.2));
  col += uSolCor * uClarao * c4 * (1.0 - 0.4 * h);
  float limpo = uNuvens < 0.0 ? 1.0 + uNuvens : uNuvens > 0.0 ? smoothstep(0.5, 0.97, uNuvens) : 1.0; // chuva fecha o céu: sem estrela, lua nem disco do sol
#ifdef AMBIENTE
  limpo = 1.0 - uFechado; float baixo = clamp(1.15 - uSol.y * 1.6, 0.0, 1.0);
  col += uSolCor * ((1.0 - uNoite) * limpo * (0.10 * c * c + (0.15 + 0.55 * baixo) * c4 + 0.9 * pow(c, 60.0)));
#else
  if (uNoite * limpo > 0.01) { // estrelas e lua
    vec3 semAstros = col;
    vec2 g = vec2(atan(d.z, d.x) * 90.0, d.y * 130.0), id = floor(g), q = fract(g) - 0.5;
    float e = hh(id);
    col += vec3(0.9, 0.93, 1.0) * step(0.985, e) * smoothstep(0.32, 0.0, length(q)) * (0.55 + 0.45 * sin(uTempo * 2.0 + e * 900.0)) * uNoite * smoothstep(0.05, 0.35, d.y);
    float l = smoothstep(0.99955, 0.99970, c);
    col = mix(col, vec3(0.93, 0.93, 0.86) * (0.8 + 0.2 * vn(d.xy * 90.0)), l * uNoite);
    col += vec3(0.20, 0.22, 0.30) * pow(c, 180.0) * uNoite;
    col = mix(semAstros, col, limpo);
  }
#endif
  col += uSolCor * (1.0 - uNoite) * limpo * (smoothstep(0.9992, 0.9996, c) * 1.2 + pow(c, 350.0) * 0.35);
  if (uNuvens > 0.0 && d.y > 0.015) {
    vec2 p = d.xz / (d.y + 0.12) * 1.15 + vec2(uTempo * 0.006, uTempo * 0.002);
    float g = grosso(p);
    if (g > 0.2825) { // sem isto nem a borda chega a virar nuvem (0,47 − 0,1875): céu limpo não paga o resto
    float n = g + fino(p), cob = smoothstep(0.47, 0.72, n) * smoothstep(0.015, 0.16, d.y) * uNuvens;
    float claro = clamp((g - grosso(p + uSol.xz * 0.16)) * 3.2 + 0.62, 0.0, 1.0); // lado virado para o sol
    vec3 sombra = mix(uHoriz, uAlto, 0.55) * mix(0.82, 0.55, uNoite), luz = mix(vec3(1.0), uSolCor, 0.45) * mix(1.0, 0.24, uNoite);
    col = mix(col, mix(sombra, luz, claro) + uSolCor * c4 * 0.10, cob * 0.9);
    }
  }
#ifdef AMBIENTE
  col = mix(uChao * 0.45 + uSolCor * (0.10 * max(uSol.y, 0.0) * (1.0 - uNoite)), col, smoothstep(-0.05, 0.02, d.y)); col *= 0.5; // a rua, escura, com a emenda macia
#endif
  finalColor = vec4(col, 1.0);
})";
struct Estado { Material mat{}; Mesh tela{}; int frente = -1, direita = -1, cima = -1, alto = -1, horiz = -1, sol = -1, solCor = -1, clarao = -1, noite = -1, tempo = -1, nuvens = -1; bool ok = false; };
inline void load(Estado &s) {
  const Shader sh = LoadShaderFromMemory(Glsl::fonte(VS).c_str(), Glsl::fonte(FS).c_str());
  auto L = [&](const char *n) { return GetShaderLocation(sh, n); };
  s.frente = L("uFrente"); s.direita = L("uDireita"); s.cima = L("uCima"); s.alto = L("uAlto"); s.horiz = L("uHoriz"); s.sol = L("uSol"); s.solCor = L("uSolCor");
  s.clarao = L("uClarao"); s.noite = L("uNoite"); s.tempo = L("uTempo"); s.nuvens = L("uNuvens");
  s.mat = LoadMaterialDefault(); s.mat.shader = sh;
  s.tela.vertexCount = 3; s.tela.triangleCount = 1; // um triângulo só cobre a tela
  s.tela.vertices = static_cast<float *>(MemAlloc(9 * sizeof(float)));
  const float v[9] = {-1, -1, 0, 3, -1, 0, -1, 3, 0};
  for (int i = 0; i < 9; ++i) s.tela.vertices[i] = v[i];
  UploadMesh(&s.tela, false);
  s.ok = IsShaderValid(sh);
}
/** Dentro de BeginMode3D, depois do que é opaco. `aspecto` = largura/altura da cena. */
inline void desenhar(const Estado &s, const Camera3D &cam, float aspecto, Vector3 alto, Vector3 horizonte, Vector3 sol, Vector3 solCor, float clarao, float noite, float tempo, float nuvens) {
  if (!s.ok) return;
  const Shader &sh = s.mat.shader;
  const Vector3 f = Vector3Normalize(Vector3Subtract(cam.target, cam.position)), r = Vector3Normalize(Vector3CrossProduct(f, cam.up)), u = Vector3CrossProduct(r, f);
  const float t = std::tan(cam.fovy * 0.5f * DEG2RAD);
  Fog::vec3u(sh, s.frente, f); Fog::vec3u(sh, s.direita, Vector3Scale(r, t * aspecto)); Fog::vec3u(sh, s.cima, Vector3Scale(u, t));
  Fog::vec3u(sh, s.alto, alto); Fog::vec3u(sh, s.horiz, horizonte); Fog::vec3u(sh, s.sol, sol); Fog::vec3u(sh, s.solCor, solCor);
  Fog::floatu(sh, s.clarao, clarao); Fog::floatu(sh, s.noite, noite); Fog::floatu(sh, s.tempo, tempo); Fog::floatu(sh, s.nuvens, nuvens);
  DrawMesh(s.tela, s.mat, MatrixIdentity());
}
inline void unload(Estado &s) { if (s.tela.vaoId || s.tela.vertices) UnloadMesh(s.tela); UnloadMaterial(s.mat); s = {}; } // o material leva o shader junto
}
