#pragma once
#include "render/Fog.hpp"
/**
 * RAMOS DAS ÁRVORES DE PERTO: cartões com folhas recortadas (Mat::RAMO, map/Cenario) em volta da copa lisa. Têm programa próprio, bem
 * curto, porque recortar pede `discard`, e ele faria a placa do celular perder o descarte do que está escondido no mundo inteiro.
 * Luz por vértice (céu, sol com uma leitura da sombra, noite escura), névoa igual à do mundo.
 */
namespace Ramos {
inline const char *VS = R"(#version 330
in vec3 vertexPosition; in vec2 vertexTexCoord; in vec2 vertexTexCoord2; in vec3 vertexNormal; in vec4 vertexColor;
uniform mat4 mvp; uniform float time; uniform vec3 camPos; uniform vec3 sunDir; uniform vec3 sunCol; uniform vec3 ambSky; uniform vec3 ambGround; uniform float night;
uniform mat4 lightVP; uniform sampler2D shadowMap; uniform float shadowOn; uniform vec4 uLuz[12]; uniform float uNLuz;
out vec3 uvc; out vec3 luz; out vec3 pos;
void main() {
  vec3 p = vertexPosition, N = normalize(vertexNormal);
  float a = time * 1.5 + p.x * 0.5 + p.z * 0.4 + p.y * 0.3; p += vec3(sin(a), 0.5 * sin(a * 1.7), cos(a * 0.8)) * 0.045; // cada um balança no seu passo
  float s = 1.0;
  if (shadowOn > 0.5) { vec3 q = (lightVP * vec4(p + N * 0.9, 1.0)).xyz * 0.5 + 0.5; if (all(greaterThan(q, vec3(0.0))) && all(lessThan(q, vec3(1.0)))) s = q.z - 0.0012 > textureLod(shadowMap, q.xy, 0.0).r ? 0.0 : 1.0; }
  vec3 V = normalize(camPos - p); float contra = max(dot(-V, sunDir), 0.0);
  luz = mix(ambGround, ambSky, N.y * 0.5 + 0.5) + sunCol * s * (max(dot(N, sunDir) * 0.8 + 0.2, 0.0) + 0.35 * contra * contra * (1.0 - night)); // folha deixa passar luz
  if (night > 0.01) { vec3 soma = vec3(0.0);
    for (int i = 0; i < 4; i++) { if (float(i) >= uNLuz) break; vec3 L = uLuz[i].xyz - p; float d2 = dot(L, L), k = max(1.0 - d2 / 484.0, 0.0); soma += vec3(1.0, 0.74, 0.42) * (uLuz[i].w * k * k * (0.4 + 0.6 * max(dot(N, L * inversesqrt(d2 + 0.01)), 0.0))); }
    luz += 1.20 * (1.0 - exp(-soma * 0.62)) * night; }
  luz *= mix(vec3(dot(vertexColor.rgb, vec3(0.333))), vertexColor.rgb, 0.82) * 0.92; uvc = vec3(vertexTexCoord, 14.0 + vertexTexCoord2.y); pos = p;
  gl_Position = mvp * vec4(p, 1.0);
})";
inline const char *FS = R"(#version 330
in vec3 uvc; in vec3 luz; in vec3 pos;
uniform sampler2DArray uMatCor; uniform vec3 camPos; uniform vec3 sunDir; uniform vec3 sunCol; uniform vec3 fogColor; uniform float fogDensity; uniform float uClarao;
out vec4 finalColor;
void main() {
  vec3 V = camPos - pos; float d2 = dot(V, V); vec4 t = texture(uMatCor, uvc);
  if (t.a < mix(0.45, 0.20, clamp(d2 * 0.0004, 0.0, 1.0))) discard; // de longe a redução afina as folhas: aceita as mais claras
  float cl = max(-dot(V, sunDir), 0.0); cl = cl * cl / d2;
  finalColor = vec4(mix(min(t.rgb * 2.0 * luz, vec3(1.0)), fogColor + sunCol * (uClarao * cl * cl), 1.0 - exp(-d2 * fogDensity * fogDensity)), 1.0);
})";
struct Estado { Shader sh{}; int cam = -1, nev = -1, dens = -1, sol = -1, solCor = -1, ceu = -1, chao = -1, noite = -1, tempo = -1, clarao = -1, vp = -1, mapa = -1, som = -1, luz = -1, nLuz = -1; };
inline void carregar(Estado &s) {
  s.sh = LoadShaderFromMemory(Glsl::fonte(VS).c_str(), Glsl::fonte(FS).c_str());
  auto L = [&](const char *n) { return GetShaderLocation(s.sh, n); };
  s.sh.locs[SHADER_LOC_VERTEX_TEXCOORD02] = GetShaderLocationAttrib(s.sh, "vertexTexCoord2");
  s.cam = L("camPos"); s.nev = L("fogColor"); s.dens = L("fogDensity"); s.sol = L("sunDir"); s.solCor = L("sunCol"); s.ceu = L("ambSky"); s.chao = L("ambGround"); s.noite = L("night"); s.tempo = L("time");
  s.clarao = L("uClarao"); s.vp = L("lightVP"); s.mapa = L("shadowMap"); s.som = L("shadowOn"); s.luz = L("uLuz"); s.nLuz = L("uNLuz");
  Materiais::ligar(s.sh); const int u = 10; SetShaderValue(s.sh, s.mapa, &u, SHADER_UNIFORM_INT); // a mesma unidade de Shadow::bind
}
struct Quadro { Vector3 cam, nevoa, sol, solCor, ceu, chao; float densidade, noite, tempo, clarao; const Matrix *vpSombra; const Vector4 *luz; int nLuz; };
/** Os valores do quadro (os mesmos do shader do mundo). */
inline void quadro(const Estado &s, const Quadro &q) {
  Fog::vec3u(s.sh, s.cam, q.cam); Fog::vec3u(s.sh, s.nev, q.nevoa); Fog::vec3u(s.sh, s.sol, q.sol); Fog::vec3u(s.sh, s.solCor, q.solCor); Fog::vec3u(s.sh, s.ceu, q.ceu); Fog::vec3u(s.sh, s.chao, q.chao);
  Fog::floatu(s.sh, s.dens, q.densidade); Fog::floatu(s.sh, s.noite, q.noite); Fog::floatu(s.sh, s.tempo, q.tempo); Fog::floatu(s.sh, s.clarao, q.clarao);
  Fog::floatu(s.sh, s.som, q.vpSombra ? 1.f : 0.f); if (q.vpSombra) SetShaderValueMatrix(s.sh, s.vp, *q.vpSombra);
  const float n = float(q.nLuz < 4 ? q.nLuz : 4); Fog::floatu(s.sh, s.nLuz, n); if (n > 0) SetShaderValueV(s.sh, s.luz, q.luz, SHADER_UNIFORM_VEC4, int(n));
}
}
