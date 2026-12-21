#include <array>
#include <cstdlib>
#include "map/ChunkBuilder.hpp"
#include "map/MapConfig.hpp"
#include "map/Triangulate.hpp"
#include "game/Guia.hpp"
#include <Jolt/Physics/Collision/Shape/HeightFieldShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>

using JPH::Vec3;

namespace {
// ---- tabelas de dados (cores e larguras) ----
constexpr Color PARK{88, 132, 64, 255}, WATER{52, 96, 128, 255};

inline std::uint32_t hashU(std::uint64_t x) { x ^= x >> 33; x *= 0xff51afd7ed558ccdULL; x ^= x >> 33; x *= 0xc4ceb9fe1a85ec53ULL; x ^= x >> 33; return std::uint32_t(x); }
inline float rnd(std::uint64_t s, int k) { return (hashU(s * 31 + std::uint64_t(k)) & 0xFFFFFF) / 16777216.f; }
inline bool str(const MVT::Value *v, const char *s) { return v && v->kind == MVT::Value::STR && v->s == s; }

/** Largura (m) e "nível" (ordem de desenho) por classe de via do Overture. 0 = não desenha. */
void roadStyle(const std::string &cls, float &w, int &rank, bool &car) {
  struct R { const char *c; float w; int r; bool car; };
  static const R T[] = {{"motorway", 14, 6, true}, {"trunk", 12, 5, true}, {"primary", 10, 4, true}, {"secondary", 9, 3, true}, {"tertiary", 8, 2, true},
                        {"residential", 7, 1, true}, {"living_street", 6, 1, true}, {"unclassified", 6, 1, true}, {"unknown", 6, 1, true}, {"service", 4.5f, 0, true},
                        {"pedestrian", 3, 0, false}, {"footway", 2.2f, 0, false}, {"sidewalk", 2.2f, 0, false}, {"path", 2, 0, false}, {"steps", 2, 0, false}, {"cycleway", 2.2f, 0, false}};
  for (const R &r : T) if (cls == r.c) { w = r.w; rank = r.r; car = r.car; return; }
  w = 0; rank = 0; car = false;
}

/** Copia para o fim de `a` os vértices de `b` a partir do vértice `v0`. */
void anexarDesde(MeshData &a, const MeshData &b, std::size_t v0) {
  auto poe = [v0](auto &d, const auto &o, int k) { d.insert(d.end(), o.begin() + std::ptrdiff_t(v0) * k, o.end()); };
  poe(a.pos, b.pos, 3); poe(a.nrm, b.nrm, 3); poe(a.uv, b.uv, 2); poe(a.inf, b.inf, 2); poe(a.col, b.col, 4);
}

/** Junta `b` no fim de `a` (mesma ordem dos triângulos: o chão sai terreno → áreas → ruas, como antes). */
void anexar(MeshData &a, const MeshData &b) {
  a.pos.insert(a.pos.end(), b.pos.begin(), b.pos.end()); a.nrm.insert(a.nrm.end(), b.nrm.begin(), b.nrm.end());
  a.uv.insert(a.uv.end(), b.uv.begin(), b.uv.end()); a.inf.insert(a.inf.end(), b.inf.begin(), b.inf.end());
  a.col.insert(a.col.end(), b.col.begin(), b.col.end());
}

/**
 * Divide a sopa de triângulos `m` pelas células do bloco (o centro de cada triângulo decide a célula) e cria um
 * pedaço por célula — mais de um se passar de MAX_VERTS. A caixa de cada pedaço cobre TODOS os seus vértices, então
 * um prédio que atravessa a divisa entra inteiro nas caixas das duas células (o recorte nunca abre buraco).
 * Roda na thread de carregamento (aloca à vontade); a ordem dos triângulos dentro da célula é preservada.
 */
void particionar(const MeshData &m, std::uint8_t tipo, float x0, float z0, std::vector<PecaMalha> &out) {
  const std::size_t nTri = m.verts() / 3;
  if (!nTri) return;
  constexpr int N = ChunkData::CELULAS;
  constexpr float LADO = ChunkData::SIZE / N;
  std::vector<std::uint8_t> cel(nTri);
  int conta[N * N] = {};
  for (std::size_t t = 0; t < nTri; ++t) {
    const float *p = &m.pos[t * 9];
    const float cx = (p[0] + p[3] + p[6]) * (1.f / 3.f), cz = (p[2] + p[5] + p[8]) * (1.f / 3.f);
    const int ix = std::clamp(int(std::floor((cx - x0) / LADO)), 0, N - 1), iz = std::clamp(int(std::floor((cz - z0) / LADO)), 0, N - 1);
    cel[t] = std::uint8_t(iz * N + ix);
    ++conta[cel[t]];
  }
  constexpr std::size_t MAX_TRI = ChunkData::MAX_VERTS / 3;
  for (int c = 0; c < N * N; ++c) {
    std::size_t resta = std::size_t(conta[c]), t = 0;
    while (resta) {
      const std::size_t n = std::min(resta, MAX_TRI);
      PecaMalha pc; pc.tipo = tipo;
      MeshData &d = pc.malha;
      d.pos.reserve(n * 9); d.nrm.reserve(n * 9); d.uv.reserve(n * 6); d.inf.reserve(n * 6); d.col.reserve(n * 12);
      Vector3 lo{1e30f, 1e30f, 1e30f}, hi{-1e30f, -1e30f, -1e30f};
      for (std::size_t k = 0; k < n; ++t) {
        if (cel[t] != c) continue;
        d.pos.insert(d.pos.end(), m.pos.begin() + std::ptrdiff_t(t * 9), m.pos.begin() + std::ptrdiff_t(t * 9 + 9));
        d.nrm.insert(d.nrm.end(), m.nrm.begin() + std::ptrdiff_t(t * 9), m.nrm.begin() + std::ptrdiff_t(t * 9 + 9));
        d.uv.insert(d.uv.end(), m.uv.begin() + std::ptrdiff_t(t * 6), m.uv.begin() + std::ptrdiff_t(t * 6 + 6));
        d.inf.insert(d.inf.end(), m.inf.begin() + std::ptrdiff_t(t * 6), m.inf.begin() + std::ptrdiff_t(t * 6 + 6));
        d.col.insert(d.col.end(), m.col.begin() + std::ptrdiff_t(t * 12), m.col.begin() + std::ptrdiff_t(t * 12 + 12));
        for (int v = 0; v < 3; ++v) {
          const float *p = &m.pos[t * 9 + std::size_t(v) * 3];
          lo = {std::min(lo.x, p[0]), std::min(lo.y, p[1]), std::min(lo.z, p[2])};
          hi = {std::max(hi.x, p[0]), std::max(hi.y, p[1]), std::max(hi.z, p[2])};
        }
        ++k;
      }
      pc.caixa = {lo, hi};
      out.push_back(std::move(pc));
      resta -= n;
    }
  }
}
}

ChunkBuilder::ChunkBuilder(const Projection &p, Terrain &t)
    : proj(p), ter(t), pmBuild(MapConfig::overtureUrl("buildings"), "overture/buildings"),
      pmTrans(MapConfig::overtureUrl("transportation"), "overture/transportation"), pmBase(MapConfig::overtureUrl("base"), "overture/base"),
      pmPlaces(MapConfig::overtureUrl("places"), "overture/places") {
  proj.toXZ(MapConfig::CENTRO_LON, MapConfig::CENTRO_LAT, cxJ, czJ);
}

ChunkBuilder::TileP ChunkBuilder::tile(PMTiles &pm, const std::string &key, int z, int x, int y) {
  const std::string k = key + "/" + std::to_string(z) + "/" + std::to_string(x) + "/" + std::to_string(y);
  { std::lock_guard<std::mutex> lk(cacheM); auto it = cache.find(k); if (it != cache.end()) return it->second; }
  std::vector<std::uint8_t> bytes;
  auto t = std::make_shared<MVT::Tile>();
  if (!pm.tile(z, x, y, bytes) || !MVT::decode(bytes, *t)) t = nullptr;
  std::lock_guard<std::mutex> lk(cacheM);
  cache[k] = t; cacheOrder.push_back(k);
  if (cacheOrder.size() > 12) { cache.erase(cacheOrder.front()); cacheOrder.erase(cacheOrder.begin()); } // os mais antigos saem
  return t;
}

void ChunkBuilder::toLocal(const MVT::Ring &r, std::uint32_t extent, int z, int tx, int ty, std::vector<Vector3> &out) const {
  out.clear();
  for (const MVT::Point &p : r) {
    const double lon = TileMath::x2lon(tx + double(p.x) / extent, z), lat = TileMath::y2lat(ty + double(p.y) / extent, z);
    float x, zz; proj.toXZ(lon, lat, x, zz);
    out.push_back({x, 0, zz});
  }
}

// ---------------- terreno: malha 128×128 + HeightFieldShape (mesmas amostras) ----------------
void ChunkBuilder::buildTerrain(ChunkData &c) {
  const int N = ChunkData::GRID;
  const float sp = ChunkData::SIZE / float(N - 1);
  c.terrain.mat = Mat::GRAMA;
  std::vector<float> h(std::size_t(N) * N);
  for (int iz = 0; iz < N; ++iz) for (int ix = 0; ix < N; ++ix) h[std::size_t(iz) * N + ix] = ter.height(c.x0 + ix * sp, c.z0 + iz * sp);
  auto P = [&](int ix, int iz) { return Vector3{c.x0 + ix * sp, h[std::size_t(iz) * N + ix], c.z0 + iz * sp}; };
  for (int iz = 0; iz < N - 1; ++iz) for (int ix = 0; ix < N - 1; ++ix) {
    const Vector3 a = P(ix, iz), b = P(ix + 1, iz), cc = P(ix + 1, iz + 1), d = P(ix, iz + 1);
    // capim com manchas de terra nas encostas (inclinação) e variação leve por célula
    const float slope = std::fabs(a.y - cc.y) / sp, v = rnd(std::uint64_t(c.cx * 7919 + ix) * 104729 + std::uint64_t(c.cz * 31 + iz), 1);
    const float k = std::min(1.f, slope * 1.6f);
    Color g{(unsigned char)(112 + 40 * k + v * 14), (unsigned char)(118 - 6 * k + v * 12), (unsigned char)(66 + 18 * k), 255}; // capim mais seco que o dos parques
    c.terrain.tri(a, d, cc, g); c.terrain.tri(a, cc, b, g); // normais para cima (material GRAMA: manchas no shader)
  }
  JPH::HeightFieldShapeSettings hs(h.data(), Vec3(c.x0, 0, c.z0), Vec3(sp, 1, sp), std::uint32_t(N));
  auto r = hs.Create();
  if (r.IsValid()) c.groundShape = r.Get();
}

// ---------------- dados temporários de um bloco ----------------
struct ChunkBuilder::Obra {
  std::vector<float> cv; std::vector<std::uint32_t> ci;                // colisão dos prédios
  struct Poly { float x0, z0, x1, z1; std::vector<Tri::P> p; };
  std::vector<Poly> predios;                                          // contornos (árvore/calçada não entram em prédio)
  struct Calcada { float ax, az, bx, bz, w; bool poste; };
  std::vector<Calcada> calcadas;                                      // ruas que ganham calçada + árvores
  std::vector<Vector3> arvoresParque;                                 // árvores sorteadas nos parques
  std::vector<RoadPiece> pistas;  // pistas do bloco E dos vizinhos até 80 m da borda: calçada não atravessa rua de outro bloco
  bool dentroPredio(float x, float z) const {
    for (const Poly &q : predios) {
      if (x < q.x0 || x > q.x1 || z < q.z0 || z > q.z1) continue;
      bool in = false; // par/ímpar
      for (std::size_t i = 0, j = q.p.size() - 1; i < q.p.size(); j = i++)
        if (((q.p[i].z > z) != (q.p[j].z > z)) && (x < (q.p[j].x - q.p[i].x) * (z - q.p[i].z) / (q.p[j].z - q.p[i].z) + q.p[i].x)) in = !in;
      if (in) return true;
    }
    return false;
  }
};

namespace {
constexpr unsigned PALETTE[] = {0xf1e6d0, 0xe8d9b0, 0xf4f1ea, 0xe7b99b, 0xc9dbe0, 0xd6e2c4, 0xbdb7ad, 0xf0c987, 0xe3c1c1, 0xfafafa};
constexpr unsigned HOUSE[] = {0xf3e3c3, 0xf6d7b0, 0xe9eef0, 0xd9e8cf, 0xf2c9a8, 0xfff4dc, 0xe2d4f0, 0xcfe3ef, 0xf7e08f, 0xe8b9a3};
inline Color hex(unsigned h, float k = 1.f) {
  auto c = [&](unsigned v) { const float f = float(v) * k; return (unsigned char)(f > 255 ? 255 : f); };
  return {c((h >> 16) & 255), c((h >> 8) & 255), c(h & 255), 255};
}
enum Zona { CASA, COMERCIO, INDUSTRIA, TIJOLO, VIDRO, IGREJA, MURO };
inline bool tem(const std::string &s, std::initializer_list<const char *> l) { for (const char *k : l) if (s.find(k) != std::string::npos) return true; return false; }
/** Triângulo de telhado com a face para cima (corrige a ordem). */
void roofTri(MeshData &m, Vector3 a, Vector3 b, Vector3 c, Vector2 ta, Vector2 tb, Vector2 tc, Color col) {
  const float ux = b.x - a.x, uz = b.z - a.z, vx = c.x - a.x, vz = c.z - a.z;
  if (uz * vx - ux * vz >= 0) m.triUV(a, b, c, ta, tb, tc, col); else m.triUV(a, c, b, ta, tc, tb, col);
}
/** Parede de (a) a (b), de y0 a y1; u acumulado ao longo do contorno, v = altura acima de `chao`. Devolve o comprimento. */
float wallQuad(MeshData &m, Vector3 a, Vector3 b, float y0, float y1, float chao, float u0, Color col) {
  const float L = std::hypot(b.x - a.x, b.z - a.z);
  if (L < 0.01f) return 0;
  m.quadUV({a.x, y0, a.z}, {b.x, y0, b.z}, {b.x, y1, b.z}, {a.x, y1, a.z}, {u0, y0 - chao}, {u0 + L, y0 - chao}, {u0 + L, y1 - chao}, {u0, y1 - chao}, col);
  return L;
}
bool convexo(const std::vector<Vector3> &p) {
  int sgn = 0;
  for (std::size_t i = 0, n = p.size(); i < n; ++i) {
    const Vector3 &a = p[i], &b = p[(i + 1) % n], &c = p[(i + 2) % n];
    const float cr = (b.x - a.x) * (c.z - b.z) - (b.z - a.z) * (c.x - b.x);
    const int s = cr > 1e-4f ? 1 : cr < -1e-4f ? -1 : 0;
    if (s && sgn && s != sgn) return false;
    if (s) sgn = s;
  }
  return true;
}
/** Telhado de quatro águas (porte do hipRoof do JS): retângulo → cumeeira no eixo maior; outros convexos → pirâmide. */
void hipRoof(MeshData &m, const std::vector<Vector3> &pts, float h, Color rc) {
  float cx = 0, cz = 0; for (const Vector3 &p : pts) { cx += p.x; cz += p.z; } cx /= float(pts.size()); cz /= float(pts.size());
  Vector2 ridge[2]; int nr = 1; float span;
  if (pts.size() == 4) {
    const float e0 = std::hypot(pts[1].x - pts[0].x, pts[1].z - pts[0].z), e1 = std::hypot(pts[2].x - pts[1].x, pts[2].z - pts[1].z);
    const int i = e0 >= e1 ? 0 : 1; const float La = std::max(e0, e1), Lb = std::min(e0, e1);
    const float dx = (pts[std::size_t(i) + 1].x - pts[std::size_t(i)].x) / La, dz = (pts[std::size_t(i) + 1].z - pts[std::size_t(i)].z) / La, r = std::max(0.f, (La - Lb) / 2);
    span = Lb; ridge[0] = {cx - dx * r, cz - dz * r}; ridge[1] = {cx + dx * r, cz + dz * r}; nr = 2;
  } else {
    float A = 0; for (std::size_t i = 0, n = pts.size(); i < n; ++i) A += pts[i].x * pts[(i + 1) % n].z - pts[(i + 1) % n].x * pts[i].z;
    span = std::sqrt(std::fabs(A * 0.5f)); ridge[0] = {cx, cz};
  }
  const float rise = std::min(2.6f, 0.3f * span), top = h + rise;
  m.mat = Mat::TELHA;
  for (std::size_t i = 0, n = pts.size(); i < n; ++i) {
    const Vector3 &a = pts[i], &b = pts[(i + 1) % n];
    const float ex = b.x - a.x, ez = b.z - a.z, L = std::hypot(ex, ez);
    if (L < 0.01f) continue;
    auto near = [&](const Vector3 &p) { int k = 0; for (int j = 1; j < nr; ++j) if (std::hypot(ridge[j].x - p.x, ridge[j].y - p.z) < std::hypot(ridge[k].x - p.x, ridge[k].y - p.z)) k = j; return k; };
    const int ia = near(a), ib = near(b);
    auto uvOf = [&](float px, float pz, float y) { const float t = ((px - a.x) * ex + (pz - a.z) * ez) / L, d = std::fabs(((px - a.x) * ez - (pz - a.z) * ex) / L); return Vector2{t, std::hypot(d, y - h)}; };
    const Vector3 A{a.x, h, a.z}, B{b.x, h, b.z}, RA{ridge[ia].x, top, ridge[ia].y}, RB{ridge[ib].x, top, ridge[ib].y};
    roofTri(m, A, B, RB, uvOf(a.x, a.z, h), uvOf(b.x, b.z, h), uvOf(RB.x, RB.z, top), rc);
    if (ia != ib) roofTri(m, A, RB, RA, uvOf(a.x, a.z, h), uvOf(RB.x, RB.z, top), uvOf(RA.x, RA.z, top), rc);
  }
}
/** Torre quadrada (igreja) de lado 2s, alinhada a (dx,dz), do chão `base` até h, com pináculo. */
void torre(MeshData &m, float cx, float cz, float dx, float dz, float s, float base, float chao, float h, float spire, Color parede, Color telhado) {
  const float px = -dz, pz = dx;
  Vector3 C[4] = {{cx + (dx + px) * s, 0, cz + (dz + pz) * s}, {cx + (dx - px) * s, 0, cz + (dz - pz) * s}, {cx + (-dx - px) * s, 0, cz + (-dz - pz) * s}, {cx + (-dx + px) * s, 0, cz + (-dz + pz) * s}};
  float A = 0; for (int i = 0; i < 4; ++i) A += C[i].x * C[(i + 1) % 4].z - C[(i + 1) % 4].x * C[i].z;
  if (A > 0) std::swap(C[1], C[3]); // horário em (x,z): paredes para fora
  m.mat = Mat::IGREJA; m.param = h - chao;
  float u = 0;
  for (int i = 0; i < 4; ++i) u += wallQuad(m, C[i], C[(i + 1) % 4], base, h, chao, u, parede);
  m.mat = Mat::LAJE; m.param = 0;
  const Vector3 apex{cx, h + spire, cz};
  for (int i = 0; i < 4; ++i) {
    const Vector3 a{C[i].x, h, C[i].z}, b{C[(i + 1) % 4].x, h, C[(i + 1) % 4].z};
    // face para fora: (a, apex, b) com a→b horário visto de cima
    m.tri(a, apex, b, telhado);
  }
}
/** Árvore leve: tronco (prisma de 4 lados) + copa de dois anéis de 6 lados. ~40 triângulos. */
void arvore(MeshData &m, float x, float y, float z, float esc, float var) {
  m.mat = Mat::LISO; m.param = 0;
  const Color tronco{92, 70, 52, 255};
  const float tr = 0.16f * esc, th = 2.2f * esc;
  const Vector3 t0{x - tr, y, z - tr}, t1{x + tr, y, z - tr}, t2{x + tr, y, z + tr}, t3{x - tr, y, z + tr};
  const Vector3 u0{t0.x, y + th, t0.z}, u1{t1.x, y + th, t1.z}, u2{t2.x, y + th, t2.z}, u3{t3.x, y + th, t3.z};
  const Vector3 ctr{x, y + th * 0.5f, z};
  m.quadOut(t0, t1, u1, u0, tronco, ctr); m.quadOut(t1, t2, u2, u1, tronco, ctr); m.quadOut(t2, t3, u3, u2, tronco, ctr); m.quadOut(t3, t0, u0, u3, tronco, ctr);
  const Color copa{(unsigned char)(52 + var * 30), (unsigned char)(98 + var * 34), (unsigned char)(44 + var * 14), 255};
  // copa arredondada: 2 bolhas achatadas (esferas facetadas de 4 faixas × 7 gomos), uma maior e outra deslocada,
  // como as copas do jogo web (antes era um losango); a de baixo mais escura (sombra da própria copa)
  const float r = 2.0f * esc, cy = y + th + 1.2f * esc;
  auto bolha = [&](float bx, float by, float bz, float rr, float ry, Color col) {
    constexpr int NL = 4, NG = 7;
    Vector3 P[NL + 1][NG];
    for (int a = 0; a <= NL; ++a) {
      const float th2 = 3.14159265f * a / NL, sy = std::cos(th2), sr = std::sin(th2);
      for (int g = 0; g < NG; ++g) {
        const float ph = 6.2831853f * g / NG + var * 5.f;
        const float k = 0.88f + 0.24f * std::fabs(std::sin(ph * 2.f + a + var * 7.f)); // irregular
        P[a][g] = {bx + std::cos(ph) * sr * rr * k, by + sy * ry * (a == 0 || a == NL ? 1.f : k), bz + std::sin(ph) * sr * rr * k};
      }
    }
    const Vector3 cc{bx, by, bz};
    for (int a = 0; a < NL; ++a)
      for (int g = 0; g < NG; ++g) {
        const int h = (g + 1) % NG;
        const float sh = 0.78f + 0.22f * (1.f - float(a) / NL); // embaixo mais escuro
        const Color c2{(unsigned char)(col.r * sh), (unsigned char)(col.g * sh), (unsigned char)(col.b * sh), 255};
        auto out = [&](Vector3 p, Vector3 q, Vector3 r2) {
          const float ux = q.x - p.x, uy = q.y - p.y, uz = q.z - p.z, vx = r2.x - p.x, vy = r2.y - p.y, vz = r2.z - p.z;
          const float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
          const float mx = (p.x + q.x + r2.x) / 3 - cc.x, my = (p.y + q.y + r2.y) / 3 - cc.y, mz = (p.z + q.z + r2.z) / 3 - cc.z;
          if (nx * mx + ny * my + nz * mz >= 0) m.tri(p, q, r2, c2); else m.tri(p, r2, q, c2);
        };
        if (a > 0) out(P[a][g], P[a][h], P[a + 1][g]);
        if (a < NL - 1) out(P[a][h], P[a + 1][h], P[a + 1][g]);
      }
  };
  bolha(x, cy, z, r, 1.55f * esc, copa);
  const float a2 = var * 11.f;
  bolha(x + std::cos(a2) * r * 0.45f, cy + 0.9f * esc, z + std::sin(a2) * r * 0.45f, r * 0.7f, 1.15f * esc,
        Color{(unsigned char)std::min(255.f, copa.r * 1.08f), (unsigned char)std::min(255.f, copa.g * 1.08f), (unsigned char)std::min(255.f, copa.b * 1.05f), 255});
}
/** A mesma árvore vista de longe: tronco de 3 lados + UMA copa que cobre as duas bolhas. 26 triângulos (a de perto: 92). */
void arvoreLonge(MeshData &m, float x, float y, float z, float esc, float var) {
  m.mat = Mat::LISO; m.param = 0;
  const float tr = 0.2f * esc, th = 2.2f * esc, r = 2.0f * esc, a2 = var * 11.f;
  Vector3 b[3], t[3];
  for (int k = 0; k < 3; ++k) { const float a = 2.0943951f * k; b[k] = {x + std::cos(a) * tr, y, z + std::sin(a) * tr}; t[k] = {b[k].x, y + th, b[k].z}; }
  for (int k = 0; k < 3; ++k) { const int h = (k + 1) % 3; m.quadOut(b[k], b[h], t[h], t[k], Color{92, 70, 52, 255}, Vector3{x, y + th * 0.5f, z}); }
  // elipsoide no meio das duas bolhas, com a cor média delas
  const Vector3 cc{x + std::cos(a2) * r * 0.12f, y + th + 1.5f * esc, z + std::sin(a2) * r * 0.12f};
  const float rr = r * 1.04f, ry = 1.9f * esc;
  const float cr = 54 + var * 31, cg = 101 + var * 35, cb = 45 + var * 14;
  constexpr int NL = 3, NG = 5;
  Vector3 P[NL + 1][NG];
  for (int a = 0; a <= NL; ++a) for (int g = 0; g < NG; ++g) {
    const float t2 = 3.14159265f * a / NL, ph = 6.2831853f * g / NG + var * 5.f;
    P[a][g] = {cc.x + std::cos(ph) * std::sin(t2) * rr * 1.12f, cc.y + std::cos(t2) * ry, cc.z + std::sin(ph) * std::sin(t2) * rr * 1.12f};
  }
  for (int a = 0; a < NL; ++a) for (int g = 0; g < NG; ++g) {
    const int h = (g + 1) % NG;
    const float sh = 0.78f + 0.22f * (1.f - float(a) / NL);
    const Color c{(unsigned char)(cr * sh), (unsigned char)(cg * sh), (unsigned char)(cb * sh), 255};
    // faixa inteira de uma vez: nos polos o quad vira um triângulo só
    if (a > 0 && a < NL - 1) m.quadOut(P[a][g], P[a][h], P[a + 1][h], P[a + 1][g], c, cc);
    else {
      const Vector3 p = P[a][g], q = a == 0 ? P[a + 1][h] : P[a][h], s = P[a + 1][g];
      const float ux = q.x - p.x, uy = q.y - p.y, uz = q.z - p.z, vx = s.x - p.x, vy = s.y - p.y, vz = s.z - p.z;
      const float d = (uy * vz - uz * vy) * (p.x + q.x + s.x - 3 * cc.x) + (uz * vx - ux * vz) * (p.y + q.y + s.y - 3 * cc.y) + (ux * vy - uy * vx) * (p.z + q.z + s.z - 3 * cc.z);
      if (d >= 0) m.tri(p, q, s, c); else m.tri(p, s, q, c);
    }
  }
}
/** Poste de longe: haste de 3 lados + a luminária por baixo (acende à noite). 8 triângulos (o de perto: 22). */
void posteLonge(MeshData &m, float x, float y, float z, float dx, float dz) {
  m.mat = Mat::LISO; m.param = 0;
  constexpr float h = 7.f;
  Vector3 b[3], t[3];
  for (int k = 0; k < 3; ++k) { const float a = 2.0943951f * k; b[k] = {x + std::cos(a) * 0.09f, y, z + std::sin(a) * 0.09f}; t[k] = {b[k].x, y + h, b[k].z}; }
  for (int k = 0; k < 3; ++k) { const int n = (k + 1) % 3; m.quadOut(b[k], b[n], t[n], t[k], Color{120, 122, 126, 255}, Vector3{x, y + h * 0.5f, z}); }
  const float lx = x + dx * 1.8f, lz = z + dz * 1.8f, ly = y + h - 0.2f;
  m.mat = Mat::POSTE_LUZ;
  m.quadOut({lx - 0.35f, ly, lz - 0.2f}, {lx + 0.35f, ly, lz - 0.2f}, {lx + 0.35f, ly, lz + 0.2f}, {lx - 0.35f, ly, lz + 0.2f}, Color{255, 240, 210, 255}, Vector3{lx, ly + 1.f, lz});
  m.mat = Mat::LISO;
}
/** Poste de luz: haste + braço + luminária (acende à noite no shader). */
void poste(MeshData &m, float x, float y, float z, float dx, float dz) {
  m.mat = Mat::LISO; m.param = 0;
  const Color cinza{120, 122, 126, 255};
  const float r = 0.07f, h = 7.f;
  const Vector3 ctr{x, y + h * 0.5f, z};
  const Vector3 a{x - r, y, z - r}, b{x + r, y, z - r}, c{x + r, y, z + r}, d{x - r, y, z + r};
  const Vector3 A{a.x, y + h, a.z}, B{b.x, y + h, b.z}, C{c.x, y + h, c.z}, D{d.x, y + h, d.z};
  m.quadOut(a, b, B, A, cinza, ctr); m.quadOut(b, c, C, B, cinza, ctr); m.quadOut(c, d, D, C, cinza, ctr); m.quadOut(d, a, A, D, cinza, ctr);
  // braço até sobre a rua e a luminária
  const float lx = x + dx * 1.8f, lz = z + dz * 1.8f, ly = y + h - 0.1f;
  const Vector3 lc{lx, ly, lz};
  const Vector3 l0{lx - 0.35f, ly - 0.12f, lz - 0.2f}, l1{lx + 0.35f, ly - 0.12f, lz - 0.2f}, l2{lx + 0.35f, ly - 0.12f, lz + 0.2f}, l3{lx - 0.35f, ly - 0.12f, lz + 0.2f};
  const Vector3 h0{l0.x, ly + 0.08f, l0.z}, h1{l1.x, ly + 0.08f, l1.z}, h2{l2.x, ly + 0.08f, l2.z}, h3{l3.x, ly + 0.08f, l3.z};
  m.quadOut(h0, h1, h2, h3, cinza, lc); m.quadOut(A, B, h1, h0, cinza, ctr);
  m.mat = Mat::POSTE_LUZ;
  m.quadOut(l0, l1, l2, l3, Color{255, 240, 210, 255}, lc);
  m.mat = Mat::LISO;
  m.quadOut(l0, l1, h1, h0, cinza, lc); m.quadOut(l1, l2, h2, h1, cinza, lc); m.quadOut(l2, l3, h3, h2, cinza, lc); m.quadOut(l3, l0, h0, h3, cinza, lc);
}
/** Árvore/poste nas duas versões (perto e longe): o Streamer escolhe qual desenhar pela distância da célula. */
void plantar(ChunkData &c, float x, float y, float z, float esc, float var) { arvore(c.props, x, y, z, esc, var); arvoreLonge(c.propsLonge, x, y, z, esc, var); }
void porPoste(ChunkData &c, float x, float y, float z, float dx, float dz) { poste(c.props, x, y, z, dx, dz); posteLonge(c.propsLonge, x, y, z, dx, dz); }
}

// ---------------- fachada de prédio explorável: toldo e letreiro na cor da marca e rampa até o piso ----------------
void ChunkBuilder::fachadaAberta(MeshData &M, Obra &o, const TipoInterior &t, Vector3 a, Vector3 b, float portaU, float chaoY, float top, float chaoRua,
                                 const std::vector<Vector3> &pts) {
  const float L = std::hypot(b.x - a.x, b.z - a.z);
  const float ex = (b.x - a.x) / L, ez = (b.z - a.z) / L;
  float ox = ez, oz = -ex; // para fora (contorno horário: dentro é (ez,−ex)… confere com o contorno)
  {
    const float mx = a.x + ex * portaU, mz = a.z + ez * portaU;
    bool in = false;
    for (std::size_t i = 0, n = pts.size(), j = n - 1; i < n; j = i++)
      if ((pts[i].z > mz + oz * 0.5f) != (pts[j].z > mz + oz * 0.5f) &&
          mx + ox * 0.5f < (pts[j].x - pts[i].x) * (mz + oz * 0.5f - pts[i].z) / (pts[j].z - pts[i].z) + pts[i].x) in = !in;
    if (in) { ox = -ox; oz = -oz; }
  }
  const float cx = a.x + ex * portaU, cz = a.z + ez * portaU;
  auto P = [&](float u, float w, float y) { return Vector3{cx + ex * u + ox * w, y, cz + ez * u + oz * w}; };
  const float meia = std::min(L * 0.5f - 0.15f, InteriorGeo::PORTA_L * 0.5f + 1.2f);
  M.mat = Mat::LISO; M.param = 0;
  // toldo inclinado (visto dos dois lados)
  const float yT = chaoY + 2.85f, yB = chaoY + 2.5f;
  M.quad2(P(-meia, 0.02f, yT), P(meia, 0.02f, yT), P(meia, 1.15f, yB), P(-meia, 1.15f, yB), t.destaque);
  M.quad2(P(-meia, 1.15f, yB), P(meia, 1.15f, yB), P(meia, 1.15f, yB - 0.25f), P(-meia, 1.15f, yB - 0.25f), t.detalhe); // babado
  // letreiro na parede (se o prédio for alto o bastante)
  if (top > chaoY + 3.9f) {
    const Vector3 c3 = P(0, 0.06f, chaoY + 3.3f);
    const float hy = 0.32f, hw = 0.06f;
    const Vector3 q[8] = {P(-meia, 0, chaoY + 3.3f - hy), P(meia, 0, chaoY + 3.3f - hy), P(meia, hw * 2, chaoY + 3.3f - hy), P(-meia, hw * 2, chaoY + 3.3f - hy),
                          P(-meia, 0, chaoY + 3.3f + hy), P(meia, 0, chaoY + 3.3f + hy), P(meia, hw * 2, chaoY + 3.3f + hy), P(-meia, hw * 2, chaoY + 3.3f + hy)};
    const int fc[5][4] = {{4, 5, 6, 7}, {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}};
    for (const auto &k : fc) M.quadOut(q[k[0]], q[k[1]], q[k[2]], q[k[3]], t.destaque, c3);
    M.quadOut(P(-meia * 0.8f, 0.125f, chaoY + 3.22f), P(meia * 0.8f, 0.125f, chaoY + 3.22f), P(meia * 0.8f, 0.125f, chaoY + 3.38f), P(-meia * 0.8f, 0.125f, chaoY + 3.38f),
              t.detalhe, P(0, -1.f, chaoY + 3.3f));
  }
  // rampa da calçada até o piso (o piso fica acima do ponto mais alto do terreno sob o prédio)
  const float h = chaoY - chaoRua;
  if (h > 0.08f) {
    const float comp = std::clamp(h * 3.f, 0.8f, 4.5f), hw = InteriorGeo::PORTA_L * 0.5f + 0.25f;
    const Color cz2{168, 166, 160, 255};
    const Vector3 t0 = P(-hw, 0, chaoY), t1 = P(hw, 0, chaoY), t2 = P(hw, comp, chaoRua - 0.05f), t3 = P(-hw, comp, chaoRua - 0.05f);
    M.quadOut(t0, t1, t2, t3, cz2, Vector3{(t0.x + t2.x) * 0.5f, chaoRua - 5.f, (t0.z + t2.z) * 0.5f});
    for (float s : {-1.f, 1.f}) { // laterais
      const Vector3 s0 = P(s * hw, 0, chaoY), s1 = P(s * hw, comp, chaoRua - 0.05f), s2 = P(s * hw, comp, chaoRua - 0.6f), s3 = P(s * hw, 0, chaoRua - 0.6f);
      M.quadOut(s0, s1, s2, s3, Color{142, 140, 135, 255}, P(0, comp * 0.5f, chaoRua));
    }
    const std::uint32_t k = std::uint32_t(o.cv.size() / 3);
    for (const Vector3 &q : {t0, t1, t2, t3}) o.cv.insert(o.cv.end(), {q.x, q.y, q.z});
    o.ci.insert(o.ci.end(), {k, k + 1, k + 2, k, k + 2, k + 3});
  }
}

// ---------------- prédios: contorno real, tipo pela vizinhança (lugares), fachada no shader, telhado de telha ----------------
void ChunkBuilder::buildBuildings(ChunkData &c, const MVT::Layer &L, int z, int tx, int ty, Obra &o) {
  std::vector<MVT::Ring> rings; std::vector<Vector3> pts; std::vector<Tri::P> poly; std::vector<std::uint32_t> tris;
  const float x1 = c.x0 + ChunkData::SIZE, z1 = c.z0 + ChunkData::SIZE;
  MeshData &M = c.buildings;
  for (const MVT::Feature &f : L.features) {
    if (f.type != 3) continue;
    const MVT::Value *und = L.prop(f, "is_underground");
    if ((und && und->kind == MVT::Value::BOOL && und->b) || str(L.prop(f, "class"), "roof")) continue; // marquise de posto etc.
    MVT::geometry(f, rings);
    for (const MVT::Ring &r : rings) {
      if (r.size() < 4 || MVT::ringArea(r) <= 0) continue; // só anel externo
      toLocal(r, L.extent, z, tx, ty, pts);
      pts.pop_back(); // o último repete o primeiro
      if (pts.size() < 3) continue;
      float mx = 0, mz = 0; for (const Vector3 &p : pts) { mx += p.x; mz += p.z; }
      mx /= float(pts.size()); mz /= float(pts.size());
      if (mx < c.x0 || mx >= x1 || mz < c.z0 || mz >= z1) continue; // o prédio é do bloco onde fica o centro
      if (dom.ok) { // área do Dom Olívio: o prédio modelado (world/DomOlivio) fica no lugar dos genéricos
        bool fora = !dom.naArea(mx, mz, 2.f);
        for (const Vector3 &p : pts) if (dom.naArea(p.x, p.z, -3.f)) fora = false;
        if (!fora) continue;
      }
      poly.clear(); for (const Vector3 &p : pts) poly.push_back({p.x, p.z});
      float A = Tri::area(poly);
      if (A > 0) { std::reverse(pts.begin(), pts.end()); std::reverse(poly.begin(), poly.end()); A = -A; } // horário: paredes para fora
      const float area = -A;
      if (area < 6) continue;
      Obra::Poly bp{1e9f, 1e9f, -1e9f, -1e9f, poly};
      for (const Tri::P &p : poly) { bp.x0 = std::min(bp.x0, p.x); bp.z0 = std::min(bp.z0, p.z); bp.x1 = std::max(bp.x1, p.x); bp.z1 = std::max(bp.z1, p.z); }
      // ---- o que é o prédio: nome do próprio prédio ou de um lugar (Overture places) dentro dele ----
      std::string nome; { const MVT::Value *nv = L.prop(f, "@name"); if (nv && nv->kind == MVT::Value::STR) nome = Guia::semAcento(nv->s); }
      std::string cats; int lugarGuia = -1;
      int lugarDentro = -1, tipoLugar = -1; // lugar (e tipo) do interior explorável, se houver
      for (std::size_t pi = 0; pi < c.places.size(); ++pi) {
        const PlaceInfo &pl = c.places[pi];
        if (pl.x < bp.x0 - 6 || pl.x > bp.x1 + 6 || pl.z < bp.z0 - 6 || pl.z > bp.z1 + 6) continue;
        Obra tmp; tmp.predios.push_back(bp);
        const bool dentro = tmp.dentroPredio(pl.x, pl.z);
        if (!dentro && pl.lugar < 0) continue;
        if (!dentro && std::hypot(pl.x - mx, pl.z - mz) > 30.f) continue; // lugar do Guia: o prédio mais perto (até 30 m)
        cats += ' '; cats += pl.categoria; cats += ' '; cats += Guia::semAcento(pl.nome);
        if (pl.lugar >= 0) lugarGuia = pl.lugar;
        // interior: o 1º lugar DENTRO do prédio cujo tipo (só dele: categoria + nome) está em interiores.json
        if (dentro && lugarDentro < 0 && interiores && dom.ok) {
          const int ti = interiores->tipoDe(pl.categoria + ' ' + Guia::semAcento(pl.nome));
          if (ti >= 0) { lugarDentro = int(pi); tipoLugar = ti; }
        }
      }
      const std::string tudo = nome + " " + cats;
      const std::string gid = lugarGuia >= 0 && guia ? guia->lugares[std::size_t(lugarGuia)].id : std::string();
      const bool igreja = tem(tudo, {"igreja", "paroquia", "capela", "catedral", "santuario", "church", "religious", "place_of_worship", "mosteiro"}) || gid == "catedral";
      const bool catedral = gid == "catedral" || tem(tudo, {"catedral", "desterro"});
      const bool torreApto = tem(nome, {"edificio ", "ed. ", "residencial ", "torre ", "apartamentos", "flat ", "condominio edificio"});
      // ---- altura ----
      const std::uint64_t seed = f.id ? f.id : std::uint64_t(mx * 13 + mz * 7);
      const MVT::Value *hv = L.prop(f, "height"), *fv = L.prop(f, "num_floors");
      float H; int floors; bool real = false;
      const float dc = std::hypot(mx - cxJ, mz - czJ);
      if (hv && hv->kind == MVT::Value::NUM && hv->d > 2) { H = float(hv->d); floors = std::max(1, int(H / 3.2f)); real = true; }
      else if (fv && fv->kind == MVT::Value::NUM && fv->d >= 1) { floors = int(fv->d); H = floors * 3.2f + 0.6f; real = true; }
      else if (torreApto && area > 150) { floors = 8 + int(rnd(seed, 9) * 14) + (area > 600 ? 4 : 0); H = floors * 3.0f + 1.f; }
      else {
        floors = area < 300 ? 1 + (rnd(seed, 3) < (dc < 900 ? 0.65f : 0.35f)) : dc < 900 ? 2 + int(rnd(seed, 4) * 4) : 1 + (rnd(seed, 4) < 0.35f);
        if (area > 1500 && dc > 1800) floors = 2; // galpão
        H = floors * 3.2f + 0.6f;
      }
      // ---- zona (fachada) ----
      Zona zona;
      if (tem(tudo, {"factory", "manufactur", "industr", "warehouse", "logistic", "deposito", "galpao", "hangar"})) zona = INDUSTRIA;
      else if (tem(tudo, {"store", "shop", "restaurant", "bank", "pharmacy", "supermarket", "market", "bakery", "cafe", "bar ", "hotel", "office", "loja", "mercado", "posto", "clinic", "salon", "dentist"})) zona = COMERCIO;
      else zona = floors >= 2 && rnd(seed, 5) < 0.35f ? COMERCIO : CASA;
      if (!real && area > 1500 && dc > 1800 && zona == CASA) zona = INDUSTRIA; // planta enorme longe do Centro: galpão
      if (torreApto && zona == CASA) zona = COMERCIO;
      if (zona == INDUSTRIA && rnd(seed, 13) < 0.35f) zona = TIJOLO;
      if (zona == COMERCIO && floors >= 8 && rnd(seed, 17) < 0.4f) zona = VIDRO;
      if (tem(tudo, {"fepasa", "ferrovi", "estacao", "oficinas", "armazem", "train_station"})) zona = TIJOLO;
      if (tem(tudo, {"paco municipal", "prefeitura"}) || gid == "paco") { zona = VIDRO; H = std::max(H, 26.f); }
      if (tem(tudo, {"shopping"})) { zona = COMERCIO; H = std::max(H, 14.f); }
      if (igreja) { zona = IGREJA; H = std::max(H, catedral ? 18.f : 11.f); }
      // ---- cor ----
      const Color wall = zona == IGREJA ? hex(0xf3ead2) : zona == CASA && area < 300 ? hex(HOUSE[hashU(seed + 1) % 10]) : hex(PALETTE[hashU(seed + 1) % 10]);
      float gmin = 1e9f, gmax = -1e9f;
      for (Vector3 &p : pts) { p.y = ter.height(p.x, p.z); gmin = std::min(gmin, p.y); gmax = std::max(gmax, p.y); }
      const float base = gmin - 2.f, top = gmax + H;
      // ---- prédio explorável? (lugar real perto do Dom, de um tipo de interiores.json) ----
      int portaAresta = -1; float portaU = 0, chaoY = 0;
      if (interiores && dom.ok && lugarDentro >= 0 && !igreja && area >= interiores->areaMin && area <= interiores->areaMax &&
          std::hypot(mx - dom.x, mz - dom.z) < interiores->raio) {
        const int tipoInt = tipoLugar;
        // porta: aresta (com espaço para o vão) cujo meio fica mais perto do leito de uma rua
        float bd = 30.f;
        for (std::size_t i = 0, n = pts.size(); tipoInt >= 0 && i < n; ++i) {
          const Vector3 &a = pts[i], &b = pts[(i + 1) % n];
          const float Lq = std::hypot(b.x - a.x, b.z - a.z);
          if (Lq < InteriorGeo::PORTA_L + 1.4f) continue;
          const float qx = (a.x + b.x) * 0.5f, qz = (a.z + b.z) * 0.5f;
          for (const RoadPiece &r : c.roadPieces) {
            const float vx = r.bx - r.ax, vz = r.bz - r.az, l2 = vx * vx + vz * vz;
            const float tq = l2 > 0 ? std::clamp(((qx - r.ax) * vx + (qz - r.az) * vz) / l2, 0.f, 1.f) : 0.f;
            const float d = std::hypot(qx - (r.ax + vx * tq), qz - (r.az + vz * tq)) - r.w * 0.5f;
            if (d < bd) { bd = d; portaAresta = int(i); portaU = Lq * 0.5f; }
          }
        }
        if (portaAresta >= 0) {
          const Vector3 &a = pts[std::size_t(portaAresta)], &b = pts[(std::size_t(portaAresta) + 1) % pts.size()];
          const float px = a.x + (b.x - a.x) * 0.5f, pz = a.z + (b.z - a.z) * 0.5f;
          chaoY = gmax + 0.12f;
          const float tetoY = std::min(chaoY + 3.4f, top - 0.3f);
          const float degrau = chaoY - ter.height(px, pz);
          MalhaInterior mi; InteriorInfo info;
          const std::size_t cv0 = o.cv.size(), ci0 = o.ci.size();
          if (tetoY - chaoY < 2.7f || degrau > 1.6f ||
              !InteriorGeo::montar(*interiores, tipoInt, pts, portaAresta, portaU, chaoY, tetoY, std::uint32_t(seed), mi, o.cv, o.ci, info)) {
            o.cv.resize(cv0); o.ci.resize(ci0); portaAresta = -1;
          } else {
            info.nome = c.places[std::size_t(lugarDentro)].nome;
            c.places[std::size_t(lugarDentro)].interior = true;
            c.interiores.push_back(std::move(info));
            PecaMalha pc; pc.tipo = Peca::INTERIOR; pc.caixa = mi.caixa; pc.malha = std::move(mi.malha);
            c.pecas.push_back(std::move(pc));
            fachadaAberta(M, o, interiores->tipos[std::size_t(tipoInt)], a, b, portaU, chaoY, top, ter.height(px, pz), pts);
          }
        }
      }
      // ---- paredes (com coordenadas em metros para o shader da fachada) ----
      M.mat = float(1 + int(zona)); M.param = top - gmin;
      const std::size_t n = pts.size();
      float u = 0;
      for (std::size_t i = 0; i < n; ++i) {
        const Vector3 &a = pts[i], &b = pts[(i + 1) % n];
        // parede (visual + colisão) de a→b entre y0 e y1, com o u da fachada continuando ao longo do contorno
        auto parede = [&](Vector3 pa, Vector3 pb, float y0, float y1, float uu) {
          wallQuad(M, pa, pb, y0, y1, gmin, uu, wall);
          const Vector3 ab{pa.x, y0, pa.z}, bb{pb.x, y0, pb.z}, bt{pb.x, y1, pb.z}, at{pa.x, y1, pa.z};
          const std::uint32_t k = std::uint32_t(o.cv.size() / 3);
          for (const Vector3 &q : {ab, bb, bt, at}) o.cv.insert(o.cv.end(), {q.x, q.y, q.z});
          o.ci.insert(o.ci.end(), {k, k + 1, k + 2, k, k + 2, k + 3});
        };
        const float Lw = std::hypot(b.x - a.x, b.z - a.z);
        if (int(i) == portaAresta && Lw > 0.01f) { // fachada com o vão da porta
          const float d0 = portaU - InteriorGeo::PORTA_L * 0.5f, d1 = portaU + InteriorGeo::PORTA_L * 0.5f;
          const Vector3 p0{a.x + (b.x - a.x) * d0 / Lw, 0, a.z + (b.z - a.z) * d0 / Lw}, p1{a.x + (b.x - a.x) * d1 / Lw, 0, a.z + (b.z - a.z) * d1 / Lw};
          parede(a, p0, base, top, u); parede(p1, b, base, top, u + d1);
          parede(p0, p1, chaoY + InteriorGeo::PORTA_H, top, u + d0); // verga
          parede(p0, p1, base, chaoY, u + d0);                       // degrau (abaixo do piso)
          u += Lw;
        } else {
          parede(a, b, base, top, u);
          u += Lw;
        }
      }
      // ---- telhado ----
      const bool pitched = zona == CASA && floors <= 2 && !real && area > 25 && area < 320 && n <= 6 && convexo(pts);
      const float kr = 0.8f + rnd(seed, 2) * 0.25f;
      if (pitched) {
        std::vector<Vector3> tp(pts); for (Vector3 &p : tp) p.y = top;
        hipRoof(M, tp, top, Color{(unsigned char)(178 * kr), (unsigned char)(86 * kr), (unsigned char)(56 * kr), 255});
      }
      tris.clear();
      if (Tri::earcut(poly, tris)) {
        // laje: zinco nos galpões; nas casas, barro só às vezes; o resto concreto em tons variados
        static constexpr unsigned CONCRETO[] = {0x8a8a86, 0x7d756a, 0x9a948a, 0x6f6c66, 0xa09a8e};
        const float rr = rnd(seed, 21);
        const Color rc = zona == INDUSTRIA || zona == TIJOLO || area > 1500 ? hex(0xa3aab0, kr) : floors <= 2 && rr < 0.4f ? hex(0x9c4a32, kr) : hex(CONCRETO[hashU(seed + 9) % 5], kr);
        M.mat = Mat::LAJE; M.param = 0;
        for (std::size_t i = 0; i + 2 < tris.size(); i += 3) {
          const Tri::P &p0 = poly[tris[i]], &p1 = poly[tris[i + 1]], &p2 = poly[tris[i + 2]];
          const Vector3 A3{p0.x, top, p0.z}, B3{p1.x, top, p1.z}, C3{p2.x, top, p2.z};
          if (!pitched) M.tri(A3, C3, B3, rc); // earcut devolve anti-horário: invertido = para cima
          const std::uint32_t k = std::uint32_t(o.cv.size() / 3);
          for (const Vector3 &q : {A3, C3, B3}) o.cv.insert(o.cv.end(), {q.x, q.y, q.z});
          o.ci.insert(o.ci.end(), {k, k + 1, k + 2});
        }
      }
      // ---- igreja: duas torres com pináculo na fachada (lado mais curto, com mais de 6 m) ----
      if (igreja) {
        std::size_t bi = 0; float bl = 1e9f;
        for (std::size_t i = 0; i < n; ++i) { const float Lq = std::hypot(pts[(i + 1) % n].x - pts[i].x, pts[(i + 1) % n].z - pts[i].z); if (Lq > 6 && Lq < bl) { bl = Lq; bi = i; } }
        if (bl < 1e8f) {
          const Vector3 &a = pts[bi], &q = pts[(bi + 1) % n];
          const float ex = (q.x - a.x) / bl, ez = (q.z - a.z) / bl;
          const float ix = ez, iz = -ex; // para dentro (contorno horário)
          const float s2 = catedral ? 2.4f : 1.6f;
          for (float fr : {0.18f, 0.82f}) {
            const float tx2 = a.x + (q.x - a.x) * fr + ix * s2, tz2 = a.z + (q.z - a.z) * fr + iz * s2;
            torre(M, tx2, tz2, ex, ez, s2, base, gmin, top + (catedral ? 16.f : 8.f), catedral ? 9.f : 5.f, wall, Color{78, 90, 87, 255});
          }
        }
      }
      M.mat = Mat::LISO; M.param = 0;
      o.predios.push_back(std::move(bp));
      ++c.nBuildings;
    }
  }
}

// ---------------- ruas: asfalto com faixas (shader), faixa de pedestre nas esquinas; calçadas depois ----------------
void ChunkBuilder::buildRoads(ChunkData &c, const MVT::Layer &L, int z, int tx, int ty, Obra &o) {
  std::vector<MVT::Ring> lines; std::vector<Vector3> pts;
  const float x1 = c.x0 + ChunkData::SIZE, z1 = c.z0 + ChunkData::SIZE;
  // grau de cada ponta (esquina = 3 ou mais ruas de carro chegando)
  std::unordered_map<std::uint64_t, int> grau;
  auto chave = [](float x, float z2) { return (std::uint64_t(std::uint32_t(int(std::floor(x * 2)))) << 32) | std::uint32_t(int(std::floor(z2 * 2))); };
  for (const MVT::Feature &f : L.features) {
    if (f.type != 2) continue;
    const MVT::Value *cls = L.prop(f, "class"); if (!cls || cls->kind != MVT::Value::STR) continue;
    float w; int rank; bool car; roadStyle(cls->s, w, rank, car);
    if (!car || w <= 0) continue;
    MVT::geometry(f, lines);
    for (const MVT::Ring &ln : lines) { if (ln.size() < 2) continue; toLocal(ln, L.extent, z, tx, ty, pts); ++grau[chave(pts.front().x, pts.front().z)]; ++grau[chave(pts.back().x, pts.back().z)]; }
  }
  MeshData &R = c.roads;
  int nRua = 0; // degrau de milímetros entre ruas da mesma categoria: sem "z-fighting" (blocos piscando) nas esquinas
  for (const MVT::Feature &f : L.features) {
    if (f.type != 2) continue;
    const MVT::Value *sub = L.prop(f, "subtype"), *cls = L.prop(f, "class"), *subcls = L.prop(f, "subclass");
    float w; int rank; bool car; Color col{255, 255, 255, 255}; float mat;
    if (str(sub, "rail")) { w = 3; rank = 0; car = false; mat = Mat::TRILHO; }
    else {
      if (!cls || cls->kind != MVT::Value::STR) continue;
      // calçada e faixa de pedestre do mapa: o jogo já desenha as suas (calçada com meio-fio; zebra no shader da rua).
      // Desenhadas também, furavam o asfalto em blocos (o relevo é amostrado em pontos diferentes nas duas fitas).
      if (str(subcls, "sidewalk") || str(subcls, "crosswalk")) continue;
      roadStyle(cls->s, w, rank, car);
      if (w <= 0) continue;
      mat = car ? Mat::ASFALTO : Mat::CALCADA;
    }
    // caminhos de pedestre ABAIXO das ruas (onde cruzam, a rua cobre; a faixa de pedestre é pintada pelo shader da rua)
    // degraus de centímetros: o relevo inclina as fitas de modo diferente e milímetros não bastam (máx. 0,23 m < meio-fio 0,26 m)
    const float lift = car ? 0.10f + rank * 0.015f + float(nRua++ % 5) * 0.01f : 0.04f;
    const int flag = !car ? 0 : rank >= 3 ? 2 : rank >= 1 ? 1 : 0;
    int nomeIdx = -1;
    if (car) if (const MVT::Value *nv = L.prop(f, "@name"); nv && nv->kind == MVT::Value::STR && !nv->s.empty()) {
      for (std::size_t k = 0; k < c.nomesRuas.size() && nomeIdx < 0; ++k) if (c.nomesRuas[k] == nv->s) nomeIdx = int(k);
      if (nomeIdx < 0) { nomeIdx = int(c.nomesRuas.size()); c.nomesRuas.push_back(nv->s); }
    }
    MVT::geometry(f, lines);
    for (const MVT::Ring &ln : lines) {
      toLocal(ln, L.extent, z, tx, ty, pts);
      if (pts.size() < 2) continue;
      const bool esqA = car && rank >= 1 && grau[chave(pts.front().x, pts.front().z)] >= 3, esqB = car && rank >= 1 && grau[chave(pts.back().x, pts.back().z)] >= 3;
      for (std::size_t i = 0; i + 1 < pts.size(); ++i) {
        const Vector3 &p = pts[i], &q = pts[i + 1];
        const float mx = (p.x + q.x) * 0.5f, mz = (p.z + q.z) * 0.5f;
        if (car && mx >= c.x0 - 80 && mx < x1 + 80 && mz >= c.z0 - 80 && mz < z1 + 80) o.pistas.push_back({p.x, p.z, q.x, q.z, w, nomeIdx});
        if (mx < c.x0 || mx >= x1 || mz < c.z0 || mz >= z1) continue; // cada trecho pertence a um bloco só
        const float dx = q.x - p.x, dz = q.z - p.z, len = std::sqrt(dx * dx + dz * dz);
        if (len < 0.05f) continue;
        const float ux = dx / len, uz = dz / len, nx = -uz * w * 0.5f, nz = ux * w * 0.5f;
        if (car) c.roadPieces.push_back({p.x, p.z, q.x, q.z, w, nomeIdx});
        if (car && rank >= 1 && rank <= 4) o.calcadas.push_back({p.x, p.z, q.x, q.z, w, flag == 2});
        const bool zA = esqA && i == 0 && len > 16, zB = esqB && i + 2 == pts.size() && len > 16;
        R.mat = mat; R.param = float(flag + (zA ? 4 : 0) + (zB ? 8 : 0) + 16 * int(len));
        R.alpha = (unsigned char)std::min(255.f, w * 10.f);
        // pedaços de até 8 m (o relevo deforma cada vértice), esticados meia largura nas pontas (fecha as esquinas)
        const int steps = std::max(1, int(std::ceil(len / 8.f)));
        for (int s = 0; s < steps; ++s) {
          const float t0 = (s == 0 ? -w * 0.5f / len : float(s) / steps), t1 = (s == steps - 1 ? 1 + w * 0.5f / len : float(s + 1) / steps);
          const float ax = p.x + dx * t0, az = p.z + dz * t0, bx = p.x + dx * t1, bz = p.z + dz * t1;
          const Vector3 A{ax + nx, ter.height(ax + nx, az + nz) + lift, az + nz}, B{ax - nx, ter.height(ax - nx, az - nz) + lift, az - nz};
          const Vector3 C{bx - nx, ter.height(bx - nx, bz - nz) + lift, bz - nz}, D{bx + nx, ter.height(bx + nx, bz + nz) + lift, bz + nz};
          // uv: x = metros através (A/D de um lado = 0, B/C do outro = w), y = metros ao longo desde p
          const Vector2 tA{0, t0 * len}, tB{w, t0 * len}, tC{w, t1 * len}, tD{0, t1 * len};
          const float cy = (B.z - A.z) * (C.x - A.x) - (B.x - A.x) * (C.z - A.z);
          if (cy > 0) R.quadUV(A, B, C, D, tA, tB, tC, tD, col); else R.quadUV(A, D, C, B, tA, tD, tC, tB, col);
        }
      }
      ++c.nRoads;
    }
  }
  R.mat = Mat::LISO; R.param = 0; R.alpha = 255;
}

// ---------------- calçadas com meio-fio, árvores e postes (depois de todos os prédios e ruas do bloco) ----------------
void ChunkBuilder::buildSidewalksAndTrees(ChunkData &c, Obra &o) {
  if (dom.ok) { // a área do Dom conta como prédio: árvore e poste não nascem no estacionamento
    Obra::Poly q{1e9f, 1e9f, -1e9f, -1e9f, {}};
    const float hx = DomCfg::W / 2 + DomCfg::LOT + 2, za = -DomCfg::D - 8, zb = DomCfg::SET - 7.f;
    const float cantos[4][2] = {{-hx, za}, {hx, za}, {hx, zb}, {-hx, zb}};
    for (const auto &k : cantos) {
      float wx, wz; dom.mundo(k[0], k[1], wx, wz);
      q.p.push_back({wx, wz}); q.x0 = std::min(q.x0, wx); q.z0 = std::min(q.z0, wz); q.x1 = std::max(q.x1, wx); q.z1 = std::max(q.z1, wz);
    }
    o.predios.push_back(std::move(q));
  }
  // grade das pistas do bloco: a calçada de uma rua não pode cobrir o asfalto de outra (esquinas)
  constexpr float G = 25.f;
  const int NG = int(ChunkData::SIZE / G) + 2;
  std::vector<std::vector<int>> grade(std::size_t(NG) * NG);
  auto cel = [&](float x, float z) { const int i = std::clamp(int((x - c.x0) / G), 0, NG - 1), j = std::clamp(int((z - c.z0) / G), 0, NG - 1); return std::size_t(j) * NG + i; };
  for (std::size_t k = 0; k < o.pistas.size(); ++k) {
    const RoadPiece &r = o.pistas[k];
    const float steps = std::max(1.f, std::hypot(r.bx - r.ax, r.bz - r.az) / (G * 0.5f));
    for (int s = 0; s <= int(steps); ++s) { const float t = s / steps; auto &v = grade[cel(r.ax + (r.bx - r.ax) * t, r.az + (r.bz - r.az) * t)]; if (v.empty() || v.back() != int(k)) v.push_back(int(k)); }
  }
  auto naPista = [&](float x, float z, float pad) {
    const int i0 = int((x - c.x0) / G), j0 = int((z - c.z0) / G);
    for (int j = j0 - 1; j <= j0 + 1; ++j) for (int i = i0 - 1; i <= i0 + 1; ++i) {
      if (i < 0 || j < 0 || i >= NG || j >= NG) continue;
      for (int k : grade[std::size_t(j) * NG + i]) {
        const RoadPiece &r = o.pistas[std::size_t(k)];
        const float vx = r.bx - r.ax, vz = r.bz - r.az, l2 = vx * vx + vz * vz;
        const float t = l2 > 0 ? std::clamp(((x - r.ax) * vx + (z - r.az) * vz) / l2, 0.f, 1.f) : 0.f;
        if (std::hypot(x - (r.ax + vx * t), z - (r.az + vz * t)) < r.w * 0.5f + pad) return true;
      }
    }
    return false;
  };
  MeshData &W = c.roads;
  const float CW = 2.4f, H = 0.16f; // largura da calçada e altura do meio-fio
  int nArv = 0;
  for (const Obra::Calcada &s : o.calcadas) {
    const float dx = s.bx - s.ax, dz = s.bz - s.az, len = std::hypot(dx, dz);
    if (len < 1.f) continue;
    const float ux = dx / len, uz = dz / len, px = -uz, pz = ux;
    const int steps = std::max(1, int(std::ceil(len / 4.f)));
    for (int side = -1; side <= 1; side += 2) {
      const float in = s.w * 0.5f, out = in + CW;
      for (int k = 0; k < steps; ++k) {
        const float t0 = float(k) / steps, t1 = float(k + 1) / steps, tm = (t0 + t1) * 0.5f;
        const float cx = s.ax + dx * tm + px * side * (in + CW * 0.5f), cz = s.az + dz * tm + pz * side * (in + CW * 0.5f);
        { // esquina, canteiro entre pistas ou encostada no prédio: sem calçada (confere o meio e as duas bordas)
          const float ix = s.ax + dx * tm + px * side * (in + 0.3f), iz = s.az + dz * tm + pz * side * (in + 0.3f);
          const float ox = s.ax + dx * tm + px * side * (out + 0.6f), oz = s.az + dz * tm + pz * side * (out + 0.6f);
          if (naPista(cx, cz, 0.3f) || naPista(ix, iz, 0.f) || naPista(ox, oz, 0.f) || o.dentroPredio(cx, cz)) continue;
        }
        auto P = [&](float t, float off, float up) { const float x = s.ax + dx * t + px * side * off, z = s.az + dz * t + pz * side * off; return Vector3{x, ter.height(x, z) + up, z}; };
        const Vector3 a = P(t0, in, 0.10f + H), b = P(t1, in, 0.10f + H), cc = P(t1, out, 0.10f + H), d = P(t0, out, 0.10f + H);
        W.mat = Mat::CALCADA;
        const float cy = (b.z - a.z) * (cc.x - a.x) - (b.x - a.x) * (cc.z - a.z);
        if (cy > 0) W.quad(a, b, cc, d, WHITE); else W.quad(a, d, cc, b, WHITE);
        // meio-fio: face vertical voltada para a rua
        W.mat = Mat::MEIO_FIO;
        const Vector3 a0 = P(t0, in, 0.08f), b0 = P(t1, in, 0.08f);
        const Vector3 ctrRua{s.ax + dx * tm, a.y, s.az + dz * tm};
        // a face aponta para o eixo da rua: quadOut a partir de um ponto do outro lado (centro da calçada)
        W.quadOut(a0, b0, b, a, WHITE, Vector3{cx, a.y, cz});
        (void)ctrRua;
        // árvore na beira da calçada (~1 a cada 14 m) e poste nas avenidas (~1 a cada 32 m)
        const std::uint64_t sd = std::uint64_t(std::int64_t(cx * 3)) * 73856093u ^ std::uint64_t(std::int64_t(cz * 3)) * 19349663u;
        if (rnd(sd, 1) < 4.f / 14.f * 0.75f && nArv < 1600) {
          const float ax = s.ax + dx * tm + px * side * (out - 0.6f), az = s.az + dz * tm + pz * side * (out - 0.6f);
          if (!o.dentroPredio(ax, az) && !naPista(ax, az, 0.8f)) { plantar(c, ax, ter.height(ax, az) + 0.25f, az, 0.75f + 0.45f * rnd(sd, 2), rnd(sd, 3)); ++nArv; }
        } else if (s.poste && rnd(sd, 4) < 4.f / 32.f) {
          const float ax = s.ax + dx * tm + px * side * (in + 0.4f), az = s.az + dz * tm + pz * side * (in + 0.4f);
          porPoste(c, ax, ter.height(ax, az) + 0.25f, az, -px * side, -pz * side);
        }
      }
    }
  }
  W.mat = Mat::LISO;
  for (const Vector3 &t : o.arvoresParque) {
    if (nArv >= 3200) break;
    if (o.dentroPredio(t.x, t.z) || naPista(t.x, t.z, 1.5f)) continue;
    const std::uint64_t sd = std::uint64_t(std::int64_t(t.x * 7)) * 83492791u ^ std::uint64_t(std::int64_t(t.z * 7));
    plantar(c, t.x, ter.height(t.x, t.z) + 0.05f, t.z, 0.85f + 0.6f * rnd(sd, 2), rnd(sd, 3));
    ++nArv;
  }
}

// ---------------- parques e água: polígono triangulado e subdividido para acompanhar o relevo ----------------
void ChunkBuilder::buildAreas(ChunkData &c, const MVT::Layer &L, int z, int tx, int ty, bool water, Obra &o) {
  std::vector<MVT::Ring> rings; std::vector<Vector3> pts; std::vector<Tri::P> poly; std::vector<std::uint32_t> tris;
  const float x1 = c.x0 + ChunkData::SIZE, z1 = c.z0 + ChunkData::SIZE;
  const Color col = water ? WATER : PARK;
  const float lift = water ? 0.06f : 0.05f;
  struct T3 { Tri::P a, b, c; };
  std::vector<T3> stack;
  c.areas.mat = water ? Mat::AGUA : Mat::GRAMA;
  for (const MVT::Feature &f : L.features) {
    if (f.type != 3) continue;
    bool mata = false, cemiterio = false;
    if (!water) {
      const MVT::Value *sub = L.prop(f, "subtype"), *cls = L.prop(f, "class");
      const std::string k = (sub && sub->kind == MVT::Value::STR ? sub->s : "") + "/" + (cls && cls->kind == MVT::Value::STR ? cls->s : "");
      if (k.find("park") == std::string::npos && k.find("grass") == std::string::npos && k.find("recreation") == std::string::npos &&
          k.find("garden") == std::string::npos && k.find("cemetery") == std::string::npos && k.find("forest") == std::string::npos && k.find("wood") == std::string::npos) continue;
      mata = k.find("forest") != std::string::npos || k.find("wood") != std::string::npos;
      cemiterio = k.find("cemetery") != std::string::npos;
    }
    MVT::geometry(f, rings);
    for (const MVT::Ring &r : rings) {
      if (r.size() < 4 || MVT::ringArea(r) <= 0) continue;
      toLocal(r, L.extent, z, tx, ty, pts);
      pts.pop_back();
      poly.clear(); for (const Vector3 &p : pts) poly.push_back({p.x, p.z});
      // ---- parque vivo (world/Parques): área verde grande perto do Dom, montada pelo bloco onde fica o centro ----
      if (!water && !mata && parques && dom.ok && pts.size() >= 3 && !cemiterio) {
        float pcx = 0, pcz = 0; for (const Vector3 &p : pts) { pcx += p.x; pcz += p.z; }
        pcx /= float(pts.size()); pcz /= float(pts.size());
        const float areaP = std::fabs(Tri::area(poly));
        if (areaP >= parques->areaMin && pcx >= c.x0 && pcx < x1 && pcz >= c.z0 && pcz < z1 && std::hypot(pcx - dom.x, pcz - dom.z) < parques->raio) {
          std::string nomeA; { const MVT::Value *nv = L.prop(f, "@name"); if (nv && nv->kind == MVT::Value::STR) nomeA = nv->s; }
          const std::string nomeS = Guia::semAcento(nomeA);
          int esp = nomeS.find("cemiterio") != std::string::npos ? -2 : -1; // -2: cemitério não vira parque
          for (std::size_t e = 0; esp == -1 && e < parques->especiais.size(); ++e) {
            const ParqueEspecial &pe = parques->especiais[e];
            for (const std::string &w : pe.palavras) if (!nomeS.empty() && nomeS.find(w) != std::string::npos) esp = int(e);
            for (const PlaceInfo &pl : c.places) // ou um lugar do Guia com esse id dentro da área
              if (esp < 0 && pl.lugar >= 0 && guia && guia->lugares[std::size_t(pl.lugar)].id == pe.lugar) {
                bool in = false;
                for (std::size_t i = 0, n = pts.size(), j = n - 1; i < n; j = i++)
                  if ((pts[i].z > pl.z) != (pts[j].z > pl.z) && pl.x < (pts[j].x - pts[i].x) * (pl.z - pts[i].z) / (pts[j].z - pts[i].z) + pts[i].x) in = !in;
                if (in) esp = int(e);
              }
          }
          ParqueInfo pinfo;
          const std::size_t vProps = c.props.verts();
          const std::size_t cv0 = o.cv.size(), ci0 = o.ci.size();
          if (esp != -2 && ParqueGeo::montar(*parques, ter, pts, esp, std::uint32_t(pcx * 7 + pcz * 13), c.props, o.cv, o.ci, pinfo)) {
            if (pinfo.nome.empty()) pinfo.nome = nomeA;
            anexarDesde(c.propsLonge, c.props, vProps); // quadra, coreto e bancos também aparecem de longe
            c.parques.push_back(std::move(pinfo));
          } else { o.cv.resize(cv0); o.ci.resize(ci0); }
        }
      }
      tris.clear();
      if (!Tri::earcut(poly, tris)) continue;
      for (std::size_t i = 0; i + 2 < tris.size(); i += 3) {
        stack.push_back({poly[tris[i]], poly[tris[i + 1]], poly[tris[i + 2]]});
        while (!stack.empty()) { // divide em 4 até os lados terem no máximo 30 m
          const T3 t = stack.back(); stack.pop_back();
          const float mx = (t.a.x + t.b.x + t.c.x) / 3, mz = (t.a.z + t.b.z + t.c.z) / 3;
          auto d2 = [](Tri::P u, Tri::P v) { return (u.x - v.x) * (u.x - v.x) + (u.z - v.z) * (u.z - v.z); };
          if (std::max({d2(t.a, t.b), d2(t.b, t.c), d2(t.c, t.a)}) > 900.f) {
            const Tri::P ab{(t.a.x + t.b.x) / 2, (t.a.z + t.b.z) / 2}, bc{(t.b.x + t.c.x) / 2, (t.b.z + t.c.z) / 2}, ca{(t.c.x + t.a.x) / 2, (t.c.z + t.a.z) / 2};
            stack.push_back({t.a, ab, ca}); stack.push_back({ab, t.b, bc}); stack.push_back({ca, bc, t.c}); stack.push_back({ab, bc, ca});
            continue;
          }
          if (mx < c.x0 || mx >= x1 || mz < c.z0 || mz >= z1) continue;
          const Vector3 A{t.a.x, ter.height(t.a.x, t.a.z) + lift, t.a.z}, B{t.b.x, ter.height(t.b.x, t.b.z) + lift, t.b.z}, C{t.c.x, ter.height(t.c.x, t.c.z) + lift, t.c.z};
          c.areas.tri(A, C, B, col); // anti-horário → invertido = para cima
          if (!water) { // árvores espalhadas: ~1 a cada 220 m² (mata: 1 a cada 60 m²)
            const float ar = std::fabs((t.b.x - t.a.x) * (t.c.z - t.a.z) - (t.c.x - t.a.x) * (t.b.z - t.a.z)) * 0.5f;
            const std::uint64_t sd = std::uint64_t(std::int64_t(mx * 5)) * 2654435761u ^ std::uint64_t(std::int64_t(mz * 5));
            const float esperado = ar / (mata ? 60.f : 220.f);
            for (int k = 0; k < 4 && rnd(sd, 10 + k) < esperado - k; ++k) {
              float r1 = rnd(sd, 20 + k), r2 = rnd(sd, 30 + k); if (r1 + r2 > 1) { r1 = 1 - r1; r2 = 1 - r2; }
              o.arvoresParque.push_back({t.a.x + (t.b.x - t.a.x) * r1 + (t.c.x - t.a.x) * r2, 0, t.a.z + (t.b.z - t.a.z) * r1 + (t.c.z - t.a.z) * r2});
            }
          }
        }
      }
    }
  }
  c.areas.mat = Mat::LISO;
}

// ---------------- lugares com nome (Overture places): Guia (placas), táxi, NPCs, missões ----------------
void ChunkBuilder::buildPlaces(ChunkData &c, const MVT::Layer &L, int z, int tx, int ty) {
  std::vector<MVT::Ring> pts; std::vector<Vector3> loc;
  const float x1 = c.x0 + ChunkData::SIZE, z1 = c.z0 + ChunkData::SIZE;
  for (const MVT::Feature &f : L.features) {
    if (f.type != 1) continue;
    const MVT::Value *nm = L.prop(f, "@name"), *conf = L.prop(f, "confidence");
    if (!nm || nm->kind != MVT::Value::STR || (conf && conf->kind == MVT::Value::NUM && conf->d < 0.4)) continue;
    MVT::geometry(f, pts);
    if (pts.empty() || pts[0].empty()) continue;
    toLocal(pts[0], L.extent, z, tx, ty, loc);
    const float x = loc[0].x, zz = loc[0].z;
    if (x < c.x0 || x >= x1 || zz < c.z0 || zz >= z1) continue;
    int lugar = guia ? guia->match(nm->s) : -1;
    if (lugar >= 0) { // faixa de distância do Centro (homônimos com endereço errado ficam de fora)
      const auto &Lg = guia->lugares[std::size_t(lugar)];
      const float dc = std::hypot(x - cxJ, zz - czJ) / 1000.f;
      if ((Lg.raioKm > 0 && dc > Lg.raioKm) || (Lg.raioMinKm > 0 && dc < Lg.raioMinKm)) lugar = -1;
    }
    const MVT::Value *cat = L.prop(f, "basic_category");
    c.places.push_back({x, zz, lugar, nm->s, cat && cat->kind == MVT::Value::STR ? cat->s : std::string()});
  }
}

DomPose ChunkBuilder::acharDom(float sx, float sz) {
  ChunkData c; // rascunho: só as ruas de uma janela de 800 m em volta do ponto
  c.x0 = sx - ChunkData::SIZE / 2; c.z0 = sz - ChunkData::SIZE / 2;
  const float x1 = c.x0 + ChunkData::SIZE, z1 = c.z0 + ChunkData::SIZE;
  ter.ensure(sx - 200, sz - 200, sx + 200, sz + 200);
  double lonA, latA, lonB, latB;
  proj.toLonLat(sx - 200, sz + 200, lonA, latA); proj.toLonLat(sx + 200, sz - 200, lonB, latB);
  Obra o;
  const int tx0 = int(TileMath::lon2x(lonA, 14)), tx1 = int(TileMath::lon2x(lonB, 14)), ty0 = int(TileMath::lat2y(latB, 14)), ty1 = int(TileMath::lat2y(latA, 14));
  for (int tx = tx0; tx <= tx1; ++tx) for (int ty = ty0; ty <= ty1; ++ty)
    if (TileP t = tile(pmTrans, "t", 14, tx, ty)) if (const MVT::Layer *L = t->layer("segment")) buildRoads(c, *L, 14, tx, ty, o);
  (void)x1; (void)z1;
  DomPose p = DomPose::achar(o.pistas, c.nomesRuas, sx, sz);
  if (p.ok) {
    p.y = ter.heightNatural(p.x, p.z);
    ter.nivelar(p);
    dom = p;
  }
  return p;
}

void ChunkBuilder::prebaixar(float x0, float z0, float x1, float z1, int camada) {
  std::vector<std::uint8_t> bytes; // só baixa para o cache em disco (sem decodificar): a montagem lê de lá depois
  switch (camada) {
  case 0: ter.ensure(x0, z0, x1, z1); break;
  case 1: paraCadaTile(x0, z0, x1, z1, 14, [&](int tx, int ty) { pmPlaces.tile(14, tx, ty, bytes); }); break;
  case 2: paraCadaTile(x0, z0, x1, z1, 14, [&](int tx, int ty) { pmBuild.tile(14, tx, ty, bytes); }); break;
  case 3: paraCadaTile(x0, z0, x1, z1, 14, [&](int tx, int ty) { pmTrans.tile(14, tx, ty, bytes); }); break;
  default: paraCadaTile(x0, z0, x1, z1, 13, [&](int tx, int ty) { pmBase.tile(13, tx, ty, bytes); }); break;
  }
}

bool ChunkBuilder::build(ChunkData &c) {
  c.x0 = c.cx * ChunkData::SIZE; c.z0 = c.cz * ChunkData::SIZE;
  const float x1 = c.x0 + ChunkData::SIZE, z1 = c.z0 + ChunkData::SIZE;
  ter.ensure(c.x0 - 20, c.z0 - 20, x1 + 20, z1 + 20);
  buildTerrain(c);
  Obra o;
  auto faixa = [&](int z, auto &&fn) { paraCadaTile(c.x0, c.z0, x1, z1, z, fn); };
  // 1º os lugares (dizem o que é cada prédio), 2º prédios, ruas e áreas, 3º calçadas e árvores
  faixa(14, [&](int tx, int ty) { if (TileP t = tile(pmPlaces, "p", 14, tx, ty)) if (const MVT::Layer *L = t->layer("place")) buildPlaces(c, *L, 14, tx, ty); });
  // ruas antes dos prédios: a porta dos prédios exploráveis fica na fachada virada para a rua mais perto
  faixa(14, [&](int tx, int ty) { if (TileP t = tile(pmTrans, "t", 14, tx, ty)) if (const MVT::Layer *L = t->layer("segment")) buildRoads(c, *L, 14, tx, ty, o); });
  faixa(14, [&](int tx, int ty) { if (TileP t = tile(pmBuild, "b", 14, tx, ty)) if (const MVT::Layer *L = t->layer("building")) buildBuildings(c, *L, 14, tx, ty, o); });
  faixa(13, [&](int tx, int ty) {
    if (TileP t = tile(pmBase, "a", 13, tx, ty)) {
      if (const MVT::Layer *L = t->layer("land_use")) buildAreas(c, *L, 13, tx, ty, false, o);
      if (const MVT::Layer *L = t->layer("water")) buildAreas(c, *L, 13, tx, ty, true, o);
    }
  });
  buildSidewalksAndTrees(c, o);
  std::vector<float> &cv = o.cv; std::vector<std::uint32_t> &ci = o.ci;
  if (!ci.empty()) { // colisão dos prédios: uma MeshShape por bloco
    JPH::VertexList V; JPH::IndexedTriangleList I;
    V.reserve(cv.size() / 3); I.reserve(ci.size() / 3);
    for (std::size_t i = 0; i < cv.size(); i += 3) V.push_back(JPH::Float3(cv[i], cv[i + 1], cv[i + 2]));
    for (std::size_t i = 0; i < ci.size(); i += 3) I.push_back(JPH::IndexedTriangle(ci[i], ci[i + 1], ci[i + 2], 0));
    auto r = JPH::MeshShapeSettings(V, I).Create();
    if (r.IsValid()) c.buildShape = r.Get();
  }
  // divide as malhas em células de 200 m (recorte fino no desenho e na sombra) e solta as malhas inteiras
  MeshData solo = std::move(c.terrain);
  anexar(solo, c.areas); anexar(solo, c.roads);
  particionar(solo, Peca::SOLO, c.x0, c.z0, c.pecas);
  particionar(c.buildings, Peca::PREDIOS, c.x0, c.z0, c.pecas);
  particionar(c.props, Peca::PROPS, c.x0, c.z0, c.pecas);
  particionar(c.propsLonge, Peca::PROPS_LONGE, c.x0, c.z0, c.pecas);
  c.terrain = {}; c.areas = {}; c.roads = {}; c.buildings = {}; c.buildingsFar = {}; c.props = {}; c.propsLonge = {};
  c.ok = c.groundShape != nullptr;
  return c.ok;
}
