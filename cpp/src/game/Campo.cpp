#include "game/Campo.hpp"
#include "core/CameraRig.hpp"
#include "game/Parede.hpp"
#include "map/Triangulate.hpp"
#include "raymath.h"
#include "render/Aeronaves.hpp"
#include "rlgl.h"
#include "world/Obra.hpp"
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <algorithm>
#include <cmath>
#include <vector>

namespace {
constexpr float PI2 = 2.f * PI; float dif(float a, float b) { float q = b - a; while (q > PI) q -= PI2; while (q < -PI) q += PI2; return q; }
bool dentroDe(const std::vector<Vector2> &p, float x, float z) { bool r = false; for (std::size_t i = 0, j = p.size() - 1; i < p.size(); j = i++) if ((p[i].y > z) != (p[j].y > z) && x < (p[j].x - p[i].x) * (z - p[i].y) / (p[j].y - p[i].y) + p[i].x) r = !r; return r; }
float daBorda(const std::vector<Vector2> &p, float x, float z) { float m = 1e9f; for (std::size_t i = 0, j = p.size() - 1; i < p.size(); j = i++) { const float ex = p[i].x - p[j].x, ez = p[i].y - p[j].y, k = std::clamp(((x - p[j].x) * ex + (z - p[j].y) * ez) / std::max(0.01f, ex * ex + ez * ez), 0.f, 1.f); m = std::min(m, std::hypot(p[j].x + ex * k - x, p[j].y + ez * k - z)); } return m; }
}

void Campo::criar(const Shader &mundo) {
  mat = LoadMaterialDefault(); mat.shader = mundo; std::vector<float> cv; std::vector<std::uint32_t> ci; const Moldura f{0, 0, 1, 0, 0, 1}; const Color pneu{30, 30, 32, 255};
  const auto rodas = [&](Obra &o, float hu, float hv) { for (const float s : {-1.f, 1.f}) for (const float r : {-1.f, 1.f}) o.caixa(s * hu, r * hv, 0.1f, 0.24f, 0, 0.48f, pneu); };
  { MeshData q; q.param = -1; Obra o{q, cv, ci, f, 0}; const Color am{236, 186, 50, 255}; o.caixa(0, 0, 0.7f, 1.35f, 0.3f, 0.85f, am); o.caixa(0, 0.75f, 0.6f, 0.55f, 0.85f, 1.05f, am); o.caixa(0, -0.4f, 0.3f, 0.3f, 0.85f, 1.0f, pneu); o.caixa(0, -0.75f, 0.32f, 0.08f, 0.85f, 1.5f, pneu); for (const float s : {-0.62f, 0.62f}) for (const float r : {-1.1f, 0.3f}) o.caixa(s, r, 0.03f, 0.03f, 0.85f, 1.95f, pneu); o.caixa(0, -0.4f, 0.7f, 0.8f, 1.95f, 2.02f, am); rodas(o, 0.68f, 0.9f); q.indexar(); trator = q.upload(); }
  { MeshData q; q.param = -1; Obra o{q, cv, ci, f, 0}; const Color az{58, 86, 128, 255}; o.caixa(0, 0, 0.75f, 1.3f, 0.42f, 0.52f, az); o.caixa(0, 1.6f, 0.04f, 0.4f, 0.4f, 0.46f, pneu); for (const float s : {-0.72f, 0.72f}) for (const float r : {-1.25f, 1.25f}) o.caixa(s, r, 0.03f, 0.03f, 0.5f, 1.55f, az); o.caixa(0, 0, 0.78f, 1.33f, 1.55f, 1.6f, az);
    constexpr Color M[5] = {{150, 52, 48, 255}, {46, 74, 120, 255}, {52, 52, 58, 255}, {188, 132, 62, 255}, {66, 112, 80, 255}}; for (int k = 0; k < 9; ++k) o.caixa(-0.45f + 0.45f * float(k % 3), -0.85f + 0.8f * float(k / 3), 0.19f, 0.32f, 0.52f, 0.95f + 0.1f * float(k * 7 % 4), M[k % 5]); rodas(o, 0.7f, 0.85f); q.indexar(); reboque = q.upload(); }
  Aeronaves::criar(mundo);
}
void Campo::soltar(Physics &phys) { if (malha.vertexCount) UnloadMesh(malha); malha = Mesh{}; if (!corpo.IsInvalid()) { phys.bodies().RemoveBody(corpo); phys.bodies().DestroyBody(corpo); corpo = JPH::BodyID(); } est.fill(FORA); dono = -1; som = 0; tentativas = esperas = 0; }
void Campo::descarregar(Physics &phys) { soltar(phys); UnloadMesh(trator); UnloadMesh(reboque); Aeronaves::descarregar(); }
float Campo::somaChao(const Streamer &mapa) const { float s = 0; for (int k = 0; k <= 12; ++k) { const Vector2 q = ponto(L * float(k) / 12.f, 0); s += mapa.height(q.x, q.y); } return s; }

/** Vagas dentro dos pátios do mapa: longe da borda e da pista, separadas entre si, sem prédio em volta. Se faltar pátio, ao lado da pista. */
bool Campo::escolherVagas(const Aerodromo &a, float tx, float tz, const Streamer &mapa, const Physics &phys, bool vale) {
  struct C { float x, z, u, t, nota; }; std::vector<C> cs; float ut, tt; naPista(tx, tz, ut, tt); const float lado = tt < 0 ? -1.f : 1.f;
  for (const Aerodromo::Linha &q : a.patios) { float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f; for (const Vector2 &p : q.p) { x0 = std::min(x0, p.x); x1 = std::max(x1, p.x); z0 = std::min(z0, p.y); z1 = std::max(z1, p.y); }
    if ((x1 - x0) * (z1 - z0) > 4e6f) continue; for (float gx = x0 + 4; gx < x1; gx += 8.f) for (float gz = z0 + 4; gz < z1; gz += 8.f) { float u, t; naPista(gx, gz, u, t); if (std::fabs(t) < 34.f || std::fabs(t) > 260.f || u < 20.f || u > L - 20.f || !dentroDe(q.p, gx, gz)) continue; const float b = daBorda(q.p, gx, gz); if (b < 9.f) continue; cs.push_back({gx, gz, u, t, std::hypot(gx - tx, gz - tz) - std::min(b, 16.f) * 3.f + (t * lado < 0 ? 400.f : 0.f)}); } }
  for (int k = 0; k < 14; ++k) { const float u = std::clamp(ut, 120.f, L - 120.f) + (float(k) - 6.5f) * 34.f, t = lado * 52.f; if (u < 30.f || u > L - 30.f) continue; const Vector2 q = ponto(u, t); cs.push_back({q.x, q.y, u, t, 3000.f + std::fabs(u - ut)}); }
  std::sort(cs.begin(), cs.end(), [](const C &p, const C &q) { return p.nota < q.nota; }); int n = 0; std::size_t olhados = 0;
  for (const C &c : cs) {
    if (n == N_VAGAS) break; if (++olhados > 900) break; const bool grande = n < 2; bool livre = mapa.ready(c.x, c.z) || vale; for (int k = 0; k < n && livre; ++k) livre = std::hypot(vagas[std::size_t(k)].x - c.x, vagas[std::size_t(k)].z - c.z) > (grande || k < 2 ? 27.f : 22.f); if (!livre) continue;
    const float y = mapa.height(c.x, c.z); Vector3 e, m; for (int k = 0; k < 8 && livre; ++k) livre = !Parede::raio(phys, {c.x, y + 1.6f, c.z}, std::sin(float(k) * PI / 4), std::cos(float(k) * PI / 4), grande ? 12.f : 9.f, e, m); if (!livre) continue;
    const float s = c.t > 0 ? -1.f : 1.f, dist = std::fabs(c.t) - aj.meiaPista; if (const float px = -d.y * s, pz = d.x * s; n != V_TORRE) for (const float o : {-5.f, 0.f, 5.f}) livre = livre && !Parede::raio(phys, {c.x + d.x * o, y + 1.6f, c.z + d.y * o}, px, pz, dist, e, m); if (!livre) continue; // caminho reto até a pista
    vagas[std::size_t(n++)] = {c.x, y, c.z, std::atan2(-d.y * s, d.x * s), c.u};
  }
  return n == N_VAGAS;
}

void Campo::montar(const Aerodromo &a, const Streamer &mapa, Physics &phys) {
  MeshData q; q.param = -1; 
  // o chão desenhado é uma grade de triângulos, não o relevo exato: usa o mais alto dos dois, para o capim não furar o asfalto
  constexpr float sp = ChunkData::SIZE / float(ChunkData::GRID - 1); const auto chao = [&](float x, float z) {
    const float gx = std::floor(x / sp) * sp, gz = std::floor(z / sp) * sp, fx = (x - gx) / sp, fz = (z - gz) / sp, a = mapa.height(gx, gz), c = mapa.height(gx + sp, gz + sp), m = fx > fz ? a + (mapa.height(gx + sp, gz) - a) * fx + (c - mapa.height(gx + sp, gz)) * fz : a + (mapa.height(gx, gz + sp) - a) * fz + (c - mapa.height(gx, gz + sp)) * fx; return std::max(m, mapa.height(x, z)); };
  const auto P = [&](float x, float z, float s) { return Vector3{x, chao(x, z) + s, z}; };
  const auto fita = [&](float u0, float u1, float t0, float t1, float s, Color c, float passo = 5.f) { const int nu = std::max(1, int(std::ceil((u1 - u0) / passo))), nt = std::max(1, int(std::ceil((t1 - t0) / 5.f)));
    for (int i = 0; i < nu; ++i) for (int j = 0; j < nt; ++j) { const auto V = [&](int k, int m) { const Vector2 g = ponto(u0 + (u1 - u0) * float(k) / float(nu), t0 + (t1 - t0) * float(m) / float(nt)); return P(g.x, g.y, s); }; const Vector3 v0 = V(i, j); q.quadOut(v0, V(i + 1, j), V(i + 1, j + 1), V(i, j + 1), c, {v0.x, v0.y - 50.f, v0.z}); } };
  // pátios: triângulos do contorno, cortados até seguirem o relevo
  std::vector<std::uint32_t> ti; std::vector<Tri::P> pp; struct T3 { Vector2 a, b, c; }; std::vector<T3> pilha;
  for (const Aerodromo::Linha &l : a.patios) { pp.clear(); for (const Vector2 &v : l.p) if (pp.empty() || std::hypot(v.x - pp.back().x, v.y - pp.back().z) > 0.3f) pp.push_back({v.x, v.y}); if (pp.size() > 3 && std::hypot(pp[0].x - pp.back().x, pp[0].z - pp.back().z) < 0.3f) pp.pop_back(); ti.clear(); if (pp.size() < 3 || !Tri::earcut(pp, ti)) continue;
    for (std::size_t k = 0; k + 2 < ti.size(); k += 3) pilha.push_back({{pp[ti[k]].x, pp[ti[k]].z}, {pp[ti[k + 1]].x, pp[ti[k + 1]].z}, {pp[ti[k + 2]].x, pp[ti[k + 2]].z}});
    int limite = 16000; while (!pilha.empty() && --limite > 0) { T3 t = pilha.back(); pilha.pop_back(); const auto dd = [](Vector2 e, Vector2 f) { return std::hypot(e.x - f.x, e.y - f.y); }; const float ab = dd(t.a, t.b), bc = dd(t.b, t.c), ca = dd(t.c, t.a), m = std::max({ab, bc, ca});
      if (m > 10.f) { if (m == bc) t = {t.b, t.c, t.a}; else if (m == ca) t = {t.c, t.a, t.b}; const Vector2 h{(t.a.x + t.b.x) * 0.5f, (t.a.y + t.b.y) * 0.5f}; pilha.push_back({t.a, h, t.c}); pilha.push_back({h, t.b, t.c}); continue; }
      Vector3 A3 = P(t.a.x, t.a.y, 0.12f), B3 = P(t.b.x, t.b.y, 0.12f), C3 = P(t.c.x, t.c.y, 0.12f); if ((B3.z - A3.z) * (C3.x - A3.x) - (B3.x - A3.x) * (C3.z - A3.z) < 0) std::swap(B3, C3); q.tri(A3, B3, C3, Color{150, 152, 150, 255}); } pilha.clear(); }
  // faixas de táxi: asfalto e linha amarela
  const auto caminho = [&](Vector2 e, Vector2 f, float meia, float s, Color c) { const float dx = f.x - e.x, dz = f.y - e.y, m = std::hypot(dx, dz); if (m < 0.5f) return; const int n = std::max(1, int(m / 5.f)); const float nx = -dz / m * meia, nz = dx / m * meia;
    for (int k = 0; k < n; ++k) { const float a0 = float(k) / float(n), a1 = float(k + 1) / float(n); const Vector2 p{e.x + dx * a0, e.y + dz * a0}, r{e.x + dx * a1, e.y + dz * a1}; const Vector3 v0 = P(p.x - nx, p.y - nz, s); q.quadOut(v0, P(r.x - nx, r.y - nz, s), P(r.x + nx, r.y + nz, s), P(p.x + nx, p.y + nz, s), c, {v0.x, v0.y - 50.f, v0.z}); } };
  const Color asf{78, 80, 84, 255}, am{232, 186, 52, 255}, br{232, 232, 226, 255};
  for (const Aerodromo::Linha &l : a.taxis) for (std::size_t k = 0; k + 1 < l.p.size(); ++k) { caminho(l.p[k], l.p[k + 1], 5.f, 0.15f, asf); caminho(l.p[k], l.p[k + 1], 0.12f, 0.20f, am); }
  for (int k = 0; k < V_TORRE; ++k) { const Vaga &g = vagas[std::size_t(k)]; const Vector2 e{g.x, g.z}, f = ponto(g.u, 0); if (k != V_HELI) { caminho(e, f, 5.f, 0.15f, asf); caminho(e, f, 0.12f, 0.20f, am); } }
  // pista
  fita(-8, L + 8, -aj.meiaPista, aj.meiaPista, 0.18f, Color{62, 64, 68, 255}); for (const float s : {-1.f, 1.f}) fita(0, L, s * (aj.meiaPista - 1.f) - 0.25f, s * (aj.meiaPista - 1.f) + 0.25f, 0.23f, br);
  for (float u = 60.f; u < L - 70.f; u += 42.f) fita(u, u + 24.f, -0.25f, 0.25f, 0.23f, br); for (const float e : {6.f, L - 30.f}) for (int k = 0; k < 8; ++k) { const float t = -10.f + (k < 4 ? 0.f : 3.2f) + float(k) * 2.35f; fita(e, e + 24.f, t, t + 1.1f, 0.23f, br); }
  if (L > 700.f) for (const float e : {180.f, L - 220.f}) for (const float t : {-6.5f, 3.5f}) fita(e, e + 40.f, t, t + 3.f, 0.23f, br);
  // luzes de borda (acendem à noite)
  q.param = -2; const auto luz = [&](Vector2 g, float r, float alto, Color c) { const float y = mapa.height(g.x, g.y); const Moldura f{g.x, g.y, 1, 0, 0, 1}; std::vector<float> cv; std::vector<std::uint32_t> ci; Obra o{q, cv, ci, f, y}; o.caixa(0, 0, r, r, 0.f, alto, c); };
  for (float u = 0; u <= L; u += 60.f) for (const float s : {-1.f, 1.f}) luz(ponto(u, s * (aj.meiaPista + 1.6f)), 0.16f, 0.5f, u > L - 500.f || u < 500.f ? Color{255, 224, 150, 255} : Color{255, 250, 236, 255});
  for (int k = -4; k <= 4; ++k) { luz(ponto(-10.f, float(k) * 2.8f), 0.18f, 0.45f, Color{90, 255, 130, 255}); luz(ponto(L + 10.f, float(k) * 2.8f), 0.18f, 0.45f, Color{255, 70, 60, 255}); }
  for (int k = 0; k < V_HELI; ++k) { const Vaga &g = vagas[std::size_t(k)]; const Vector2 f = ponto(g.u, 0); for (int j = 1; j < 4; ++j) for (const float s : {-6.f, 6.f}) { const float h = float(j) / 4.f; const Vector2 e{g.x + (f.x - g.x) * h + d.x * s, g.z + (f.y - g.z) * h + d.y * s}; luz(e, 0.13f, 0.35f, Color{90, 140, 255, 255}); } }
  // heliponto: disco e H
  q.param = -1; { const Vaga &g = vagas[V_HELI]; const auto anel = [&](float r0, float r1, float s, Color c) { for (int k = 0; k < 32; ++k) { const float a0 = PI2 * float(k) / 32, a1 = PI2 * float(k + 1) / 32; const Vector3 v = P(g.x + r0 * std::sin(a0), g.z + r0 * std::cos(a0), s); q.quadOut(v, P(g.x + r1 * std::sin(a0), g.z + r1 * std::cos(a0), s), P(g.x + r1 * std::sin(a1), g.z + r1 * std::cos(a1), s), P(g.x + r0 * std::sin(a1), g.z + r0 * std::cos(a1), s), c, {v.x, v.y - 50.f, v.z}); } }; anel(0.05f, 8.f, 0.16f, Color{84, 86, 90, 255}); anel(6.9f, 7.4f, 0.21f, am);
    const Vector2 e{g.x, g.z}; const auto E = [&](float a0, float b0) { return Vector2{e.x + d.x * a0 - d.y * b0, e.y + d.y * a0 + d.x * b0}; }; caminho(E(-1.8f, -2.6f), E(-1.8f, 2.6f), 0.45f, 0.21f, br); caminho(E(1.8f, -2.6f), E(1.8f, 2.6f), 0.45f, 0.21f, br); caminho(E(-1.8f, 0), E(1.8f, 0), 0.45f, 0.21f, br); }
  // hangar aberto para a pista e torre de controle: malha + colisão
  std::vector<float> cv; std::vector<std::uint32_t> ci; const auto moldura = [&](const Vaga &g) { const float ix = -std::sin(g.yaw), iz = -std::cos(g.yaw); return Moldura{g.x, g.z, -iz, ix, ix, iz}; };
  { const Moldura f = moldura(vagas[V_HANGAR]); Obra o{q, cv, ci, f, vagas[V_HANGAR].y}; const Color chapa{176, 184, 190, 255}, azul{42, 92, 148, 255}; o.caixa(0, 6.4f, 7.2f, 0.12f, -2.f, 4.7f, chapa, true); for (const float s : {-7.1f, 7.1f}) { o.caixa(s, 1.f, 0.12f, 5.5f, -2.f, 4.7f, chapa, true); o.caixa(s, -4.5f, 0.2f, 0.2f, -2.f, 4.9f, azul, true); } for (int k = 0; k < 6; ++k) { const float h = std::sin(PI * (float(k) + 0.5f) / 6.f); o.caixa(-6.05f + 2.42f * float(k), 1.f, 1.24f, 5.7f, 4.6f + 0.9f * h, 4.85f + 0.9f * h, k % 2 ? chapa : Color{162, 170, 177, 255}, true); } o.caixa(0, -4.6f, 7.2f, 0.1f, 4.0f, 5.0f, azul, true);
    o.caixa(-5.8f, 5.8f, 0.9f, 0.4f, 0, 0.95f, Color{170, 128, 84, 255}, true); o.caixa(5.9f, 5.6f, 0.5f, 0.6f, 0, 1.2f, Color{196, 60, 48, 255}, true); q.param = -2; for (const float s : {-3.5f, 3.5f}) o.caixa(s, 1.f, 0.9f, 0.15f, 4.5f, 4.58f, Color{255, 250, 232, 255}); q.param = -1; }
  { const Moldura f = moldura(vagas[V_TORRE]); Obra o{q, cv, ci, f, vagas[V_TORRE].y}; const Color conc{214, 210, 202, 255}; o.caixa(0, 0, 2.1f, 2.1f, -3.f, 15.f, conc, true); for (int k = 0; k < 4; ++k) o.caixa(0, -2.12f, 0.45f, 0.04f, 2.2f + float(k) * 3.4f, 3.5f + float(k) * 3.4f, Color{70, 90, 108, 255}); o.caixa(0, -2.12f, 0.6f, 0.05f, 0, 2.15f, Color{90, 108, 124, 255}); o.caixa(0, 0, 3.3f, 3.3f, 15.f, 15.5f, conc, true); q.param = -2; o.caixa(0, 0, 3.0f, 3.0f, 15.5f, 17.8f, Color{118, 164, 184, 255}); q.param = -1; for (const float s : {-3.f, 3.f}) for (const float r : {-3.f, 3.f}) o.caixa(s, r, 0.12f, 0.12f, 15.5f, 17.8f, conc); o.caixa(0, 0, 3.6f, 3.6f, 17.8f, 18.2f, Color{42, 92, 148, 255}, true); o.caixa(0, 0, 0.06f, 0.06f, 18.2f, 22.f, conc); q.param = -2; o.caixa(0, 0, 0.18f, 0.18f, 22.f, 22.35f, Color{255, 60, 50, 255}); q.param = -1; }
  q.indexar(); malha = q.upload(); H = somaChao(mapa); soma = H;
  JPH::VertexList V; JPH::IndexedTriangleList I; for (std::size_t i = 0; i + 2 < cv.size(); i += 3) V.push_back(JPH::Float3(cv[i], cv[i + 1], cv[i + 2])); for (std::size_t i = 0; i + 2 < ci.size(); i += 3) I.push_back(JPH::IndexedTriangle(ci[i], ci[i + 1], ci[i + 2], 0));
  if (auto r = JPH::MeshShapeSettings(V, I).Create(); r.IsValid()) corpo = phys.bodies().CreateAndAddBody(JPH::BodyCreationSettings(r.Get(), JPH::RVec3::sZero(), JPH::Quat::sIdentity(), JPH::EMotionType::Static, Layer::STATIC), JPH::EActivation::DontActivate);
}

bool Campo::faixaLivre(const Streamer &mapa, const Physics &phys, float x, float z, float &ox, float &oz, float &rumo) {
  constexpr float MEIA = 36.f, BORDA = 11.f, ALTO = 1.8f, DESNIVEL = 3.f; // m
  for (int k = 0; k < 11; ++k) for (int a = 0; a < 12; ++a) for (int g = 0; g < 4; ++g) { // do centro para fora; quatro direções por ponto
    const float ang = 0.5236f * float(a) + 0.2f * float(k), r = 40.f + 60.f * float(k), cx = x + std::cos(ang) * r, cz = z + std::sin(ang) * r, y = 0.7854f * float(g), s = std::sin(y), c = std::cos(y);
    if (!mapa.ready(cx, cz) || mapa.naMata(cx, cz)) break;
    const float h = mapa.height(cx, cz); bool ok = true;
    for (int q = -2; ok && q <= 2; ++q) for (const float l : {-BORDA, 0.f, BORDA}) { // plano, e com o mapa já lá
      const float px = cx + s * MEIA * 0.5f * float(q) + c * l, pz = cz + c * MEIA * 0.5f * float(q) - s * l; Vector3 tronco;
      ok = ok && mapa.ready(px, pz) && std::fabs(mapa.height(px, pz) - h) < DESNIVEL && !mapa.naMata(px, pz) && !mapa.troncoPerto(px, pz, 9.f, tronco);
    }
    for (const float l : {-BORDA, -BORDA * 0.5f, 0.f, BORDA * 0.5f, BORDA}) { // nada no caminho das asas
      if (!ok) break;
      const Vector3 p{cx - s * MEIA + c * l, 0, cz - c * MEIA - s * l}, q{cx + s * MEIA + c * l, 0, cz + c * MEIA - s * l};
      const Vector3 A1{p.x, mapa.height(p.x, p.z) + ALTO, p.z}, B1{q.x, mapa.height(q.x, q.z) + ALTO, q.z};
      ok = CameraRig::livre(phys, A1, B1) > 0.97f && !mapa.tapado(A1, B1);
    }
    if (ok) { ox = cx; oz = cz; rumo = y; return true; }
  }
  return false;
}

void Campo::procurar(float px, float pz, const Aerodromo *a, float tx, float tz, const Streamer &mapa, Physics &phys) {
  if (!a) return; if (L <= 0) { A = a->a; L = a->comprimento(); d = {(a->b.x - a->a.x) / L, (a->b.y - a->a.y) / L}; }
  float u, t; naPista(px, pz, u, t); const float longe = std::hypot(u - std::clamp(u, 0.f, L), t);
  if (pronto()) {
    if (longe > aj.longe) { soltar(phys); return; }
    if ((conferir -= 1.f) < 0) { conferir = 5; if (const float s = somaChao(mapa); std::fabs(s - soma) > 0.5f) { carregou = true; TraceLog(LOG_INFO, "ATJ: aeroporto: o relevo da pista chegou, refeito"); const auto E = est; const auto X = x, Y = y, Z = z; const int D = dono; UnloadMesh(malha); malha = Mesh{}; if (!corpo.IsInvalid()) { phys.bodies().RemoveBody(corpo); phys.bodies().DestroyBody(corpo); corpo = JPH::BodyID(); } for (Vaga &g : vagas) g.y = mapa.height(g.x, g.z); montar(*a, mapa, phys); est = E; x = X; y = Y; z = Z; dono = D; } }
    return;
  }
  if (longe > aj.perto) return;
  carregou = true;
  // com blocos do mapa a caminho, os prédios em volta ainda não existem: espera por eles (até 40 vezes) em vez de aceitar qualquer vaga
  if (mapa.pending() == 0 || ++esperas > 40) ++tentativas;
  if (std::hypot(px - tx, pz - tz) > 450.f && tentativas < 25) return; // de perto do terminal dá para conferir os prédios em volta
  if (!escolherVagas(*a, tx, tz, mapa, phys, tentativas > 12)) return;
  sent = vagas[0].u < L * 0.5f ? 1 : -1; montar(*a, mapa, phys);
  tipo = {Aeronaves::BIMOTOR, Aeronaves::BIMOTOR, Aeronaves::MONOMOTOR}; cor = {0, 2, 1}; if (L < 650.f) tipo[0] = tipo[1] = Aeronaves::MONOMOTOR;
  for (int i = 0; i < MAX; ++i) { const auto k = std::size_t(i); const Vaga &g = vagas[k]; const bool la = i != 1; est[k] = la ? PARADO : FORA; x[k] = g.x; y[k] = g.y; z[k] = g.z; yaw[k] = g.yaw; v[k] = pitch[k] = 0; espera[k] = i == 0 ? 25.f : i == 1 ? 8.f : 70.f; passo[k] = 0; }
  for (int k = 0; k < CARROS; ++k) { ck[std::size_t(k)] = float(k); cdir[std::size_t(k)] = k ? -1 : 1; cesp[std::size_t(k)] = 2.f + 4.f * float(k); }
  TraceLog(LOG_INFO, "ATJ: aeroporto: patio pronto (pista %.0f m, %d vertices)", double(L), malha.vertexCount);
}

/** Taxiar até `alvo`: vira parado no lugar se for preciso, acelera devagar. true = chegou. */
bool Campo::rolar(int i, Vector2 alvo, float vmax, float dt, bool parar) {
  const auto k = std::size_t(i); const float dx = alvo.x - x[k], dz = alvo.y - z[k], m = std::hypot(dx, dz), q = dif(yaw[k], std::atan2(dx, dz)); if (m < std::max(1.2f, v[k] * dt * 1.5f)) return true;
  yaw[k] += std::clamp(q, -0.6f * dt, 0.6f * dt); const float quer = parar ? 0.f : std::fabs(q) > 0.25f ? 1.6f : std::min(vmax, 1.5f + m * 0.35f); v[k] += std::clamp(quer - v[k], (parar ? -6.f : -2.6f) * dt, 1.6f * dt); if (std::fabs(q) > 1.2f) { v[k] = 0; } x[k] += std::sin(yaw[k]) * v[k] * dt; z[k] += std::cos(yaw[k]) * v[k] * dt; return false;
}

void Campo::update(float dt, float px, float py, float pz, bool voando, const Streamer &mapa) {
  som = 0; batida = 0; if (!pronto()) return; tempo += dt; dt = std::min(dt, 0.05f); float ju, jt; naPista(px, pz, ju, jt); const bool naFrente = std::fabs(jt) < 26.f && ju > -120.f && ju < L + 120.f && py < H / 13.f + 90.f; const float s = float(sent), u0 = sent > 0 ? 45.f : L - 45.f, yawP = sent > 0 ? rumo() : rumo() + PI;
  float melhor = 1e9f;
  for (int i = 0; i < MAX; ++i) {
    const auto k = std::size_t(i); const Vaga &g = vagas[k]; const float d3 = Vector3Distance({x[k], y[k], z[k]}, {px, py, pz}), chao = mapa.height(x[k], z[k]) + 0.18f; const float jx = px - x[k], jz = pz - z[k], fr = jx * std::sin(yaw[k]) + jz * std::cos(yaw[k]), la = std::fabs(jx * std::cos(yaw[k]) - jz * std::sin(yaw[k])); const bool barrado = !voando && fr > 0 && fr < 16.f && la < 7.f && py < chao + 4.f; // gente na frente: espera
    float carga = 0;
    switch (est[k]) {
    case FORA: if ((espera[k] -= dt) < 0) { if (dono < 0 && !(voando && i == 2)) { dono = i; est[k] = APROXIMA; const Vector2 p = ponto(u0 - s * 1750.f, 0); x[k] = p.x; z[k] = p.y; yaw[k] = yawP; v[k] = aj.vVoo; pitch[k] = -0.02f; y[k] = chao + 100.f; } else espera[k] = 3.f; } break;
    case APROXIMA: { x[k] += std::sin(yawP) * v[k] * dt; z[k] += std::cos(yawP) * v[k] * dt; float u, t; naPista(x[k], z[k], u, t); const Vector2 pt = ponto(u0 + s * 90.f, 0); const float falta = (u0 + s * 90.f - u) * s, base = mapa.height(pt.x, pt.y) + 0.18f, alto = std::max(0.f, falta) * aj.rampa; carga = 0.45f;
      if (naFrente && falta > 60.f && falta < 700.f && (ju - u) * s > 0) { est[k] = DECOLA; passo[k] = 1; ++arremetidas; break; } // pista ocupada: arremete
      y[k] = std::max(chao, base + alto); pitch[k] += ((falta < 130.f ? 0.06f : -0.03f) - pitch[k]) * std::min(1.f, dt * 1.5f); if (falta <= 0 || y[k] <= chao + 0.05f) { est[k] = POUSA; ++pousos; } break; }
    case POUSA: v[k] = std::max(8.f, v[k] - 3.4f * dt); pitch[k] *= 1.f - std::min(1.f, dt * 1.2f); x[k] += std::sin(yawP) * v[k] * dt; z[k] += std::cos(yawP) * v[k] * dt; y[k] = chao; carga = 0.6f; if (v[k] <= 8.1f) { est[k] = VOLTA; passo[k] = 0; } break;
    case VOLTA: carga = 0.25f; y[k] = chao; if (passo[k] == 0) { if (rolar(i, ponto(g.u, 0), aj.vTaxi, dt, barrado)) passo[k] = 1; } else if (passo[k] == 1) { if (rolar(i, {g.x, g.z}, 6.f, dt, barrado)) { passo[k] = 2; if (dono == i) dono = -1; } } else { v[k] = 0; const float q = dif(yaw[k], g.yaw); yaw[k] += std::clamp(q, -0.6f * dt, 0.6f * dt); if (std::fabs(q) < 0.02f) { est[k] = PARADO; espera[k] = 45.f + 60.f * sorte(); } } break;
    case PARADO: y[k] = chao; v[k] = pitch[k] = 0; if ((espera[k] -= dt) < 0) { if (dono < 0) { dono = i; est[k] = SAI; passo[k] = 0; } else espera[k] = 4.f; } break;
    case SAI: carga = 0.3f; y[k] = chao; if (passo[k] == 0) { if (rolar(i, ponto(g.u, 0), 6.f, dt, barrado)) passo[k] = 1; } else if (passo[k] == 1) { if (std::fabs(g.u - u0) < 30.f || rolar(i, ponto(u0, 0), aj.vTaxi, dt, barrado)) passo[k] = 2; } else { v[k] = 0; const float q = dif(yaw[k], yawP); yaw[k] += std::clamp(q, -0.6f * dt, 0.6f * dt); if (std::fabs(q) < 0.01f && !naFrente) { yaw[k] = yawP; est[k] = DECOLA; passo[k] = 0; } } break;
    case DECOLA: { carga = 1.f; const bool leve = tipo[k] == Aeronaves::MONOMOTOR; v[k] = std::min(leve ? 48.f : 62.f, v[k] + (leve ? 3.2f : 3.8f) * dt); if (v[k] > (leve ? 27.f : 40.f)) passo[k] = 1; pitch[k] += ((passo[k] ? 0.17f : 0.f) - pitch[k]) * std::min(1.f, dt * 1.3f); x[k] += std::sin(yawP) * v[k] * dt; z[k] += std::cos(yawP) * v[k] * dt; y[k] = passo[k] ? std::max(chao, y[k] + std::sin(std::max(0.f, pitch[k])) * v[k] * dt) : chao; float u, t; naPista(x[k], z[k], u, t);
      if (dono == i && y[k] > chao + 30.f) { dono = -1; ++decolagens; } if ((u - L * 0.5f) * s > L * 0.5f + 1500.f) { if (dono == i) dono = -1; est[k] = FORA; espera[k] = 30.f + 50.f * sorte(); } break; }
    }
    if (est[k] == FORA) continue; giro[k] += dt * (est[k] == PARADO ? 0.f : 14.f + 30.f * carga); if (giro[k] > 628.3185f) giro[k] -= 628.3185f;
    if (carga > 0 && d3 < melhor) { melhor = d3; som = carga * std::clamp(1.f - d3 / 650.f, 0.f, 1.f); som *= som; somGiro = carga; }
    if (!voando && v[k] > 5.f && y[k] < chao + 2.f && la < Aeronaves::medida(tipo[k]).largura * 0.45f && std::fabs(fr) < 4.f && py < y[k] + 3.f) batida = std::max(batida, v[k]);
  }
  // carrinhos de bagagem: vão e voltam entre as vagas da frente
  const Vaga &a = vagas[0], &b = vagas[1]; const float r = 9.5f, ax = a.x + std::sin(a.yaw) * -r, az = a.z + std::cos(a.yaw) * -r, bx = b.x + std::sin(b.yaw) * -r, bz = b.z + std::cos(b.yaw) * -r, m = std::max(1.f, std::hypot(bx - ax, bz - az));
  for (int i = 0; i < CARROS; ++i) { const auto k = std::size_t(i); const float lado = float(i) * 3.4f, ex = (bx - ax) / m, ez = (bz - az) / m; cx[k] = ax + (bx - ax) * ck[k] - ez * lado; cz[k] = az + (bz - az) * ck[k] + ex * lado; const float alvo = std::atan2(ex * float(cdir[k]), ez * float(cdir[k])); cyaw[k] += std::clamp(dif(cyaw[k], alvo), -1.4f * dt, 1.4f * dt);
    if ((cesp[k] -= dt) > 0) continue; const float fx = px - cx[k], fz = pz - cz[k]; if (std::hypot(fx, fz) < 4.5f && (fx * ex + fz * ez) * float(cdir[k]) > 0) continue; ck[k] += float(cdir[k]) * 3.6f * dt / m; if (ck[k] > 1.f || ck[k] < 0.f) { ck[k] = std::clamp(ck[k], 0.f, 1.f); cdir[k] = -cdir[k]; cesp[k] = 7.f; } }
}

void Campo::desenhar(const Camera3D &cam, const Font &fonte, float noite, float t) const {
  if (!pronto()) return; DrawMesh(malha, mat, MatrixIdentity());
  for (int i = 0; i < MAX; ++i) { const auto k = std::size_t(i); if (est[k] == FORA || Vector3Distance(cam.position, {x[k], y[k], z[k]}) > 2200.f) continue; Aeronaves::desenhar(tipo[k], cor[k], MatrixMultiply(MatrixMultiply(MatrixRotateX(-pitch[k]), MatrixRotateY(yaw[k])), MatrixTranslate(x[k], y[k], z[k])), giro[k], est[k] == PARADO ? 0.f : std::max(noite, 0.2f), t + float(i) * 0.37f); }
  for (int i = 0; i < CARROS; ++i) { const auto k = std::size_t(i); const float y0 = vagas[0].y + (vagas[1].y - vagas[0].y) * ck[k] + 0.14f; if (Vector3Distance(cam.position, {cx[k], y0, cz[k]}) > 260.f) continue; const float s = std::sin(cyaw[k]), c = std::cos(cyaw[k]); const Matrix R = MatrixRotateY(cyaw[k]); DrawMesh(trator, mat, MatrixMultiply(R, MatrixTranslate(cx[k], y0, cz[k]))); for (int j = 1; j < 3; ++j) DrawMesh(reboque, mat, MatrixMultiply(R, MatrixTranslate(cx[k] - s * (3.1f * float(j)), y0, cz[k] - c * (3.1f * float(j))))); }
  const Vaga &h = vagas[V_HANGAR]; const float s = std::sin(h.yaw), c = std::cos(h.yaw); if ((cam.position.x - h.x) * s + (cam.position.z - h.z) * c > 4.7f && std::hypot(cam.position.x - h.x, cam.position.z - h.z) < 140.f) { const char *tx = "HANGAR · ESCOLA DE VOO"; const Vector2 m = MeasureTextEx(fonte, tx, 40, 0); const float e = 0.7f / 40.f; rlDisableBackfaceCulling(); rlPushMatrix(); rlTranslatef(h.x + s * 4.76f, h.y + 4.5f, h.z + c * 4.76f); rlRotatef(h.yaw * RAD2DEG, 0, 1, 0); rlScalef(e, -e, e); DrawTextEx(fonte, tx, {-m.x * 0.5f, -m.y * 0.5f}, 40, 0, WHITE); rlPopMatrix(); rlDrawRenderBatchActive(); rlEnableBackfaceCulling(); }
}
