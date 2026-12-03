#pragma once
#include "raylib.h"
#include <cmath>
/**
 * "timecyc" no estilo San Andreas (porte de src/render/Timecyc.js): cores por hora, misturadas linearmente.
 * Dá ao shader do mundo a cor do céu, do horizonte/névoa, do sol e da luz ambiente (céu e chão).
 * Só aritmética: pode rodar todo quadro sem alocar.
 */
namespace Timecyc {
struct Amostra { Vector3 skyTop, horizon, sun, ambSky, ambGround; float sunI, ambI, night; };
namespace detail {
struct Key { float h; unsigned skyTop, horizon, sun; float sunI; unsigned ambSky, ambGround; float ambI; };
inline constexpr Key KEYS[] = {
    {0, 0x0a1020, 0x1c2438, 0x8fa0d0, 0.6f, 0x6a7cb8, 0x2a2a30, 2.2f},  {5, 0x2a3052, 0x86606a, 0xff9a60, 0.8f, 0x7a7a9a, 0x3a3028, 1.6f},
    {7, 0x6a9ad0, 0xf2b482, 0xffc27e, 1.5f, 0xa8aec4, 0x6a5440, 1.25f}, {12, 0x4f86cc, 0xd6d2c0, 0xfff4e0, 2.2f, 0x87ceeb, 0x7a6c50, 1.15f},
    {17, 0x5f80bc, 0xf2a85e, 0xffae5a, 1.8f, 0xd8a684, 0x7a5440, 1.3f}, {19, 0x3a3a72, 0xe2703e, 0xff7230, 1.2f, 0xb07a88, 0x553828, 1.3f},
    {21, 0x101830, 0x342c44, 0x8fa0d0, 0.6f, 0x6a74a8, 0x2a2a30, 2.0f}, {24, 0x0a1020, 0x1c2438, 0x8fa0d0, 0.6f, 0x6a7cb8, 0x2a2a30, 2.2f},
};
inline Vector3 rgb(unsigned h) { return {((h >> 16) & 255) / 255.f, ((h >> 8) & 255) / 255.f, (h & 255) / 255.f}; }
inline Vector3 mix(unsigned a, unsigned b, float t) { const Vector3 A = rgb(a), B = rgb(b); return {A.x + (B.x - A.x) * t, A.y + (B.y - A.y) * t, A.z + (B.z - A.z) * t}; }
}
inline Amostra sample(float hour) {
  using namespace detail;
  const float h = std::fmod(std::fmod(hour, 24.f) + 24.f, 24.f);
  int i = 0;
  while (KEYS[i + 1].h <= h) ++i;
  const Key &A = KEYS[i], &B = KEYS[i + 1];
  const float t = (h - A.h) / (B.h - A.h);
  const float night = h < 5.5f || h > 19.5f ? 1.f : h < 6.5f ? 6.5f - h : h > 18.5f ? h - 18.5f : 0.f;
  return {mix(A.skyTop, B.skyTop, t), mix(A.horizon, B.horizon, t), mix(A.sun, B.sun, t), mix(A.ambSky, B.ambSky, t), mix(A.ambGround, B.ambGround, t),
          A.sunI + (B.sunI - A.sunI) * t, A.ambI + (B.ambI - A.ambI) * t, std::fmin(1.f, night)};
}
/** Direção PARA o sol (leste de manhã, oeste à tarde); à noite, a "lua" fixa. */
inline Vector3 sunDirection(float hour) {
  const bool noite = hour < 6 || hour >= 19;
  const float elev = (noite ? 35.f : std::fmax(6.f, 72.f * std::sin(3.14159265f * (hour - 6.f) / 12.f))) * 0.0174533f;
  const float azim = (hour < 12 ? 80.f : -80.f) * 0.0174533f;
  const float phi = 1.5707963f - elev;
  return {std::sin(phi) * std::sin(azim), std::cos(phi), std::sin(phi) * std::cos(azim)};
}
inline Color toColor(Vector3 v) { auto c = [](float f) { return (unsigned char)(f < 0 ? 0 : f > 1 ? 255 : f * 255.f); }; return {c(v.x), c(v.y), c(v.z), 255}; }
}
