#pragma once
#include "raylib.h"
#include <cmath>
/** Moldura do salão: origem no meio da porta, u ao longo da fachada, v para dentro. */
struct Moldura {
  float ox, oz, ex, ez, ix, iz;
  Vector3 p(float u, float v, float y) const { return {ox + ex * u + ix * v, y, oz + ez * u + iz * v}; }
  float yaw(float du, float dv) const { const float dx = ex * du + ix * dv, dz = ez * du + iz * dv; return std::atan2(dx, dz); }
};
