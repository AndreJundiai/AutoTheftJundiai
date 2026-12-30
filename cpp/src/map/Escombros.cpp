#include "map/Escombros.hpp"
#include "raymath.h"
#include <algorithm>
#include <cmath>

namespace {
struct Sorte { std::uint64_t s; float operator()() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return float(s >> 40) / 16777216.f; } };
Color tom(Color c, float k) { const auto f = [&](unsigned char v) { return (unsigned char)(std::clamp(float(v) * k, 0.f, 255.f)); }; return {f(c.r), f(c.g), f(c.b), 255}; }

/** Caixa solta: centro, eixos já girados e meias medidas. */
void caixa(MeshData &M, Vector3 c, Vector3 ex, Vector3 ey, Vector3 ez, float hx, float hy, float hz, Color cor, std::vector<float> *cv, std::vector<std::uint32_t> *ci) {
  const auto p = [&](float a, float b, float d) { return Vector3Add(c, Vector3Add(Vector3Scale(ex, a * hx), Vector3Add(Vector3Scale(ey, b * hy), Vector3Scale(ez, d * hz)))); };
  const Vector3 q[8] = {p(-1, -1, -1), p(1, -1, -1), p(1, -1, 1), p(-1, -1, 1), p(-1, 1, -1), p(1, 1, -1), p(1, 1, 1), p(-1, 1, 1)};
  static constexpr int F[6][4] = {{4, 7, 6, 5}, {0, 1, 2, 3}, {0, 4, 5, 1}, {1, 5, 6, 2}, {2, 6, 7, 3}, {3, 7, 4, 0}};
  for (int f = 0; f < 6; ++f) {
    const float a = f < 2 ? hx * 2 : f % 2 ? hz * 2 : hx * 2, b = f < 2 ? hz * 2 : hy * 2; const Vector3 &A = q[F[f][0]], &B = q[F[f][1]], &C = q[F[f][2]], &D = q[F[f][3]]; const Color k = tom(cor, f == 0 ? 1.f : f == 1 ? 0.55f : 0.82f);
    M.triUV(A, B, C, {0, 0}, {0, b}, {a, b}, k); M.triUV(A, C, D, {0, 0}, {a, b}, {a, 0}, k);
    if (cv) { const auto i = std::uint32_t(cv->size() / 3); for (const Vector3 &v : {A, B, C, D}) cv->insert(cv->end(), {v.x, v.y, v.z}); ci->insert(ci->end(), {i, i + 1, i + 2, i, i + 2, i + 3}); }
  }
}
}

bool Escombros::dentro(const std::vector<Tri::P> &p, float x, float z) {
  bool d = false; for (std::size_t i = 0, n = p.size(), j = n - 1; i < n; j = i++) if ((p[i].z > z) != (p[j].z > z) && x < (p[j].x - p[i].x) * (z - p[i].z) / (p[j].z - p[i].z) + p[i].x) d = !d; return d;
}
Vector2 Escombros::pontoDentro(const std::vector<Tri::P> &p) {
  float x = 0, z = 0; for (const Tri::P &q : p) { x += q.x; z += q.z; } x /= float(p.size()); z /= float(p.size()); if (dentro(p, x, z)) return {x, z};
  std::vector<std::uint32_t> t; float melhor = 0; if (Tri::earcut(p, t)) for (std::size_t i = 0; i + 2 < t.size(); i += 3) { const Tri::P &a = p[t[i]], &b = p[t[i + 1]], &c = p[t[i + 2]]; const float A = std::fabs((b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x)); if (A > melhor) { melhor = A; x = (a.x + b.x + c.x) / 3.f; z = (a.z + b.z + c.z) / 3.f; } }
  return {x, z};
}

void Escombros::montar(MeshData &M, std::vector<float> &cv, std::vector<std::uint32_t> &ci, const std::vector<Vector3> &pts, const std::vector<Tri::P> &poly, float altura, int andares, Color parede, std::uint64_t semente) {
  Sorte r{semente * 2654435761ull + 88172645463325252ull}; for (int i = 0; i < 4; ++i) r();
  const std::size_t n = pts.size(); const float area = std::fabs(Tri::area(poly)); static const Color CONCRETO{128, 122, 114, 255}, TIJOLO{150, 88, 64, 255}, CINZA{66, 62, 58, 255};
  float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f, chao = 0; for (const Vector3 &p : pts) { x0 = std::min(x0, p.x); z0 = std::min(z0, p.z); x1 = std::max(x1, p.x); z1 = std::max(z1, p.z); chao += p.y / float(n); }
  const auto solo = [&](float x, float z) { float s = 0, y = 0; for (const Vector3 &p : pts) { const float w = 1.f / (0.5f + (p.x - x) * (p.x - x) + (p.z - z) * (p.z - z)); s += w; y += w * p.y; } return y / s; }; // o chão entre os cantos
  M.mat = Mat::LAJE; M.param = 0;
  std::vector<std::uint32_t> t; if (Tri::earcut(poly, t)) for (std::size_t i = 0; i + 2 < t.size(); i += 3) { // piso queimado
    const Vector3 a{pts[t[i]].x, pts[t[i]].y + 0.12f, pts[t[i]].z}, b{pts[t[i + 1]].x, pts[t[i + 1]].y + 0.12f, pts[t[i + 1]].z}, c{pts[t[i + 2]].x, pts[t[i + 2]].y + 0.12f, pts[t[i + 2]].z}; M.triUV(a, c, b, {a.x, a.z}, {c.x, c.z}, {b.x, b.z}, CINZA); }
  // tocos de parede: módulos de ~1,5 m com altura que sobe e desce ao longo do contorno
  const float alto = std::min(altura * 0.75f, 2.2f + 0.7f * float(std::min(andares, 5)));
  for (std::size_t i = 0; i < n; ++i) {
    const Vector3 &a = pts[i], &b = pts[(i + 1) % n]; const float L = std::hypot(b.x - a.x, b.z - a.z); if (L < 0.4f) continue; const Vector3 e{(b.x - a.x) / L, 0, (b.z - a.z) / L}, d{e.z, 0, -e.x}; const int k = std::max(1, int(L / 1.5f)); float h = alto * (0.25f + 0.6f * r());
    for (int s = 0; s < k; ++s) {
      h = std::clamp(h + (r() - 0.52f) * alto * 0.6f, 0.15f, alto); if (r() < 0.14f) continue; const float u = (float(s) + 0.5f) / float(k), y = a.y + (b.y - a.y) * u; const float meia = L / float(k) * 0.5f;
      caixa(M, {a.x + (b.x - a.x) * u + d.x * 0.12f, y + h * 0.5f - 0.3f, a.z + (b.z - a.z) * u + d.z * 0.12f}, e, {0, 1, 0}, d, meia, h * 0.5f + 0.3f, 0.12f, r() < 0.35f ? TIJOLO : tom(parede, 0.55f + 0.25f * r()), &cv, &ci);
    }
  }
  // montes de entulho: mais altos no meio dos prédios maiores
  const int pedacos = std::clamp(int(area / 5.f), 10, 110), lajes = std::clamp(int(area / 45.f), 1, 10); const float monte = std::min(3.2f, 0.5f + 0.28f * float(andares)); const float mx = (x0 + x1) * 0.5f, mz = (z0 + z1) * 0.5f, raio = std::max(x1 - x0, z1 - z0) * 0.55f;
  const auto sorteia = [&](float &x, float &z) { for (int k = 0; k < 24; ++k) { x = x0 + (x1 - x0) * r(); z = z0 + (z1 - z0) * r(); if (dentro(poly, x, z)) return true; } return false; };
  const auto sobe = [&](float x, float z) { const float q = std::clamp(1.f - std::hypot(x - mx, z - mz) / raio, 0.f, 1.f); return solo(x, z) + monte * q * (0.4f + 0.6f * r()); };
  const auto eixos = [&](float inclina, Vector3 &ex, Vector3 &ey, Vector3 &ez) { const Quaternion q = QuaternionFromEuler((r() - 0.5f) * inclina, r() * 6.283f, (r() - 0.5f) * inclina); ex = Vector3RotateByQuaternion({1, 0, 0}, q); ey = Vector3RotateByQuaternion({0, 1, 0}, q); ez = Vector3RotateByQuaternion({0, 0, 1}, q); };
  Vector3 ex, ey, ez; float x, z;
  for (int k = 0; k < lajes; ++k) if (sorteia(x, z)) { eixos(1.1f, ex, ey, ez); caixa(M, {x, sobe(x, z) + 0.35f, z}, ex, ey, ez, 0.9f + 1.3f * r(), 0.1f, 0.7f + 0.9f * r(), tom(CONCRETO, 0.75f + 0.4f * r()), &cv, &ci); }
  for (int k = 0; k < pedacos; ++k) if (sorteia(x, z)) { eixos(2.4f, ex, ey, ez); const float g = 0.14f + 0.55f * r() * r(); const bool grande = g > 0.42f; caixa(M, {x, sobe(x, z) + g * 0.4f, z}, ex, ey, ez, g, g * (0.4f + 0.4f * r()), g * (0.6f + 0.5f * r()), r() < 0.4f ? tom(TIJOLO, 0.7f + 0.5f * r()) : tom(CONCRETO, 0.6f + 0.6f * r()), grande ? &cv : nullptr, grande ? &ci : nullptr); }
  M.mat = Mat::LISO; M.param = 0; (void)chao;
}
