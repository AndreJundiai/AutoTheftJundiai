#pragma once
#include "raylib.h"
#include "rlgl.h"
#include <cmath>
/**
 * SOMBRA DE CONTATO (porte do BlobShadows.js do jogo web): elipse escura e macia embaixo de cada pessoa e carro.
 * Uma textura de gradiente radial (feita uma vez) num quad no chão; transparente e sem gravar profundidade.
 * Sem alocação no laço: só DrawMesh com uma matriz montada na pilha.
 */
namespace Manchas {
struct State { Mesh quad{}; Material mat{}; Texture2D tex{}; bool ok = false; };
inline void load(State &s) {
  Image im = GenImageColor(64, 64, BLANK);
  for (int y = 0; y < 64; ++y)
    for (int x = 0; x < 64; ++x) {
      const float d = std::hypot(x - 31.5f, y - 31.5f) / 31.f;
      // 0,85 no centro → 0,45 em 60% → 0 na borda (as mesmas paradas do canvas do JS)
      const float a = d < 0.13f ? 0.85f : d < 0.6f ? 0.85f - (d - 0.13f) / 0.47f * 0.4f : d < 1.f ? 0.45f * (1.f - (d - 0.6f) / 0.4f) : 0.f;
      ImageDrawPixel(&im, x, y, Color{0, 0, 0, (unsigned char)(a * 255.f)});
    }
  s.tex = LoadTextureFromImage(im);
  UnloadImage(im);
  SetTextureFilter(s.tex, TEXTURE_FILTER_BILINEAR);
  s.quad = GenMeshPlane(1, 1, 1, 1);
  s.mat = LoadMaterialDefault();
  s.mat.maps[MATERIAL_MAP_DIFFUSE].texture = s.tex;
  s.ok = true;
}
inline void unload(State &s) {
  if (!s.ok) return;
  UnloadMesh(s.quad); UnloadTexture(s.tex);
  s.mat.maps[MATERIAL_MAP_DIFFUSE].texture.id = rlGetTextureIdDefault();
  UnloadMaterial(s.mat);
  s.ok = false;
}
/** Começa o lote (transparente, sem gravar profundidade). */
inline void begin() { rlDrawRenderBatchActive(); rlDisableDepthMask(); rlDisableBackfaceCulling(); }
/** Uma elipse: largura (x) e comprimento (z) em metros, girada por `yaw`, no chão em y. */
inline void add(const State &s, float x, float y, float z, float largura, float comp, float yaw) {
  if (!s.ok) return;
  const float c = std::cos(yaw), sn = std::sin(yaw);
  Matrix m{};
  m.m0 = c * largura; m.m2 = -sn * largura;   // coluna x
  m.m5 = 1;                                   // y
  m.m8 = sn * comp; m.m10 = c * comp;         // coluna z
  m.m12 = x; m.m13 = y + 0.13f; m.m14 = z; m.m15 = 1;
  DrawMesh(s.quad, s.mat, m);
}
inline void end() { rlDrawRenderBatchActive(); rlEnableDepthMask(); rlEnableBackfaceCulling(); }
}
