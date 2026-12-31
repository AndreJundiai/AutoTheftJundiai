#include "game/LagoVivo.hpp"
#include "map/Streamer.hpp"
#include "map/Terrain.hpp"
#include "physics/Physics.hpp"
#include "render/Formas.hpp"
#include "render/Frustum.hpp"
#include "render/Multidao.hpp"
#include "raymath.h"
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/NarrowPhaseQuery.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <algorithm>
#include <cmath>

namespace {
constexpr float ALTO_PIER = 0.75f, LARGO_PIER = 1.1f, PERTO = 150.f, LACO = 88.f; // m: margem com gente para cada lado do píer; raio do laço dos barcos; m acima da água; meia largura
unsigned mistura(unsigned x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; return x ^ (x >> 16); }
float parte(unsigned h) { return float(h & 0xffffu) / 65535.f; }
void caixa(MeshData &m, Vector3 c, Vector3 h, Color col) {
  const auto P = [&](float a, float b, float d) { return Vector3{c.x + a * h.x, c.y + b * h.y, c.z + d * h.z}; };
  m.quadOut(P(-1, -1, 1), P(1, -1, 1), P(1, 1, 1), P(-1, 1, 1), col, c); m.quadOut(P(1, -1, -1), P(-1, -1, -1), P(-1, 1, -1), P(1, 1, -1), col, c);
  m.quadOut(P(1, -1, 1), P(1, -1, -1), P(1, 1, -1), P(1, 1, 1), col, c); m.quadOut(P(-1, -1, -1), P(-1, -1, 1), P(-1, 1, 1), P(-1, 1, -1), col, c);
  m.quadOut(P(-1, 1, 1), P(1, 1, 1), P(1, 1, -1), P(-1, 1, -1), col, c); m.quadOut(P(-1, -1, -1), P(1, -1, -1), P(1, -1, 1), P(-1, -1, 1), col, c);
}
/** Casco: seções ao longo de z (proa em +z), linha da água em y = 0, por fora e por dentro, com borda e piso. */
void casco(MeshData &m, float comp, float larg, float borda, Color fora, Color dentro, float bico) {
  constexpr int N = 12; Vector3 q[N + 1], b[N + 1], g[N + 1], gi[N + 1], pi[N + 1]; const Color friso{70, 52, 38, 255};
  for (int i = 0; i <= N; ++i) {
    const float u = float(i) / N, p = std::max(0.f, (u - 0.45f) / 0.55f), w = larg * 0.5f * (1.f - std::pow(p, bico)) * (0.86f + 0.14f * std::min(1.f, u * 4.f)), z = (u - 0.5f) * comp, sobe = borda + 0.16f * p * p;
    q[i] = {0, -0.26f + 0.30f * p * p, z}; b[i] = {w * 0.78f, -0.14f + 0.20f * p * p, z}; g[i] = {w, sobe, z + 0.10f * p}; gi[i] = {std::max(0.f, w - 0.05f), sobe, g[i].z}; pi[i] = {std::max(0.f, w * 0.80f - 0.05f), 0.07f + 0.10f * p * p, z};
  }
  const auto E = [](Vector3 v) { return Vector3{-v.x, v.y, v.z}; };
  for (int i = 0; i < N; ++i) {
    const Vector3 c{0, 0.1f, (q[i].z + q[i + 1].z) * 0.5f}, alto{0, 9.f, c.z};
    m.quadOut(q[i], q[i + 1], b[i + 1], b[i], fora, c); m.quadOut(b[i], b[i + 1], g[i + 1], g[i], fora, c);
    m.quadOut(E(q[i]), E(q[i + 1]), E(b[i + 1]), E(b[i]), fora, c); m.quadOut(E(b[i]), E(b[i + 1]), E(g[i + 1]), E(g[i]), fora, c);
    m.quad2(gi[i], gi[i + 1], pi[i + 1], pi[i], dentro); m.quad2(E(gi[i]), E(gi[i + 1]), E(pi[i + 1]), E(pi[i]), dentro);
    const Vector3 baixo{0, -9.f, c.z}; m.quadOut(g[i], g[i + 1], gi[i + 1], gi[i], friso, baixo); m.quadOut(E(g[i]), E(g[i + 1]), E(gi[i + 1]), E(gi[i]), friso, baixo); m.quadOut(pi[i], pi[i + 1], E(pi[i + 1]), E(pi[i]), dentro, baixo); (void)alto;
  }
  m.quad2(b[0], g[0], E(g[0]), E(b[0]), fora); m.quad2(q[0], b[0], E(b[0]), q[0], fora); // popa reta
}
}

void LagoVivo::iniciar() { malhas(); }

void LagoVivo::malhas() {
  const Color branco{240, 240, 236, 255}, madeira{146, 104, 66, 255}, escura{104, 74, 48, 255}, aco{120, 124, 128, 255};
  const auto assentos = [&](MeshData &m, Color c) { for (float s : {-0.34f, 0.34f}) { caixa(m, {s, 0.30f, -0.12f}, {0.27f, 0.05f, 0.24f}, c); caixa(m, {s, 0.58f, -0.38f}, {0.27f, 0.26f, 0.04f}, c); } caixa(m, {0, 0.24f, 0.52f}, {0.5f, 0.10f, 0.05f}, aco); };
  { MeshData m; casco(m, 2.9f, 1.75f, 0.30f, branco, Color{214, 218, 222, 255}, 2.6f); assentos(m, Color{44, 110, 170, 255}); // cisne: pescoço em curva, bico e asas
    for (int i = 0; i <= 9; ++i) { const float u = float(i) / 9.f, a = u * 2.5f; Formas::bola(m, {0, 0.42f + 1.05f * u, 1.18f + 0.26f * std::sin(a * 1.25f)}, 0.15f - 0.05f * u, 0.15f, 0.16f - 0.05f * u, branco); }
    Formas::bola(m, {0, 1.55f, 1.28f}, 0.14f, 0.14f, 0.20f, branco); Formas::bola(m, {0, 1.51f, 1.52f}, 0.055f, 0.045f, 0.16f, Color{232, 126, 30, 255}); for (float s : {-1.f, 1.f}) { Formas::bola(m, {s * 0.11f, 1.60f, 1.38f}, 0.03f, 0.03f, 0.03f, Color{20, 20, 22, 255}); Formas::bola(m, {s * 0.84f, 0.38f, -0.25f}, 0.11f, 0.30f, 0.86f, branco); Formas::bola(m, {s * 0.80f, 0.58f, -0.75f}, 0.08f, 0.20f, 0.46f, branco); }
    m.indexar(); malha[CISNE] = m.upload(); }
  { MeshData m; m.param = 0; casco(m, 2.7f, 1.6f, 0.30f, Color{255, 255, 255, 255}, Color{226, 226, 222, 255}, 3.2f); assentos(m, Color{60, 62, 68, 255}); // pedalinho com toldo
    for (float x : {-0.68f, 0.68f}) for (float z : {-0.72f, 0.66f}) caixa(m, {x, 0.95f, z}, {0.022f, 0.70f, 0.022f}, aco); caixa(m, {0, 1.68f, -0.03f}, {0.80f, 0.035f, 0.86f}, Color{255, 255, 255, 255}); caixa(m, {0, 1.62f, -0.03f}, {0.82f, 0.03f, 0.88f}, Color{236, 236, 232, 255});
    m.indexar(); malha[PEDALINHO] = m.upload(); }
  { MeshData m; casco(m, 3.7f, 1.35f, 0.30f, Color{255, 255, 255, 255}, madeira, 2.0f); for (float z : {-1.15f, -0.1f, 0.95f}) caixa(m, {0, 0.30f, z}, {z > 0.5f ? 0.44f : 0.56f, 0.025f, 0.15f}, escura); m.indexar(); malha[BOTE] = m.upload(); }
  { MeshData m; casco(m, 4.2f, 1.6f, 0.32f, Color{255, 255, 255, 255}, Color{222, 214, 196, 255}, 1.9f); caixa(m, {0, 0.30f, -0.85f}, {0.66f, 0.03f, 0.2f}, madeira); caixa(m, {0, 2.75f, 0.62f}, {0.035f, 2.6f, 0.035f}, aco); caixa(m, {0.02f, 0.92f, -0.55f}, {0.025f, 0.025f, 1.2f}, aco); caixa(m, {0, 0.1f, -2.12f}, {0.02f, 0.42f, 0.10f}, madeira);
    const auto V = [](float u, float v) { const float z = 0.58f - 2.2f * u * (1.f - v), y = 1.0f + 4.2f * v; return Vector3{0.30f * std::sin(u * PI) * (1.f - 0.7f * v), y, z}; }; // vela grande com barriga
    constexpr int A = 8, B = 4; for (int i = 0; i < A; ++i) for (int j = 0; j < B; ++j) { const float v0 = float(i) / A, v1 = float(i + 1) / A, u0 = float(j) / B, u1 = float(j + 1) / B; m.quad2(V(u0, v0), V(u1, v0), V(u1, v1), V(u0, v1), i == 2 || i == 3 ? Color{206, 60, 44, 255} : branco); }
    const Vector3 topo{0, 4.4f, 0.64f}, pe{0.12f, 0.75f, 0.75f}, bico{0, 0.62f, 2.05f}; m.quad2(topo, pe, bico, topo, branco); m.indexar(); malha[VELEIRO] = m.upload(); }
  { MeshData m; caixa(m, {0.50f, 0, 0}, {0.98f, 0.018f, 0.018f}, madeira); caixa(m, {1.68f, 0, 0}, {0.26f, 0.012f, 0.075f}, Color{214, 70, 48, 255}); malha[REMO] = m.upload(); } // x = 0 na borda do barco
  { MeshData m; // píer: degraus, tábuas, estacas e cabeços; +z entra na água, y = 0 na água
    for (int i = 0; i < 2; ++i) caixa(m, {0, ALTO_PIER * float(i + 1) / 3.f - 0.12f, -0.9f + 0.4f * float(i)}, {LARGO_PIER, 0.12f, 0.2f}, escura);
    for (int i = 0; i < 40; ++i) { const float z = -0.08f + 0.30f * float(i); const int k = (i * 7) % 5; caixa(m, {0, ALTO_PIER - 0.03f, z + 0.14f}, {LARGO_PIER, 0.03f, 0.138f}, Color{(unsigned char)(138 + 6 * k), (unsigned char)(100 + 5 * k), (unsigned char)(66 + 3 * k), 255}); }
    for (int i = 0; i < 6; ++i) for (float s : {-1.f, 1.f}) { const float z = 0.3f + 2.25f * float(i); caixa(m, {s * (LARGO_PIER - 0.1f), -0.55f, z}, {0.075f, 1.35f + (i % 2 ? 0.35f : 0.f), 0.075f}, escura); }
    for (float s : {-1.f, 1.f}) caixa(m, {s * (LARGO_PIER - 0.12f), ALTO_PIER - 0.13f, 5.9f}, {0.05f, 0.07f, 5.95f}, escura); m.indexar(); malha[PIER] = m.upload(); }
  { MeshData m; const Color parede{226, 214, 186, 255}; // quiosque dos barcos: balcão aberto para +z, toldo listrado e coletes pendurados
    caixa(m, {0, 0.55f, 0.95f}, {1.5f, 0.55f, 0.08f}, Color{32, 106, 160, 255}); caixa(m, {0, 0.45f, 0}, {1.58f, 0.40f, 1.07f}, Color{32, 106, 160, 255}); caixa(m, {0, 1.13f, 1.0f}, {1.6f, 0.035f, 0.22f}, madeira); caixa(m, {0, 1.25f, -1.0f}, {1.5f, 1.25f, 0.06f}, parede); for (float s : {-1.f, 1.f}) caixa(m, {s * 1.5f, 1.25f, 0}, {0.06f, 1.25f, 1.03f}, parede); caixa(m, {0, 0.03f, 0}, {1.5f, 0.05f, 1.0f}, Color{150, 148, 142, 255});
    caixa(m, {0, 2.56f, -0.05f}, {1.68f, 0.07f, 1.22f}, Color{84, 60, 44, 255}); for (int i = 0; i < 10; ++i) { const float x = -1.6f + 0.32f * float(i); m.quad2({x, 2.50f, 1.15f}, {x + 0.32f, 2.50f, 1.15f}, {x + 0.32f, 2.10f, 2.05f}, {x, 2.10f, 2.05f}, i & 1 ? branco : Color{32, 106, 160, 255}); }
    for (int i = 0; i < 5; ++i) caixa(m, {-1.0f + 0.5f * float(i), 1.75f, -0.88f}, {0.17f, 0.26f, 0.06f}, i & 1 ? Color{240, 196, 30, 255} : Color{236, 104, 26, 255}); m.indexar(); malha[QUIOSQUE] = m.upload(); }
  { MeshData m; for (int i = 0; i < 4; ++i) caixa(m, {0, 0.44f, -0.17f + 0.115f * float(i)}, {0.85f, 0.018f, 0.048f}, madeira); for (int i = 0; i < 3; ++i) caixa(m, {0, 0.60f + 0.13f * float(i), -0.25f - 0.02f * float(i)}, {0.85f, 0.05f, 0.016f}, madeira); for (float s : {-0.66f, 0.66f}) { caixa(m, {s, 0.1f, 0}, {0.035f, 0.32f, 0.20f}, Color{40, 42, 46, 255}); caixa(m, {s, 0.65f, -0.28f}, {0.025f, 0.26f, 0.025f}, Color{40, 42, 46, 255}); } m.indexar(); malha[BANCO] = m.upload(); }
  { MeshData m; const Vector3 a{0, -0.25f, -0.18f}, b{0, 1.75f, 1.75f}; for (int i = 0; i < 4; ++i) { const float r = 0.011f, s = i & 1 ? r : -r, u = i & 2 ? r : -r; m.quad2({a.x + s, a.y + u, a.z}, {a.x + (i & 2 ? -s : s), a.y - (i & 2 ? u : -u), a.z}, b, b, Color{50, 44, 38, 255}); }
    caixa(m, {0, -0.06f, 0.02f}, {0.03f, 0.05f, 0.05f}, aco); const Vector3 l{0, -1.35f, 5.4f}; m.quad2(b, {b.x + 0.006f, b.y, b.z}, {l.x + 0.006f, l.y, l.z}, l, Color{226, 226, 226, 255}); caixa(m, {0, -1.33f, 5.4f}, {0.035f, 0.05f, 0.035f}, Color{220, 40, 34, 255}); malha[VARA] = m.upload(); } // vara, linha e boia
  { MeshData m; const Color corpoP{140, 118, 92, 255}, verde{30, 92, 60, 255}; Formas::bola(m, {0, 0.06f, 0}, 0.12f, 0.10f, 0.23f, corpoP); Formas::bola(m, {0, 0.13f, -0.22f}, 0.05f, 0.05f, 0.09f, Color{60, 52, 46, 255}); Formas::bola(m, {0, 0.18f, 0.17f}, 0.045f, 0.10f, 0.05f, verde); Formas::bola(m, {0, 0.29f, 0.20f}, 0.055f, 0.055f, 0.07f, verde); Formas::bola(m, {0, 0.275f, 0.29f}, 0.03f, 0.014f, 0.05f, Color{226, 170, 40, 255});
    for (float s : {-1.f, 1.f}) Formas::bola(m, {s * 0.10f, 0.09f, -0.04f}, 0.035f, 0.06f, 0.16f, Color{112, 92, 72, 255}); m.indexar(); malha[PATO] = m.upload(); }
}

void LagoVivo::descarregar(Physics &phys) { desmontar(phys); for (Mesh &m : malha) if (m.vertexCount) { UnloadMesh(m); m = Mesh{}; } }

void LagoVivo::desmontar(Physics &phys) {
  for (int i = 0; i < nCorpos; ++i) { phys.bodies().RemoveBody(corpo[std::size_t(i)]); phys.bodies().DestroyBody(corpo[std::size_t(i)]); }
  nCorpos = nTrilha = nBanco = nPesca = nNaAgua = 0; montado = false;
}

bool LagoVivo::montar(float lx, float lz, const Streamer &mapa, const Terrain &ter, Physics &phys) {
  const Lagos &L = ter.lagos; bool piscina = false; float melhor = 0;
  const auto agua = [&](float x, float z) { const float d = L.margem(x, z, &piscina); return d > 0 && piscina ? 0.f : d; };
  for (int i = -42; i <= 42; ++i) for (int j = -42; j <= 42; ++j) { // o meio da maior parte aberta do lago, dando preferência à que fica perto do parque
    const float x = lx + 10.f * float(i), z = lz + 10.f * float(j), d = agua(x, z); if (d <= 0) continue;
    if (const float nota = std::min(d, 60.f) - 0.10f * std::hypot(x - lx, z - lz); d > 14.f && (melhor == 0 || nota > melhor)) { melhor = nota; cx = x; cz = z; }
  }
  if (melhor == 0 || !mapa.ready(cx, cz)) return false;
  nivel = mapa.height(cx, cz); const float dentro = std::min(16.f, agua(cx, cz) * 0.45f);
  std::array<float, ANG> r{}, s{}; std::array<bool, ANG> bom{}; std::array<Vector3, ANG> margem{};
  const auto dir = [](int a) { const float g = 2 * PI * float(a) / ANG; return Vector2{std::sin(g), std::cos(g)}; };
  const auto altura = [&](float x, float z, bool &livre) { // chão da margem; `livre`: nada construído em cima
    const float h = mapa.height(x, z); JPH::RRayCast raio{JPH::RVec3(x, h + 14.f, z), JPH::Vec3(0, -13.2f, 0)}; JPH::RayCastResult hit; livre = !phys.sys.GetNarrowPhaseQuery().CastRay(raio, hit); return h; };
  for (int a = 0; a < ANG; ++a) {
    const Vector2 d = dir(a); float q = 2; while (q < 420.f && agua(cx + d.x * q, cz + d.y * q) > dentro) q += 2.f; r[std::size_t(a)] = q - 2.f;
    while (q < 440.f && agua(cx + d.x * q, cz + d.y * q) > 0) q += 1.f; s[std::size_t(a)] = q; float f = q; while (f < q + 14.f && agua(cx + d.x * f, cz + d.y * f) > -5.f) f += 0.5f; // caminho: 5 m para fora da água
    const float x = cx + d.x * f, z = cz + d.y * f; bool livre = false; const float h = mapa.ready(x, z) ? altura(x, z, livre) : 0.f; Vector3 rua; float rumo; margem[std::size_t(a)] = {x, h, z};
    bom[std::size_t(a)] = q < 430.f && f < q + 13.f && livre && h > nivel - 0.2f && h < nivel + 3.f && (!mapa.nearestRoad(x, z, rua, rumo) || std::hypot(rua.x - x, rua.z - z) > 6.f);
  }
  std::array<float, ANG> m{}; raio = 0;
  const auto fechar = [&]() { // laço liso por dentro dos raios
  for (int a = 0; a < ANG; ++a) { float k = 1e9f; for (int j = -2; j <= 2; ++j) k = std::min(k, r[std::size_t((a + j + ANG) % ANG)]); m[std::size_t(a)] = k; }
  for (int a = 0; a <= ANG; ++a) { const auto M = [&](int j) { return m[std::size_t((a + j + ANG) % ANG)]; }; const float k = (M(-1) + 2.f * M(0) + M(1)) * 0.25f; const Vector2 d = dir(a); volta[std::size_t(a)] = {d.x * k, d.y * k}; }
  acum[0] = 0; for (int a = 0; a < ANG; ++a) { const Vector2 p = volta[std::size_t(a)], q = volta[std::size_t(a + 1)]; acum[std::size_t(a + 1)] = acum[std::size_t(a)] + std::hypot(q.x - p.x, q.y - p.y); }
  }; fechar(); for (const float k : s) raio = std::max(raio, k);
  // ---- o trecho contínuo mais longo da margem ----
  const auto liga = [&](int a) { const Vector3 p = margem[std::size_t(a % ANG)], q = margem[std::size_t((a + 1) % ANG)]; return bom[std::size_t(a % ANG)] && bom[std::size_t((a + 1) % ANG)] && std::hypot(q.x - p.x, q.z - p.z) < 16.f; };
  int de = 0, n = 0; for (int a = 0; a < ANG; ++a) { int k = 0; while (k < ANG && liga(a + k)) ++k; if (k > n) { n = k; de = a; } }
  nTrilha = n > 1 ? n + 1 : 0; anda[0] = 0;
  for (int k = 0; k < nTrilha; ++k) { trilha[std::size_t(k)] = margem[std::size_t((de + k) % ANG)]; if (k) { const Vector3 p = trilha[std::size_t(k - 1)], q = trilha[std::size_t(k)]; anda[std::size_t(k)] = anda[std::size_t(k - 1)] + std::hypot(q.x - p.x, q.z - p.z); } }
  // ---- píer: onde a margem boa fica mais perto do parque ----
  int melhorA = -1; float bd = 1e9f; for (int k = 1; k + 1 < nTrilha; ++k) if (const Vector3 p = trilha[std::size_t(k)]; std::hypot(p.x - lx, p.z - lz) < bd) { bd = std::hypot(p.x - lx, p.z - lz); melhorA = (de + k) % ANG; }
  const auto solido = [&](JPH::Vec3 h, float x, float y, float z, float yaw) { if (nCorpos < CORPOS) corpo[std::size_t(nCorpos++)] = phys.addStaticBox(h, JPH::RVec3(x, y, z), yaw); };
  if (melhorA >= 0) {
    // o movimento fica em volta do píer: o caminho da margem encolhe para perto dele e os barcos dão a volta num laço ali na frente
    int kp = 0; for (int k = 0; k < nTrilha; ++k) if ((de + k) % ANG == melhorA) kp = k;
    int k0 = kp, k1 = kp; while (k0 > 0 && anda[std::size_t(kp)] - anda[std::size_t(k0)] < PERTO) --k0; while (k1 + 1 < nTrilha && anda[std::size_t(k1)] - anda[std::size_t(kp)] < PERTO) ++k1;
    for (int k = k0; k <= k1; ++k) trilha[std::size_t(k - k0)] = trilha[std::size_t(k)]; nTrilha = k1 - k0 + 1; for (int k = 1; k < nTrilha; ++k) { const Vector3 p = trilha[std::size_t(k - 1)], q = trilha[std::size_t(k)]; anda[std::size_t(k)] = anda[std::size_t(k - 1)] + std::hypot(q.x - p.x, q.z - p.z); }
    const Vector2 d = dir(melhorA); const float q = s[std::size_t(melhorA)] + 1.2f; pierX = cx + d.x * q; pierZ = cz + d.y * q; pierYaw = std::atan2(-d.x, -d.y);
    const float fx = -d.x, fz = -d.y; solido(JPH::Vec3(LARGO_PIER, 0.4f, 6.f), pierX + fx * 5.9f, nivel + ALTO_PIER - 0.4f, pierZ + fz * 5.9f, pierYaw);
    for (int i = 0; i < 2; ++i) { const float z = -0.9f + 0.4f * float(i), y = ALTO_PIER * float(i + 1) / 3.f; solido(JPH::Vec3(LARGO_PIER, 0.3f, 0.2f), pierX + fx * z, nivel + y - 0.3f, pierZ + fz * z, pierYaw); }
    quiX = pierX - fx * 6.f + fz * 4.2f; quiZ = pierZ - fz * 6.f - fx * 4.2f; bool livre = false; quiY = altura(quiX, quiZ, livre); quiYaw = pierYaw - PI * 0.5f; if (!livre) quiY = -1e6f;
    else { const float c = std::cos(quiYaw), sn = std::sin(quiYaw); solido(JPH::Vec3(1.55f, 0.6f, 0.15f), quiX + sn, quiY + 0.6f, quiZ + c, quiYaw); solido(JPH::Vec3(1.55f, 1.3f, 0.1f), quiX - sn, quiY + 1.3f, quiZ - c, quiYaw); for (float k : {-1.5f, 1.5f}) solido(JPH::Vec3(0.08f, 1.3f, 1.f), quiX + c * k, quiY + 1.3f, quiZ - sn * k, quiYaw); }
  } else { pierX = 1e9f; quiY = -1e6f; }
  if (melhorA >= 0) { // laço dos barcos: recomeça os raios de um ponto na frente do píer
    const Vector2 d = dir(melhorA); float bx = cx, bz = cz, bm = 0; for (float q = 45.f; q < 110.f; q += 5.f) { const float x = pierX - d.x * q, z = pierZ - d.y * q, a = std::min(agua(x, z), 70.f); if (a > bm) { bm = a; bx = x; bz = z; } }
    if (bm > 22.f) { raio = PERTO + LACO; cx = bx; cz = bz;
      for (int a = 0; a < ANG; ++a) { const Vector2 e = dir(a); float q = 2; while (q < LACO && agua(cx + e.x * q, cz + e.y * q) > 14.f && std::hypot(cx + e.x * q - pierX, cz + e.y * q - pierZ) > 17.f) q += 1.f; r[std::size_t(a)] = q - 1.f; }
      fechar(); }
  }
  // ---- bancos de frente para a água e pescadores na beira ----
  const float total = nTrilha > 1 ? anda[std::size_t(nTrilha - 1)] : 0.f; const auto longePier = [&](float x, float z) { return std::hypot(x - pierX, z - pierZ) > 7.f && std::hypot(x - quiX, z - quiZ) > 5.f; };
  for (int k = 0; k < MAX_BANCOS + MAX_PESCA && total > 30.f; ++k) {
    Vector3 p; float yaw; naMargem(total * (float(k) + 0.5f) / float(MAX_BANCOS + MAX_PESCA), p, yaw); const float dx = cx - p.x, dz = cz - p.z, l = std::hypot(dx, dz); const bool peixe = k % 3 == 1; const float vai = peixe ? 3.6f : 1.6f; bool livre;
    Lugar g{p.x + dx / l * vai, 0, p.z + dz / l * vai, std::atan2(dx, dz), 0}; g.y = altura(g.x, g.z, livre); if (!livre || !longePier(g.x, g.z)) continue;
    if (peixe) { if (nPesca < MAX_PESCA && agua(g.x, g.z) < -0.4f) pesca[std::size_t(nPesca++)] = g; }
    else if (nBanco < MAX_BANCOS && agua(g.x, g.z) < -1.5f) { g.n = k % 4 == 0 ? 0 : 1 + k % 2; banco[std::size_t(nBanco++)] = g; solido(JPH::Vec3(0.85f, 0.25f, 0.22f), g.x, g.y + 0.22f, g.z, g.yaw); }
  }
  // ---- frota ----
  constexpr int T[MAX_BARCOS] = {CISNE, PEDALINHO, BOTE, CISNE, VELEIRO, PEDALINHO, CISNE, BOTE, PEDALINHO, VELEIRO, CISNE};
  constexpr Color C[5] = {{228, 180, 40, 255}, {54, 132, 196, 255}, {204, 62, 52, 255}, {74, 156, 96, 255}, {238, 238, 232, 255}};
  for (int i = 0; i < MAX_BARCOS; ++i) { // cada volta tem um só sentido e uma velocidade por tipo: quem está na mesma não se alcança
    Barco &b = barco[std::size_t(i)]; const int faixa = i % 4; b.tipo = T[i]; b.gente = b.tipo == VELEIRO ? 1 : b.tipo == BOTE ? 1 + i % 2 : 2; b.cor = b.tipo == CISNE ? WHITE : C[i % 5];
    b.fator = 0.94f - 0.22f * float(faixa); b.v = (faixa & 1 ? -1.f : 1.f) * (0.75f + 0.12f * float(faixa)); b.folga = acum[ANG] * b.fator * (float(i / 4) / 3.f + 0.09f * float(faixa)); b.fora = i >= quantosBarcos();
  }
  TraceLog(LOG_INFO, "RJ: lago do Parque da Cidade: meio (%.0f, %.0f), volta de %.0f m, margem de %.0f m, %d bancos, %d pescadores, pier %s", double(cx), double(cz), double(acum[ANG]), double(total), nBanco, nPesca, melhorA >= 0 ? "sim" : "NAO");
  return montado = true;
}

Vector2 LagoVivo::naVolta(float s, float f, float &yaw) const {
  s = std::fmod(s / f, acum[ANG]); if (s < 0) s += acum[ANG];
  int a = int(std::upper_bound(acum.begin(), acum.end(), s) - acum.begin()) - 1; a = std::clamp(a, 0, ANG - 1);
  const Vector2 p = volta[std::size_t(a)], q = volta[std::size_t(a + 1)]; const float d = acum[std::size_t(a + 1)] - acum[std::size_t(a)], u = d > 1e-4f ? (s - acum[std::size_t(a)]) / d : 0.f;
  // rumo: mistura o do trecho com o do vizinho, para a proa girar sem saltos
  const auto rumo = [&](int k) { const Vector2 o = volta[std::size_t((k + ANG) % ANG)], e = volta[std::size_t((k + ANG) % ANG + 1)]; return std::atan2(e.x - o.x, e.y - o.y); };
  const float r0 = rumo(a), r1 = rumo(u < 0.5f ? a - 1 : a + 1); yaw = r0 + std::remainder(r1 - r0, 2 * PI) * std::fabs(u - 0.5f);
  return {cx + (p.x + (q.x - p.x) * u) * f, cz + (p.y + (q.y - p.y) * u) * f};
}

bool LagoVivo::naMargem(float s, Vector3 &p, float &yaw) const {
  if (nTrilha < 2) return false;
  int k = 0; while (k + 2 < nTrilha && s > anda[std::size_t(k + 1)]) ++k;
  const Vector3 a = trilha[std::size_t(k)], b = trilha[std::size_t(k + 1)]; const float d = anda[std::size_t(k + 1)] - anda[std::size_t(k)], u = std::clamp((s - anda[std::size_t(k)]) / std::max(d, 1e-3f), 0.f, 1.f);
  p = Vector3Lerp(a, b, u); yaw = std::atan2(b.x - a.x, b.z - a.z); return true;
}

int LagoVivo::quantosBarcos() const { return int(float(MAX_BARCOS) * std::clamp(std::min(hora - 6.5f, 18.8f - hora), 0.f, 1.f) * (1.f - std::min(1.f, chuva * 2.5f)) + 0.5f); }

bool LagoVivo::pontoDeFoto(int k, Vector3 &p) const {
  if (!montado || k < 0) return false;
  if (k < MAX_BARCOS) { const Barco &b = barco[std::size_t(k)]; float yaw; const Vector2 q = naVolta(b.folga + b.v * t, b.fator, yaw); p = {q.x, nivel, q.y}; return true; }
  const bool peixe = k < 30; const int i = k - (peixe ? 20 : 30); if (i < 0 || i >= (peixe ? nPesca : nBanco)) return false;
  const Lugar &g = peixe ? pesca[std::size_t(i)] : banco[std::size_t(i)]; p = {g.x, g.y, g.z}; return true;
}

void LagoVivo::update(float dt, float h, float ch, Vector3 j, bool tem, float lx, float lz, const Streamer &mapa, const Terrain &ter, Physics &phys) {
  hora = h; chuva = ch; const float d = tem ? std::hypot(j.x - lx, j.z - lz) : 1e9f;
  if (montado) { if (d > 760.f) desmontar(phys); else t += dt; return; }
  if (d > 560.f || (espera -= dt) > 0) return;
  espera = 1.5f; if (mapa.pending() == 0) montar(lx, lz, mapa, ter, phys); // o lago inteiro já chegou
}

void LagoVivo::draw(Multidao &md, const Material &mat, Vector3 cam) {
  nGente = 0; if (!montado || std::hypot(cam.x - cx, cam.z - cz) > raio + 320.f) return;
  Frustum olhar; olhar.daCameraAtual(); const bool fraco = md.detalheAte <= 10.f; const float ateGente = fraco ? 55.f : 110.f, ateBarco = fraco ? 220.f : 420.f;
  const auto dist2 = [&](float x, float z) { return (x - cam.x) * (x - cam.x) + (z - cam.z) * (z - cam.z); };
  const auto naTela = [&](float x, float y, float z, float r, float alto) { return olhar.contem(BoundingBox{{x - r, y - 0.5f, z - r}, {x + r, y + alto, z + r}}); };
  const auto em = [](float x, float y, float z, float yaw) { return MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(x, y, z)); };
  Color &tinta = mat.maps[MATERIAL_MAP_DIFFUSE].color; const Color antes = tinta;
  const int querem = quantosBarcos();
  struct Assento { Matrix m; int tipo; int pose; float fase; }; std::array<Assento, MAX_BARCOS * 2> sentado; int nS = 0; nNaAgua = 0;
  // ---- barcos: balançam na água e vão na volta deles ----
  for (int i = 0; i < MAX_BARCOS; ++i) {
    Barco &b = barco[std::size_t(i)]; float yaw; const Vector2 p = naVolta(b.folga + b.v * t, b.fator, yaw); if (b.v < 0) yaw += PI;
    const float d2 = dist2(p.x, p.y); const bool visto = d2 < ateBarco * ateBarco && naTela(p.x, nivel, p.y, 2.4f, 5.6f);
    if (const bool quer = i < querem; quer == b.fora && !visto) b.fora = !quer; // só sai ou volta longe dos olhos
    if (b.fora) continue; ++nNaAgua; if (!visto) continue;
    const float w = t * 1.3f + float(i) * 1.9f, aderna = b.tipo == VELEIRO ? 0.13f : 0.f; const Matrix m = MatrixMultiply(MatrixMultiply(MatrixRotateZ(0.025f * std::sin(w) + aderna), MatrixRotateX(0.018f * std::sin(w * 0.77f))), em(p.x, nivel + 0.03f * std::sin(w * 0.9f), p.y, yaw));
    tinta = b.cor; DrawMesh(malha[b.tipo], mat, m); tinta = WHITE; const float rema = t * 2.2f + float(i);
    if (b.tipo == BOTE && d2 < 150.f * 150.f) for (float s : {1.f, -1.f}) { // remos presos na borda: entram na água, puxam e voltam por cima, com o cabo na mão de quem rema
      const float giro = -0.46f * std::sin(rema), desce = 0.30f - 0.12f * std::cos(rema);
      DrawMesh(malha[REMO], mat, MatrixMultiply(MatrixMultiply(MatrixMultiply(MatrixRotateZ(s > 0 ? -desce : PI + desce), MatrixRotateY(s * giro)), MatrixTranslate(s * 0.60f, 0.42f, -0.52f)), m)); }
    if (d2 > ateGente * ateGente) continue;
    for (int g = 0; g < b.gente; ++g) { const bool bote = b.tipo == BOTE; const Vector3 a = bote ? Vector3{0, 0.43f, g ? -1.15f : -0.10f} : b.tipo == VELEIRO ? Vector3{0.22f, 0.44f, -0.85f} : Vector3{g ? -0.34f : 0.34f, 0.46f, -0.12f};
      sentado[std::size_t(nS++)] = {MatrixMultiply(MatrixMultiply(MatrixRotateY(bote && !g ? PI : 0.f), MatrixTranslate(a.x, a.y, a.z)), m), int(mistura(unsigned(i * 7 + g + 301)) % 97u), bote && !g ? int(Multidao::REMAR) : int(Multidao::NADA), std::sin(rema)}; }
  }
  // ---- píer com os barcos amarrados, quiosque e bancos ----
  if (pierX < 1e8f) {
    const float fx = std::sin(pierYaw), fz = std::cos(pierYaw); if (naTela(pierX + fx * 5.f, nivel, pierZ + fz * 5.f, 8.f, 3.f)) {
      DrawMesh(malha[PIER], mat, em(pierX, nivel, pierZ, pierYaw)); constexpr Malha A[4] = {CISNE, PEDALINHO, BOTE, CISNE};
      for (int k = 0; k < 4; ++k) { const float l = k & 1 ? -2.15f : 2.15f, z = k < 2 ? 6.6f : 10.2f, w = t * 1.1f + float(k) * 2.f; tinta = A[k] == CISNE ? WHITE : Color{54, 132, 196, 255}; DrawMesh(malha[A[k]], mat, MatrixMultiply(MatrixRotateZ(0.02f * std::sin(w)), em(pierX + fx * z + fz * l, nivel + 0.02f * std::sin(w * 1.2f), pierZ + fz * z - fx * l, pierYaw))); } tinta = WHITE; }
    if (quiY > -1e5f && naTela(quiX, quiY, quiZ, 2.4f, 3.f)) DrawMesh(malha[QUIOSQUE], mat, em(quiX, quiY, quiZ, quiYaw));
  }
  for (int i = 0; i < nBanco; ++i) if (const Lugar &g = banco[std::size_t(i)]; dist2(g.x, g.z) < 130.f * 130.f && naTela(g.x, g.y, g.z, 1.f, 1.2f)) DrawMesh(malha[BANCO], mat, em(g.x, g.y, g.z, g.yaw));
  // ---- patos: três bandos nadando devagar perto da margem ----
  for (int i = 0; i < PATOS; ++i) { const int bando = i % 3; float yaw; const Vector2 p = naVolta(acum[ANG] * (0.13f + 0.31f * float(bando)) + 0.22f * t + 0.9f * float(i / 3) + 0.4f * std::sin(t * 0.21f + float(i)), 1.f, yaw); const float l = (float((i * 5) % 4) - 1.5f) * 0.8f + 0.3f * std::sin(t * 0.17f + float(i) * 2.f), x = p.x + std::cos(yaw) * l, z = p.y - std::sin(yaw) * l;
    if (dist2(x, z) < 90.f * 90.f && naTela(x, nivel, z, 0.4f, 0.6f)) DrawMesh(malha[PATO], mat, em(x, nivel + 0.012f * std::sin(t * 2.f + float(i)), z, yaw + 0.35f * std::sin(t * 0.33f + float(i) * 1.7f))); }
  // ---- gente ----
  if (!md.pronto()) { tinta = antes; return; }
  std::array<Matrix, MAX_PESCA> varas; int nV = 0; md.comecar();
  for (int i = 0; i < nS; ++i) { const Assento &a = sentado[std::size_t(i)]; md.pega = a.pose; md.remada = a.fase; md.desenharNoBanco(md.tipo(a.tipo), Multidao::SENTAR, 0.5f, a.m); ++nGente; }
  const auto pessoa = [&](int var, Multidao::Clipe c, float fase, float x, float y, float z, float yaw) { if (dist2(x, z) > ateGente * ateGente || !naTela(x, y, z, 0.7f, 2.2f)) return false; md.jeito = 901u + unsigned(var) * 13u; md.desenhar(md.tipo(var), c, fase, x, y, z, yaw); ++nGente; return true; };
  const float cheio = std::clamp(std::min(hora - 5.5f, 21.f - hora), 0.15f, 1.f) * (1.f - 0.7f * std::min(1.f, chuva * 1.5f));
  for (int i = 0; i < nBanco; ++i) { const Lugar &g = banco[std::size_t(i)]; if (parte(mistura(unsigned(i) + 77u)) > cheio) continue;
    for (int k = 0; k < g.n; ++k) { const float l = g.n > 1 ? (k ? 0.42f : -0.42f) : 0.1f; pessoa(int(mistura(unsigned(i * 3 + k) + 500u) % 97u), Multidao::SENTAR, 0.5f, g.x + std::cos(g.yaw) * l, g.y, g.z - std::sin(g.yaw) * l, g.yaw); } }
  for (int i = 0; i < nPesca; ++i) { const Lugar &g = pesca[std::size_t(i)]; if (parte(mistura(unsigned(i) + 991u)) > cheio) continue; md.pega = Multidao::EMPURRA;
    if (pessoa(int(mistura(unsigned(i) + 900u) % 97u), Multidao::PARADO, t / 3.2f + float(i) * 0.3f, g.x, g.y, g.z, g.yaw)) { const Vector3 m = md.mao(true); varas[std::size_t(nV++)] = MatrixMultiply(MatrixRotateX(0.05f * std::sin(t * 0.8f + float(i))), em(m.x, m.y, m.z, g.yaw)); } md.pega = Multidao::NADA; }
  if (pierX < 1e8f) { const float fx = std::sin(pierYaw), fz = std::cos(pierYaw); // quem espera a vez no píer e no quiosque
    const auto noPier = [&](int v, float l, float z, float r, Multidao::Clipe c) { if (cheio > 0.5f) pessoa(v, c, t / Multidao::duracao(c) + float(v) * 0.13f, pierX + fx * z + fz * l, nivel + ALTO_PIER, pierZ + fz * z - fx * l, pierYaw + r); };
    noPier(11, 0.5f, 8.6f, 1.4f, Multidao::CONVERSAR); noPier(24, -0.5f, 8.8f, -1.7f, Multidao::CONVERSAR); noPier(37, 0.1f, 11.2f, 0.f, Multidao::TELEFONE); // fotografa o lago
    if (quiY > -1e5f && cheio > 0.5f) { const float c = std::cos(quiYaw), s = std::sin(quiYaw); pessoa(52, Multidao::ESPERA, t / 5.f, quiX + s * 0.35f, quiY + 0.08f, quiZ + c * 0.35f, quiYaw); pessoa(63, Multidao::CONVERSAR, t / 4.f, quiX + s * 1.75f + c * 0.4f, quiY, quiZ + c * 1.75f - s * 0.4f, quiYaw + PI); pessoa(70, Multidao::PARADO, t / 3.2f, quiX + s * 1.95f - c * 0.5f, quiY, quiZ + c * 1.95f + s * 0.5f, quiYaw + PI); } }
  if (const float total = nTrilha > 1 ? anda[std::size_t(nTrilha - 1)] : 0.f; total > 60.f) for (int i = 0; i < GRUPOS; ++i) { // rodinhas de conversa na grama, um pouco para dentro
    if (parte(mistura(unsigned(i) + 4021u)) > cheio) continue; Vector3 p; float yaw; naMargem(total * (float(i) + 0.8f) / (float(GRUPOS) + 0.6f), p, yaw); const float gx = p.x + (p.x - cx) / std::hypot(p.x - cx, p.z - cz) * 2.2f, gz = p.z + (p.z - cz) / std::hypot(p.x - cx, p.z - cz) * 2.2f; const int n = 2 + i % 2;
    if (std::hypot(gx - quiX, gz - quiZ) < 6.f) continue;
    for (int k = 0; k < n; ++k) { const float a = float(i) + 2.f * PI * float(k) / float(n), fase = t / 5.f + 0.37f * float(i + k); const bool fala = int(t / 4.f + float(i)) % n == k; pessoa(int(mistura(unsigned(i * 5 + k) + 7001u) % 97u), fala ? Multidao::CONVERSAR : k == 1 && i % 3 == 0 ? Multidao::TELEFONE : Multidao::ESPERA, fase, gx + std::sin(a) * 0.72f, p.y, gz + std::cos(a) * 0.72f, a + PI); } }
  if (const float total = nTrilha > 1 ? anda[std::size_t(nTrilha - 1)] : 0.f; total > 30.f) for (int i = 0; i < MAX_ANDA; ++i) { // caminha até o fim do trecho, olha o lago e volta
    const unsigned u = mistura(unsigned(i) + 1234u); if (float(i) >= float(MAX_ANDA) * cheio) break; const bool corre = i % 3 == 2; const int tp = md.tipo(int(u % 97u)); const float v = (corre ? 2.7f : 1.2f) * (0.88f + 0.24f * parte(u >> 7)), perna = total / v, pausa = corre ? 1.5f : 6.f, ciclo = 2.f * (perna + pausa);
    float q = std::fmod(t + ciclo * parte(u >> 3), ciclo); const bool volta2 = q >= perna + pausa; if (volta2) q -= perna + pausa; const bool para = q > perna; const float s = std::min(q, perna) * v; Vector3 p; float yaw; naMargem(volta2 ? total - s : s, p, yaw); if (volta2) yaw += PI;
    const float lado = volta2 ? -0.7f : 0.7f; p.x += std::cos(yaw) * std::fabs(lado); p.z -= std::sin(yaw) * std::fabs(lado); const float lago = std::atan2(cx - p.x, cz - p.z), vira = para ? std::min(1.f, (q - perna) * 1.6f) * std::min(1.f, (perna + pausa - q) * 1.6f) : 0.f; const Multidao::Clipe c = para ? Multidao::PARADO : corre ? Multidao::CORRER : Multidao::ANDAR;
    pessoa(int(u % 97u), c, para ? q / 3.2f : s / md.passada(tp, c), p.x, p.y, p.z, yaw + std::remainder(lago - yaw, 2 * PI) * vira); }
  md.fim(); for (int i = 0; i < nV; ++i) DrawMesh(malha[VARA], mat, varas[std::size_t(i)]);
  tinta = antes;
}
