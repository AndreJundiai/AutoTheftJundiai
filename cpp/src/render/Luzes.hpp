#pragma once
#include "map/Streamer.hpp"
#include "raylib.h"
#include "raymath.h"
#include "render/Fog.hpp"
#include "rlgl.h"
#include <algorithm>
#include <cmath>
/**
 * LUZES DA NOITE: escolhe os postes acesos mais perto de onde a câmera olha e manda ao shader do mundo (uLuz), que
 * ilumina chão, paredes, carros e gente de verdade; os outros aparecem só pela lâmpada e pelo halo.
 * A força de cada um cai a zero na distância do primeiro que ficou de fora: ninguém acende ou apaga de repente.
 * Também desenha os halos (postes e faróis), somando luz. Vetores fixos: nada aloca.
 */
namespace Luzes {
constexpr int MAX = 12, MAX_HALO = 96;
struct Estado {
  Texture2D brilho{};
  Vector3 pos[MAX + 1]{}; float d2[MAX + 1]{}; int n = 0;
  Vector4 v[MAX]{}; int nv = 0; // o que foi ao shader neste quadro (posição e força)
  Vector3 halo[MAX_HALO]{}; int nHalo = 0;
  Vector3 fixa[8]{}; int nFixa = 0; // lâmpadas de prédio (marquise do Dom Olívio): iluminam como os postes, sem halo
};
inline void load(Estado &s) {
  Image im = GenImageColor(64, 64, BLANK);
  for (int y = 0; y < 64; ++y) for (int x = 0; x < 64; ++x) {
    const float r = std::hypot(float(x) - 31.5f, float(y) - 31.5f) / 31.5f, v = r >= 1 ? 0.f : (1 - r) * (1 - r) * 0.75f + (r < 0.16f ? 0.25f : 0.f);
    ImageDrawPixel(&im, x, y, Color{255, 255, 255, (unsigned char)(v * 255.f)});
  }
  s.brilho = LoadTextureFromImage(im); UnloadImage(im);
  SetTextureFilter(s.brilho, TEXTURE_FILTER_BILINEAR);
}
/** `maxLuz` (até MAX) pela qualidade; `noite` 0..1. Chamar antes de desenhar a cena. */
inline void atualizar(Estado &s, const Fog::State &fog, const Streamer *mapa, const Camera3D &cam, float noite, int maxLuz) {
  s.n = s.nHalo = s.nv = 0;
  const float zero = 0.f;
  if (noite <= 0.01f || !mapa || maxLuz <= 0) { SetShaderValue(fog.sh, fog.locNLuz, &zero, SHADER_UNIFORM_FLOAT); return; }
  const int cap = std::min(maxLuz, MAX) + 1; // a última só dá a distância em que a força zera
  const Vector3 f = Vector3Normalize(Vector3Subtract(cam.target, cam.position)), c = Vector3Add(cam.position, Vector3Scale(f, 22.f));
  const auto candidata = [&](const Vector3 &p, bool comHalo) {
    const float dx = p.x - c.x, dz = p.z - c.z, d = dx * dx + dz * dz;
    if (comHalo && d < 220.f * 220.f && s.nHalo < MAX_HALO && (p.x - cam.position.x) * f.x + (p.z - cam.position.z) * f.z > 0) s.halo[s.nHalo++] = p;
    if (s.n == cap && d >= s.d2[cap - 1]) return;
    int k = s.n < cap ? s.n++ : cap - 1;
    while (k > 0 && s.d2[k - 1] > d) { s.d2[k] = s.d2[k - 1]; s.pos[k] = s.pos[k - 1]; --k; }
    s.d2[k] = d; s.pos[k] = p;
  };
  mapa->forEachLuz([&](const Vector3 &p) { candidata(p, true); });
  for (int i = 0; i < s.nFixa; ++i) candidata(s.fixa[i], false);
  const float lim = s.n == cap ? std::sqrt(s.d2[cap - 1]) : 1e6f;
  const int n = std::min(s.n, cap - 1);
  for (int i = 0; i < n; ++i) s.v[i] = {s.pos[i].x, s.pos[i].y, s.pos[i].z, 1.25f * std::clamp((lim - std::sqrt(s.d2[i])) / 18.f, 0.f, 1.f)};
  if (n) SetShaderValueV(fog.sh, fog.locLuz, s.v, SHADER_UNIFORM_VEC4, n);
  s.nv = n; const float nf = float(n); SetShaderValue(fog.sh, fog.locNLuz, &nf, SHADER_UNIFORM_FLOAT);
}
/** Farol do carro do jogador (força 0 = apagado). */
inline void farol(const Fog::State &fog, Vector3 p, Vector3 dir, float forca) {
  const float v[4] = {p.x, p.y, p.z, forca}; SetShaderValue(fog.sh, fog.locFarol, v, SHADER_UNIFORM_VEC4); Fog::vec3u(fog.sh, fog.locFarolDir, Vector3Normalize(dir));
}
inline void comecarHalos() { BeginBlendMode(BLEND_ADDITIVE); rlDisableDepthMask(); }
inline void halo(const Estado &s, const Camera3D &cam, Vector3 p, float tam, Color c) { DrawBillboard(cam, s.brilho, p, tam, c); }
inline void fimHalos() { rlDrawRenderBatchActive(); rlEnableDepthMask(); EndBlendMode(); }
inline void halosDosPostes(const Estado &s, const Camera3D &cam, float noite) {
  for (int i = 0; i < s.nHalo; ++i) {
    const float d = Vector3Distance(cam.position, s.halo[i]), k = noite * std::clamp(1.2f - d / 220.f, 0.f, 1.f);
    halo(s, cam, s.halo[i], 2.2f + d * 0.012f, Color{255, 190, 110, (unsigned char)(120.f * k)});
  }
}
inline void unload(Estado &s) { if (s.brilho.id) UnloadTexture(s.brilho); s = {}; }
}
