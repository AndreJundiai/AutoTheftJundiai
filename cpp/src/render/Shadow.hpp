#pragma once
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include "render/Fog.hpp"
/**
 * SOMBRA DO SOL: mapa de profundidade (2048²) visto do sol, com câmera ortográfica que segue o jogador
 * (cobre ~300 m; presa a uma grade de texels para a sombra não "tremer" quando a câmera anda).
 * Uma passada extra só com os objetos que fazem sombra (prédios, árvores, carros, pessoas), com o shader mínimo.
 * Nada aloca por quadro: o framebuffer é criado uma vez.
 */
namespace Shadow {
constexpr int RES = 2048;
constexpr float AREA = 300.f;
struct State { RenderTexture2D rt{}; Camera3D cam{}; Matrix vp{}; bool ok = false; };
inline void load(State &s) {
  s.rt.id = rlLoadFramebuffer();
  s.rt.texture.width = RES; s.rt.texture.height = RES;
  if (!s.rt.id) return;
  rlEnableFramebuffer(s.rt.id);
  s.rt.depth.id = rlLoadTextureDepth(RES, RES, false);
  s.rt.depth.width = RES; s.rt.depth.height = RES; s.rt.depth.format = 19; s.rt.depth.mipmaps = 1;
  rlFramebufferAttach(s.rt.id, s.rt.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);
  s.ok = rlFramebufferComplete(s.rt.id);
  rlDisableFramebuffer();
  s.cam.up = {0, 1, 0}; s.cam.fovy = AREA; s.cam.projection = CAMERA_ORTHOGRAPHIC;
}
/** Começa a passada de sombra centrada em `foco`, com o sol na direção `sun` (unitário, para cima). */
inline void begin(State &s, Vector3 foco, Vector3 sun) {
  const float texel = AREA / RES * 4.f;
  foco.x = std::floor(foco.x / texel) * texel; foco.z = std::floor(foco.z / texel) * texel; foco.y = std::floor(foco.y / texel) * texel;
  s.cam.target = foco;
  s.cam.position = Vector3Add(foco, Vector3Scale(sun, 400.f));
  BeginTextureMode(s.rt);
  rlClearScreenBuffers();
  BeginMode3D(s.cam);
  s.vp = MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
}
inline void end() { EndMode3D(); EndTextureMode(); }
/** Liga a sombra no shader do mundo (textura na unidade 10) — chamar antes de desenhar a cena. */
inline void bind(const State &s, const Fog::State &f, bool on) {
  const float o = on && s.ok ? 1.f : 0.f;
  SetShaderValue(f.sh, f.locShadowOn, &o, SHADER_UNIFORM_FLOAT);
  if (!on || !s.ok) return;
  SetShaderValueMatrix(f.sh, f.locLightVP, s.vp);
  const int slot = 10;
  rlActiveTextureSlot(slot); rlEnableTexture(s.rt.depth.id); rlActiveTextureSlot(0);
  SetShaderValue(f.sh, f.locShadowMap, &slot, SHADER_UNIFORM_INT);
  const float tx = 1.f / RES; SetShaderValue(f.sh, f.locTexel, &tx, SHADER_UNIFORM_FLOAT);
}
inline void unload(State &s) { if (s.rt.depth.id) rlUnloadTexture(s.rt.depth.id); if (s.rt.id) rlUnloadFramebuffer(s.rt.id); }
}
