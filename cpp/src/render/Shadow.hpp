#pragma once
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include "render/Fog.hpp"
/**
 * SOMBRA DO SOL: mapa de profundidade (2048² no Alto, 1024² no Médio/Baixo) visto do sol, com câmera ortográfica que segue o jogador
 * (cobre 300 m, 190 m no Médio; o centro anda de PASSO em PASSO: a sombra não "treme" quando a câmera anda).
 * Prédios e árvores são desenhados num mapa à parte (`fixa`), refeito só quando o centro anda PASSO metros, o sol gira ou um bloco entra;
 * a cada quadro ele é copiado e só os carros e objetos são desenhados por cima, com o shader mínimo.
 * Nada aloca por quadro: os framebuffers são criados uma vez.
 */
namespace Shadow {
constexpr int RES = 2048;          // Alto (PC)
constexpr int RES_ULTRA = 4096;    // Ultra: sombra nítida
constexpr int RES_CELULAR = 1024;  // Médio e Baixo: 1/4 dos texels a preencher (celular)
constexpr float AREA = 300.f, AREA_CELULAR = 190.f; // metros cobertos: no Médio menos, com quase o mesmo detalhe e metade dos objetos desenhados
/** De quantos em quantos metros o centro do mapa anda: até lá a sombra do que não se mexe (`fixa`) é a mesma. */
constexpr float PASSO = 10.f, PASSO_CELULAR = 7.f;
constexpr float GIRO_SOL = 0.9999939f; // cosseno de 0,2°: a sombra de um prédio de 10 m anda uns 4 cm
struct State {
  RenderTexture2D rt{}, fixa{}; Camera3D cam{}; Matrix vp{}; bool ok = false; int res = RES; float area = AREA;
  bool temFixa = false; unsigned versao = 0; Vector3 sol{}; float borda[3] = {0, 0, 1}; // borda: desvio do centro do mapa até o foco e escala, para a sombra sumir na mesma distância
};
inline RenderTexture2D mapa(int res) {
  RenderTexture2D t{}; t.id = rlLoadFramebuffer(); t.texture.width = t.texture.height = res; if (!t.id) return t;
  rlEnableFramebuffer(t.id);
  t.depth.id = rlLoadTextureDepth(res, res, false); t.depth.width = t.depth.height = res; t.depth.format = 19; t.depth.mipmaps = 1;
  rlFramebufferAttach(t.id, t.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);
  return t;
}
/** Cria os mapas de profundidade `res`×`res` (RES no Alto, RES_CELULAR no Médio/Baixo): o do quadro e o do que não se mexe. */
inline void load(State &s, int res = RES) {
  s.res = res; s.area = res <= RES_CELULAR ? AREA_CELULAR : AREA;
  s.rt = mapa(res); s.ok = s.rt.id && rlFramebufferComplete(s.rt.id);
  if (s.ok) { s.fixa = mapa(res); s.ok = s.fixa.id && rlFramebufferComplete(s.fixa.id); }
  rlDisableFramebuffer(); s.temFixa = false;
  s.cam.up = {0, 1, 0}; s.cam.fovy = s.area; s.cam.projection = CAMERA_ORTHOGRAPHIC;
}
inline float passo(const State &s) { return s.res <= RES_CELULAR ? PASSO_CELULAR : PASSO; }
/** Posiciona o mapa em volta de `foco`, com o sol na direção `sun` (unitário, para cima). Verdadeiro = a sombra fixa precisa ser refeita
 *  (o foco andou, o sol girou ou o mapa mudou: `versao`): desenhar os objetos parados entre comecarFixa e end. */
inline bool preparar(State &s, Vector3 foco, Vector3 sun, unsigned versao) {
  const float p = passo(s); const Vector3 c{std::round(foco.x / p) * p, std::round(foco.y / p) * p, std::round(foco.z / p) * p};
  const bool refaz = !s.temFixa || versao != s.versao || c.x != s.cam.target.x || c.y != s.cam.target.y || c.z != s.cam.target.z || Vector3DotProduct(sun, s.sol) < GIRO_SOL;
  if (refaz) { s.cam.target = c; s.cam.position = Vector3Add(c, Vector3Scale(sun, 400.f)); s.sol = sun; s.versao = versao; s.temFixa = true; }
  const Matrix v = MatrixLookAt(s.cam.position, s.cam.target, s.cam.up); // o foco de verdade, visto do sol, em fração do mapa
  const Vector3 f = Vector3Transform(foco, v); s.borda[0] = f.x / s.area; s.borda[1] = f.y / s.area; s.borda[2] = 1.f / (1.f - 1.74f * p / s.area);
  return refaz;
}
inline void comecarFixa(State &s) {
  BeginTextureMode(s.fixa);
  rlClearScreenBuffers();
  BeginMode3D(s.cam);
  s.vp = MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
}
/** Copia a sombra fixa e deixa pronto para desenhar por cima o que se mexe (carros, pessoas, objetos soltos). */
inline void comecarMoveis(State &s) {
  constexpr unsigned LER = 0x8CA8, ESCREVER = 0x8CA9; constexpr int PROFUNDIDADE = 0x100; // GL_READ_FRAMEBUFFER, GL_DRAW_FRAMEBUFFER, GL_DEPTH_BUFFER_BIT
  rlDrawRenderBatchActive();
  rlBindFramebuffer(LER, s.fixa.id); rlBindFramebuffer(ESCREVER, s.rt.id);
  rlBlitFramebuffer(0, 0, s.res, s.res, 0, 0, s.res, s.res, PROFUNDIDADE);
  BeginTextureMode(s.rt);
  BeginMode3D(s.cam);
}
inline void end() { EndMode3D(); EndTextureMode(); }
/** Folga contra a superfície fazer sombra em si mesma, em metros na direção do sol: um texel e meio. Já foi 2,4 m, e o carro parado não fazia sombra de dia. */
constexpr float FOLGA_TEXEIS = 1.5f, FOLGA_MIN = 0.12f, LONGE = 2000.f; // LONGE: plano de corte (rlSetClipPlanes)
constexpr float SOL = 0.028f, PENUMBRA_MAX = 0.9f; // meia largura da borda por metro até o objeto (o sol de verdade dá 0,005; um pouco mais lê melhor) e o máximo, m
/** Liga a sombra no shader do mundo (textura na unidade 10) — chamar antes de desenhar a cena. `macia`: 0 borda fixa, 1 e 2 = penumbra leve e completa. */
inline void bind(const State &s, const Fog::State &f, bool on, int macia = 0) {
  const float o = on && s.ok ? 1.f : 0.f;
  SetShaderValue(f.sh, f.locShadowOn, &o, SHADER_UNIFORM_FLOAT);
  if (!on || !s.ok) return;
  SetShaderValueMatrix(f.sh, f.locLightVP, s.vp);
  SetShaderValue(f.sh, f.locSombraBorda, s.borda, SHADER_UNIFORM_VEC3);
  const int slot = 10;
  rlActiveTextureSlot(slot); rlEnableTexture(s.rt.depth.id); rlActiveTextureSlot(0);
  SetShaderValue(f.sh, f.locShadowMap, &slot, SHADER_UNIFORM_INT);
  const float tx = 1.f / float(s.res); SetShaderValue(f.sh, f.locTexel, &tx, SHADER_UNIFORM_FLOAT);
  const float leve = s.res <= RES_CELULAR ? 1.f : -float(macia), folga = std::fmax(FOLGA_MIN, FOLGA_TEXEIS * s.area / float(s.res)) / LONGE, pen[2] = {LONGE * SOL / s.area, PENUMBRA_MAX / s.area};
  Fog::floatu(f.sh, f.locFolga, folga); SetShaderValue(f.sh, f.locPenumbra, pen, SHADER_UNIFORM_VEC2);
  SetShaderValue(f.sh, f.locSombraLeve, &leve, SHADER_UNIFORM_FLOAT);
}
inline void unload(State &s) {
  for (RenderTexture2D *t : {&s.rt, &s.fixa}) { if (t->depth.id) rlUnloadTexture(t->depth.id); if (t->id) rlUnloadFramebuffer(t->id); *t = {}; }
  s.ok = s.temFixa = false;
}
}
