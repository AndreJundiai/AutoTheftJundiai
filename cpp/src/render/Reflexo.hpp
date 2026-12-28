#pragma once
#include "raylib.h"
#include "raymath.h"
#include "render/Glsl.hpp"
#include "rlgl.h"
#include <cmath>
/**
 * REFLEXO DA CENA NO CHÃO MOLHADO: prédios, árvores, carros e luzes aparecem na rua. Lê a imagem já pronta e a profundidade dela
 * (nada é desenhado duas vezes) e por isso acompanha as ladeiras. O shader do mundo guarda no canal alfa quanto cada ponto da rua
 * reflete; onde não há água o ponto custa uma leitura. Roda numa textura menor, só com o chão molhado (ver Post::end).
 * Limite conhecido: o que está fora da tela não aparece; ali fica o reflexo do céu.
 */
namespace Reflexo {
inline const char *FS = R"(#version 330
in vec2 fragTexCoord; out vec4 finalColor;
uniform sampler2D texture0; uniform sampler2D uProf; uniform vec2 uRes; uniform vec2 uTela; uniform vec3 uCima; uniform float uPassos;
float inv(vec2 p) { return (2000.3 - (textureLod(uProf, p, 0.0).r * 2.0 - 1.0) * 1999.7) / 1200.0; } // 1/distância, igual ao Post
vec3 ponto(vec2 p) { float d = 1.0 / inv(p); return vec3((p - 0.5) / uTela * d, -d); }
void main() {
  vec2 uv = (floor(fragTexCoord * uRes) + 0.5) / uRes; float w = (1.0 - textureLod(texture0, uv, 0.0).a) * 2.0; finalColor = vec4(0.0);
  if (w < 0.03) return;
  vec3 p = ponto(uv); if (p.z < -90.0) return;
  vec2 px = 1.0 / uRes; vec3 a = ponto(uv + vec2(px.x, 0.0)) - p, b = p - ponto(uv - vec2(px.x, 0.0)), c = ponto(uv + vec2(0.0, px.y)) - p, d = p - ponto(uv - vec2(0.0, px.y));
  vec3 n = normalize(cross(abs(a.z) < abs(b.z) ? a : b, abs(c.z) < abs(d.z) ? c : d));
  if (dot(n, uCima) < 0.86) return; // só chão
  vec3 r = reflect(normalize(p), n); float j = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
  float t = 0.25 + 0.012 * -p.z, k = pow(70.0 / t, 1.0 / uPassos), ant = 0.0, achou = 0.0; t *= mix(1.0, k, j); vec2 s = uv;
  for (int i = 0; i < 26; i++) {
    if (float(i) >= uPassos) break;
    vec3 q = p + r * t; if (q.z > -0.3) break;
    s = 0.5 + q.xy / -q.z * uTela; if (s.x < 0.0 || s.x > 1.0 || s.y < 0.0 || s.y > 1.0) break;
    float atras = -q.z - 1.0 / inv(s);
    if (atras > 0.0 && atras < 0.5 + (t - ant) * 1.6) { achou = 1.0; break; }
    ant = t; t *= k;
  }
  if (achou < 0.5) return;
  float lo = ant, hi = t; for (int i = 0; i < 5; i++) { float m = (lo + hi) * 0.5; vec3 q = p + r * m; vec2 u = 0.5 + q.xy / -q.z * uTela; if (-q.z > 1.0 / inv(u)) { hi = m; s = u; } else lo = m; }
  vec2 e = min(s, 1.0 - s); float some = smoothstep(0.0, 0.08, min(e.x, e.y)) * smoothstep(70.0, 40.0, hi) * smoothstep(90.0, 60.0, -p.z);
  finalColor = vec4(textureLod(texture0, s, clamp(1.0 + hi * 0.16 * (1.3 - w), 0.0, 3.5)).rgb, 1.0) * (some * w); // mais longe do chão e chão menos molhado: mais borrado
})";
struct Estado { Shader sh{}; RenderTexture2D rt{}; int prof = -1, res = -1, tela = -1, cima = -1, passos = -1; };
inline void soltar(Estado &s) { if (s.rt.id) UnloadRenderTexture(s.rt); if (s.sh.id) UnloadShader(s.sh); s = {}; }
/** `cena` com reduções prontas e profundidade em textura; `nivel` 1 = um terço do tamanho e 14 passos, 2 = metade e 22. Falso: não dá neste aparelho. */
inline bool desenhar(Estado &s, const RenderTexture2D &cena, int nivel, const float tela[2], Vector3 cima) {
  if (!s.sh.id) {
    s.sh = LoadShaderFromMemory(nullptr, Glsl::fonte(FS).c_str());
    s.prof = GetShaderLocation(s.sh, "uProf"); s.res = GetShaderLocation(s.sh, "uRes"); s.tela = GetShaderLocation(s.sh, "uTela"); s.cima = GetShaderLocation(s.sh, "uCima"); s.passos = GetShaderLocation(s.sh, "uPassos");
  }
  const int w = std::max(16, cena.texture.width / (nivel > 1 ? 2 : 3)), h = std::max(16, cena.texture.height / (nivel > 1 ? 2 : 3));
  if (w != s.rt.texture.width || h != s.rt.texture.height) { if (s.rt.id) UnloadRenderTexture(s.rt); s.rt = LoadRenderTexture(w, h); SetTextureFilter(s.rt.texture, TEXTURE_FILTER_BILINEAR); SetTextureWrap(s.rt.texture, TEXTURE_WRAP_CLAMP); }
  if (!s.rt.id || !IsShaderValid(s.sh)) return false;
  const float r[2] = {float(cena.texture.width), float(cena.texture.height)}, c[3] = {cima.x, cima.y, cima.z}, n = nivel > 1 ? 22.f : 14.f;
  SetShaderValue(s.sh, s.res, r, SHADER_UNIFORM_VEC2); SetShaderValue(s.sh, s.tela, tela, SHADER_UNIFORM_VEC2); SetShaderValue(s.sh, s.cima, c, SHADER_UNIFORM_VEC3); SetShaderValue(s.sh, s.passos, &n, SHADER_UNIFORM_FLOAT);
  BeginTextureMode(s.rt); rlDisableColorBlend(); BeginShaderMode(s.sh); SetShaderValueTexture(s.sh, s.prof, cena.depth);
  DrawTexturePro(cena.texture, {0, 0, r[0], -r[1]}, {0, 0, float(w), float(h)}, {0, 0}, 0.f, WHITE); // de pé: a mesma coordenada vale nas duas
  EndShaderMode(); rlEnableColorBlend(); EndTextureMode();
  return true;
}
}
