#include "render/Gente.hpp"
#include "render/ModeloGltf.hpp"
#include "raymath.h"
#include "rlgl.h"
#include <cmath>

// mesmos macros do Player (raylib 6 renomeou campos da animação)
#if RAYLIB_VERSION_MAJOR >= 6
#define GENTE_FRAMES(a) ((a).keyframeCount)
#define GENTE_FRAME(f) (f)
#else
#define GENTE_FRAMES(a) ((a).frameCount)
#define GENTE_FRAME(f) int(f)
#endif

namespace {
// roupas do jogo JS (REAL_VARIANTS em src/entities/RealHuman.js), em sRGB
constexpr unsigned ROUPAS[9][2] = {{0xd94b4b, 0x2c3e66}, {0x2e8b57, 0x333333}, {0xf0b429, 0x5b4a3a}, {0x3f7fd6, 0x22252b}, {0x6b4fa3, 0x7a8691},
                                   {0x222222, 0x1d2a44}, {0xe57aa1, 0x3a4a6a}, {0x8a6f4d, 0x26334d}, {0xf2f2f2, 0x5a3a22}};
// tons de pele (multiplicador sobre a pele do Nathan, em espaço linear; 1 = original)
constexpr float PELES[5][3] = {{1.f, 1.f, 1.f}, {1.12f, 1.1f, 1.08f}, {0.62f, 0.5f, 0.42f}, {0.38f, 0.28f, 0.22f}, {0.8f, 0.68f, 0.56f}};
constexpr float H = 1.78f;
inline float lin(unsigned c, int sh) { return std::pow(float((c >> sh) & 255u) / 255.f, 2.2f); }
}

bool Gente::load(const char *path, int vagas, const Fog::State &fog) {
  vagas = vagas < 0 ? 0 : vagas > MAX ? MAX : vagas;
  if (vagas == 0) return false;
  anims = LoadModelAnimations(path, &animCount);
  if (!anims || animCount == 0) return false;
  for (int k = 0; k < vagas; ++k) {
    mod[k] = ModeloGltf::carregar(path); // textura certa também no Android (ver ModeloGltf.hpp)
    if (mod[k].meshCount == 0) break;
    for (int m = 0; m < mod[k].materialCount; ++m) {
      mod[k].materials[m].shader = fog.sh;
      // a textura é a mesma em todas as cópias: as cópias usam a da primeira (menos memória de vídeo)
      if (k > 0) {
        Texture2D &t = mod[k].materials[m].maps[MATERIAL_MAP_DIFFUSE].texture;
        if (t.id != rlGetTextureIdDefault()) UnloadTexture(t);
        t = mod[0].materials[m < mod[0].materialCount ? m : 0].maps[MATERIAL_MAP_DIFFUSE].texture;
      }
    }
    n = k + 1;
  }
  if (n == 0) return false;
  // pré-aquece: o raylib reserva os buffers da animação na CPU no primeiro UpdateModelAnimation de cada cópia —
  // aqui, no carregamento, e não no meio do jogo quando o primeiro pedestre chega perto (zero alocação no laço)
  for (int k = 0; k < n; ++k) UpdateModelAnimation(mod[k], anims[0], GENTE_FRAME(2.f));
  const BoundingBox bb = GetModelBoundingBox(mod[0]);
  const Vector3 ext = Vector3Subtract(bb.max, bb.min);
  yUp = ext.y >= ext.z;
  const float tall = yUp ? ext.y : ext.z;
  scale = tall > 0 ? H / tall : 1.f;
  feet = -(yUp ? bb.min.y : bb.min.z) * scale;
  TraceLog(LOG_INFO, "ATJ: gente de verdade: %d vagas", n);
  return true;
}

void Gente::unload() {
  for (int k = 0; k < n; ++k) {
    if (k > 0) for (int m = 0; m < mod[k].materialCount; ++m) mod[k].materials[m].maps[MATERIAL_MAP_DIFFUSE].texture.id = rlGetTextureIdDefault(); // a textura é da cópia 0
    UnloadModel(mod[k]);
  }
  if (anims) UnloadModelAnimations(anims, animCount);
  anims = nullptr; n = 0;
}

int Gente::quadros() const { return anims ? GENTE_FRAMES(anims[0]) : 1; }

bool Gente::cabe(float x, float z, float alcance) const {
  if (usadas >= n) return false;
  const float dx = x - camPos.x, dz = z - camPos.z;
  return dx * dx + dz * dz < alcance * alcance;
}

void Gente::desenhar(const Fog::State &fog, float x, float y, float z, float yaw, float frame, int variante) {
  if (usadas >= n) return;
  Model &md = mod[usadas++];
  const int v = variante < 0 ? -variante : variante;
  const unsigned *r = ROUPAS[v % 9];
  const float *p = PELES[(v / 9) % 5];
  const float rec[4] = {p[0], p[1], p[2], 1.f};
  const float camisa[3] = {lin(r[0], 16), lin(r[0], 8), lin(r[0], 0)}, calca[3] = {lin(r[1], 16), lin(r[1], 8), lin(r[1], 0)};
  SetShaderValue(fog.sh, fog.locRecolor, rec, SHADER_UNIFORM_VEC4);
  SetShaderValue(fog.sh, fog.locShirt, camisa, SHADER_UNIFORM_VEC3);
  SetShaderValue(fog.sh, fog.locPants, calca, SHADER_UNIFORM_VEC3);
  const int nf = GENTE_FRAMES(anims[0]);
  UpdateModelAnimation(md, anims[0], GENTE_FRAME(std::fmod(frame, float(nf))));
  Matrix m = MatrixScale(scale, scale, scale);
  if (!yUp) m = MatrixMultiply(m, MatrixRotateX(-PI / 2));
  m = MatrixMultiply(m, MatrixRotateY(yaw));
  m = MatrixMultiply(m, MatrixTranslate(x, y + feet, z));
  md.transform = m;
  DrawModel(md, {0, 0, 0}, 1.f, WHITE);
}

void Gente::fim(const Fog::State &fog) const {
  const float zero[4] = {1.f, 1.f, 1.f, 0.f};
  SetShaderValue(fog.sh, fog.locRecolor, zero, SHADER_UNIFORM_VEC4);
}
