#pragma once
#include <cstdint>
#include <vector>
/**
 * Triangulação de polígono simples por "corte de orelhas" (ear clipping), O(n²) — os contornos de prédio e
 * de parque têm poucas dezenas de pontos. Entrada: pontos (x, z) sem repetir o primeiro no fim.
 * Saída: índices de triângulos (3 por triângulo). Retorna false se não conseguir (polígono degenerado).
 */
namespace Tri {
struct P { float x, z; };
inline float cross(const P &a, const P &b, const P &c) { return (b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x); }
inline float area(const std::vector<P> &v) { float s = 0; for (std::size_t i = 0, n = v.size(); i < n; ++i) { const P &a = v[i], &b = v[(i + 1) % n]; s += a.x * b.z - b.x * a.z; } return s * 0.5f; }
inline bool inside(const P &p, const P &a, const P &b, const P &c) { return cross(a, b, p) >= 0 && cross(b, c, p) >= 0 && cross(c, a, p) >= 0; }
inline bool earcut(const std::vector<P> &v, std::vector<std::uint32_t> &out) {
  const std::size_t n = v.size();
  if (n < 3) return false;
  std::vector<std::uint32_t> idx(n);
  const bool ccw = area(v) > 0;
  for (std::size_t i = 0; i < n; ++i) idx[i] = std::uint32_t(ccw ? i : n - 1 - i);
  std::size_t guard = 0;
  while (idx.size() > 3 && guard++ < n * n) {
    bool cut = false;
    for (std::size_t i = 0, m = idx.size(); i < m; ++i) {
      const P &a = v[idx[(i + m - 1) % m]], &b = v[idx[i]], &c = v[idx[(i + 1) % m]];
      if (cross(a, b, c) <= 1e-6f) continue; // vértice côncavo
      bool empty = true;
      for (std::size_t k = 0; k < m && empty; ++k) {
        const std::uint32_t q = idx[k];
        if (q == idx[(i + m - 1) % m] || q == idx[i] || q == idx[(i + 1) % m]) continue;
        if (inside(v[q], a, b, c)) empty = false;
      }
      if (!empty) continue;
      out.insert(out.end(), {idx[(i + m - 1) % m], idx[i], idx[(i + 1) % m]});
      idx.erase(idx.begin() + std::ptrdiff_t(i));
      cut = true;
      break;
    }
    if (!cut) return false;
  }
  if (idx.size() == 3) out.insert(out.end(), {idx[0], idx[1], idx[2]});
  return true;
}
}
