#pragma once
#include "raylib.h"
#include "render/MeshData.hpp"
#include "world/Moldura.hpp"
#include <cmath>
#include <cstdint>
#include <vector>
/**
 * OBRA: o que monta móveis e paredes de dentro (malha com material INTERIOR + colisão), usado pelos prédios abertos do mapa
 * (world/Interiores) e pelos ambientes que só existem enquanto o jogador está neles (world/Salas).
 */
inline Color escurecer(Color c, float k) { return Color{(unsigned char)(c.r * k), (unsigned char)(c.g * k), (unsigned char)(c.b * k), 255}; }
inline std::uint32_t hashU(std::uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }

/** Quem monta: malha (com material INTERIOR) + colisão + moldura. */
struct Obra {
  MeshData &m;
  std::vector<float> &cv;
  std::vector<std::uint32_t> &ci;
  const Moldura &f;
  float y0; // piso
  void colTri(Vector3 a, Vector3 b, Vector3 c) {
    const std::uint32_t k = std::uint32_t(cv.size() / 3);
    for (const Vector3 &q : {a, b, c}) cv.insert(cv.end(), {q.x, q.y, q.z});
    ci.insert(ci.end(), {k, k + 1, k + 2});
  }
  /** Caixa no salão: centro (u,v), meia-largura (hu,hv), de y0+ya a y0+yb. `col` = vira colisão. */
  void caixa(float u, float v, float hu, float hv, float ya, float yb, Color c, bool col = false) {
    const Vector3 q[8] = {f.p(u - hu, v - hv, y0 + ya), f.p(u + hu, v - hv, y0 + ya), f.p(u + hu, v + hv, y0 + ya), f.p(u - hu, v + hv, y0 + ya),
                          f.p(u - hu, v - hv, y0 + yb), f.p(u + hu, v - hv, y0 + yb), f.p(u + hu, v + hv, y0 + yb), f.p(u - hu, v + hv, y0 + yb)};
    const Vector3 cen = f.p(u, v, y0 + (ya + yb) * 0.5f);
    const int fc[5][4] = {{4, 5, 6, 7}, {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}}; // topo e 4 lados (o fundo nunca aparece)
    for (const auto &k : fc) {
      m.quadOut(q[k[0]], q[k[1]], q[k[2]], q[k[3]], c, cen, false);
      if (col) { colTri(q[k[0]], q[k[1]], q[k[2]]); colTri(q[k[0]], q[k[2]], q[k[3]]); }
    }
  }
  /** Peça torneada (bola, pino, cone): `n` anéis {raio, altura, cor} de baixo para cima, em `seg` gomos. */
  struct Anel { float r, y; Color c; };
  void torno(float u, float v, const Anel *a, int n, int seg) {
    for (int i = 0; i + 1 < n; ++i) for (int k = 0; k < seg; ++k) {
      const float t0 = 6.2831853f * float(k) / float(seg), t1 = 6.2831853f * float(k + 1) / float(seg); const auto q = [&](const Anel &x, float t) { const float r = x.r > 1e-3f ? x.r : 1e-3f; return f.p(u + r * std::cos(t), v + r * std::sin(t), y0 + x.y); };
      m.quadOut(q(a[i], t0), q(a[i], t1), q(a[i + 1], t1), q(a[i + 1], t0), a[i].c, f.p(u, v, y0 + (a[i].y + a[i + 1].y) * 0.5f), false);
    }
  }
  void esfera(float u, float v, float y, float r, Color c, int seg = 10) { Anel a[7]; for (int i = 0; i < 7; ++i) { const float t = 3.1415927f * float(i) / 6.f; a[i] = {r * std::sin(t), y - r * std::cos(t), c}; } torno(u, v, a, 7, seg); }
  /** Retângulo vertical virado para +u (lado = +1) ou −u (−1), no plano u = u0: produtos nas prateleiras. */
  void faceU(float u0, float lado, float va, float vb, float ya, float yb, Color c) {
    const Vector3 a = f.p(u0, va, y0 + ya), b = f.p(u0, vb, y0 + ya), cc = f.p(u0, vb, y0 + yb), d = f.p(u0, va, y0 + yb);
    m.quadOut(a, b, cc, d, c, f.p(u0 - lado, (va + vb) * 0.5f, y0 + (ya + yb) * 0.5f), false);
  }
  /** Retângulo vertical virado para −v (para a porta), no plano v = v0. */
  void faceV(float v0, float lado, float ua, float ub, float ya, float yb, Color c) {
    const Vector3 a = f.p(ua, v0, y0 + ya), b = f.p(ub, v0, y0 + ya), cc = f.p(ub, v0, y0 + yb), d = f.p(ua, v0, y0 + yb);
    m.quadOut(a, b, cc, d, c, f.p((ua + ub) * 0.5f, v0 - lado, y0 + (ya + yb) * 0.5f), false);
  }
};

/** Leito com cabeceira na parede `up`, saindo no sentido `s`. */
inline void leito(Obra &o, float up, float s, float v, Color colcha, bool grade) {
  o.caixa(up + s * 1.05f, v, 1.0f, 0.46f, 0.18f, 0.5f, Color{228, 230, 230, 255}, true); o.caixa(up + s * 1.3f, v, 0.74f, 0.48f, 0.5f, 0.56f, colcha);
  o.caixa(up + s * 0.35f, v, 0.22f, 0.32f, 0.5f, 0.62f, Color{250, 250, 248, 255}); o.caixa(up + s * 0.05f, v, 0.04f, 0.48f, 0.18f, 1.05f, grade ? Color{170, 178, 182, 255} : Color{110, 76, 48, 255});
}
