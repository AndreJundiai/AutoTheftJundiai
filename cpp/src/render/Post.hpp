#pragma once
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include <cmath>
#include "render/Glsl.hpp"
#include "render/Reflexo.hpp"
/**
 * Imagem final no estilo do jogo JS (porte do GradeShader de src/render/PostFX.js, num passe só):
 * leve dourado nos claros e frio nas sombras, curva de filme em S, brilho em volta das luzes (bloom, só no Alto),
 * leve aberração cromática nas bordas, granulação de película e vinheta.
 * Antes do filtro, FXAA (suaviza o serrilhado das faixas pintadas e das bordas dos prédios: a textura da cena não
 * tem MSAA e, no celular, é desenhada em menos linhas e ampliada).
 * No Baixo (`leve`) fica só a cor: este passe roda em todos os pixels da tela, que no celular são ~7× os da cena.
 * A cena 3D é desenhada numa RenderTexture (criada uma vez; refeita só se a janela mudar de tamanho).
 */
namespace Post {
inline const char *FS = R"(#version 330
in vec2 fragTexCoord; in vec4 fragColor;
uniform sampler2D texture0; uniform float uTime; uniform vec2 uRes; uniform float uBloom; uniform float uLeve; // 1 = Baixo: só a cor (uma leitura por pixel)
uniform sampler2D uProf; uniform float uAO; uniform vec2 uTela; // oclusão de ambiente (Ultra): profundidade da cena, força, foco da câmera
uniform vec3 uSol; uniform float uRapido; uniform vec2 uFoco; // sol na tela (x, y) e força dos raios · borrão da velocidade 0..1 · foco (m) e força do desfoque
uniform sampler2D uReflexo; uniform float uMolha; // reflexo da cena no chão molhado (render/Reflexo)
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
// oclusão de ambiente em espaço de tela: o que está encostado e na frente do plano da superfície tira luz do ponto.
// 1/distância é linear na tela sobre um plano: a inclinação da própria parede ou do chão não conta como obstáculo.
float inv(vec2 p) { return (2000.3 - (texture(uProf, p).r * 2.0 - 1.0) * 1999.7) / 1200.0; } // planos: 0,3 e 2000 m
float oclusao(vec2 uv) {
  float i0 = inv(uv), d0 = 1.0 / i0;
  if (d0 > 38.0) return 1.0;
  vec2 px = 1.0 / uRes;
  float l = inv(uv - vec2(px.x, 0.0)), r = inv(uv + vec2(px.x, 0.0)), b = inv(uv - vec2(0.0, px.y)), t = inv(uv + vec2(0.0, px.y));
  vec2 g = vec2(abs(l - i0) < abs(r - i0) ? i0 - l : r - i0, abs(b - i0) < abs(t - i0) ? i0 - b : t - i0) * uRes; // lado liso da borda
  vec2 pq = mod(floor(uv * uRes), 2.0); float a = (pq.x + 2.0 * pq.y + 2.0 * mod(pq.x * pq.y, 2.0)) * 0.25 * 0.5236 * 3.0, // 4 giros em xadrez: o olho junta, sem chuvisco
         oc = 0.0;
  vec2 raio = min(vec2(0.55 * i0) * uTela, vec2(0.09));
  for (int k = 0; k < 12; k++) {
    float q = (float(k) + 0.5) / 12.0; vec2 o = vec2(cos(a), sin(a)) * sqrt(q) * raio; a += 2.3999632;
    float dif = 1.0 / max(i0 + dot(g, o), 1e-4) - 1.0 / inv(uv + o);
    oc += smoothstep(0.03 + 0.012 * d0, 0.15 + 0.03 * d0, dif) * smoothstep(1.3, 0.5, dif);
  }
  vec2 lado = mod(floor(gl_FragCoord.xy), 2.0) - 0.5; oc = clamp(oc - lado.x * dFdx(oc) - lado.y * dFdy(oc), 0.0, 12.0); // média do bloco de 2x2 (os 4 giros), sem leitura a mais
  return 1.0 - oc / 12.0 * uAO * smoothstep(38.0, 20.0, d0);
}
void main() {
  vec2 uv = fragTexCoord;
  vec3 c = uLeve > 0.5 ? texture(texture0, uv).rgb : fxaa(uv);
  if (uLeve < 0.5) { // nitidez: devolve o detalhe fino que a suavização e a ampliação tiram, sem criar halo nas bordas fortes
    vec2 px = 1.0 / uRes; vec3 n1 = texture(texture0, uv + vec2(px.x, 0.0)).rgb, n2 = texture(texture0, uv - vec2(px.x, 0.0)).rgb, n3 = texture(texture0, uv + vec2(0.0, px.y)).rgb, n4 = texture(texture0, uv - vec2(0.0, px.y)).rgb;
    vec3 lo = min(c, min(min(n1, n2), min(n3, n4))), hi = max(c, max(max(n1, n2), max(n3, n4)));
    c = clamp(c + (c - (n1 + n2 + n3 + n4) * 0.25) * 0.55, lo, hi);
  }
#ifndef SIMPLES // Baixo e Médio não usam nada daqui até o brilho: numa variante sem isso, o shader final fica menor
  if (uAO > 0.0) c *= oclusao(uv);
  if (uMolha > 0.5 && texture(texture0, uv).a < 0.985) { vec2 o = 1.3 / uRes; vec4 r = (texture(uReflexo, uv + o) + texture(uReflexo, uv - o) + texture(uReflexo, uv + vec2(o.x, -o.y)) + texture(uReflexo, uv + vec2(-o.x, o.y))) * 0.25; c = c * (1.0 - r.a) + r.rgb; }
  if (uFoco.y > 0.0) { // cena de conversa: o que está longe do foco perde a nitidez (as reduções da imagem são o borrão)
    float d = 1.0 / inv(uv), cc = clamp(abs(d - uFoco.x) / max(d, 0.5) - 0.18, 0.0, 1.0) * uFoco.y;
    vec2 e = vec2(2.5 * cc) / uRes; float n = cc * 2.4;
    vec3 b = (textureLod(texture0, uv + e, n).rgb + textureLod(texture0, uv - e, n).rgb + textureLod(texture0, uv + vec2(e.x, -e.y), n).rgb + textureLod(texture0, uv + vec2(-e.x, e.y), n).rgb) * 0.25;
    c = mix(c, b, smoothstep(0.05, 0.3, cc));
  }
  if (uRapido > 0.0) { // velocidade: as beiradas borram para fora; o meio, onde está o carro, fica nítido
    vec2 r = uv - vec2(0.5, 0.52); float k = smoothstep(0.24, 0.62, length(r)) * uRapido;
    if (k > 0.01) { vec2 p = r * k * 0.035; c = (c + texture(texture0, uv - p).rgb + texture(texture0, uv - p * 2.0).rgb + texture(texture0, uv - p * 3.0).rgb) * 0.25; }
  }
  if (uSol.z > 0.0) { // raios de sol: quanto céu aberto há entre este ponto e o sol (folhas e prédios fazem a sombra)
    vec2 p = (uSol.xy - uv) * 0.085; float dl = length((uSol.xy - uv) * vec2(uRes.x / uRes.y, 1.0)), s = 0.0, a = hash(floor(uv * uRes));
    if (dl < 1.1) {
      for (int k = 0; k < 10; k++) { vec2 q = uv + p * (float(k) + a); if (q.x > 0.0 && q.x < 1.0 && q.y > 0.0 && q.y < 1.0) s += step(inv(q), 0.0022) * (1.0 - float(k) * 0.05); }
      float f = 1.0 - dl / 1.1; c += vec3(1.0, 0.84, 0.58) * (s * 0.1 * f * f * uSol.z);
    }
  }
  if (uBloom > 0.0) { // médias da própria cena (mipmaps): as partes claras vazam para os lados
    vec3 b = max(textureLod(texture0, uv, 3.0).rgb - 0.80, 0.0) + max(textureLod(texture0, uv, 4.5).rgb - 0.72, 0.0) + max(textureLod(texture0, uv, 6.0).rgb - 0.66, 0.0);
    c += b * uBloom;
  }
#endif
  float l = dot(c, vec3(0.299, 0.587, 0.114));
  vec3 iv = mix(vec3(l), c, 0.98);
  iv *= vec3(1.06, 1.045, 1.0);
  iv = mix(iv, iv * vec3(0.86, 0.97, 1.02), (1.0 - smoothstep(0.0, 0.45, l)) * 0.35);
  iv = clamp(iv, 0.0, 1.0);
  iv = mix(iv, iv * iv * (3.0 - 2.0 * iv), 0.22);
  iv = iv * 0.985 + 0.01;
  if (uLeve < 0.5) iv += (hash(uv * uRes + fract(uTime * 7.13) * 91.7) - 0.5) * 0.006; // só o bastante para o céu não ficar em degraus
  float v = smoothstep(0.88, 0.32, length(uv - 0.5));
  finalColor = vec4(iv * mix(0.88, 1.0, v), 1.0);
})";
struct State { Shader sh{}, simples{}; int simTime = -1, simRes = -1, simLeve = -1; RenderTexture2D rt{}; int locTime = -1, locRes = -1, locBloom = -1, w = 0, h = 0; float parte = 1.f; bool bloom = false, leve = false; int locLeve = -1; float ao = 0; int locAO = -1, locProf = -1, locTela = -1, locSol = -1, locRapido = -1, locFoco = -1; Vector3 sol{}; float rapido = 0, foco = 0, desfoca = 0; float noite = 0.f, fovy = 60.f; Reflexo::Estado reflexo{}; int nivelReflexo = 0, locReflexo = -1, locMolha = -1; bool comAO = true, comRaios = true; Vector3 cima{0, 1, 0}; }; // noite: o brilho das luzes é mais forte no escuro
inline void load(State &s) {
  { std::string t = FS; t.insert(t.find('\n') + 1, "#define SIMPLES 1\n"); s.simples = LoadShaderFromMemory(nullptr, Glsl::fonte(t.c_str()).c_str()); s.simTime = GetShaderLocation(s.simples, "uTime"); s.simRes = GetShaderLocation(s.simples, "uRes"); s.simLeve = GetShaderLocation(s.simples, "uLeve"); }
  s.sh = LoadShaderFromMemory(nullptr, Glsl::fonte(FS).c_str()); s.locTime = GetShaderLocation(s.sh, "uTime"); s.locReflexo = GetShaderLocation(s.sh, "uReflexo"); s.locMolha = GetShaderLocation(s.sh, "uMolha"); s.locRes = GetShaderLocation(s.sh, "uRes"); s.locAO = GetShaderLocation(s.sh, "uAO"); s.locProf = GetShaderLocation(s.sh, "uProf"); s.locTela = GetShaderLocation(s.sh, "uTela"); s.locSol = GetShaderLocation(s.sh, "uSol"); s.locRapido = GetShaderLocation(s.sh, "uRapido"); s.locFoco = GetShaderLocation(s.sh, "uFoco"); s.locBloom = GetShaderLocation(s.sh, "uBloom"); s.locLeve = GetShaderLocation(s.sh, "uLeve"); }
/** Textura da cena com a profundidade também em textura (a oclusão de ambiente a lê). */
inline RenderTexture2D comProfundidade(int w, int h) {
  RenderTexture2D t{}; t.id = rlLoadFramebuffer();
  if (!t.id) return LoadRenderTexture(w, h);
  rlEnableFramebuffer(t.id);
  t.texture.id = rlLoadTexture(nullptr, w, h, RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, 1); // 8 bits de propósito: o shader do mundo já comprime os claros; em 16 bits o quadro ficou ~11% mais lento (rodada 52)
  t.texture.width = w; t.texture.height = h; t.texture.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8; t.texture.mipmaps = 1;
  t.depth.id = rlLoadTextureDepth(w, h, false); t.depth.width = w; t.depth.height = h; t.depth.format = 19; t.depth.mipmaps = 1;
  rlFramebufferAttach(t.id, t.texture.id, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0);
  rlFramebufferAttach(t.id, t.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);
  const bool ok = rlFramebufferComplete(t.id);
  rlDisableFramebuffer();
  if (!ok) { TraceLog(LOG_WARNING, "ATJ: textura de profundidade recusada; oclusao desligada"); UnloadRenderTexture(t); return LoadRenderTexture(w, h); }
  return t;
}
/** Dá para refletir a cena no chão neste quadro (profundidade em textura e resolução cheia)? O shader do mundo só marca o alfa se der. */
inline bool podeRefletir(const State &s) { return s.nivelReflexo > 0 && s.ao > 0 && s.rt.id && s.rt.depth.id; }
/**
 * Começa a desenhar a cena na textura (refaz a textura só quando a janela muda de tamanho).
 * `escala` < 1 desenha a cena em resolução menor e amplia na tela (celular: menos pixels para o shader do mundo).
 * `parte` < 1 usa só um canto da textura (qualidade automática): mudar a resolução não recria nada, não trava.
 */
inline void begin(State &s, float escala = 1.f, float parte = 1.f) {
  const int w = int(GetScreenWidth() * escala + 0.5f), h = int(GetScreenHeight() * escala + 0.5f);
  if (w != s.w || h != s.h) {
    if (s.rt.id) UnloadRenderTexture(s.rt);
    s.rt = s.ao > 0 ? comProfundidade(w, h) : LoadRenderTexture(w, h); s.w = w; s.h = h;
    SetTextureFilter(s.rt.texture, TEXTURE_FILTER_BILINEAR);
    const float r[2] = {float(w), float(h)}; SetShaderValue(s.sh, s.locRes, r, SHADER_UNIFORM_VEC2); SetShaderValue(s.simples, s.simRes, r, SHADER_UNIFORM_VEC2);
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
  const bool reflete = podeRefletir(s) && s.parte >= 1.f, comProf = s.ao > 0 && s.rt.depth.id && s.parte >= 1.f;
  const float fz = 0.5f / std::tan(s.fovy * 0.5f * DEG2RAD), tela[2] = {fz * float(s.h) / float(s.w), fz};
  SetShaderValue(s.sh, s.locTime, &time, SHADER_UNIFORM_FLOAT);
  const float forca = s.bloom ? 0.20f + 0.75f * s.noite : 0.f;
  SetShaderValue(s.sh, s.locBloom, &forca, SHADER_UNIFORM_FLOAT);
  const float leve = s.leve ? 1.f : 0.f; SetShaderValue(s.sh, s.locLeve, &leve, SHADER_UNIFORM_FLOAT);
  if (s.bloom || reflete) { // as reduções da imagem (feitas pela placa de vídeo) são o borrão do brilho
    int niveis = 0; SetTraceLogLevel(LOG_WARNING); // o raylib escreve uma linha no log a cada chamada: a cada quadro encheria o arquivo
    rlGenTextureMipmaps(s.rt.texture.id, s.w, s.h, s.rt.texture.format, &niveis); SetTraceLogLevel(LOG_INFO);
    rlTextureParameters(s.rt.texture.id, RL_TEXTURE_MIN_FILTER, RL_TEXTURE_FILTER_LINEAR_MIP_NEAREST);
  }
  const float molha = reflete && Reflexo::desenhar(s.reflexo, s.rt, s.nivelReflexo, tela, s.cima) ? 1.f : 0.f; SetShaderValue(s.sh, s.locMolha, &molha, SHADER_UNIFORM_FLOAT);
  const float ao = comProf && s.comAO ? s.ao : 0.f; // com a resolução automática reduzida, desliga
  SetShaderValue(s.sh, s.locAO, &ao, SHADER_UNIFORM_FLOAT);
  // efeitos de cinema: precisam da profundidade e das reduções (Alto do PC e Ultra, resolução cheia)
  const bool cinema = comProf && s.bloom; const float sol[3] = {s.sol.x, s.sol.y, cinema && s.comRaios ? s.sol.z : 0.f}, rapido = cinema ? s.rapido : 0.f, foco[2] = {s.foco, cinema ? s.desfoca : 0.f};
  SetShaderValue(s.sh, s.locSol, sol, SHADER_UNIFORM_VEC3); SetShaderValue(s.sh, s.locRapido, &rapido, SHADER_UNIFORM_FLOAT); SetShaderValue(s.sh, s.locFoco, foco, SHADER_UNIFORM_VEC2);
  const bool simples = ao <= 0 && molha <= 0 && !s.bloom; // sem bloom não há `cinema`
  if (simples) { SetShaderValue(s.simples, s.simTime, &time, SHADER_UNIFORM_FLOAT); SetShaderValue(s.simples, s.simLeve, &leve, SHADER_UNIFORM_FLOAT); }
  BeginShaderMode(simples ? s.simples : s.sh);
  if (molha > 0) SetShaderValueTexture(s.sh, s.locReflexo, s.reflexo.rt.texture);
  if (comProf && !simples) {
    SetShaderValue(s.sh, s.locTela, tela, SHADER_UNIFORM_VEC2); SetShaderValueTexture(s.sh, s.locProf, s.rt.depth);
  }
  // a textura vem de cabeça para baixo; ocupa a tela inteira (ampliada se a cena foi desenhada menor)
  DrawTexturePro(s.rt.texture, fonte(s), Rectangle{0, 0, float(GetScreenWidth()), float(GetScreenHeight())}, Vector2{0, 0}, 0.f, WHITE);
  EndShaderMode();
}
/** Onde o sol está na tela (coordenada da textura) e a força dos raios: forte com o sol baixo e de frente, nada à noite, na chuva ou dentro de casa. */
inline void raios(State &s, const Camera3D &cam, Vector3 dirSol, float forca) {
  const Vector3 f = Vector3Normalize(Vector3Subtract(cam.target, cam.position)); const float frente = Vector3DotProduct(f, dirSol);
  s.sol = {0, 0, 0}; if (forca <= 0.f || frente < 0.25f) return;
  const Vector2 p = GetWorldToScreen(Vector3Add(cam.position, Vector3Scale(dirSol, 1000.f)), cam);
  s.sol = {p.x / float(GetScreenWidth()), 1.f - p.y / float(GetScreenHeight()), forca * std::fmin(1.f, (frente - 0.25f) * 2.5f)};
}
inline void unload(State &s) { Reflexo::soltar(s.reflexo); if (s.rt.id) UnloadRenderTexture(s.rt); UnloadShader(s.sh); UnloadShader(s.simples); }
}
