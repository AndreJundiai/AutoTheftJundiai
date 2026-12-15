#include "render/Pintor.hpp"
#include <algorithm>
#include <cmath>

Pintor::Pintor(int lado) : n(lado), px(std::size_t(lado) * std::size_t(lado) * 4u), cob(std::size_t(lado) * std::size_t(lado), 0.f) {
  arestas.reserve(4096); xs.reserve(256);
}

void Pintor::limpar(Color c) {
  for (std::size_t i = 0, m = px.size(); i < m; i += 4) { px[i] = c.r; px[i + 1] = c.g; px[i + 2] = c.b; px[i + 3] = 255; }
}

void Pintor::misturar(int i, Color c, float a) {
  a *= float(c.a) / 255.f;
  if (a <= 0.003f) return;
  std::uint8_t *p = &px[std::size_t(i) * 4u];
  if (a >= 0.997f) { p[0] = c.r; p[1] = c.g; p[2] = c.b; return; }
  const float b = 1.f - a;
  p[0] = std::uint8_t(float(c.r) * a + float(p[0]) * b + 0.5f);
  p[1] = std::uint8_t(float(c.g) * a + float(p[1]) * b + 0.5f);
  p[2] = std::uint8_t(float(c.b) * a + float(p[2]) * b + 0.5f);
}

// ---------------------------------------------------------------------------------------------------------------
// Polígono (par-ímpar) com 4 sub-linhas por linha de pixel
// ---------------------------------------------------------------------------------------------------------------
void Pintor::poligono(const float *xy, const int *inicio, int nAneis, int nPontos, Color c) {
  arestas.clear();
  float ymin = 1e30f, ymax = -1e30f, xmin = 1e30f, xmax = -1e30f;
  for (int r = 0; r < nAneis; ++r) {
    const int a = inicio[r], b = r + 1 < nAneis ? inicio[r + 1] : nPontos;
    if (b - a < 3) continue;
    for (int i = a; i < b; ++i) {
      const int j = i + 1 < b ? i + 1 : a;
      const float x0 = xy[2 * i], y0 = xy[2 * i + 1], x1 = xy[2 * j], y1 = xy[2 * j + 1];
      ymin = std::min(ymin, y0); ymax = std::max(ymax, y0); xmin = std::min(xmin, x0); xmax = std::max(xmax, x0);
      if (y0 != y1) arestas.push_back({x0, y0, x1, y1});
    }
  }
  if (arestas.empty() || ymax < 0 || ymin >= float(n) || xmax < 0 || xmin >= float(n)) return;
  const int y0 = std::max(0, int(std::floor(ymin))), y1 = std::min(n - 1, int(std::ceil(ymax)));
  const int bx0 = std::max(0, int(std::floor(xmin))), bx1 = std::min(n - 1, int(std::ceil(xmax)));
  float *linhaCob = cob.data(); // usa a 1ª linha do buffer de cobertura
  constexpr int SUB = 4;
  for (int y = y0; y <= y1; ++y) {
    std::fill(linhaCob + bx0, linhaCob + bx1 + 1, 0.f);
    bool algo = false;
    for (int s = 0; s < SUB; ++s) {
      const float sy = float(y) + (float(s) + 0.5f) / float(SUB);
      xs.clear();
      for (const Aresta &e : arestas) {
        if ((e.y0 <= sy) == (e.y1 <= sy)) continue; // não cruza esta sub-linha
        xs.push_back(e.x0 + (sy - e.y0) * (e.x1 - e.x0) / (e.y1 - e.y0));
      }
      if (xs.size() < 2) continue;
      std::sort(xs.begin(), xs.end());
      for (std::size_t k = 0; k + 1 < xs.size(); k += 2) {
        float xa = std::max(xs[k], 0.f), xb = std::min(xs[k + 1], float(n));
        if (xb <= xa) continue;
        algo = true;
        const int ia = int(xa), ib = int(xb);
        constexpr float w = 1.f / float(SUB);
        if (ia == ib) { linhaCob[ia] += (xb - xa) * w; continue; }
        linhaCob[ia] += (float(ia + 1) - xa) * w;
        for (int x = ia + 1; x < ib && x < n; ++x) linhaCob[x] += w;
        if (ib < n) linhaCob[ib] += (xb - float(ib)) * w;
      }
    }
    if (!algo) continue;
    for (int x = bx0; x <= bx1; ++x) if (linhaCob[x] > 0.f) misturar(y * n + x, c, std::min(1.f, linhaCob[x]));
  }
  std::fill(linhaCob, linhaCob + n, 0.f);
}

// ---------------------------------------------------------------------------------------------------------------
// Polilinha grossa: cobertura pela distância ao segmento (pontas e juntas redondas), máximo por polilinha
// ---------------------------------------------------------------------------------------------------------------
void Pintor::linha(const float *xy, int nPts, float w, Color c) {
  if (nPts < 2) return;
  const float r = w * 0.5f, rr = r + 0.5f;
  int bx0 = n, by0 = n, bx1 = -1, by1 = -1;
  for (int i = 0; i + 1 < nPts; ++i) {
    const float ax = xy[2 * i], ay = xy[2 * i + 1], bx = xy[2 * i + 2], by = xy[2 * i + 3];
    const int x0 = std::max(0, int(std::floor(std::min(ax, bx) - rr))), x1 = std::min(n - 1, int(std::ceil(std::max(ax, bx) + rr)));
    const int y0 = std::max(0, int(std::floor(std::min(ay, by) - rr))), y1 = std::min(n - 1, int(std::ceil(std::max(ay, by) + rr)));
    if (x0 > x1 || y0 > y1) continue;
    bx0 = std::min(bx0, x0); by0 = std::min(by0, y0); bx1 = std::max(bx1, x1); by1 = std::max(by1, y1);
    const float dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
    const float inv = l2 > 1e-9f ? 1.f / l2 : 0.f;
    for (int y = y0; y <= y1; ++y) {
      const float py = float(y) + 0.5f;
      float *row = &cob[std::size_t(y) * std::size_t(n)];
      for (int x = x0; x <= x1; ++x) {
        const float qx = float(x) + 0.5f;
        float t = ((qx - ax) * dx + (py - ay) * dy) * inv;
        t = t < 0.f ? 0.f : t > 1.f ? 1.f : t;
        const float ex = ax + dx * t - qx, ey = ay + dy * t - py;
        const float d = std::sqrt(ex * ex + ey * ey);
        float k = r - d + 0.5f;
        if (k <= 0.f) continue;
        if (k > 1.f) k = 1.f;
        if (r < 0.5f) k *= r * 2.f; // linha mais fina que 1 pixel: fica mais clara em vez de sumir
        if (k > row[x]) row[x] = k;
      }
    }
  }
  for (int y = by0; y <= by1; ++y) {
    float *row = &cob[std::size_t(y) * std::size_t(n)];
    for (int x = bx0; x <= bx1; ++x) if (row[x] > 0.f) { misturar(y * n + x, c, row[x]); row[x] = 0.f; }
  }
}
