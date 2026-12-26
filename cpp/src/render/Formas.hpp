#pragma once
#include "render/MeshData.hpp"
#include "raymath.h"
#include <cmath>
/** Formas simples feitas em código, usadas pelos animais (world/Bichos e world/Pets). */
namespace Formas {
/** Elipsoide com raios (rx, ry, rz) e ponta puxada em z (focinho): 5 anéis de 7 lados. */
inline void bola(MeshData &m, Vector3 c, float rx, float ry, float rz, Color cor, float barriga = 0.75f) {
  constexpr int A = 5, G = 7; Vector3 P[A + 1][G], N[A + 1][G];
  for (int a = 0; a <= A; ++a) for (int g = 0; g < G; ++g) {
    const float t = PI * float(a) / A, f = 2 * PI * float(g) / G; const Vector3 u{std::sin(t) * std::cos(f), std::cos(t), std::sin(t) * std::sin(f)};
    P[a][g] = {c.x + u.x * rx, c.y + u.y * ry, c.z + u.z * rz}; N[a][g] = Vector3Normalize({u.x / rx, u.y / ry, u.z / rz});
  }
  const auto k = [&](const Vector3 &n) { const float s = n.y < -0.2f ? barriga : 1.f; return Color{(unsigned char)(float(cor.r) * s), (unsigned char)(float(cor.g) * s), (unsigned char)(float(cor.b) * s), 255}; };
  const auto T = [&](Vector3 p0, Vector3 n0, Vector3 p1, Vector3 n1, Vector3 p2, Vector3 n2) { const Vector3 p[3] = {p0, p1, p2}, n[3] = {n0, n1, n2}; const Color cc[3] = {k(n0), k(n1), k(n2)}; const float v[3] = {}; m.triN(p, n, cc, v); };
  for (int a = 0; a < A; ++a) for (int g = 0; g < G; ++g) {
    const int h = (g + 1) % G;
    if (a > 0) T(P[a][g], N[a][g], P[a][h], N[a][h], P[a + 1][g], N[a + 1][g]);
    if (a + 1 < A) T(P[a][h], N[a][h], P[a + 1][h], N[a + 1][h], P[a + 1][g], N[a + 1][g]);
    else if (a == 0) T(P[0][0], N[0][0], P[1][h], N[1][h], P[1][g], N[1][g]);
  }
}
}
