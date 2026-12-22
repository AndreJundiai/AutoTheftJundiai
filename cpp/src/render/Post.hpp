#pragma once
#include "raylib.h"
#include "rlgl.h"
#include <cmath>
#include "render/Glsl.hpp"
/**
 * Imagem final no estilo do jogo JS (porte do GradeShader de src/render/PostFX.js, num passe só):
 * leve dourado nos claros e frio nas sombras, curva de filme em S, brilho em volta das luzes (bloom, só no Alto),
 * leve aberração cromática nas bordas, granulação de película e vinheta.
 * Antes do filtro, FXAA (suaviza o serrilhado das faixas pintadas e das bordas dos prédios: a textura da cena não
 * tem MSAA e, no celular, é desenhada em menos linhas e ampliada).
 * A cena 3D é desenhada numa RenderTexture (criada uma vez; refeita só se a janela mudar de tamanho).
 */
namespace Post {
inline const char *FS = R"(#version 330
in vec2 fragTexCoord; in vec4 fragColor;
uniform sampler2D texture0; uniform float uTime; uniform vec2 uRes; uniform float uBloom;
out vec4 finalColor;
float hash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }
// FXAA (versão compacta do algoritmo de Timothy Lottes), em texels da textura da cena
vec3 fxaa(vec2 uv) {
  vec2 px = 1.0 / uRes; const vec3 L = vec3(0.299, 0.587, 0.114);
  vec3 cM = texture(texture0, uv).rgb;
  float nw = dot(texture(texture0, uv + vec2(-1.0, -1.0) * px).rgb, L), ne = dot(texture(texture0, uv + vec2(1.0, -1.0) * px).rgb, L);
  float sw = dot(texture(texture0, uv + vec2(-1.0, 1.0) * px).rgb, L), se = dot(texture(texture0, uv + vec2(1.0, 1.0) * px).rgb, L);
  float m = dot(cM, L);
  float lo = min(m, min(min(nw, ne), min(sw, se))), hi = max(m, max(max(nw, ne), max(sw, se)));
  if (hi - lo < max(0.0312, hi * 0.125)) return cM; // sem borda: nada a fazer
  vec2 dir = vec2(-((nw + ne) - (sw + se)), (nw + sw) - (ne + se));
  float red = max((nw + ne + sw + se) * 0.03125, 1.0 / 128.0);
  dir = clamp(dir / (min(abs(dir.x), abs(dir.y)) + red), vec2(-8.0), vec2(8.0)) * px;
  vec3 a = 0.5 * (texture(texture0, uv + dir * (1.0 / 3.0 - 0.5)).rgb + texture(texture0, uv + dir * (2.0 / 3.0 - 0.5)).rgb);
  vec3 b = a * 0.5 + 0.25 * (texture(texture0, uv - dir * 0.5).rgb + texture(texture0, uv + dir * 0.5).rgb);
  float lb = dot(b, L);
  return (lb < lo || lb > hi) ? a : b;
}
void main() {
  vec2 uv = fragTexCoord;
  vec3 c = fxaa(uv);
  if (uBloom > 0.0) { // médias da própria cena (mipmaps): as partes claras vazam para os lados
    vec3 b = max(textureLod(texture0, uv, 3.0).rgb - 0.80, 0.0) + max(textureLod(texture0, uv, 4.5).rgb - 0.72, 0.0) + max(textureLod(texture0, uv, 6.0).rgb - 0.66, 0.0);
    c += b * uBloom;
  }
  float l = dot(c, vec3(0.299, 0.587, 0.114));
  vec3 iv = mix(vec3(l), c, 0.90);
  iv *= vec3(1.05, 1.0, 0.92);
  iv = mix(iv, iv * vec3(0.86, 0.97, 1.02), (1.0 - smoothstep(0.0, 0.45, l)) * 0.45);
  iv = clamp(iv, 0.0, 1.0);
  iv = mix(iv, iv * iv * (3.0 - 2.0 * iv), 0.4);
  iv = iv * 0.985 + 0.01;
  iv += (hash(uv * uRes + fract(uTime * 7.13) * 91.7) - 0.5) * 0.018;
  float v = smoothstep(0.88, 0.32, length(uv - 0.5));
  finalColor = vec4(iv * mix(0.8, 1.0, v), 1.0);
})";
struct State { Shader sh{}; RenderTexture2D rt{}; int locTime = -1, locRes = -1, locBloom = -1, w = 0, h = 0; float parte = 1.f; bool bloom = false; float noite = 0.f; }; // noite: o brilho das luzes é mais forte no escuro
inline void load(State &s) { s.sh = LoadShaderFromMemory(nullptr, Glsl::fonte(FS).c_str()); s.locTime = GetShaderLocation(s.sh, "uTime"); s.locRes = GetShaderLocation(s.sh, "uRes"); s.locBloom = GetShaderLocation(s.sh, "uBloom"); }
/**
 * Começa a desenhar a cena na textura (refaz a textura só quando a janela muda de tamanho).
 * `escala` < 1 desenha a cena em resolução menor e amplia na tela (celular: menos pixels para o shader do mundo).
 * `parte` < 1 usa só um canto da textura (qualidade automática): mudar a resolução não recria nada, não trava.
 */
inline void begin(State &s, float escala = 1.f, float parte = 1.f) {
  const int w = int(GetScreenWidth() * escala + 0.5f), h = int(GetScreenHeight() * escala + 0.5f);
  if (w != s.w || h != s.h) {
    if (s.rt.id) UnloadRenderTexture(s.rt);
    s.rt = LoadRenderTexture(w, h); s.w = w; s.h = h;
    SetTextureFilter(s.rt.texture, TEXTURE_FILTER_BILINEAR);
    const float r[2] = {float(w), float(h)}; SetShaderValue(s.sh, s.locRes, r, SHADER_UNIFORM_VEC2);
  }
  s.parte = parte;
  BeginTextureMode(s.rt);
  if (parte < 1.f) rlViewport(0, 0, int(float(s.w) * parte), int(float(s.h) * parte));
}
/** Parte desenhada da textura. Origem do OpenGL = canto de baixo; o raylib conta y a partir de cima da textura virada.
 *  Meio texel a menos na borda: o filtro bilinear não puxa o que ficou fora. */
inline Rectangle fonte(const State &s) {
  if (s.parte >= 1.f) return {0, 0, float(s.w), -float(s.h)};
  const float w = std::floor(float(s.w) * s.parte), h = std::floor(float(s.h) * s.parte);
  return {0.5f, 0.5f, w - 1.f, -(h - 1.f)};
}
/** Fecha a textura e a desenha na tela com o filtro de cor (chamar dentro de BeginDrawing). */
inline void end(State &s, float time) {
  EndTextureMode();
  SetShaderValue(s.sh, s.locTime, &time, SHADER_UNIFORM_FLOAT);
  const float forca = s.bloom ? 0.20f + 0.75f * s.noite : 0.f;
  SetShaderValue(s.sh, s.locBloom, &forca, SHADER_UNIFORM_FLOAT);
  if (s.bloom) { // as reduções da imagem (feitas pela placa de vídeo) são o borrão do brilho
    int niveis = 0; SetTraceLogLevel(LOG_WARNING); // o raylib escreve uma linha no log a cada chamada: a cada quadro encheria o arquivo
    rlGenTextureMipmaps(s.rt.texture.id, s.w, s.h, s.rt.texture.format, &niveis); SetTraceLogLevel(LOG_INFO);
    rlTextureParameters(s.rt.texture.id, RL_TEXTURE_MIN_FILTER, RL_TEXTURE_FILTER_LINEAR_MIP_NEAREST);
  }
  BeginShaderMode(s.sh);
  // a textura vem de cabeça para baixo; ocupa a tela inteira (ampliada se a cena foi desenhada menor)
  DrawTexturePro(s.rt.texture, fonte(s), Rectangle{0, 0, float(GetScreenWidth()), float(GetScreenHeight())}, Vector2{0, 0}, 0.f, WHITE);
  EndShaderMode();
}
inline void unload(State &s) { if (s.rt.id) UnloadRenderTexture(s.rt); UnloadShader(s.sh); }
}
