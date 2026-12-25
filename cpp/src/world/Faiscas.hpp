#pragma once
#include "raylib.h"
#include <array>
#include <cmath>
/** Faíscas da lata raspando e cacos da batida: pontos com gravidade, desenhados como riscos. Pool fixo, arrays por componente. */
class Faiscas {
public:
  static constexpr int N = 72;
  /** `n` faíscas em p, jogadas para trás do movimento (sentido v, m/s vel). `caco`: vidro e lataria em vez de brasa. */
  void soltar(Vector3 p, Vector3 v, float vel, int n, bool caco) {
    for (; n > 0; --n) {
      const auto i = std::size_t(prox); prox = (prox + 1) % N;
      const float k = vel * (0.25f + 0.35f * r());
      x[i] = p.x; y[i] = p.y; z[i] = p.z; brasa[i] = !caco; vida[i] = caco ? 0.9f + 0.5f * r() : 0.25f + 0.3f * r();
      vx[i] = v.x * k + (r() - 0.5f) * 3.f; vy[i] = 1.f + r() * 2.8f; vz[i] = v.z * k + (r() - 0.5f) * 3.f; chao[i] = p.y - 0.7f;
    }
  }
  void update(float dt) {
    for (std::size_t i = 0; i < std::size_t(N); ++i) if (vida[i] > 0) {
      vida[i] -= dt; vy[i] -= 9.81f * dt; x[i] += vx[i] * dt; y[i] += vy[i] * dt; z[i] += vz[i] * dt;
      if (y[i] < chao[i]) { y[i] = chao[i]; vy[i] *= -0.3f; vx[i] *= 0.5f; vz[i] *= 0.5f; }
    }
  }
  void desenhar() const {
    for (std::size_t i = 0; i < std::size_t(N); ++i) if (vida[i] > 0) {
      const float q = brasa[i] ? 0.035f : 0.02f;
      DrawLine3D({x[i], y[i], z[i]}, {x[i] - vx[i] * q, y[i] - vy[i] * q, z[i] - vz[i] * q}, brasa[i] ? Color{255, static_cast<unsigned char>(150 + 90 * std::fmin(1.f, vida[i] * 3)), 60, 255} : Color{200, 214, 220, 255});
    }
  }
private:
  float r() { semente = semente * 1664525u + 1013904223u; return float(semente >> 8) * (1.f / 16777216.f); }
  std::array<float, N> x{}, y{}, z{}, vx{}, vy{}, vz{}, vida{}, chao{}; std::array<bool, N> brasa{};
  int prox = 0; unsigned semente = 99;
};
