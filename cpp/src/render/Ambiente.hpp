#pragma once
#include "raylib.h"
#include "raymath.h"
#include "render/Ceu.hpp"
#include "render/Fog.hpp"
#include "render/Programa.hpp"
#include "rlgl.h"
#include <array>
#include <cmath>
/**
 * LUZ DO CÉU (iluminação por imagem): o próprio céu do jogo vira fonte de luz e de reflexo.
 *  - luz: 64 direções do céu e do chão somadas em 4 cores (harmônicas esféricas de 1ª ordem, uSH). A parede virada para o poente fica
 *    quente e a de costas, fria. São 3 contas por ponto, iguais em todas as qualidades; ler mais direções não custa nada à placa.
 *  - reflexo: mapa de 128×64 com o céu inteiro (o mesmo shader do Ceu.hpp) e o chão embaixo, repintado em 8 faixas, uma por quadro.
 *    As reduções da imagem são o borrão das superfícies ásperas. Só no Alto e no Ultra.
 * Nada aloca por quadro.
 */
namespace Ambiente {
constexpr int W = 128, H = 64, FAIXAS = 8, UNIDADE = 13, DIRECOES = 64, POR_QUADRO = 16;
struct Cores { Vector3 alto, horizonte, sol, solCor, ambCeu, ambChao; float clarao, noite, chuva, nuvens; };
struct Estado {
  RenderTexture2D rt{}; Material mat{}; Mesh tela{}; bool ok = false, inteiro = false; int faixa = 0;
  int alto = -1, horiz = -1, sol = -1, solCor = -1, clarao = -1, noite = -1, tempo = -1, nuvens = -1, chao = -1, chuva = -1;
  std::array<Vector3, DIRECOES> dir{}; std::array<Vector3, 4> soma{}, sh{}, alvo{}; int prox = 0; bool temLuz = false;
};
inline void carregar(Estado &s) {
  for (int i = 0; i < DIRECOES; ++i) { const float y = 1.f - (2.f * float(i) + 1.f) / DIRECOES, r = std::sqrt(1.f - y * y), a = 2.3999632f * float(i); s.dir[std::size_t((i * 13) % DIRECOES)] = {r * std::cos(a), y, r * std::sin(a)}; } // embaralhadas: cada quarto já cobre o céu todo
}
/** O mapa de reflexo (só quem usa reflexo paga a textura). */
inline void carregarMapa(Estado &s) {
  if (s.rt.id) return;
  std::string fs = Glsl::fonte(Ceu::FS); fs.insert(fs.find("in vec3 raio"), "#define AMBIENTE 1\n");
  const Shader sh = LoadShaderFromMemory(Glsl::fonte(R"(#version 330
in vec3 vertexPosition; out vec3 raio; void main() { raio = vertexPosition * 0.5 + 0.5; gl_Position = vec4(vertexPosition.xy, 0.0, 1.0); })").c_str(), fs.c_str());
  auto L = [&](const char *n) { return GetShaderLocation(sh, n); };
  s.alto = L("uAlto"); s.horiz = L("uHoriz"); s.sol = L("uSol"); s.solCor = L("uSolCor"); s.clarao = L("uClarao"); s.noite = L("uNoite"); s.tempo = L("uTempo"); s.nuvens = L("uNuvens"); s.chao = L("uChao"); s.chuva = L("uFechado");
  s.mat = LoadMaterialDefault(); s.mat.shader = sh;
  s.tela.vertexCount = 3; s.tela.triangleCount = 1; s.tela.vertices = static_cast<float *>(MemAlloc(9 * sizeof(float)));
  const float v[9] = {-1, -1, 0, 3, -1, 0, -1, 3, 0}; for (int i = 0; i < 9; ++i) s.tela.vertices[i] = v[i];
  UploadMesh(&s.tela, false);
  s.rt = LoadRenderTexture(W, H); s.ok = IsShaderValid(sh) && s.rt.id; s.inteiro = false;
}
/** O céu visto na direção `d`, nas mesmas cores do Ceu.hpp, sem nuvens; embaixo, o chão claro pelo sol. */
inline Vector3 olhar(const Cores &c, Vector3 d) {
  const float cs = std::fmax(Vector3DotProduct(d, c.sol), 0.f), c2 = cs * cs, dia = (1.f - c.noite) * (1.f - 0.9f * c.chuva), baixo = std::fmin(1.f, std::fmax(0.f, 1.15f - c.sol.y * 1.6f)); // sol baixo: o céu em volta dele domina
  if (d.y < 0) return Vector3Add(c.ambChao, Vector3Scale(c.solCor, 0.16f * dia * std::fmax(c.sol.y, 0.f)));
  const float h = 1.f - std::fmin(d.y * 1.25f, 1.f); Vector3 r = Vector3Lerp(c.horizonte, c.alto, 1.f - h * h);
  return Vector3Add(r, Vector3Scale(c.solCor, dia * (0.25f * c2 + (0.35f + 0.9f * baixo) * c2 * c2)));
}
inline float claridade(Vector3 v) { return v.x * 0.3f + v.y * 0.59f + v.z * 0.11f; }
/** Uma parte das direções por quadro; a luz antiga passa para a nova aos poucos. Manda uSH ao shader do mundo.
 *  `liga` falso (comparação ou dentro de casa): as mesmas 4 cores guardam o degradê simples de antes, céu em cima e chão embaixo. */
inline void luz(Estado &s, const Fog::State &fog, const Cores &c, bool liga, float dt) {
  const Vector3 meio = Vector3Scale(Vector3Add(c.ambCeu, c.ambChao), 0.5f), sobe = Vector3Scale(Vector3Subtract(c.ambCeu, c.ambChao), 0.5f), zero{0, 0, 0};
  if (!liga) { s.sh = {meio, zero, sobe, zero}; s.temLuz = false; }
  else {
    for (int n = s.temLuz ? POR_QUADRO : DIRECOES; n > 0; --n) {
      const Vector3 d = s.dir[std::size_t(s.prox)], L = olhar(c, d); s.soma[0] = Vector3Add(s.soma[0], L);
      const float p[3] = {d.x, d.y, d.z}; for (std::size_t k = 0; k < 3; ++k) s.soma[k + 1] = Vector3Add(s.soma[k + 1], Vector3Scale(L, p[k] * 2.f)); // 3 (projeção) × 2/3 (soma do cosseno)
      if (++s.prox < DIRECOES) continue;
      s.prox = 0;
      // o jogo já tem a claridade certa de cada hora: o céu dá a direção e o tom, não a quantidade
      const float k = claridade(meio) / std::fmax(claridade(s.soma[0]), 1e-4f);
      s.alvo[0] = Vector3Lerp(meio, Vector3Scale(s.soma[0], k), 0.45f); s.alvo[1] = Vector3Scale(s.soma[1], k); s.alvo[2] = Vector3Lerp(sobe, Vector3Scale(s.soma[2], k), 0.45f); s.alvo[3] = Vector3Scale(s.soma[3], k);
      s.soma = {zero, zero, zero, zero}; if (!s.temLuz) { s.sh = s.alvo; s.temLuz = true; }
    }
    const float a = std::fmin(1.f, dt * 4.f); for (std::size_t k = 0; k < 4; ++k) s.sh[k] = Vector3Lerp(s.sh[k], s.alvo[k], a);
  }
  SetShaderValueV(fog.sh, fog.locSH, s.sh.data(), SHADER_UNIFORM_VEC3, 4);
}
/** Repinta uma faixa do mapa de reflexo (todas na primeira vez) e o prende ao shader do mundo. Chamar fora de BeginTextureMode. */
inline void reflexo(Estado &s, const Fog::State &fog, const Cores &c, float tempo) {
  carregarMapa(s); if (!s.ok) return;
  const Shader &sh = s.mat.shader;
  Fog::vec3u(sh, s.alto, c.alto); Fog::vec3u(sh, s.horiz, c.horizonte); Fog::vec3u(sh, s.sol, c.sol); Fog::vec3u(sh, s.solCor, c.solCor); Fog::vec3u(sh, s.chao, c.ambChao);
  Fog::floatu(sh, s.clarao, c.clarao); Fog::floatu(sh, s.noite, c.noite); Fog::floatu(sh, s.tempo, tempo); Fog::floatu(sh, s.nuvens, c.nuvens); Fog::floatu(sh, s.chuva, c.chuva);
  BeginTextureMode(s.rt); rlDisableDepthTest(); rlDisableColorBlend(); rlDisableBackfaceCulling();
  if (s.inteiro) { rlEnableScissorTest(); rlScissor(0, s.faixa * H / FAIXAS, W, H / FAIXAS); }
  DrawMesh(s.tela, s.mat, MatrixIdentity());
  if (s.inteiro) rlDisableScissorTest();
  rlEnableBackfaceCulling(); rlEnableColorBlend(); EndTextureMode();
  if (!s.inteiro || ++s.faixa == FAIXAS) { // volta completa: refaz o borrão
    s.faixa = 0; int n = 0; SetTraceLogLevel(LOG_WARNING); rlGenTextureMipmaps(s.rt.texture.id, W, H, s.rt.texture.format, &n); SetTraceLogLevel(LOG_INFO);
    if (!s.inteiro) { rlTextureParameters(s.rt.texture.id, RL_TEXTURE_MIN_FILTER, RL_TEXTURE_FILTER_TRILINEAR); rlTextureParameters(s.rt.texture.id, RL_TEXTURE_MAG_FILTER, RL_TEXTURE_FILTER_LINEAR); rlTextureParameters(s.rt.texture.id, RL_TEXTURE_WRAP_S, RL_TEXTURE_WRAP_REPEAT); rlTextureParameters(s.rt.texture.id, RL_TEXTURE_WRAP_T, RL_TEXTURE_WRAP_CLAMP); }
    s.inteiro = true;
  }
  const int u = UNIDADE; SetShaderValue(fog.sh, fog.locAmbMapa, &u, SHADER_UNIFORM_INT);
  rlActiveTextureSlot(u); rlEnableTexture(s.rt.texture.id); rlActiveTextureSlot(0);
}
inline void soltar(Estado &s) { if (s.rt.id) { UnloadRenderTexture(s.rt); UnloadMesh(s.tela); UnloadMaterial(s.mat); } s = {}; }
}
