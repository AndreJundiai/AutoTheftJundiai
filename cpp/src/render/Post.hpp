#pragma once
#include "raylib.h"
#include "render/Glsl.hpp"
/**
 * Imagem final no estilo do jogo JS (porte do GradeShader de src/render/PostFX.js, num passe só):
 * cores dessaturadas puxadas para o dourado nos claros e para o frio nas sombras, curva de filme em S,
 * leve aberração cromática nas bordas, granulação de película e vinheta.
 * A cena 3D é desenhada numa RenderTexture (criada uma vez; refeita só se a janela mudar de tamanho).
 */
namespace Post {
inline const char *FS = R"(#version 330
in vec2 fragTexCoord; in vec4 fragColor;
uniform sampler2D texture0; uniform float uTime; uniform vec2 uRes;
out vec4 finalColor;
float hash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }
void main() {
  vec2 uv = fragTexCoord;
  vec2 d = (uv - 0.5) * 0.0035;
  vec3 c = vec3(texture(texture0, uv + d).r, texture(texture0, uv).g, texture(texture0, uv - d).b);
  float l = dot(c, vec3(0.299, 0.587, 0.114));
  vec3 iv = mix(vec3(l), c, 0.72);
  iv *= vec3(1.07, 1.0, 0.86);
  iv = mix(iv, iv * vec3(0.86, 0.97, 1.02), (1.0 - smoothstep(0.0, 0.45, l)) * 0.55);
  iv = clamp(iv, 0.0, 1.0);
  iv = mix(iv, iv * iv * (3.0 - 2.0 * iv), 0.4);
  iv = pow(iv, vec3(1.06)) * 0.97 + 0.015;
  iv += (hash(uv * uRes + fract(uTime * 7.13) * 91.7) - 0.5) * 0.035;
  float v = smoothstep(0.88, 0.32, length(uv - 0.5));
  finalColor = vec4(iv * mix(0.7, 1.0, v), 1.0);
})";
struct State { Shader sh{}; RenderTexture2D rt{}; int locTime = -1, locRes = -1, w = 0, h = 0; };
inline void load(State &s) { s.sh = LoadShaderFromMemory(nullptr, Glsl::fonte(FS).c_str()); s.locTime = GetShaderLocation(s.sh, "uTime"); s.locRes = GetShaderLocation(s.sh, "uRes"); }
/**
 * Começa a desenhar a cena na textura (refaz a textura só quando a janela muda de tamanho).
 * `escala` < 1 desenha a cena em resolução menor e amplia na tela (celular: menos pixels para o shader do mundo).
 */
inline void begin(State &s, float escala = 1.f) {
  const int w = int(GetScreenWidth() * escala + 0.5f), h = int(GetScreenHeight() * escala + 0.5f);
  if (w != s.w || h != s.h) {
    if (s.rt.id) UnloadRenderTexture(s.rt);
    s.rt = LoadRenderTexture(w, h); s.w = w; s.h = h;
    SetTextureFilter(s.rt.texture, TEXTURE_FILTER_BILINEAR);
    const float r[2] = {float(w), float(h)}; SetShaderValue(s.sh, s.locRes, r, SHADER_UNIFORM_VEC2);
  }
  BeginTextureMode(s.rt);
}
/** Fecha a textura e a desenha na tela com o filtro de cor (chamar dentro de BeginDrawing). */
inline void end(State &s, float time) {
  EndTextureMode();
  SetShaderValue(s.sh, s.locTime, &time, SHADER_UNIFORM_FLOAT);
  BeginShaderMode(s.sh);
  // a textura vem de cabeça para baixo; ocupa a tela inteira (ampliada se a cena foi desenhada menor)
  DrawTexturePro(s.rt.texture, Rectangle{0, 0, float(s.w), -float(s.h)}, Rectangle{0, 0, float(GetScreenWidth()), float(GetScreenHeight())}, Vector2{0, 0}, 0.f, WHITE);
  EndShaderMode();
}
inline void unload(State &s) { if (s.rt.id) UnloadRenderTexture(s.rt); UnloadShader(s.sh); }
}
