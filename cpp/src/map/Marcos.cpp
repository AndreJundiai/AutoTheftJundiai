#include "map/Marcos.hpp"
#include "raymath.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace {
constexpr Color BARRO{176, 92, 66, 255}, REJUNTE{150, 84, 62, 255}, ARGAMASSA{186, 170, 150, 255};
/** AJUSTE DA PONTE (m): alturas acima do chão. */
struct Ponte { float vao = 0.30f, flecha = 4.3f, topo = 6.0f, ponta = 4.6f, mureta = 0.55f, anel = 0.55f; };
constexpr Ponte PONTE{};
constexpr int FATIAS = 32;
struct Fatia { Vector2 e, d; float u, baixo, alto; }; // beirada esquerda e direita (x, z), posição ao longo, intradorso e tabuleiro
}

void Marcos::ponteTorta(Cenario::Dupla d, std::vector<float> &cv, std::vector<std::uint32_t> &ci, const std::vector<Tri::P> &c, float chao) {
  // eixo: os dois pontos mais distantes do contorno
  Tri::P A = c[0], B = c[0]; float maior = 0;
  for (const Tri::P &p : c) for (const Tri::P &q : c) if (const float l = std::hypot(p.x - q.x, p.z - q.z); l > maior) { maior = l; A = p; B = q; }
  if (maior < 5.f) return;
  const float ex = (B.x - A.x) / maior, ez = (B.z - A.z) / maior, nx = -ez, nz = ex, vao = std::min(maior * PONTE.vao, 5.2f);
  std::array<Fatia, FATIAS + 1> f; float antes0 = -1.f, antes1 = 1.f;
  for (int i = 0; i <= FATIAS; ++i) { // corta o contorno de través: a ponte acompanha a curva dele
    const float s = maior * std::clamp(float(i) / float(FATIAS), 0.015f, 0.985f); float v0 = 1e9f, v1 = -1e9f;
    for (std::size_t k = 0, n = c.size(); k < n; ++k) {
      const Tri::P &p = c[k], &q = c[(k + 1) % n]; const float sp = (p.x - A.x) * ex + (p.z - A.z) * ez, sq = (q.x - A.x) * ex + (q.z - A.z) * ez;
      if ((sp <= s) == (sq <= s)) continue;
      const float t = (s - sp) / (sq - sp), v = (p.x + (q.x - p.x) * t - A.x) * nx + (p.z + (q.z - p.z) * t - A.z) * nz; v0 = std::min(v0, v); v1 = std::max(v1, v);
    }
    if (v1 < v0) { v0 = antes0; v1 = antes1; }
    if (v1 - v0 < 2.4f) { const float m = (v0 + v1) * 0.5f; v0 = m - 1.2f; v1 = m + 1.2f; } // nas pontas o contorno afina
    antes0 = v0; antes1 = v1;
    const float u = s - maior * 0.5f, w = std::fabs(u) / (maior * 0.5f), x = A.x + ex * s, z = A.z + ez * s;
    f[std::size_t(i)] = {{x + nx * v0, z + nz * v0}, {x + nx * v1, z + nz * v1}, u,
                         std::fabs(u) < vao ? chao + PONTE.flecha * std::sqrt(std::max(0.f, 1.f - u * u / (vao * vao))) : chao - 1.5f, chao + PONTE.topo + (PONTE.ponta - PONTE.topo) * w * w};
  }
  const auto colide = [&](Vector3 a, Vector3 b, Vector3 cc, Vector3 dd) {
    const std::uint32_t k = std::uint32_t(cv.size() / 3); for (const Vector3 &q : {a, b, cc, dd}) cv.insert(cv.end(), {q.x, q.y, q.z});
    ci.insert(ci.end(), {k, k + 1, k + 2, k, k + 2, k + 3, k, k + 2, k + 1, k, k + 3, k + 2});
  };
  for (MeshData *m : {&d.perto, &d.longe}) {
    const bool det = m == &d.perto;
    for (int i = 0; i < FATIAS; ++i) {
      const Fatia &a = f[std::size_t(i)], &b = f[std::size_t(i) + 1]; const float meioX = (a.e.x + a.d.x + b.e.x + b.d.x) * 0.25f, meioZ = (a.e.y + a.d.y + b.e.y + b.d.y) * 0.25f;
      const Vector3 dentro{meioX, (a.baixo + a.alto) * 0.5f, meioZ}; const float ta = a.alto + PONTE.mureta, tb = b.alto + PONTE.mureta;
      for (const bool esq : {true, false}) {
        const Vector2 p = esq ? a.e : a.d, q = esq ? b.e : b.d; const Vector3 P0{p.x, a.baixo, p.y}, Q0{q.x, b.baixo, q.y}, Q1{q.x, tb, q.y}, P1{p.x, ta, p.y};
        // face de tijolo: u negativo = parede cega (sem janela); param alto = longe do rufo e do encardido do topo
        m->mat = Mat::TIJOLO; m->param = 60.f; const float ua = -80.f + a.u, ub = -80.f + b.u;
        const Vector2 t0{ua, a.baixo - chao}, t1{ub, b.baixo - chao}, t2{ub, tb - chao}, t3{ua, ta - chao};
        const Vector3 fora{meioX - p.x, 0, meioZ - p.y}, nn = Vector3CrossProduct(Vector3Subtract(Q0, P0), Vector3Subtract(P1, P0));
        if (Vector3DotProduct(nn, fora) < 0) m->quadUV(P0, Q0, Q1, P1, t0, t1, t2, t3, BARRO); else m->quadUV(P0, P1, Q1, Q0, t0, t3, t2, t1, BARRO);
        if (det || i % 2 == 0) colide(P0, Q0, Q1, P1);
        // rufo da mureta e anel do arco, um pouco para fora da face
        const float fx = -fora.x, fz = -fora.z, fl = std::max(0.01f, std::hypot(fx, fz)), sx = fx / fl, sz = fz / fl; m->mat = Mat::LISO; m->param = 0;
        const auto borda = [&](float ya0, float yb0, float ya1, float yb1, float sai, Color cor) {
          m->quadOut({p.x + sx * sai, ya0, p.y + sz * sai}, {q.x + sx * sai, yb0, q.y + sz * sai}, {q.x + sx * sai, yb1, q.y + sz * sai}, {p.x + sx * sai, ya1, p.y + sz * sai}, cor, dentro);
          m->quadOut({p.x + sx * sai, ya1, p.y + sz * sai}, {q.x + sx * sai, yb1, q.y + sz * sai}, {q.x - sx * 0.35f, yb1, q.y - sz * 0.35f}, {p.x - sx * 0.35f, ya1, p.y - sz * 0.35f}, cor, {dentro.x, ya0 - 3.f, dentro.z});
        };
        borda(ta - 0.10f, tb - 0.10f, ta + 0.04f, tb + 0.04f, 0.07f, ARGAMASSA);
        if (det) borda(a.alto - 0.16f, b.alto - 0.16f, a.alto, b.alto, 0.06f, REJUNTE);
        if (std::fabs(a.u) < vao && std::fabs(b.u) < vao) borda(a.baixo, b.baixo, a.baixo + PONTE.anel, b.baixo + PONTE.anel, 0.05f, i % 2 ? BARRO : REJUNTE); // aduelas
        // face de dentro da mureta
        m->mat = Mat::TIJOLO; m->param = 60.f;
        const Vector3 I0{p.x - sx * 0.35f, a.alto, p.y - sz * 0.35f}, J0{q.x - sx * 0.35f, b.alto, q.y - sz * 0.35f}, J1{J0.x, tb, J0.z}, I1{I0.x, ta, I0.z};
        const Vector2 h0{ua, 0.3f}, h1{ub, 0.3f}, h2{ub, 0.3f + PONTE.mureta}, h3{ua, 0.3f + PONTE.mureta};
        if (Vector3DotProduct(nn, fora) < 0) m->quadUV(I0, I1, J1, J0, h0, h3, h2, h1, BARRO); else m->quadUV(I0, J0, J1, I1, h0, h1, h2, h3, BARRO);
      }
      m->mat = Mat::LISO; m->param = 0;
      m->quadOut({a.e.x, a.alto, a.e.y}, {b.e.x, b.alto, b.e.y}, {b.d.x, b.alto, b.d.y}, {a.d.x, a.alto, a.d.y}, Color{142, 120, 98, 255}, {meioX, a.alto - 3.f, meioZ}); // tabuleiro
      m->quadOut({a.e.x, a.baixo, a.e.y}, {b.e.x, b.baixo, b.e.y}, {b.d.x, b.baixo, b.d.y}, {a.d.x, a.baixo, a.d.y}, REJUNTE, {meioX, std::max(a.baixo, b.baixo) + 3.f, meioZ}); // intradorso
      if (m == &d.perto) { colide({a.e.x, a.alto, a.e.y}, {b.e.x, b.alto, b.e.y}, {b.d.x, b.alto, b.d.y}, {a.d.x, a.alto, a.d.y}); colide({a.e.x, a.baixo, a.e.y}, {b.e.x, b.baixo, b.e.y}, {b.d.x, b.baixo, b.d.y}, {a.d.x, a.baixo, a.d.y}); }
    }
    for (const int k : {0, FATIAS}) { // fecha as duas pontas
      const Fatia &a = f[std::size_t(k)]; const float s = k ? 1.f : -1.f; m->mat = Mat::TIJOLO; m->param = 60.f; const float L = std::hypot(a.d.x - a.e.x, a.d.y - a.e.y), ta = a.alto + PONTE.mureta;
      const Vector3 p0{a.e.x, a.baixo, a.e.y}, p1{a.d.x, a.baixo, a.d.y}, p2{a.d.x, ta, a.d.y}, p3{a.e.x, ta, a.e.y}, nn = Vector3CrossProduct(Vector3Subtract(p1, p0), Vector3Subtract(p3, p0));
      const Vector2 t0{-80, a.baixo - chao}, t1{-80 + L, a.baixo - chao}, t2{-80 + L, ta - chao}, t3{-80, ta - chao};
      if ((nn.x * ex + nn.z * ez) * s > 0) m->quadUV(p0, p1, p2, p3, t0, t1, t2, t3, BARRO); else m->quadUV(p0, p3, p2, p1, t0, t3, t2, t1, BARRO);
      if (m == &d.perto) colide(p0, p1, p2, p3);
    }
    m->mat = Mat::LISO; m->param = 0;
  }
}

void Marcos::fileiraDeUva(Cenario::Dupla d, Vector3 a, Vector3 b, std::uint32_t semente) {
  const float L = std::hypot(b.x - a.x, b.z - a.z); if (L < 3.f) return;
  const float ex = (b.x - a.x) / L, ez = (b.z - a.z) / L, nx = -ez, nz = ex; const int n = std::max(1, int(L / 3.f));
  const auto P = [&](float s, float v, float h) { return Vector3{a.x + ex * s + nx * v, a.y + (b.y - a.y) * s / L + h, a.z + ez * s + nz * v}; };
  const auto sorte = [&](int i) { const std::uint32_t h = (semente + std::uint32_t(i) * 2654435761u) * 1597334677u; return float((h >> 12) & 1023u) / 1023.f; };
  for (MeshData *m : {&d.perto, &d.longe}) {
    const bool det = m == &d.perto;
    m->mat = Mat::VERDE; m->param = 0;
    for (int i = 0; i < n; ++i) { // folhagem: cada vão com altura e espessura um pouco diferentes
      const float s0 = L * float(i) / float(n), s1 = L * float(i + 1) / float(n), e = 0.26f + 0.12f * sorte(i), h0 = 0.95f + 0.15f * sorte(i + 40), h1 = 1.75f + 0.3f * sorte(i + 80);
      const Vector3 meio = P((s0 + s1) * 0.5f, 0, (h0 + h1) * 0.5f); const Color cor{static_cast<unsigned char>(150 + 50 * sorte(i + 7)), 214, 110, 255};
      const auto face = [&](Vector3 p, Vector3 q, Vector3 r, Vector3 t) {
        const Vector3 nn = Vector3CrossProduct(Vector3Subtract(q, p), Vector3Subtract(t, p)); const Vector2 u0{s0, 0}, u1{s1, 0}, u2{s1, h1 - h0}, u3{s0, h1 - h0};
        if (Vector3DotProduct(nn, Vector3Subtract(p, meio)) > 0) m->quadUV(p, q, r, t, u0, u1, u2, u3, cor); else m->quadUV(p, t, r, q, u0, u3, u2, u1, cor);
      };
      for (const float v : {-e, e}) face(P(s0, v, h0), P(s1, v, h0), P(s1, v * 0.7f, h1), P(s0, v * 0.7f, h1));
      face(P(s0, -e * 0.7f, h1), P(s1, -e * 0.7f, h1), P(s1, e * 0.7f, h1), P(s0, e * 0.7f, h1));
      if (det) { face(P(s0, -e, h0), P(s1, -e, h0), P(s1, e, h0), P(s0, e, h0)); face(P(s0, -e, h0), P(s0, e, h0), P(s0, e * 0.7f, h1), P(s0, -e * 0.7f, h1)); face(P(s1, -e, h0), P(s1, e, h0), P(s1, e * 0.7f, h1), P(s1, -e * 0.7f, h1)); }
    }
    if (!det) continue;
    m->mat = Mat::LISO; m->param = 0;
    const auto vara = [&](Vector3 p, float r, float h, Color cor) { const Vector3 c{p.x, p.y + h * 0.5f, p.z}; // mourão ou tronco: prisma de 4 lados
      for (int k = 0; k < 4; ++k) { const float g0 = float(k) * 1.5708f, g1 = g0 + 1.5708f; const Vector3 q0{p.x + std::cos(g0) * r, p.y - 0.3f, p.z + std::sin(g0) * r}, q1{p.x + std::cos(g1) * r, p.y - 0.3f, p.z + std::sin(g1) * r}; m->quadOut(q0, q1, {q1.x, p.y + h, q1.z}, {q0.x, p.y + h, q0.z}, cor, c); } };
    for (int i = 0; i <= n; ++i) vara(P(L * float(i) / float(n), 0, 0), 0.055f, i % 2 ? 1.0f : 2.0f, i % 2 ? Color{92, 70, 50, 255} : Color{128, 104, 78, 255}); // tronco da parreira, mourão
    for (int i = 0; i < n; ++i) for (const float v : {-0.36f, 0.36f}) { // cachos: dois cones de base comum
      if (sorte(i + 200 + int(v * 9.f)) < 0.25f) continue;
      const Vector3 c = P(L * (float(i) + 0.2f + 0.6f * sorte(i + 300)) / float(n), v, 1.02f); const Color uva = sorte(i + 400) < 0.3f ? Color{150, 176, 84, 255} : Color{88, 44, 104, 255};
      for (int k = 0; k < 4; ++k) { const float g0 = float(k) * 1.5708f, g1 = g0 + 1.5708f; const Vector3 q0{c.x + std::cos(g0) * 0.075f, c.y, c.z + std::sin(g0) * 0.075f}, q1{c.x + std::cos(g1) * 0.075f, c.y, c.z + std::sin(g1) * 0.075f};
        m->tri({c.x, c.y - 0.2f, c.z}, q0, q1, uva); m->tri({c.x, c.y + 0.06f, c.z}, q1, q0, uva); }
    }
  }
}
