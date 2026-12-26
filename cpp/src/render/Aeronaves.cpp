#include "render/Aeronaves.hpp"
#include "raymath.h"
#include "render/MeshData.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <vector>

namespace {
constexpr int CORES = 3; Mesh corpo[Aeronaves::N_TIPOS][CORES]{}, helice{}, rotor{}, ponto{}; Material mat{}; bool ok = false;
constexpr Color BRANCO{238, 240, 242, 255}, VIDRO{34, 48, 62, 255}, CINZA{128, 134, 142, 255}, PNEU{30, 30, 32, 255}, FAIXA[CORES] = {{206, 74, 46, 255}, {34, 92, 158, 255}, {42, 128, 88, 255}};

struct Anel { float z, y, w, h; };
/** Casco redondo que passa pelos anéis; `pinta(z, ângulo)` dá a cor (0 = lado, π/2 = teto). */
template <class F> void casco(MeshData &m, const std::vector<Anel> &A, F &&pinta) {
  constexpr int G = 16; const auto P = [&](std::size_t i, int g) { const float a = 2 * PI * float(g) / G; return Vector3{A[i].w * std::cos(a), A[i].y + A[i].h * std::sin(a), A[i].z}; };
  const auto N = [&](std::size_t i, int g) { const float a = 2 * PI * float(g) / G; const std::size_t e = i ? i - 1 : 0, d = std::min(i + 1, A.size() - 1); const float dz = A[d].z - A[e].z, dr = (A[d].w + A[d].h - A[e].w - A[e].h) * 0.5f; return Vector3Normalize({std::cos(a) / std::max(0.05f, A[i].w) * A[i].h, std::sin(a), dz != 0 ? -dr / dz : 0}); };
  for (std::size_t i = 0; i + 1 < A.size(); ++i) for (int g = 0; g < G; ++g) { // de trás para a frente
    const Vector3 a = P(i, g), b = P(i, g + 1), c = P(i + 1, g + 1), d = P(i + 1, g), na = N(i, g), nb = N(i, g + 1), nc = N(i + 1, g + 1), nd = N(i + 1, g); const Color k = pinta((A[i].z + A[i + 1].z) * 0.5f, 2 * PI * (float(g) + 0.5f) / G);
    const Color cc[3] = {k, k, k}; const float v[3] = {0, 0, 0}; const Vector3 p1[3] = {a, c, b}, n1[3] = {na, nc, nb}, p2[3] = {a, d, c}, n2[3] = {na, nd, nc}; m.triN(p1, n1, cc, v); m.triN(p2, n2, cc, v);
  }
}
/** Superfície reta com espessura entre duas cordas (asa, leme): cada corda é {centro, meia corda em z}; `esp`: meia espessura no eixo `e`. */
void asa(MeshData &m, Vector3 a, float ca, Vector3 b, float cb, float ea, float eb, bool vertical, Color c) {
  const auto pt = [&](Vector3 p, float dz, float t) { return vertical ? Vector3{p.x + t, p.y, p.z + dz} : Vector3{p.x, p.y + t, p.z + dz}; }; const Vector3 meio = Vector3Scale(Vector3Add(a, b), 0.5f);
  const Vector3 A[4] = {pt(a, ca, 0), pt(a, ca * 0.2f, ea), pt(a, -ca, 0), pt(a, ca * 0.2f, -ea)}, B[4] = {pt(b, cb, 0), pt(b, cb * 0.2f, eb), pt(b, -cb, 0), pt(b, cb * 0.2f, -eb)};
  for (int k = 0; k < 4; ++k) { const int n = (k + 1) % 4; m.quadOut(A[k], A[n], B[n], B[k], c, meio); } m.quadOut(B[0], B[1], B[2], B[3], c, a); m.quadOut(A[0], A[1], A[2], A[3], c, b);
}
void caixa(MeshData &m, Vector3 c, Vector3 h, Color k) {
  const Vector3 q[8] = {{c.x - h.x, c.y - h.y, c.z - h.z}, {c.x + h.x, c.y - h.y, c.z - h.z}, {c.x + h.x, c.y - h.y, c.z + h.z}, {c.x - h.x, c.y - h.y, c.z + h.z}, {c.x - h.x, c.y + h.y, c.z - h.z}, {c.x + h.x, c.y + h.y, c.z - h.z}, {c.x + h.x, c.y + h.y, c.z + h.z}, {c.x - h.x, c.y + h.y, c.z + h.z}};
  constexpr int F[6][4] = {{4, 5, 6, 7}, {0, 1, 2, 3}, {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}}; for (const auto &f : F) m.quadOut(q[f[0]], q[f[1]], q[f[2]], q[f[3]], k, c);
}
void roda(MeshData &m, float x, float z, float r) { constexpr int G = 10; for (int g = 0; g < G; ++g) { const float a = 2 * PI * float(g) / G, b = 2 * PI * float(g + 1) / G; const Vector3 p{x, r + r * std::sin(a), z + r * std::cos(a)}, q{x, r + r * std::sin(b), z + r * std::cos(b)}, e{0.4f * r, 0, 0}, c{x, r, z};
    m.quadOut(Vector3Add(p, e), Vector3Add(q, e), Vector3Subtract(q, e), Vector3Subtract(p, e), PNEU, c); for (const float s : {-1.f, 1.f}) { const Vector3 o{x + s * 0.4f * r, r, z}, u = Vector3Add(p, Vector3Scale(e, s)), v = Vector3Add(q, Vector3Scale(e, s)); if (s > 0) m.tri(o, v, u, CINZA); else m.tri(o, u, v, CINZA); } } }

void monomotor(MeshData &m, Color f) { // asa alta, trem fixo
  casco(m, {{-4.6f, 1.75f, 0.06f, 0.10f}, {-3.2f, 1.68f, 0.26f, 0.34f}, {-1.4f, 1.62f, 0.50f, 0.60f}, {-0.6f, 1.62f, 0.57f, 0.74f}, {0.5f, 1.60f, 0.58f, 0.76f}, {1.15f, 1.48f, 0.56f, 0.58f}, {2.1f, 1.42f, 0.48f, 0.44f}, {2.7f, 1.40f, 0.30f, 0.30f}, {2.95f, 1.40f, 0.10f, 0.10f}},
        [&](float z, float a) { const float s = std::sin(a); if (z > -1.2f && z < 1.1f && s > 0.10f && s < 0.86f) return VIDRO; if (s < 0.12f && s > -0.35f) return f; return s < -0.7f ? Color{206, 208, 212, 255} : BRANCO; });
  for (const float s : {-1.f, 1.f}) { asa(m, {0.3f * s, 2.36f, 0.35f}, 0.80f, {5.5f * s, 2.48f, 0.25f}, 0.55f, 0.11f, 0.05f, false, BRANCO); asa(m, {4.6f * s, 2.462f, 0.27f}, 0.60f, {5.52f * s, 2.482f, 0.25f}, 0.56f, 0.07f, 0.055f, false, f);
    asa(m, {0.5f * s, 1.05f, 0.35f}, 0.09f, {2.6f * s, 2.36f, 0.3f}, 0.08f, 0.03f, 0.03f, false, CINZA); asa(m, {0.1f * s, 1.80f, -4.1f}, 0.50f, {1.75f * s, 1.84f, -4.2f}, 0.34f, 0.05f, 0.03f, false, BRANCO);
    asa(m, {0.4f * s, 1.0f, 0.1f}, 0.08f, {1.2f * s, 0.32f, 0.1f}, 0.06f, 0.04f, 0.03f, false, CINZA); roda(m, 1.22f * s, 0.1f, 0.27f); }
  asa(m, {0, 1.8f, -3.9f}, 0.75f, {0, 3.0f, -4.45f}, 0.36f, 0.06f, 0.04f, true, f); caixa(m, {0, 0.62f, 2.0f}, {0.05f, 0.45f, 0.05f}, CINZA); roda(m, 0, 2.05f, 0.23f);
}
void bimotor(MeshData &m, Color f) { // passageiros: asa baixa, cauda em T
  casco(m, {{-9.6f, 3.0f, 0.10f, 0.14f}, {-7.2f, 2.72f, 0.55f, 0.62f}, {-4.6f, 2.45f, 1.02f, 1.08f}, {-3.8f, 2.4f, 1.12f, 1.16f}, {-2.f, 2.4f, 1.15f, 1.18f}, {0, 2.4f, 1.15f, 1.18f}, {2, 2.4f, 1.15f, 1.18f}, {4, 2.4f, 1.15f, 1.18f}, {5.4f, 2.38f, 1.10f, 1.12f}, {6.4f, 2.26f, 0.92f, 0.92f}, {7.4f, 2.08f, 0.55f, 0.56f}, {8.0f, 1.98f, 0.12f, 0.14f}},
        [&](float z, float a) { const float s = std::sin(a); if (z > 5.4f && z < 6.5f && s > 0.25f && s < 0.95f) return VIDRO; if (s < 0.02f && s > -0.38f) return f; return s < -0.75f ? Color{200, 203, 208, 255} : BRANCO; });
  for (const float s : {-1.f, 1.f}) { for (int k = 0; k < 9; ++k) caixa(m, {1.10f * s, 2.78f, 4.6f - float(k) * 0.95f}, {0.045f, 0.17f, 0.14f}, VIDRO); // janelas
    asa(m, {0.7f * s, 1.55f, 0.3f}, 1.35f, {9.f * s, 2.05f, -0.4f}, 0.60f, 0.17f, 0.06f, false, Color{222, 225, 229, 255}); asa(m, {8.9f * s, 2.04f, -0.4f}, 0.60f, {9.3f * s, 2.75f, -0.7f}, 0.30f, 0.05f, 0.03f, false, f);
    std::vector<Anel> N{{-1.6f, 1.95f, 0.10f, 0.12f}, {-0.6f, 1.95f, 0.36f, 0.38f}, {1.4f, 1.95f, 0.42f, 0.46f}, {2.3f, 1.98f, 0.34f, 0.36f}, {2.65f, 1.98f, 0.12f, 0.12f}}; const std::size_t v0 = m.verts(); casco(m, N, [&](float, float a) { return std::fabs(std::sin(a)) < 0.4f ? f : BRANCO; }); for (std::size_t i = v0; i < m.verts(); ++i) m.pos[i * 3] += 3.1f * s;
    asa(m, {0.f, 5.55f, -9.2f}, 0.75f, {3.2f * s, 5.6f, -9.5f}, 0.42f, 0.07f, 0.04f, false, BRANCO); caixa(m, {3.1f * s, 1.0f, 0.2f}, {0.08f, 0.65f, 0.08f}, CINZA); for (const float d : {-0.2f, 0.2f}) roda(m, 3.1f * s + d, 0.2f, 0.40f); }
  asa(m, {0, 3.0f, -8.2f}, 1.35f, {0, 5.6f, -9.1f}, 0.85f, 0.12f, 0.09f, true, f); caixa(m, {0, 0.95f, 6.0f}, {0.07f, 0.6f, 0.07f}, CINZA); for (const float d : {-0.14f, 0.14f}) roda(m, d, 6.0f, 0.30f);
}
void helicoptero(MeshData &m, Color f) {
  casco(m, {{-1.7f, 1.75f, 0.30f, 0.36f}, {-1.1f, 1.65f, 0.72f, 0.78f}, {-0.3f, 1.58f, 0.92f, 0.98f}, {0.6f, 1.52f, 0.95f, 0.98f}, {1.3f, 1.42f, 0.86f, 0.84f}, {1.95f, 1.28f, 0.60f, 0.58f}, {2.35f, 1.18f, 0.16f, 0.18f}},
        [&](float z, float a) { const float s = std::sin(a); if (z > -0.7f && s > -0.05f && s < 0.93f) return VIDRO; if (s < -0.05f && s > -0.55f) return f; return BRANCO; });
  casco(m, {{-6.4f, 2.15f, 0.07f, 0.08f}, {-4.f, 2.05f, 0.14f, 0.16f}, {-1.5f, 1.85f, 0.26f, 0.32f}}, [&](float z, float) { return z < -4.f ? f : BRANCO; });
  casco(m, {{-1.2f, 2.65f, 0.10f, 0.12f}, {-0.5f, 2.68f, 0.38f, 0.30f}, {0.5f, 2.64f, 0.34f, 0.26f}, {0.95f, 2.5f, 0.10f, 0.10f}}, [&](float, float) { return BRANCO; });
  asa(m, {0, 2.1f, -6.1f}, 0.35f, {0, 3.1f, -6.6f}, 0.20f, 0.05f, 0.03f, true, f); asa(m, {0, 1.9f, -6.2f}, 0.25f, {0, 1.45f, -6.45f}, 0.14f, 0.04f, 0.03f, true, f); caixa(m, {0, 2.98f, 0}, {0.06f, 0.22f, 0.06f}, CINZA);
  for (const float s : {-1.f, 1.f}) { asa(m, {0.05f * s, 2.1f, -4.9f}, 0.2f, {0.95f * s, 2.12f, -4.95f}, 0.15f, 0.03f, 0.02f, false, BRANCO); caixa(m, {1.0f * s, 0.06f, 0.2f}, {0.05f, 0.05f, 1.75f}, CINZA); for (const float z : {-0.6f, 1.0f}) asa(m, {0.6f * s, 0.75f, z}, 0.05f, {1.0f * s, 0.08f, z}, 0.05f, 0.03f, 0.03f, false, CINZA); }
}
}

namespace Aeronaves {
Medida medida(int t) { constexpr Medida M[N_TIPOS] = {{7.6f, 11.f, 1.6f}, {17.6f, 18.6f, 2.4f}, {9.f, 8.6f, 1.6f}}; return M[t]; }
bool pronto() { return ok; }
void criar(const Shader &mundo) {
  if (ok) return;
  mat = LoadMaterialDefault(); mat.shader = mundo; void (*const FAZ[N_TIPOS])(MeshData &, Color) = {monomotor, bimotor, helicoptero};
  for (int t = 0; t < N_TIPOS; ++t) for (int c = 0; c < CORES; ++c) { MeshData m; m.param = -1; FAZ[t](m, FAIXA[c]); m.indexar(); corpo[t][c] = m.upload(); }
  MeshData h; h.param = -1; for (const float s : {-1.f, 1.f}) asa(h, {0, 0.08f * s, 0}, 0.05f, {0, 0.95f * s, 0}, 0.03f, 0.08f, 0.05f, true, Color{50, 52, 56, 255}); caixa(h, {0, 0, 0.05f}, {0.09f, 0.09f, 0.12f}, CINZA); helice = h.upload();
  MeshData r; r.param = -1; for (const float s : {-1.f, 1.f}) asa(r, {0.15f * s, 0, 0}, 0.12f, {4.3f * s, 0.05f, 0}, 0.09f, 0.03f, 0.02f, false, Color{50, 52, 56, 255}); rotor = r.upload();
  MeshData p; p.mat = Mat::LUZ_INTERIOR; caixa(p, {0, 0, 0}, {1, 1, 1}, WHITE); ponto = p.upload(); ok = true;
}
void descarregar() { if (!ok) return; for (auto &t : corpo) for (Mesh &m : t) UnloadMesh(m); UnloadMesh(helice); UnloadMesh(rotor); UnloadMesh(ponto); MemFree(mat.maps); mat = {}; ok = false; }
void desenhar(int t, int cor, const Matrix &M, float giro, float luz, float tempo) {
  if (!ok) return;
  DrawMesh(corpo[t][cor % CORES], mat, M); const auto em = [&](float x, float y, float z, const Matrix &l) { return MatrixMultiply(MatrixMultiply(l, MatrixTranslate(x, y, z)), M); };
  if (t == MONOMOTOR) DrawMesh(helice, mat, em(0, 1.40f, 3.0f, MatrixRotateZ(giro)));
  else if (t == BIMOTOR) for (const float s : {-1.f, 1.f}) DrawMesh(helice, mat, em(3.1f * s, 1.98f, 2.7f, MatrixMultiply(MatrixScale(1.25f, 1.25f, 1.25f), MatrixRotateZ(giro * s))));
  else { for (const float q : {0.f, PI * 0.5f}) DrawMesh(rotor, mat, em(0, 3.18f, 0, MatrixRotateY(giro * 0.7f + q))); DrawMesh(rotor, mat, em(0.16f, 2.2f, -6.35f, MatrixMultiply(MatrixMultiply(MatrixScale(0.2f, 0.4f, 0.4f), MatrixRotateZ(PI * 0.5f)), MatrixRotateX(giro)))); }
  if (luz < 0.05f) return;
  const auto lamp = [&](float x, float y, float z, float r, Color c) { mat.maps[MATERIAL_MAP_DIFFUSE].color = c; DrawMesh(ponto, mat, em(x, y, z, MatrixScale(r, r, r))); mat.maps[MATERIAL_MAP_DIFFUSE].color = WHITE; };
  const Medida d = medida(t); const float a = t == HELICOPTERO ? 1.f : d.largura * 0.5f, y = t == MONOMOTOR ? 2.48f : t == BIMOTOR ? 2.7f : 1.2f, zf = t == BIMOTOR ? 7.5f : t == MONOMOTOR ? 2.6f : 2.2f;
  lamp(a, y, 0, 0.10f, Color{255, 60, 50, 255}); lamp(-a, y, 0, 0.10f, Color{60, 255, 90, 255}); lamp(0, t == BIMOTOR ? 1.7f : 1.15f, zf, 0.16f, Color{255, 250, 226, 255});
  if (std::fmod(tempo, 1.1f) < 0.12f) { lamp(0, t == BIMOTOR ? 3.7f : t == MONOMOTOR ? 2.6f : 3.0f, -0.6f, 0.13f, Color{255, 70, 60, 255}); lamp(0, t == BIMOTOR ? 5.8f : 2.4f, t == BIMOTOR ? -9.6f : -4.6f, 0.12f, WHITE); }
}
}
