#include "game/PlacesIndex.hpp"
#include "platform/Memoria.hpp"
#include <array>
#include <cstdlib>
#include "map/ChunkBuilder.hpp"
#include "map/RecuoRua.hpp"
#include "map/Escombros.hpp"
#include "raymath.h"
#include "map/Semente.hpp"
#include "viagem/CityGenerator.hpp"
#include "map/Cenario.hpp"
#include "map/Marcos.hpp"
#include "map/Fachada.hpp"
#include "map/Shopping.hpp"
#include "map/Mobiliario.hpp"
#include "map/MapConfig.hpp"
#include "map/Triangulate.hpp"
#include "game/Guia.hpp"
#include <Jolt/Physics/Collision/Shape/HeightFieldShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include "net/Http.hpp"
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
                        {"pedestrian", 3, 0, false}, {"footway", 2.2f, 0, false}, {"sidewalk", 2.2f, 0, false}, {"path", 2, 0, false}, {"steps", 2, 0, false}, {"cycleway", 2.2f, 0, false}, {"track", 3.2f, 0, false} /* estrada de terra */};
  for (const R &r : T) if (cls == r.c) { w = r.w; rank = r.r; car = r.car; return; }
  w = 0; rank = 0; car = false;
}

/** Sentido da rua no mapa: 0 = duas mãos, 1 = só no sentido do desenho, -1 = só no contrário. (Overture: proibição por sentido, sem condição de veículo; OpenMapTiles: `oneway`.) */
int maoUnica(const MVT::Layer &L, const MVT::Feature &f) {
  if (const MVT::Value *a = L.prop(f, "access_restrictions"); a && a->kind == MVT::Value::STR) {
    if (a->s.find(R"({"access_type":"denied","when":{"heading":"backward"}})") != std::string::npos) return 1;
    if (a->s.find(R"({"access_type":"denied","when":{"heading":"forward"}})") != std::string::npos) return -1;
  }
  const MVT::Value *o = L.prop(f, "oneway");
  return o && o->kind == MVT::Value::NUM ? (o->d > 0) - (o->d < 0) : 0;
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
void particionar(const MeshData &m, std::uint8_t tipo, float x0, float z0, int N, std::vector<PecaMalha> &out, std::vector<Solto> *soltos = nullptr, int versao = 0) {
  const std::size_t nTri = ChunkBuilder::semMalhas ? 0 : m.verts() / 3;
  if (!nTri) return;
  const float LADO = ChunkData::SIZE / float(N);
  std::vector<std::uint8_t> cel(nTri);
  std::vector<int> conta(std::size_t(N) * std::size_t(N));
  for (std::size_t t = 0; t < nTri; ++t) {
    const float *p = &m.pos[t * 9];
    const float cx = (p[0] + p[3] + p[6]) * (1.f / 3.f), cz = (p[2] + p[5] + p[8]) * (1.f / 3.f);
    const int ix = std::clamp(int(std::floor((cx - x0) / LADO)), 0, N - 1), iz = std::clamp(int(std::floor((cz - z0) / LADO)), 0, N - 1);
    cel[t] = std::uint8_t(iz * N + ix);
  }
  std::vector<std::uint16_t> dono; // triângulo → peça que pode ser arrancada + 1: ela fica inteira na célula do próprio pé
  if (soltos && !soltos->empty()) {
    dono.assign(nTri, 0);
    for (std::size_t s = 0; s < soltos->size() && s < 65535; ++s) {
      const Solto &q = (*soltos)[s];
      const int ix = std::clamp(int(std::floor((q.x - x0) / LADO)), 0, N - 1), iz = std::clamp(int(std::floor((q.z - z0) / LADO)), 0, N - 1);
      for (std::size_t t = q.v0[versao] / 3; t < q.v1[versao] / 3; ++t) { cel[t] = std::uint8_t(iz * N + ix); dono[t] = std::uint16_t(s + 1); }
    }
  }
  for (std::size_t t = 0; t < nTri; ++t) ++conta[cel[t]];
  // triângulos em ordem de célula numa passada só (percorrer a malha inteira para cada célula custava 64 passadas por bloco)
  std::vector<std::uint32_t> ordem(nTri); std::vector<std::size_t> prox(conta.size()); { std::size_t a = 0; for (std::size_t c = 0; c < conta.size(); ++c) { prox[c] = a; a += std::size_t(conta[c]); } }
  for (std::size_t t = 0; t < nTri; ++t) ordem[prox[cel[t]]++] = std::uint32_t(t);
  std::size_t o = 0; // próximo de `ordem`
  constexpr std::size_t MAX_TRI = ChunkData::MAX_VERTS / 3;
  for (int c = 0; c < N * N; ++c) {
    std::size_t resta = std::size_t(conta[std::size_t(c)]);
    while (resta) {
      const std::size_t n = std::min(resta, MAX_TRI);
      PecaMalha pc; pc.tipo = tipo;
      { const float cx0 = x0 + float(c % N) * LADO, cz0 = z0 + float(c / N) * LADO; pc.celula = {{cx0, -1e4f, cz0}, {cx0 + LADO, 1e4f, cz0 + LADO}}; }
      MeshData &d = pc.malha;
      d.pos.resize(n * 9); d.nrm.resize(n * 9); d.uv.resize(n * 6); d.inf.resize(n * 6); d.col.resize(n * 12);
      Vector3 lo{1e30f, 1e30f, 1e30f}, hi{-1e30f, -1e30f, -1e30f};
      for (std::size_t k = 0; k < n; ++k) {
        const std::size_t t = ordem[o++];
        if (!dono.empty() && dono[t]) { // onde a peça ficou no buffer de índices deste pedaço
          Solto &q = (*soltos)[dono[t] - 1u]; const int p = int(out.size());
          for (int f = versao * 2; f < versao * 2 + 2; ++f) {
            if (q.faixa[f].peca < 0) q.faixa[f] = {p, std::uint32_t(k * 3), 0};
            if (q.faixa[f].peca == p) { q.faixa[f].n += 3; break; }
          }
        }
        std::copy_n(&m.pos[t * 9], 9, &d.pos[k * 9]); std::copy_n(&m.nrm[t * 9], 9, &d.nrm[k * 9]);
        std::copy_n(&m.uv[t * 6], 6, &d.uv[k * 6]); std::copy_n(&m.inf[t * 6], 6, &d.inf[k * 6]); std::copy_n(&m.col[t * 12], 12, &d.col[k * 12]);
        for (int v = 0; v < 3; ++v) {
          const float *p = &m.pos[t * 9 + std::size_t(v) * 3];
          lo = {std::min(lo.x, p[0]), std::min(lo.y, p[1]), std::min(lo.z, p[2])};
          hi = {std::max(hi.x, p[0]), std::max(hi.y, p[1]), std::max(hi.z, p[2])};
        }
      }
      pc.caixa = {lo, hi};
      d.indexar(); // vértices repetidos viram índices já aqui: o bloco inteiro nunca fica solto na memória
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
  const bool antes = Http::falhouAqui(); Http::falhouAqui() = false;
  if (!pm.tile(z, x, y, bytes) || !MVT::decode(bytes, *t)) t = nullptr;
  const bool semRede = !t && Http::falhouAqui(); Http::falhouAqui() = antes || semRede;
  if (semRede) return nullptr; // não guarda "vazio": a próxima tentativa baixa de verdade
  std::lock_guard<std::mutex> lk(cacheM);
  cache[k] = t; cacheOrder.push_back(k);
  static const std::size_t MAX = Memoria::economia() ? 6 : 12;
  if (cacheOrder.size() > MAX) { cache.erase(cacheOrder.front()); cacheOrder.erase(cacheOrder.begin()); } // os mais antigos saem
  return t;
}

const CityGenerator *ChunkBuilder::daCidade(const ChunkData &c) const { const CityGenerator *g = cidade.load(std::memory_order_acquire); return g && g->dentro(c.x0 + ChunkData::SIZE * 0.5f, c.z0 + ChunkData::SIZE * 0.5f) ? g : nullptr; }

void ChunkBuilder::toLocal(const MVT::Ring &r, std::uint32_t extent, int z, int tx, int ty, std::vector<Vector3> &out) const {
  out.clear();
  for (const MVT::Point &p : r) {
    const double lon = TileMath::x2lon(tx + double(p.x) / extent, z), lat = TileMath::y2lat(ty + double(p.y) / extent, z);
    float x, zz; proj.toXZ(lon, lat, x, zz);
    out.push_back({x, 0, zz});
  }
}

// ---------------- terreno: malha 128×128 + HeightFieldShape (mesmas amostras) ----------------
namespace {
constexpr float ALT_MATA = 820.f, ALT_ALTA = 1100.f; // m acima do mar: onde o jogo desenha a mata da serra; onde ela vira mata de altitude
/** Ruído suave 0..1 com manchas de `t` metros. */
float manchas(float x, float z, float t) {
  x /= t; z /= t; const float ix = std::floor(x), iz = std::floor(z); float u = x - ix, v = z - iz; u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
  const auto r = [&](float a, float b) { return rnd(std::uint64_t(std::int64_t(a) * 73856093 ^ std::int64_t(b) * 19349663), 5); };
  return (r(ix, iz) * (1 - u) + r(ix + 1, iz) * u) * (1 - v) + (r(ix, iz + 1) * (1 - u) + r(ix + 1, iz + 1) * u) * v;
}
}

void ChunkBuilder::lerMata(ChunkData &c) {
  const float x1 = c.x0 + ChunkData::SIZE, z1 = c.z0 + ChunkData::SIZE, mar = ter.origem();
  float alto = -1e9f; for (int a = 0; a <= 8; ++a) for (int b = 0; b <= 8; ++b) alto = std::max(alto, ter.height(c.x0 + ChunkData::SIZE * float(a) / 8, c.z0 + ChunkData::SIZE * float(b) / 8));
  if (alto + mar < ALT_MATA) return; // cidade: nada muda
  constexpr int M = ChunkData::MATA; constexpr float Q = ChunkData::SIZE / float(M);
  std::vector<std::uint8_t> g(std::size_t(M * M), 0); bool tem = false;
  std::vector<MVT::Ring> rings; std::vector<Vector3> pts; std::vector<float> cortes[M];
  paraCadaTile(c.x0, c.z0, x1, z1, 13, [&](int tx, int ty) {
    TileP t = tile(pmBase, "a", 13, tx, ty); if (!t) return;
    for (const char *camada : {"land", "land_cover"}) if (const MVT::Layer *L = t->layer(camada)) for (const MVT::Feature &f : L->features) {
      const MVT::Value *sub = L->prop(f, "subtype");
      if (f.type != 3 || !sub || sub->kind != MVT::Value::STR || sub->s != "forest") continue;
      for (auto &k : cortes) k.clear();
      MVT::geometry(f, rings);
      for (const MVT::Ring &r : rings) { // varredura par/ímpar: os buracos saem sozinhos
        toLocal(r, L->extent, 13, tx, ty, pts);
        for (std::size_t i = 0, j = pts.size() - 1; i < pts.size(); j = i++) {
          const Vector3 A = pts[j], B = pts[i]; if (A.z == B.z) continue;
          const float za = std::min(A.z, B.z), zb = std::max(A.z, B.z);
          for (int q = std::max(0, int(std::ceil((za - c.z0) / Q - 0.5f))); q < M; ++q) { const float z = c.z0 + (float(q) + 0.5f) * Q; if (z >= zb) break; cortes[q].push_back(A.x + (B.x - A.x) * (z - A.z) / (B.z - A.z)); }
        }
      }
      for (int q = 0; q < M; ++q) {
        std::sort(cortes[q].begin(), cortes[q].end());
        for (std::size_t k = 0; k + 1 < cortes[q].size(); k += 2) for (int i = std::max(0, int(std::ceil((cortes[q][k] - c.x0) / Q - 0.5f))); i < M && c.x0 + (float(i) + 0.5f) * Q < cortes[q][k + 1]; ++i) g[std::size_t(q * M + i)] = 1;
      }
    }
  });
  for (int q = 0; q < M; ++q) for (int i = 0; i < M; ++i) {
    std::uint8_t &v = g[std::size_t(q * M + i)]; if (!v) continue;
    const float x = c.x0 + (float(i) + 0.5f) * Q, z = c.z0 + (float(q) + 0.5f) * Q, alt = ter.height(x, z) + mar;
    v = alt < ALT_MATA ? ChunkData::SEM_MATA : alt > ALT_ALTA + 30.f && manchas(x, z, 46.f) > 0.70f ? ChunkData::LAJEDO : ChunkData::FLORESTA; tem |= v != 0;
  }
  if (tem) c.mata = std::move(g);
}

void ChunkBuilder::buildCorregos(ChunkData &c, const MVT::Layer &L, int z, int tx, int ty) {
  std::vector<MVT::Ring> rings; std::vector<Vector3> pts; const float x1 = c.x0 + ChunkData::SIZE, z1 = c.z0 + ChunkData::SIZE;
  c.areas.mat = Mat::AGUA; bool visto = false;
  for (const MVT::Feature &f : L.features) {
    const MVT::Value *cls = L.prop(f, "class");
    if (f.type != 2 || !cls || cls->kind != MVT::Value::STR || cls->s != "stream") continue;
    MVT::geometry(f, rings);
    for (const MVT::Ring &r : rings) {
      toLocal(r, L.extent, z, tx, ty, pts);
      Vector3 ea{}, eb{}; bool ant = false;
      for (std::size_t i = 0; i + 1 < pts.size(); ++i) {
        const float dx = pts[i + 1].x - pts[i].x, dz = pts[i + 1].z - pts[i].z, l = std::hypot(dx, dz); if (l < 0.3f) continue;
        const int n = std::max(1, int(l / 6.f)); // pedaços curtos: a água acompanha o relevo
        for (int k = 0; k <= n; ++k) {
          const float x = pts[i].x + dx * float(k) / float(n), zz = pts[i].z + dz * float(k) / float(n), w = 0.75f + 0.35f * manchas(x, zz, 9.f);
          if (x < c.x0 || x >= x1 || zz < c.z0 || zz >= z1 || ter.height(x, zz) + ter.origem() < ALT_MATA) { ant = false; continue; }
          const float ax = x - dz / l * w, az = zz + dx / l * w, bx = x + dz / l * w, bz = zz - dx / l * w;
          const Vector3 a{ax, ter.height(ax, az) + 0.14f, az}, b{bx, ter.height(bx, bz) + 0.14f, bz};
          if (ant && c.areas.verts() && !visto) { visto = true; TraceLog(LOG_INFO, "RJ: corrego no bloco (%d,%d) em %.0f, %.0f", c.cx, c.cz, double(x), double(zz)); }
          if (ant) { c.areas.quadOut(ea, eb, b, a, WATER, {x, a.y - 5.f, zz}); }
          ea = a; eb = b; ant = true;
        }
      }
    }
  }
  c.areas.mat = Mat::LISO;
}


// ---------------- dados temporários de um bloco ----------------
struct ChunkBuilder::Obra {
  std::vector<float> cv; std::vector<std::uint32_t> ci;                // colisão dos prédios
  std::vector<Terrain::Plato> platos;                                  // pisos de prédio aberto deste bloco: o relevo é cortado ali
  struct Poly { // casa: a frente do lote ganha muro ou portão
    float x0, z0, x1, z1; std::vector<Tri::P> p; bool casa = false, aberto = false, terra = false; // terra: a pedreira, sem quintal calçado em volta
    bool dentro(float x, float z) const {
      if (x < x0 || x > x1 || z < z0 || z > z1) return false;
      bool in = false; // par/ímpar
      for (std::size_t i = 0, j = p.size() - 1; i < p.size(); j = i++)
        if (((p[i].z > z) != (p[j].z > z)) && (x < (p[j].x - p[i].x) * (z - p[i].z) / (p[j].z - p[i].z) + p[i].x)) in = !in;
      return in;
    }
  };
  std::vector<Poly> predios;                                          // contornos (árvore/calçada não entram em prédio)
  struct Calcada { float ax, az, bx, bz, w; bool avenida; int via; float lift; bool zA, zB; }; // via: a mesma rua (postes e fios seguem por ela); lift: altura do asfalto; zA/zB: faixa de pedestre na ponta
  std::vector<Calcada> calcadas;                                      // ruas que ganham calçada + árvores
  std::vector<Vector3> vazios;                                        // áreas reservadas (x, raio, z): estufa, canteiros e terminal não têm árvore em cima
  Semente sem;                                                        // o que muda com o número do mundo
  std::vector<Poly> gramados;                                         // áreas verdes desenhadas por cima do relevo (ver urbanizar)
  std::vector<Vector3> arvoresParque;                                 // árvores sorteadas nos parques
  std::vector<RoadPiece> terras;  // estradas de terra do bloco e da beira dos vizinhos
  bool naTerra(float x, float z, float pad) const {
    for (const RoadPiece &r : terras) { const float vx = r.bx - r.ax, vz = r.bz - r.az, t = std::clamp(((x - r.ax) * vx + (z - r.az) * vz) / (vx * vx + vz * vz + 1e-6f), 0.f, 1.f); if (std::hypot(x - r.ax - vx * t, z - r.az - vz * t) < r.w * 0.5f + pad) return true; }
    return false;
  }
  std::vector<RoadPiece> pistas;  // pistas do bloco E dos vizinhos até 80 m da borda: calçada não atravessa rua de outro bloco
  bool dentroPredio(float x, float z) const { return qualPredio(x, z) != nullptr; }
  const Poly *qualPredio(float x, float z) const {
    for (const Poly &q : predios) if (q.dentro(x, z)) return &q;
    return nullptr;
  }
  // grade das pistas (células de 25 m), para perguntar rápido se um ponto cai no asfalto; montada depois das ruas
  static constexpr float GP = 25.f; static constexpr int NGP = int(ChunkData::SIZE / GP) + 2;
  std::vector<std::vector<int>> gradePistas; float gx0 = 0, gz0 = 0;
  void montarPistas(float x0, float z0) {
    gx0 = x0; gz0 = z0; gradePistas.assign(std::size_t(NGP) * NGP, {});
    for (std::size_t k = 0; k < pistas.size(); ++k) {
      const RoadPiece &r = pistas[k]; const float steps = std::max(1.f, std::hypot(r.bx - r.ax, r.bz - r.az) / (GP * 0.5f));
      for (int s = 0; s <= int(steps); ++s) {
        const float t = float(s) / steps; const int i = std::clamp(int((r.ax + (r.bx - r.ax) * t - x0) / GP), 0, NGP - 1), j = std::clamp(int((r.az + (r.bz - r.az) * t - z0) / GP), 0, NGP - 1);
        auto &v = gradePistas[std::size_t(j) * NGP + std::size_t(i)]; if (v.empty() || v.back() != int(k)) v.push_back(int(k));
      }
    }
  }
  /** Fundo da vala: a parte mais baixa em que a grama ou o relevo passam por baixo do asfalto (o triângulo grande deles corta a lombada e aparecia por cima da pista). */
  static constexpr float VALA = 0.16f;
  bool naPista(float x, float z, float pad) const {
    if (gradePistas.empty()) return false;
    const int i0 = int((x - gx0) / GP), j0 = int((z - gz0) / GP);
    for (int j = j0 - 1; j <= j0 + 1; ++j) for (int i = i0 - 1; i <= i0 + 1; ++i) {
      if (i < 0 || j < 0 || i >= NGP || j >= NGP) continue;
      for (const int k : gradePistas[std::size_t(j) * NGP + std::size_t(i)]) {
        const RoadPiece &r = pistas[std::size_t(k)]; const float vx = r.bx - r.ax, vz = r.bz - r.az, l2 = vx * vx + vz * vz;
        const float t = l2 > 0 ? std::clamp(((x - r.ax) * vx + (z - r.az) * vz) / l2, 0.f, 1.f) : 0.f;
        if (std::hypot(x - (r.ax + vx * t), z - (r.az + vz * t)) < r.w * 0.5f + pad) return true;
      }
    }
    return false;
  }
  std::vector<Poly> lagos;  // água do mapa: a grama e o relevo descem por baixo dela (só o desenho), senão furam o espelho
  static constexpr float LEITO = 0.7f;
  bool naAgua(float x, float z) const { for (const Poly &q : lagos) if (q.dentro(x, z)) return true; return false; }
  std::vector<Vector4> entradas;                                      // da calçada à porta dos lugares exploráveis, (x,z)-(x,z): poste, árvore e banco ficam fora
  bool naEntrada(float x, float z, float folga) const {
    for (const Vector4 &e : entradas) {
      const float vx = e.z - e.x, vz = e.w - e.y, t = std::clamp(((x - e.x) * vx + (z - e.y) * vz) / (vx * vx + vz * vz + 1e-6f), 0.f, 1.f);
      if (std::hypot(e.x + vx * t - x, e.y + vz * t - z) < folga) return true;
    }
    return false;
  }
};

/** Tira do triângulo `t` o que cai no retângulo do piso `q` e entrega as sobras (até 5 pedaços) a `fn`. */
template <class F> static void foraDoPlato(const Terrain::Plato &q, const Vector3 &a, const Vector3 &b, const Vector3 &c, F &&fn) {
  Vector3 dentro[12] = {a, b, c}, prox[12]; int n = 3;
  const auto lado = [&](const Vector3 &p, int k) { const float dx = p.x - q.x, dz = p.z - q.z, u = dx * q.ex + dz * q.ez, v = dx * q.ix + dz * q.iz; return k == 0 ? u - q.u0 : k == 1 ? q.u1 - u : k == 2 ? v - q.v0 : q.v1 - v; }; // > 0: do lado de dentro
  for (int k = 0; k < 4 && n >= 3; ++k) {
    Vector3 sobra[12]; int ns = 0, m = 0;
    for (int i = 0; i < n; ++i) { const Vector3 &p = dentro[i], &r = dentro[(i + 1) % n]; const float dp = lado(p, k), dr = lado(r, k); if (dp >= 0) prox[m++] = p; if (dp <= 0) sobra[ns++] = p; if ((dp > 0 && dr < 0) || (dp < 0 && dr > 0)) { const Vector3 x = Vector3Lerp(p, r, dp / (dp - dr)); prox[m++] = x; sobra[ns++] = x; } }
    for (int i = 1; i + 1 < ns; ++i) fn(sobra[0], sobra[i], sobra[i + 1]);
    n = m; std::copy_n(prox, m, dentro);
  }
}

/** Corta uma malha de interior em até dez pedaços (qual(centro do triângulo) diz o de cada um), para a câmera desenhar só o que vê. Devolve os triângulos. */
template <class F> static int pedacosDeDentro(ChunkData &c, const MeshData &m, F &&qual) {
  std::array<PecaMalha, 21> ped; const std::size_t nT = m.verts() / 3;
  for (std::size_t t = 0; t < nT; ++t) {
    Vector3 meio{}; for (std::size_t i = t * 3; i < t * 3 + 3; ++i) meio = Vector3Add(meio, {m.pos[i * 3] / 3.f, m.pos[i * 3 + 1] / 3.f, m.pos[i * 3 + 2] / 3.f});
    PecaMalha &pc = ped[std::size_t(qual(meio))]; MeshData &g = pc.malha; const bool novo = g.pos.empty();
    for (std::size_t i = t * 3; i < t * 3 + 3; ++i) { const Vector3 v{m.pos[i * 3], m.pos[i * 3 + 1], m.pos[i * 3 + 2]}; if (novo && i == t * 3) pc.caixa = BoundingBox{v, v}; pc.caixa = BoundingBox{Vector3Min(pc.caixa.min, v), Vector3Max(pc.caixa.max, v)};
      g.pos.insert(g.pos.end(), {v.x, v.y, v.z}); g.nrm.insert(g.nrm.end(), &m.nrm[i * 3], &m.nrm[i * 3] + 3); g.uv.insert(g.uv.end(), &m.uv[i * 2], &m.uv[i * 2] + 2); g.inf.insert(g.inf.end(), &m.inf[i * 2], &m.inf[i * 2] + 2); g.col.insert(g.col.end(), &m.col[i * 4], &m.col[i * 4] + 4); }
  }
  for (PecaMalha &pc : ped) if (pc.malha.verts()) { pc.tipo = Peca::INTERIOR; pc.celula = pc.caixa; pc.malha.indexar(); c.pecas.push_back(std::move(pc)); }
  return int(nT);
}
/** Onde os dois vãos da garagem caem na parede a→b (m desde a), em ordem. false = não é esta parede. */
static bool portasDaGaragem(const Moldura &m, const GaragemShopping::Plano &g, const Vector3 &a, const Vector3 &b, float &d0, float &d1) {
  const float L = std::hypot(b.x - a.x, b.z - a.z); if (L < 8.f) return false; const float ux = (b.x - a.x) / L, uz = (b.z - a.z) / L; float d[2];
  for (int k = 0; k < 2; ++k) { const Vector3 q = m.p(g.parede, g.porta[std::size_t(k)], 0); const float x = q.x - a.x, z = q.z - a.z; d[k] = x * ux + z * uz; if (std::fabs(x * uz - z * ux) > 1.f || d[k] < GaragemShopping::PORTA_L + 0.1f || d[k] > L - GaragemShopping::PORTA_L - 0.1f) return false; }
  d0 = std::min(d[0], d[1]); d1 = std::max(d[0], d[1]); return true;
}

/** Põe no bloco um estacionamento já montado: relevo cortado, colisão, malhas, luzes e letreiros. `dentro`: a parte coberta (só a garagem). */
void ChunkBuilder::instalarPatio(ChunkData &c, Obra &o, Patio &p, int qual, MeshData &dentro) {
  if (!p.coberto) ter.pavimentar(qual, p.piso);
  else { auto r = std::make_shared<Terrain::Rampa>(); const Terrain::Plato &q = p.cortes[0]; r->area = q; r->nu = 14; r->nv = 8; for (int j = 0; j <= r->nv; ++j) for (int i = 0; i <= r->nu; ++i) r->h.push_back(p.alto(p.L * float(i) / 14.f, (q.v1 - q.v0) * float(j) / 8.f)); ter.pavimentar(qual, std::move(r)); } // só a rampa de fora: em cima da garagem vale o piso das lojas
  o.platos.insert(o.platos.end(), p.cortes.begin(), p.cortes.end());
  const auto k = std::uint32_t(o.cv.size() / 3); o.cv.insert(o.cv.end(), p.cv.begin(), p.cv.end()); for (const std::uint32_t i : p.ci) o.ci.push_back(i + k);
  TraceLog(LOG_INFO, "RJ: %s do shopping: %.0f x %.0f m, %d vagas, %d triângulos", p.coberto ? "garagem" : "pátio", double(p.L), double(p.fundo), int(p.vagas.size()), int((p.solo.verts() + p.obra.verts() + dentro.verts()) / 3));
  if (!semMalhas) { anexar(c.roads, p.solo); anexar(c.props, p.obra); anexar(c.propsLonge, p.obra); if (dentro.verts()) pedacosDeDentro(c, dentro, [&](const Vector3 &q) { float a, w; p.local(q.x, q.z, a, w); return std::clamp(int((w - p.porta) / (p.fundo - p.porta) * 3.f), 0, 2); }); }
  const float ate = p.coberto ? p.porta : p.fundo; for (float a = 0; a <= p.L; a += 5.f) for (float w = 0; w <= ate; w += 5.5f) { const Vector3 q = p.p(a, w); o.vazios.push_back({q.x, 5.5f, q.z}); } // sem árvore em cima dos carros
  for (int q = 0; q < 2; ++q) { const Vector3 a = p.p(p.centroCancela(q), 4.f), b = p.p(p.centroCancela(q), -9.f); o.entradas.push_back({a.x, a.z, b.x, b.z}); }
  for (const Patio::Ponto &l : p.lampadas) c.luzes.push_back({l.x, l.y, l.z});
  for (const Patio::Placa &t : p.placas) { LetreiroInfo l; const Vector3 q = p.p(t.a, t.w, t.y + t.alto * 0.5f); l.x = q.x; l.y = q.y; l.z = q.z; const float s2 = t.praFora ? -1.f : 1.f; l.nx = p.f.ix * s2; l.nz = p.f.iz * s2; l.meia = 3.f; l.placa = false; l.cor = std::uint8_t(6 + qual); l.alto = t.alto; std::snprintf(l.nome, sizeof l.nome, "%s", t.nome); c.letreiros.push_back(l); }
  p.solo = {}; p.obra = {}; p.cv = {}; p.ci = {};
}

void ChunkBuilder::patioDoShopping(ChunkData &c, Obra &o) {
  if (!shoppings || c.shoppings.empty()) return;
  for (ShoppingInfo &s : c.shoppings) {
    if (!s.planta || !shoppings->centro[std::size_t(s.qual)].patio.tem || s.patio /* garagem: já veio com o prédio */) continue;
    const auto livre = [&](float x, float z) { // longe da rua, da calçada dela e de prédio, e inteiro neste bloco
      if (x < c.x0 + 1.f || z < c.z0 + 1.f || x > c.x0 + ChunkData::SIZE - 1.f || z > c.z0 + ChunkData::SIZE - 1.f || o.dentroPredio(x, z) || o.naPista(x, z, 0.8f)) return false;
      for (const Obra::Calcada &k : o.calcadas) { const float vx = k.bx - k.ax, vz = k.bz - k.az, t = std::clamp(((x - k.ax) * vx + (z - k.az) * vz) / (vx * vx + vz * vz + 1e-6f), 0.f, 1.f); if (std::hypot(k.ax + vx * t - x, k.az + vz * t - z) < k.w * 0.5f + 2.9f) return false; }
      return true; };
    auto p = std::make_shared<Patio>(); if (!PatioShopping::montar(s.f, livre, [&](float x, float z) { return o.naPista(x, z, 0.f); }, [&](float x, float z) { return ter.heightRelevo(x, z); }, *p)) { TraceLog(LOG_WARNING, "RJ: sem lugar para o pátio do shopping"); continue; }
    MeshData nada; instalarPatio(c, o, *p, s.qual, nada); s.patio = std::move(p);
  }
}

void ChunkBuilder::buildTerrain(ChunkData &c, Obra &o) {
  const int N = ChunkData::GRID;
  const float sp = ChunkData::SIZE / float(N - 1);
  c.terrain.mat = Mat::GRAMA;
  std::vector<float> h(std::size_t(N) * N);
  for (int iz = 0; iz < N; ++iz) for (int ix = 0; ix < N; ++ix) h[std::size_t(iz) * N + ix] = ter.heightRelevo(c.x0 + ix * sp, c.z0 + iz * sp);
  // prédio aberto (shopping): o relevo é cortado rente ao piso dele, no desenho e na colisão
  std::vector<std::uint8_t> semChao; const Terrain::Plato *q = o.platos.empty() ? nullptr : &o.platos[0];
  if (q) { semChao.assign(std::size_t(N) * N, 0); for (int iz = 0; iz < N; ++iz) for (int ix = 0; ix < N; ++ix) for (const auto &pl : o.platos) if (pl.dentro(c.x0 + ix * sp, c.z0 + iz * sp, sp)) semChao[std::size_t(iz) * N + ix] = 1; }
  auto P = [&](int ix, int iz) { return Vector3{c.x0 + ix * sp, h[std::size_t(iz) * N + ix], c.z0 + iz * sp}; };
  for (int iz = 0; iz < N - 1; ++iz) for (int ix = 0; ix < N - 1; ++ix) {
    const Vector3 a = P(ix, iz), b = P(ix + 1, iz), cc = P(ix + 1, iz + 1), d = P(ix, iz + 1);
    // capim com manchas de terra nas encostas (inclinação) e variação leve por célula
    const float slope = std::fabs(a.y - cc.y) / sp, v = rnd(std::uint64_t(c.cx * 7919 + ix) * 104729 + std::uint64_t(c.cz * 31 + iz), 1);
    const float k = std::min(1.f, slope * 1.6f);
    Color g{(unsigned char)(112 + 40 * k + v * 14), (unsigned char)(118 - 6 * k + v * 12), (unsigned char)(66 + 18 * k), 255}; // capim mais seco que o dos parques
    if (!c.mata.empty()) { // chão da serra: folha seca embaixo da mata, pedra nos lajedos
      const float mx = (a.x + cc.x) * 0.5f - c.x0, mz = (a.z + cc.z) * 0.5f - c.z0; constexpr float Q = ChunkData::SIZE / float(ChunkData::MATA);
      const auto q = c.mata[std::size_t(std::clamp(int(mz / Q), 0, ChunkData::MATA - 1) * ChunkData::MATA + std::clamp(int(mx / Q), 0, ChunkData::MATA - 1))];
      if (q == ChunkData::FLORESTA) g = {(unsigned char)(56 + v * 13), (unsigned char)(54 + v * 13), (unsigned char)(33 + v * 8), 255};
      if (q == ChunkData::LAJEDO) g = {(unsigned char)(88 + v * 26), (unsigned char)(88 + v * 24), (unsigned char)(74 + v * 20), 255};
      c.terrain.mat = q == ChunkData::LAJEDO ? Mat::LISO : Mat::GRAMA;
    }
    if (q && (semChao[std::size_t(iz) * N + ix] || semChao[std::size_t(iz) * N + ix + 1] || semChao[std::size_t(iz + 1) * N + ix] || semChao[std::size_t(iz + 1) * N + ix + 1])) {
      for (const auto &t : {std::array{a, d, cc}, std::array{a, cc, b}}) { std::vector<std::array<Vector3, 3>> resta{t}; for (const auto &pl : o.platos) { std::vector<std::array<Vector3, 3>> novo; for (const auto &r : resta) foraDoPlato(pl, r[0], r[1], r[2], [&](Vector3 x, Vector3 y, Vector3 z) { novo.push_back({x, y, z}); }); resta.swap(novo); }
        for (const auto &r : resta) { if (Vector3LengthSqr(Vector3CrossProduct(Vector3Subtract(r[1], r[0]), Vector3Subtract(r[2], r[0]))) < 1e-6f) continue; c.terrain.tri(r[0], r[1], r[2], g); const auto k = std::uint32_t(o.cv.size() / 3); for (const Vector3 &v3 : r) o.cv.insert(o.cv.end(), {v3.x, v3.y, v3.z}); o.ci.insert(o.ci.end(), {k, k + 1, k + 2}); } }
      continue;
    }
    c.terrain.tri(a, d, cc, g); c.terrain.tri(a, cc, b, g); // normais para cima (material GRAMA: manchas no shader)
  }
  if (q) for (std::size_t k = 0; k < h.size(); ++k) if (semChao[k]) h[k] = JPH::HeightFieldShapeConstants::cNoCollisionValue; // o pedaço cortado foi para a colisão dos prédios
  JPH::HeightFieldShapeSettings hs(h.data(), Vec3(c.x0, 0, c.z0), Vec3(sp, 1, sp), std::uint32_t(N));
  auto r = hs.Create();
  if (r.IsValid()) c.groundShape = r.Get();
}

namespace {
/** Fica com a parte do anel (fechado, coordenadas do tile) em que a coordenada `eixo` (0 = x, 1 = y) é <= lim (`menor`) ou >= lim. */
MVT::Ring recortar(const MVT::Ring &r, int eixo, int lim, bool menor) {
  const auto v = [&](const MVT::Point &p) { return eixo ? p.y : p.x; };
  const auto fica = [&](const MVT::Point &p) { return menor ? v(p) <= lim : v(p) >= lim; };
  MVT::Ring s;
  for (std::size_t i = 0; i + 1 < r.size(); ++i) {
    const MVT::Point &a = r[i], &b = r[i + 1];
    if (fica(a)) s.push_back(a);
    if (fica(a) != fica(b)) {
      const double t = double(lim - v(a)) / double(v(b) - v(a)); const int o = int(std::lround(eixo ? a.x + (b.x - a.x) * t : a.y + (b.y - a.y) * t));
      const MVT::Point q = eixo ? MVT::Point{o, lim} : MVT::Point{lim, o};
      if (s.empty() || s.back().x != q.x || s.back().y != q.y) s.push_back(q);
    }
  }
  if (!s.empty()) s.push_back(s.front());
  return s;
}
/** Cada tile repete ~35 m do vizinho: o prédio da divisa vem nos dois e saía desenhado duas vezes. Falso = é do outro tile. O que passa da
 *  sobra vem cortado nos dois: cada um fica com o seu lado, recortado na divisa (`outro`: o pedaço que sobrou do lado de lá). */
bool divisa(MVT::Ring &r, int E, MVT::Ring *outro = nullptr) {
  const int sobra = E / 64 - 2;
  for (int eixo = 0; eixo < 2; ++eixo) {
    int lo = 1 << 30, hi = -(1 << 30);
    for (const MVT::Point &p : r) { const int v = eixo ? p.y : p.x; lo = std::min(lo, v); hi = std::max(hi, v); }
    for (const bool fim : {false, true}) {
      const int fora = fim ? hi - E : -lo, aqui = fim ? E - lo : hi; // quanto passa da divisa e quanto fica
      if (fora <= 0) continue;
      const bool cortadoAqui = fora >= sobra, cortadoLa = aqui >= sobra;
      if (aqui <= 0 || (cortadoAqui && !cortadoLa) || (!cortadoAqui && !cortadoLa && (fim ? lo + hi >= 2 * E : lo + hi < 0))) return false; // inteiro nos dois: fica onde está o meio dele
      if (!cortadoAqui || !cortadoLa) continue;
      if (outro) *outro = recortar(r, eixo, fim ? E : 0, !fim);
      r = recortar(r, eixo, fim ? E : 0, fim);
      if (r.size() < 4) return false;
    }
  }
  return true;
}
}

/** Contornos dos prédios de um tile, para abrir um lugar: outro prédio não pode atravessar o salão, tapar a porta nem fechar o caminho até a rua. */
struct ChunkBuilder::Vizinhos {
  std::vector<Obra::Poly> todos; bool lidos = false; // lidos só se o bloco tiver um lugar para abrir
  std::vector<const Obra::Poly *> perto;             // os que ficam em volta do prédio da vez (sem ele)
  const Obra::Poly *eu = nullptr;

  void separar(const Obra::Poly &e, float margem) {
    eu = &e; perto.clear();
    for (const Obra::Poly &q : todos) {
      if (q.x1 < e.x0 - margem || q.x0 > e.x1 + margem || q.z1 < e.z0 - margem || q.z0 > e.z1 + margem) continue;
      if (std::fabs(q.x0 - e.x0) + std::fabs(q.x1 - e.x1) + std::fabs(q.z0 - e.z0) + std::fabs(q.z1 - e.z1) > 0.01f) perto.push_back(&q);
    }
  }
  bool ocupado(float x, float z) const { for (const Obra::Poly *q : perto) if (q->dentro(x, z)) return true; return false; }
  /** O caminho de quem entra, da porta ao balcão, não passa por dentro de outro prédio? */
  bool salaoLivre(const InteriorInfo &in) const {
    Vector2 a{in.portaX, in.portaZ};
    const auto ate = [&](Vector2 b) { const float L = std::hypot(b.x - a.x, b.y - a.y); for (float t = 0; t <= L; t += 0.35f) if (ocupado(a.x + (b.x - a.x) * t / L, a.y + (b.y - a.y) * t / L)) return false; a = b; return true; };
    for (int i = 0; i < in.nRota; ++i) if (!ate(in.rota[i])) return false;
    const Vector2 fim = a;
    for (int i = 0; i < in.nBalcao; ++i) { a = fim; if (!ate(in.balcao[i])) return false; }
    a = fim; return ate({in.acX, in.acZ});
  }
  /** Da porta (p, com a normal n para fora) à beira da rua r: 2 = em linha reta, 1 = contornando os prédios, 0 = não chega ou a porta está tapada. */
  int acesso(float px, float pz, float nx, float nz, float rx, float rz) const {
    for (const float w : {0.05f, 0.35f, 0.9f, 1.6f, 2.2f}) for (const float u : {-1.f, 0.f, 1.f}) if (ocupado(px + nx * w - nz * u, pz + nz * w + nx * u)) return 0;
    const float ax = px + nx * 1.6f, az = pz + nz * 1.6f, dx = rx - ax, dz = rz - az, D = std::hypot(dx, dz);
    bool reto = true;
    for (float t = 0; t < D && reto; t += 0.7f) for (const float u : {-0.45f, 0.45f}) { const float x = ax + (dx * t - dz * u) / D, z = az + (dz * t + dx * u) / D; if (ocupado(x, z) || eu->dentro(x, z)) reto = false; }
    if (reto || D < 1.5f) return 2;
    const float bx = std::min(ax, rx) - 18.f, bz = std::min(az, rz) - 18.f; // busca em largura numa grade de 1 m
    const int nX = int(std::fabs(dx)) + 37, nZ = int(std::fabs(dz)) + 37;
    std::vector<char> visto(std::size_t(nX) * std::size_t(nZ), 0); std::vector<int> fila{int(az - bz) * nX + int(ax - bx)}; visto[std::size_t(fila[0])] = 1;
    for (std::size_t k = 0; k < fila.size(); ++k) {
      const int i = fila[k] % nX, j = fila[k] / nX;
      if (std::hypot(bx + float(i) + 0.5f - rx, bz + float(j) + 0.5f - rz) < 1.6f) return 1;
      for (int v = 0; v < 4; ++v) {
        const int a = i + (v == 0) - (v == 1), b = j + (v == 2) - (v == 3); if (a < 0 || b < 0 || a >= nX || b >= nZ) continue;
        char &o = visto[std::size_t(b) * std::size_t(nX) + std::size_t(a)]; if (o) continue;
        o = 1; const float x = bx + float(a) + 0.5f, z = bz + float(b) + 0.5f; if (!ocupado(x, z) && !eu->dentro(x, z)) fila.push_back(b * nX + a);
      }
    }
    return 0;
  }
};

namespace {
constexpr int CORES = 22; // as dez primeiras são as de sempre; as outras, tintas fortes de rua antiga (ocre, terracota, anil, verde-água, vinho)
constexpr unsigned PALETTE[CORES] = {0xf1e6d0, 0xe8d9b0, 0xf4f1ea, 0xe7b99b, 0xc9dbe0, 0xd6e2c4, 0xbdb7ad, 0xf0c987, 0xe3c1c1, 0xfafafa, 0xd9a85a, 0xc98263, 0x9dbccb, 0xa9c8b4, 0xdba49c, 0xcfc3a2, 0x8f9a9e, 0xe9d28a, 0xb98f83, 0xd2d6d4, 0x96a88c, 0xe0b48e};
constexpr unsigned HOUSE[CORES] = {0xf3e3c3, 0xf6d7b0, 0xe9eef0, 0xd9e8cf, 0xf2c9a8, 0xfff4dc, 0xe2d4f0, 0xcfe3ef, 0xf7e08f, 0xe8b9a3, 0xdcae62, 0xcf8a6a, 0xa6c4d6, 0xaed0ba, 0xe2aaa2, 0xc9b8d6, 0xb7bcbd, 0xf0d596, 0xc79a8c, 0xf7f5f0, 0xa3b795, 0xe8bd96};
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
/** Perto e longe do bloco: o Streamer escolhe qual desenhar pela distância da célula. */
inline Cenario::Dupla dupla(ChunkData &c) { return {c.props, c.propsLonge, &c.ramos}; }
}

// ---------------- fachada de prédio explorável: toldo e letreiro na cor da marca e rampa até o piso ----------------
void ChunkBuilder::fachadaAberta(MeshData &M, Obra &o, const TipoInterior &t, Vector3 a, Vector3 b, float portaU, float chaoY, float top, float ateRua, InteriorInfo &info,
                                 const std::vector<Vector3> &pts, const Vizinhos &viz) {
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
  // letreiro na parede (se o prédio for alto o bastante; casa não tem)
  if (!t.propria && top > chaoY + 3.9f) {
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
  const float chaoRua = ter.height(cx, cz), h = chaoY - chaoRua;
  const Color cimento{168, 166, 160, 255}, sombraC{142, 140, 135, 255};
  const float hwP = InteriorGeo::PORTA_L * 0.5f + 0.25f, reta = std::clamp(h * 3.f, 0.8f, 4.5f);
  const auto bloco = [&](Vector3 t0, Vector3 t1, Vector3 t2, Vector3 t3, float fundo) { // laje de quatro cantos com as laterais até o chão e colisão
    const Vector3 cen{(t0.x + t2.x) * 0.5f, chaoRua - 5.f, (t0.z + t2.z) * 0.5f}; const Vector3 q[4] = {t0, t1, t2, t3};
    M.quadOut(t0, t1, t2, t3, cimento, cen);
    for (int k = 0; k < 4; ++k) { const Vector3 &p = q[k], &r = q[(k + 1) % 4]; M.quadOut(p, r, {r.x, fundo, r.z}, {p.x, fundo, p.z}, sombraC, {cen.x, fundo, cen.z}); }
    const std::uint32_t k = std::uint32_t(o.cv.size() / 3);
    for (const Vector3 &p : q) o.cv.insert(o.cv.end(), {p.x, p.y, p.z});
    o.ci.insert(o.ci.end(), {k, k + 1, k + 2, k, k + 2, k + 3});
  };
  bool lateral = false;
  if (((h > 1.2f && reta > ateRua - 0.3f) || h * 1.7f > ateRua - 0.3f) && h > 0.4f && ateRua > 0.75f) { // sem espaço para descer reto: patamar e rampa encostada na fachada
    const float W = std::clamp(ateRua - 0.3f, std::min(1.1f, ateRua), 1.6f); // calçada estreita: a rampa usa o que há, sem pisar no asfalto
    for (const auto &[s, aperta] : {std::pair{1.f, false}, {-1.f, true}, {1.f, true}}) { // o lado em que a rampa cabe (aperta: mais íngreme) e que não termina na parede do vizinho
      const float livre = (s > 0 ? L - portaU : portaU) - hwP - 0.3f;
      float comp = 3.f, chaoF = chaoRua;
      for (int k = 0; k < 4; ++k) { const Vector3 f = P(s * (hwP + comp), W * 0.5f, 0); chaoF = ter.height(f.x, f.z); comp = std::max(1.5f, (chaoY - chaoF) * 2.2f); }
      if (comp > livre) { if (!aperta) continue; comp = std::max(2.f, livre); const Vector3 f = P(s * (hwP + comp), W * 0.5f, 0); chaoF = ter.height(f.x, f.z); }
      bool passa = true;
      for (float t = hwP; t < hwP + comp + 1.6f && passa; t += 0.4f) for (const float w : {0.35f, W - 0.1f}) { const Vector3 f = P(s * t, w, 0); if (viz.ocupado(f.x, f.z) || viz.eu->dentro(f.x, f.z)) passa = false; }
      if (!passa) continue;
      const float fundo = std::min(chaoRua, chaoF) - 0.6f;
      bloco(P(-hwP, 0, chaoY), P(hwP, 0, chaoY), P(hwP, W, chaoY), P(-hwP, W, chaoY), fundo);
      bloco(P(s * hwP, 0, chaoY), P(s * (hwP + comp), 0, chaoF + 0.02f), P(s * (hwP + comp), W, chaoF + 0.02f), P(s * hwP, W, chaoY), fundo);
      const Vector3 f = P(s * (hwP + comp + 0.6f), W * 0.5f, 0); info.foraX = f.x; info.foraZ = f.z; info.patamar = hwP; // quem vem da rua sobe pela rampa
      lateral = true; break;
    }
  }
  if (!lateral && h > 0.08f) {
    const float comp = std::max(std::min(std::clamp(h * 3.f, 0.8f, 4.5f), ateRua - 0.3f), std::max(0.8f, h * 1.7f)) /* não entra no asfalto, salvo se ficaria íngreme demais (30°) */, hw = InteriorGeo::PORTA_L * 0.5f + 0.25f;
    const float pe = comp > ateRua - 0.25f ? comp + 0.3f : std::max(1.2f, std::min(comp + 0.5f, ateRua - 0.25f)); // quem vem da rua sobe do pé da rampa
    { const Vector3 f = P(0, pe, 0); info.foraX = f.x; info.foraZ = f.z; }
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

/** Contorno `roof` do mapa: vira posto de gasolina se há um posto registrado a até 45 m; outras coberturas ficam de fora. */
void ChunkBuilder::coberturas(ChunkData &c, const MVT::Layer &L, const MVT::Feature &f, int z, int tx, int ty, Obra &o) {
  std::vector<MVT::Ring> rings; std::vector<Vector3> pts;
  MVT::geometry(f, rings);
  for (MVT::Ring &r : rings) {
    if (r.size() < 4 || MVT::ringArea(r) <= 0 || (!daCidade(c) && !divisa(r, int(L.extent)))) continue;
    toLocal(r, L.extent, z, tx, ty, pts); pts.pop_back();
    if (pts.size() < 3) continue;
    float mx = 0, mz = 0; for (const Vector3 &p : pts) { mx += p.x; mz += p.z; }
    mx /= float(pts.size()); mz /= float(pts.size());
    if (mx < c.x0 || mx >= c.x0 + ChunkData::SIZE || mz < c.z0 || mz >= c.z0 + ChunkData::SIZE || (dom.ok && dom.naArea(mx, mz, 6.f))) continue;
    for (const PlaceInfo &pl : c.places) if (pl.categoria.find("gas_station") != std::string::npos && std::hypot(pl.x - mx, pl.z - mz) < 45.f) { posto(c, o, pts, true); ++c.nPostos; break; }
  }
}

void ChunkBuilder::candidatasCasa(ChunkData &c, const MVT::Layer &L, int z, int tx, int ty) {
  std::vector<MVT::Ring> rings; std::vector<Vector3> pts;
  for (const MVT::Feature &f : L.features) {
    if (f.type != 3 || str(L.prop(f, "class"), "roof")) continue;
    MVT::geometry(f, rings);
    for (const MVT::Ring &r : rings) {
      if (r.size() < 5 || r.size() > 12 || MVT::ringArea(r) <= 0) continue;
      toLocal(r, L.extent, z, tx, ty, pts); pts.pop_back();
      float mx = 0, mz = 0, A = 0; const std::size_t n = pts.size();
      for (std::size_t i = 0, k = n - 1; i < n; k = i++) { mx += pts[i].x; mz += pts[i].z; A += (pts[k].x - pts[i].x) * (pts[k].z + pts[i].z) * 0.5f; }
      mx /= float(n); mz /= float(n); A = std::fabs(A);
      const float d = std::hypot(mx - dom.regX, mz - dom.regZ);
      if (A < 70.f || A > 260.f || d < 60.f || d > 420.f || mx < c.x0 || mz < c.z0 || mx >= c.x0 + ChunkData::SIZE || mz >= c.z0 + ChunkData::SIZE || dom.naArea(mx, mz, 8.f)) continue;
      bool livre = true; for (const PlaceInfo &p : c.places) livre &= std::hypot(p.x - mx, p.z - mz) > 16.f; // nenhum comércio de verdade vira casa
      if (livre) c.casas.push_back({mx, d, mz});
    }
  }
}

// ---------------- prédios: contorno real, tipo pela vizinhança (lugares), fachada no shader, telhado de telha ----------------
void ChunkBuilder::buildBuildings(ChunkData &c, const MVT::Layer &L, int z, int tx, int ty, Obra &o) {
  std::vector<MVT::Ring> rings; std::vector<Vector3> pts; std::vector<Tri::P> poly; std::vector<std::uint32_t> tris;
  const float x1 = c.x0 + ChunkData::SIZE, z1 = c.z0 + ChunkData::SIZE;
  MeshData &M = c.buildings;
  Vizinhos viz;
  const auto lerVizinhos = [&] {
    viz.lidos = true; std::vector<MVT::Ring> rs; std::vector<Vector3> vs;
    for (const MVT::Feature &f : L.features) {
      if (f.type != 3 || str(L.prop(f, "class"), "roof")) continue;
      if (const MVT::Value *u = L.prop(f, "is_underground"); u && u->kind == MVT::Value::BOOL && u->b) continue;
      MVT::geometry(f, rs);
      for (std::size_t k = 0, n = rs.size(); k < n; ++k) if (rs[k].size() >= 4 && MVT::ringArea(rs[k]) > 0) { // os recortados na divisa entram em duas partes
        MVT::Ring meu = rs[k], outro; if (!daCidade(c) && divisa(meu, int(L.extent), &outro) && !outro.empty()) { rs[k] = std::move(meu); rs.push_back(std::move(outro)); }
      }
      for (const MVT::Ring &r : rs) {
        if (r.size() < 4 || MVT::ringArea(r) <= 0) continue;
        toLocal(r, L.extent, z, tx, ty, vs); vs.pop_back();
        if (vs.size() < 3) continue;
        Obra::Poly q{1e9f, 1e9f, -1e9f, -1e9f, {}};
        for (const Vector3 &p : vs) { q.p.push_back({p.x, p.z}); q.x0 = std::min(q.x0, p.x); q.z0 = std::min(q.z0, p.z); q.x1 = std::max(q.x1, p.x); q.z1 = std::max(q.z1, p.z); }
        if (q.x1 > c.x0 - 60 && q.x0 < x1 + 60 && q.z1 > c.z0 - 60 && q.z0 < z1 + 60) viz.todos.push_back(std::move(q));
      }
    }
  };
  const CityGenerator *const viagem = daCidade(c); // cidade gerada: tudo é "perto" (interiores) e as cores são da receita
  const auto ruaPerto = [&](float qx, float qz, float &rx, float &rz) { // distância até a beira do asfalto e o ponto do eixo da rua
    float m = 1e9f;
    for (const RoadPiece &r : c.roadPieces) {
      const float vx = r.bx - r.ax, vz = r.bz - r.az, l2 = vx * vx + vz * vz, t = l2 > 0 ? std::clamp(((qx - r.ax) * vx + (qz - r.az) * vz) / l2, 0.f, 1.f) : 0.f;
      const float ex = r.ax + vx * t, ez = r.az + vz * t, L2 = std::hypot(qx - ex, qz - ez), d = L2 - r.w * 0.5f;
      if (d < m) { m = d; const float k = L2 > 0.1f ? std::max(0.f, d) / L2 : 0.f; rx = qx + (ex - qx) * k; rz = qz + (ez - qz) * k; }
    }
    return m;
  };
  // cor da parede: das cinco sorteadas, a mais diferente das dos vizinhos (e com outra esquadria): nada de casas iguais lado a lado
  std::vector<std::vector<Vector3>> tapam; // prédios que ficam em cima de uma rua: ela é cortada no fim, depois que as fachadas já escolheram a frente
  struct Tinta { float x, z; Color c; }; std::vector<Tinta> tintas;
  const auto pintar = [&](const unsigned (&paleta)[CORES], std::uint64_t seed, float x, float z2) {
    Color melhor{}; float nota = -1.f;
    for (std::uint64_t k = 0; k < 5; ++k) {
      Color q = hex(paleta[hashU(seed + 1 + k * 101) % CORES]); q.r = (unsigned char)(q.r - hashU(seed + 7 + k) % 8); q.g = (unsigned char)(q.g - hashU(seed + 17 + k) % 8); // o tom muda um pouco: o acabamento da parede sai dele
      float menor = 400.f; for (const Tinta &t : tintas) if (const float d = std::hypot(t.x - x, t.z - z2); d < 34.f) menor = std::min(menor, float(std::abs(int(t.c.r) - q.r) + std::abs(int(t.c.g) - q.g) + std::abs(int(t.c.b) - q.b)) + 60.f * std::fabs(Fachada::estilo(t.c) - Fachada::estilo(q)) + d * 2.f);
      if (menor > nota) { nota = menor; melhor = q; }
    }
    return melhor;
  };
  for (const MVT::Feature &f : L.features) {
    if (f.type != 3) continue;
    const MVT::Value *und = L.prop(f, "is_underground");
    if (und && und->kind == MVT::Value::BOOL && und->b) continue;
    if (str(L.prop(f, "class"), "roof")) { coberturas(c, L, f, z, tx, ty, o); continue; } // cobertura aberta: posto de gasolina ou nada
    MVT::geometry(f, rings);
    for (MVT::Ring &r : rings) {
      if (r.size() < 4 || MVT::ringArea(r) <= 0 || (!daCidade(c) && !divisa(r, int(L.extent)))) continue; // só anel externo
      toLocal(r, L.extent, z, tx, ty, pts);
      pts.pop_back(); // o último repete o primeiro
      if (pts.size() < 3) continue;
      float mx = 0, mz = 0; for (const Vector3 &p : pts) { mx += p.x; mz += p.z; }
      mx /= float(pts.size()); mz /= float(pts.size());
      if (mx < c.x0 || mx >= x1 || mz < c.z0 || mz >= z1) { // o prédio é do bloco onde fica o centro; se cobre uma rua deste, ela é cortada aqui também
        if (viagem) continue;
        bool perto = false; for (const Vector3 &p : pts) perto |= p.x > c.x0 - 30 && p.x < x1 + 30 && p.z > c.z0 - 30 && p.z < z1 + 30;
        if (perto) { RecuoRua::afastar(pts, o.pistas, false); if (RecuoRua::fecha(pts, c.roadPieces) && std::fabs(RecuoRua::area2(pts)) * 0.5f >= RecuoRua::CASA) tapam.push_back(pts); }
        continue;
      }
      bool dentroDeOutro = false; // pedaço desenhado por cima de um prédio aberto (hospital, catedral…): apareceria no meio do salão
      for (const Obra::Poly &q : o.predios) if (q.aberto && mx > q.x0 && mx < q.x1 && mz > q.z0 && mz < q.z1) dentroDeOutro |= q.dentro(mx, mz);
      if (dentroDeOutro) continue;
      if (dom.ok && !viagem) { // área do Empório da Resenha: o prédio modelado (world/Emporio) fica no lugar dos genéricos
        bool fora = !dom.naArea(mx, mz, 2.f);
        for (const Vector3 &p : pts) if (dom.naArea(p.x, p.z, -3.f)) fora = false;
        if (!fora) continue;
      }
      if (!viagem) { // parede no meio do asfalto volta para a beira da rua
        Obra::Poly q{-1e9f, -1e9f, 1e9f, 1e9f, {}}; for (const Vector3 &p : pts) q.p.push_back({p.x, p.z});
        bool aberto = false; if (interiores) for (const PlaceInfo &pl : c.places) aberto |= std::hypot(pl.x - mx, pl.z - mz) < 60.f && !(pl.lugar >= 0 && guia && guia->lugares[std::size_t(pl.lugar)].id == "ponte-torta") /* é um arco, sem salão: não faz do vizinho uma loja aberta */ && interiores->tipoDe(pl.categoria, pl.real) >= 0 && (pl.lugar >= 0 || q.dentro(pl.x, pl.z));
        RecuoRua::afastar(pts, o.pistas, aberto);
        if (!aberto && std::fabs(RecuoRua::area2(pts)) * 0.5f < RecuoRua::CASA && RecuoRua::tapaMao(pts, o.pistas)) continue; // casinha que não tem como recuar e cobre uma mão da rua: erro de encaixe do mapa
        if (RecuoRua::fecha(pts, o.pistas)) {
          if (!aberto && std::fabs(RecuoRua::area2(pts)) * 0.5f < RecuoRua::CASA) continue;
          tapam.push_back(pts);
        }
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
        if (pl.naPorta) continue;
        if (pl.x < bp.x0 - 6 || pl.x > bp.x1 + 6 || pl.z < bp.z0 - 6 || pl.z > bp.z1 + 6) continue;
        const bool dentro = bp.dentro(pl.x, pl.z);
        if (!dentro && pl.lugar < 0) continue;
        if (!dentro && std::hypot(pl.x - mx, pl.z - mz) > 30.f) continue; // lugar do Guia: o prédio mais perto (até 30 m)
        cats += ' '; cats += pl.categoria; cats += ' '; cats += pl.real;
        if (pl.lugar >= 0) lugarGuia = pl.lugar;
        // interior: o 1º lugar DENTRO do prédio cujo tipo (só dele: categoria + nome) está em interiores.json
        if (interiores && (dom.ok || viagem) && (dentro || pl.lugar >= 0)) {
          const int ti = interiores->tipoDe(pl.categoria, pl.real);
          const bool especial = ti >= 0 && interiores->tipos[std::size_t(ti)].raio > 0; // hospital, teatro…: vale mais que a farmácia ou o café lá dentro
          if (ti >= 0 && (dentro || especial) && (lugarDentro < 0 || (especial && interiores->tipos[std::size_t(tipoLugar)].raio <= 0))) { lugarDentro = int(pi); tipoLugar = ti; }
        }
      }
      if (tipoLugar >= 0 && interiores->tipos[std::size_t(tipoLugar)].raio > 0) {
        if (c.places[std::size_t(lugarDentro)].lugar < 0) // hospital mapeado em vários blocos, com o ponto do Guia no pátio: o bloco do pronto-socorro é ele
          for (std::size_t pi = 0; pi < c.places.size(); ++pi) if (const PlaceInfo &pl = c.places[pi]; pl.lugar >= 0 && !pl.naPorta && std::hypot(pl.x - mx, pl.z - mz) < 120.f && interiores->tipoDe(pl.categoria, pl.real) == tipoLugar) { lugarDentro = int(pi); lugarGuia = pl.lugar; break; }
        for (const InteriorInfo &in : c.interiores) if (in.tipo == tipoLugar && std::hypot(in.portaX - mx, in.portaZ - mz) < 250.f) { lugarDentro = tipoLugar = -1; break; } // já aberto num bloco ao lado
      }
      if (lugarDentro < 0 && c.casasFeitas < 2 && !c.casas.empty())
        for (const Vector3 &q : c.casas) if (std::hypot(q.x - mx, q.z - mz) < 0.5f) { // casa (a 1ª que servir) e garagem (a 2ª) do jogador
          tipoLugar = interiores->id(c.casasFeitas ? "garagem" : "casa");
          if (tipoLugar >= 0) { lugarDentro = int(c.places.size()); c.places.push_back({mx, mz, -1, interiores->tipos[std::size_t(tipoLugar)].nome, "propria", false, "propria"}); }
        }
      const std::string tudo = nome + " " + cats;
      const std::string gid = lugarGuia >= 0 && guia ? guia->lugares[std::size_t(lugarGuia)].id : std::string();
      if (gid == "ponte-torta") { // o contorno do mapa é o da própria ponte: arco de tijolo no lugar de um prédio
        bool ela = false; for (const PlaceInfo &pl : c.places) ela |= pl.lugar == lugarGuia && (bp.dentro(pl.x, pl.z) || std::hypot(pl.x - mx, pl.z - mz) < 8.f);
        if (ela) {
          float rx = mx, rz = mz; const float d = ruaPerto(mx, mz, rx, rz), l = std::max(0.1f, std::hypot(rx - mx, rz - mz)), k = (d < 13.f ? -11.f : 11.f) / l;
          for (PlaceInfo &pl : c.places) if (pl.lugar == lugarGuia) { pl.x = std::clamp(mx + (rx - mx) * k, c.x0 + 1.f, x1 - 1.f); pl.z = std::clamp(mz + (rz - mz) * k, c.z0 + 1.f, z1 - 1.f); } // a placa sai de dentro do arco
          float chao = 0; for (const Vector3 &p : pts) chao += ter.height(p.x, p.z) / float(pts.size());
          Marcos::ponteTorta(dupla(c), o.cv, o.ci, poly, chao); o.vazios.push_back({mx, 14.f, mz});
          TraceLog(LOG_INFO, "RJ: Ponte Torta erguida em %.0f, %.0f", double(mx), double(mz)); continue;
        }
      }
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
      static const bool verPredios = std::getenv("ATJ_VER_PREDIOS"); // teste: lista os prédios grandes com o que o mapa diz deles
      if (verPredios && area > 800.f) TraceLog(LOG_INFO, "RJ: predio de %.0f m2 em %.0f, %.0f: '%s' [%s] %s", double(area), double(mx), double(mz), nome.c_str(), cats.substr(0, 90).c_str(), gid.c_str());
      int shopping = viagem || area < Shopping::AREA_MIN ? Shopping::NENHUM : Shopping::qual(gid); // os dois grandes têm fachada própria
      if (shopping < 0 && !viagem && guia && area >= Shopping::AREA_MIN && !nome.empty()) if (const int k = guia->match(nome); k >= 0) shopping = Shopping::qual(guia->lugares[std::size_t(k)].id); // o nome está no próprio prédio
      bool alaDoShopping = shopping >= 0; // o mapa pode ter mais de um bloco com o mesmo nome: entrada e letreiro só no que tem o ponto do Guia
      if (shopping >= 0) for (const PlaceInfo &pl : c.places)
        if (pl.lugar >= 0 && Shopping::qual(guia->lugares[std::size_t(pl.lugar)].id) == shopping && (bp.dentro(pl.x, pl.z) || std::hypot(pl.x - mx, pl.z - mz) < 60.f)) alaDoShopping = false;
      if (shopping >= 0) { zona = MURO; H = Shopping::ALTURA[shopping]; }
      if (viagem && tem(tudo, {"terminal", "(vidro)"})) zona = VIDRO; // saguão do aeroporto
      const bool estadio = viagem && tem(tudo, {"(estadio)", "(monumento)"}), chamine = viagem && tem(tudo, {"(chamine)"}), ferro = viagem && tem(tudo, {"(ferro)"}); if (estadio || chamine || ferro) zona = MURO; // parede cega
      if (igreja) { zona = IGREJA; H = std::max(H, catedral ? 18.f : 11.f); }
      // ---- cor ----
      const Color wall = shopping >= 0 ? Shopping::PAREDE[shopping] : estadio ? hex(0xe4e2dc) /* uma cor só: o acabamento da parede sai da cor */ : chamine ? hex(0xa8674a) : ferro ? hex(0x6e6258) : zona == IGREJA ? hex(0xf3ead2) : zona == CASA && area < 300 ? viagem && !viagem->receita().cores.empty() ? viagem->receita().cores[hashU(seed + 1) % viagem->receita().cores.size()] : pintar(HOUSE, seed, mx, mz) : viagem && !viagem->receita().cores.empty() ? viagem->receita().cores[hashU(seed + 1) % viagem->receita().cores.size()] : pintar(PALETTE, seed, mx, mz);
      if (zona == CASA || zona == COMERCIO) tintas.push_back({mx, mz, wall});
      float gmin = 1e9f, gmax = -1e9f;
      for (Vector3 &p : pts) { p.y = ter.height(p.x, p.z); gmin = std::min(gmin, p.y); gmax = std::max(gmax, p.y); }
      const float base = gmin - 2.f, top = gmax + H;
      // ---- prédio explorável? (lugar real perto do Empório, de um tipo de interiores.json) ----
      int portaAresta = -1; float portaU = 0, chaoY = 0, ateRua = 30.f;
      float pisoMin = gmax + 0.12f; bool especial = false; // especial: hospital, delegacia, teatro, catedral
      if (interiores && (dom.ok || viagem) && lugarDentro >= 0 && (!igreja || interiores->tipos[std::size_t(tipoLugar)].layout == TipoInterior::PLATEIA) && area >= interiores->areaMin && area <= interiores->areaDe(tipoLugar) &&
          (viagem || std::hypot(mx - dom.regX, mz - dom.regZ) < interiores->raioDe(tipoLugar))) {
        const int tipoInt = tipoLugar;
        especial = interiores->tipos[std::size_t(tipoInt)].raio > 0;
        // o terreno pode subir no meio do prédio ou da fachada, acima dos cantos: o piso fica acima de tudo
        for (float x = bp.x0; x < bp.x1; x += 4.f) for (float zz = bp.z0; zz < bp.z1; zz += 4.f) if (bp.dentro(x, zz)) pisoMin = std::max(pisoMin, ter.height(x, zz) + (especial ? 0.3f : 0.12f));
        for (std::size_t i = 0; i < pts.size(); ++i) { const Vector3 &a = pts[i], &b = pts[(i + 1) % pts.size()]; pisoMin = std::max(pisoMin, ter.height((a.x + b.x) * 0.5f, (a.z + b.z) * 0.5f) + 0.12f); }
        const float degrauMax = especial ? 2.8f : interiores->tipos[std::size_t(tipoInt)].propria ? 0.8f : 1.6f;
        if (!viz.lidos) lerVizinhos();
        viz.separar(bp, 60.f);
        // porta: aresta (com espaço para o vão) cujo meio fica mais perto do asfalto, com a frente livre e caminho até a rua.
        // hospital, teatro, catedral…: a que dá no maior salão (até 45 m da rua), sem degrau alto
        const auto larg = [&](std::size_t i) { const Vector3 &a = pts[i], &b = pts[(i + 1) % pts.size()]; return std::hypot(b.x - a.x, b.z - a.z); };
        float melhor = especial ? 0.f : -1e9f, corte = InteriorGeo::PORTA_L + 1.4f;
        if (especial) { std::vector<float> ls; for (std::size_t i = 0; i < pts.size(); ++i) ls.push_back(larg(i)); std::sort(ls.rbegin(), ls.rend()); if (ls.size() > 10) corte = std::max(corte, ls[9]); } // só as 10 maiores
        for (std::size_t i = 0; i < pts.size(); ++i) {
          const Vector3 &a = pts[i], &b = pts[(i + 1) % pts.size()]; const float Lq = larg(i), qx = (a.x + b.x) * 0.5f, qz = (a.z + b.z) * 0.5f;
          if (Lq < corte || (especial && pisoMin - ter.height(qx, qz) > degrauMax)) continue;
          float rx = qx, rz = qz; const float d = ruaPerto(qx, qz, rx, rz);
          if (d > (especial ? 45.f : 30.f)) continue;
          float q = especial ? InteriorGeo::nota(pts, int(i), Lq * 0.5f) : 0.f; if (especial && q <= 0) continue;
          q -= d; if (q <= melhor) continue;
          const int ac = viz.acesso(qx, qz, -(b.z - a.z) / Lq, (b.x - a.x) / Lq, rx, rz); // contornar vale menos que sair direto na calçada
          if (ac == 0 || (ac == 1 && (q -= 10.f) <= melhor)) continue;
          melhor = q; portaAresta = int(i); portaU = Lq * 0.5f; ateRua = d;
        }
        if (portaAresta >= 0) {
          const Vector3 &a = pts[std::size_t(portaAresta)], &b = pts[(std::size_t(portaAresta) + 1) % pts.size()];
          const float px = a.x + (b.x - a.x) * 0.5f, pz = a.z + (b.z - a.z) * 0.5f;
          chaoY = pisoMin;
          const float tetoY = std::min(chaoY + (interiores->tipos[std::size_t(tipoInt)].layout == TipoInterior::PLATEIA ? 7.f : 3.4f), top - 0.3f);
          const float degrau = chaoY - ter.height(px, pz);
          const bool propria = interiores->tipos[std::size_t(tipoInt)].propria; // a casa e a garagem: entrada baixa e fora do asfalto
          MalhaInterior mi; InteriorInfo info;
          const std::size_t cv0 = o.cv.size(), ci0 = o.ci.size();
          if (tetoY - chaoY < 2.7f || degrau > degrauMax || (propria && ateRua < 1.5f) ||
              !InteriorGeo::montar(*interiores, tipoInt, pts, portaAresta, portaU, chaoY, tetoY, std::uint32_t(seed), mi, o.cv, o.ci, info) || (!especial && !viz.salaoLivre(info))) {
            o.cv.resize(cv0); o.ci.resize(ci0); portaAresta = -1;
          } else {
            if (PlaceInfo &pl = c.places[std::size_t(lugarDentro)]; pl.lugar < 0 && nomes && !viagem) pl.nome = nomes->doTipo(pl.nome, interiores->tipos[std::size_t(tipoInt)].id);
            info.nome = c.places[std::size_t(lugarDentro)].nome;
            c.places[std::size_t(lugarDentro)].interior = true;
            if (propria) ++c.casasFeitas;
            PecaMalha pc; pc.tipo = Peca::INTERIOR; pc.caixa = mi.caixa; pc.malha = std::move(mi.malha);
            c.pecas.push_back(std::move(pc));
            fachadaAberta(M, o, interiores->tipos[std::size_t(tipoInt)], a, b, portaU, chaoY, top, ateRua, info, pts, viz);
            bp.aberto = especial;
            for (PlaceInfo &pl : c.places) if (pl.lugar >= 0 && !pl.naPorta && (pl.lugar == lugarGuia || &pl == &c.places[std::size_t(lugarDentro)])) { // a placa marrom sai do meio do salão e vai para o lado da porta
              const float ex = (b.x - a.x) / std::hypot(b.x - a.x, b.z - a.z), ez = (b.z - a.z) / std::hypot(b.x - a.x, b.z - a.z);
              const float w = std::clamp(ateRua - 0.6f, 1.4f, 2.8f); // a placa gira para a câmera
              for (float lado : {-4.f, 4.f, -3.f, 3.f}) { // o lado que não cai em outra ala do prédio nem num vizinho
                pl.x = px - info.nx * w + ex * lado; pl.z = pz - info.nz * w + ez * lado;
                if (!bp.dentro(pl.x, pl.z) && !bp.dentro(pl.x + info.nx * 1.2f, pl.z + info.nz * 1.2f) && !bp.dentro(pl.x + ex * 2.f, pl.z + ez * 2.f) && !bp.dentro(pl.x - ex * 2.f, pl.z - ez * 2.f) && !o.dentroPredio(pl.x, pl.z)) break;
              }
              pl.naPorta = true;
            }
            o.entradas.push_back({info.foraX, info.foraZ, info.portaX, info.portaZ}); o.entradas.push_back({info.foraX, info.foraZ, info.foraX - info.nx * 1.5f, info.foraZ - info.nz * 1.5f});
            c.interiores.push_back(std::move(info));
          }
        }
      }
      // ---- alvo de queda de aeronave: o que não cai é lugar aberto, de missão, de fé, de estudo ou de saúde ----
      {
        const bool firme = portaAresta >= 0 || shopping >= 0 || igreja || lugarGuia >= 0 || estadio || chamine || ferro || tem(tudo, {"school", "escola", "colegio", "creche", "kindergarten", "preschool", "educat", "hospital", "clinic", "nursing", "casa de repouso", "terminal", "airport", "aeroporto", "hangar"});
        const Vector2 meio = Escombros::pontoDentro(poly);
        if (!firme) if (const auto r2 = std::find_if(c.ruinas.begin(), c.ruinas.end(), [&](const Vector2 &q) { return Escombros::dentro(poly, q.x, q.y); }); r2 != c.ruinas.end()) { // já caiu: escombros no lugar
          if (!semMalhas) Escombros::montar(M, o.cv, o.ci, pts, poly, H, floors, wall, seed);
          o.predios.push_back(std::move(bp)); ++c.nBuildings; continue;
        }
        PredioAlvo a; a.x0 = bp.x0; a.z0 = bp.z0; a.x1 = bp.x1; a.z1 = bp.z1; a.ponto = meio; a.topo = top; a.area = area; a.andares = floors; a.firme = firme; a.casa = zona == CASA; a.de = std::uint32_t(c.contornos.size()); a.n = std::uint32_t(poly.size());
        for (const Tri::P &p : poly) c.contornos.push_back({p.x, p.z}); c.alvos.push_back(a);
      }
      // ---- paredes (com coordenadas em metros para o shader da fachada) ----
      const std::size_t n = pts.size();
      std::vector<Fachada::Trecho> trechos; // módulos inteiros por parede; em casa e sobrado, o térreo acompanha a ladeira
      Fachada::dividir(pts, igreja, floors <= 2 && zona != VIDRO, gmin, trechos);
      if (portaAresta >= 0 && !igreja) trechos[std::size_t(portaAresta)].chao = chaoY; // vitrine na altura do piso de quem entra
      if (Cenario::comRamos && (zona == CASA || zona == COMERCIO)) for (std::size_t i = 0; i < n; ++i) { // paredes que dão para a rua (até 22 m do eixo, do lado de fora)
        const Vector3 &a = pts[i], &b = pts[(i + 1) % n]; const float L2 = std::max(trechos[i].L, 0.1f), nx = -(b.z - a.z) / L2, nz = (b.x - a.x) / L2, qx = (a.x + b.x) * 0.5f, qz = (a.z + b.z) * 0.5f;
        if (L2 < 1.7f) continue;
        for (const RoadPiece &r : c.roadPieces) {
          const float vx = r.bx - r.ax, vz = r.bz - r.az, l2 = vx * vx + vz * vz, t = l2 > 0 ? std::clamp(((qx - r.ax) * vx + (qz - r.az) * vz) / l2, 0.f, 1.f) : 0.f, ex = r.ax + vx * t - qx, ez = r.az + vz * t - qz, d2 = ex * ex + ez * ez;
          if (d2 < 484.f && (ex * nx + ez * nz) > 0.5f * std::sqrt(d2)) { trechos[i].rua = true; break; }
        }
      }
      M.mat = shopping >= 0 ? Mat::PAINEL : float(1 + int(zona));
      if (shopping >= 0) for (Fachada::Trecho &t : trechos) { t.n = 0; t.u0 = 0; t.escala = 1.f; } // painel: o desenho é em metros
      const Shopping::Rua atePista = [&](float qx, float qz, float &rx, float &rz) { return ruaPerto(qx, qz, rx, rz); };
      Shopping::Entrada ent; std::shared_ptr<Planta> planta; Moldura mol{}; GaragemShopping::Plano gar; std::shared_ptr<Patio> garagem; bool morro = false;
      if (shopping >= 0) ent = Shopping::entrada(pts, trechos, atePista, ter, alaDoShopping);
      if (ent.frente >= 0 && shoppings && !viagem && shoppings->centro[std::size_t(shopping)].ok()) { // abre por dentro, se a planta cabe no contorno
        namespace PS = PlantaShopping; const Vector3 &a = pts[std::size_t(ent.frente)], &b = pts[(std::size_t(ent.frente) + 1) % n]; const Fachada::Face F = Fachada::face(a, b, ent.L); bool cabe = false; const bool alto = top - ent.chao > PS::SOBE * float(shoppings->centro[std::size_t(shopping)].andares.size()) + 2.5f;
        for (int t = 0; t < 21 && alto && !cabe; ++t) { // parede do lado torta: a porta (e a planta com ela) anda até 2,5 m para o lado
          const float meio = ent.L * 0.5f + 0.25f * float((t + 1) / 2) * (t % 2 ? 1.f : -1.f); const Vector3 q = F.p(meio, -PS::RECUO, 0); mol = {q.x, q.z, -F.nz, F.nx, -F.nx, -F.nz}; cabe = true;
          for (float v = 0.3f; v <= PS::FUNDO + 0.1f && cabe; v += 1.85f) for (const float u : {-PS::L - 0.2f, 0.f, PS::L + 0.2f}) { const Vector3 k = mol.p(u, v, 0); cabe = cabe && bp.dentro(k.x, k.z); }
          if (cabe) ent.meio = meio;
        }
        bool sala = top - ent.chao > PS::SOBE + PS::Sala::ALTO + 0.6f; // a sala de cinema fica atrás das lojas do Piso 2: só se o prédio chega até lá; onde o morro entra nela, o relevo é cortado
        for (float v = PS::FUNDO; v < PS::Sala::V1 + 1.f && sala; v += 3.2f) for (const float u : {PS::Sala::U0 - 0.2f, (PS::Sala::U0 + PS::Sala::U1) * 0.5f, PS::Sala::U1 + 0.2f}) { const Vector3 k = mol.p(u, std::min(v, PS::Sala::V1 + 0.2f), 0); sala = sala && bp.dentro(k.x, k.z) && (morro = morro || ter.heightRelevo(k.x, k.z) > ent.chao + PS::SOBE - 0.2f, true); }
        if (const auto &pd = shoppings->centro[std::size_t(shopping)].patio; cabe && pd.tem && pd.coberto) { // garagem embaixo: a parede de fora é achada andando da planta para a rua
          const auto livre = [&](float x, float z) { return x > c.x0 + 1.f && z > c.z0 + 1.f && x < x1 - 1.f && z < z1 - 1.f && !o.naPista(x, z, 1.6f); }; float fora[2]; for (int k2 = 0; k2 < 2; ++k2) { const float v = gar.porta[std::size_t(k2)]; float u = -PS::L; while (u > -PS::L - 6.f) { const Vector3 k = mol.p(u - 0.05f, v, 0); if (!bp.dentro(k.x, k.z)) break; u -= 0.05f; } fora[k2] = u; }
          gar = GaragemShopping::planejar(mol, {fora[0], fora[1]}, ent.chao, livre, [&](float x, float z) { return ter.heightRelevo(x, z); }); if (!gar.ok) TraceLog(LOG_WARNING, "RJ: sem lugar para a garagem do shopping");
        }
        const PS::Ala A = PS::ALA[shopping]; bool ala = cabe; // a ala nova (e a galeria até ela) só onde o prédio de verdade chega até lá
        for (float v = 0.f; v <= PS::FUNDO + 0.2f && ala; v += 1.85f) for (float u = -PS::L - 0.2f; u <= PS::L + 0.3f; u += 5.05f) { const Vector3 k = mol.p(A.u + u, A.v + v - 0.1f, 0); ala = ala && bp.dentro(k.x, k.z); }
        if (shopping == Shopping::AQUI) for (float v = PS::FUNDO; v < PS::GAL_V1 && ala; v += 1.5f) for (const float u : {PS::GAL_U0 - 0.2f, PS::GAL_U1 + 0.2f}) { const Vector3 k = mol.p(u, v, 0); ala = bp.dentro(k.x, k.z); }
        if (cabe && !ala) TraceLog(LOG_WARNING, "RJ: a ala nova de %s não cabe no prédio", gid.c_str()); if (PS::temTerraco(int(shoppings->centro[std::size_t(shopping)].andares.size()))) ent.terraco = PS::SOBE * float(shoppings->centro[std::size_t(shopping)].andares.size() - 1);
        planta = std::make_shared<Planta>(); if (!cabe || !PS::montar(*shoppings, shopping, mol, ent.chao, *planta, sala, gar.ok ? ent.chao - gar.piso : 0.f, ala)) { planta.reset(); TraceLog(LOG_WARNING, "RJ: a planta de %s não cabe no prédio: fica só a fachada", gid.c_str()); }
      }
      if (planta) {
        namespace PS = PlantaShopping; ent.dentro = true;
        const Terrain::Plato corpo{mol.ox, mol.oz, mol.ex, mol.ez, mol.ix, mol.iz, -PS::L - 0.1f, PS::L + 0.1f, -PS::RECUO, PS::FUNDO + 0.1f, ent.chao}; o.platos.push_back(corpo); ter.aplainar(shopping, corpo);
        if (planta->cinema && morro) { const Terrain::Plato fundo{mol.ox, mol.oz, mol.ex, mol.ez, mol.ix, mol.iz, PS::Sala::U0 - 0.3f, PS::Sala::U1 + 0.3f, PS::FUNDO, PS::Sala::V1 + 0.3f, ent.chao + PS::SOBE}; o.platos.push_back(fundo); ter.aplainar(shopping + 2, fundo); }
        if (planta->ala) { const Moldura w = PS::naAla(mol, shopping); const Terrain::Plato nova{w.ox, w.oz, w.ex, w.ez, w.ix, w.iz, -PS::L - 0.1f, PS::L + 0.1f, -0.1f, PS::FUNDO + 0.1f, ent.chao}; o.platos.push_back(nova); ter.aplainar(shopping + 4, nova);
          if (shopping == Shopping::AQUI) { const Terrain::Plato gal{mol.ox, mol.oz, mol.ex, mol.ez, mol.ix, mol.iz, PS::GAL_U0 - 0.1f, PS::GAL_U1 + 0.1f, PS::FUNDO, PS::GAL_V1, ent.chao}; o.platos.push_back(gal); ter.aplainar(shopping + 6, gal); } if (nova.dentro(c.x0, c.z0, 40.f)) TraceLog(LOG_WARNING, "RJ: ala nova na divisa do bloco"); }
        if (gar.ok) { garagem = std::make_shared<Patio>(); MeshData dentro; GaragemShopping::montar(gar, mol, shoppings->centro[std::size_t(shopping)].patio.andar.c_str(), [&](float x, float z) { return o.naPista(x, z, 0.f); }, [&](float x, float z) { return ter.heightRelevo(x, z); }, *garagem, dentro); instalarPatio(c, o, *garagem, shopping, dentro); }
        if (corpo.dentro(c.x0, c.z0, 40.f) || mx < c.x0 || mx > x1 || mz < c.z0 || mz > z1) TraceLog(LOG_WARNING, "RJ: shopping na divisa do bloco");
        const auto k = std::uint32_t(o.cv.size() / 3); o.cv.insert(o.cv.end(), planta->cv.begin(), planta->cv.end()); for (const std::uint32_t i : planta->ci) o.ci.push_back(i + k); planta->cv = {}; planta->ci = {};
        if (!semMalhas) { // pedaços: cada andar em três faixas, para a câmera desenhar só o que vê
          const int tri = pedacosDeDentro(c, planta->m, [&](const Vector3 &k) { const float cu = (k.x - mol.ox) * mol.ex + (k.z - mol.oz) * mol.ez, cv = (k.x - mol.ox) * mol.ix + (k.z - mol.oz) * mol.iz; const int faixa = std::clamp(int((k.y - ent.chao + PS::ESPESSURA) / PS::SOBE), 0, 2) * 3; if (planta->ala && (shopping == Shopping::AQUI ? cv > PS::GAL_V1 - 0.12f : cu > PS::L + 0.08f)) { const float w = cu - PS::ALA[shopping].u; return 10 + faixa + (w < -10.f ? 0 : w < 10.f ? 1 : 2); } if (cv > PS::FUNDO + 0.1f) return planta->ala && shopping == Shopping::AQUI && cu < PS::GAL_U1 + 0.05f ? 19 : 9 /* a sala de cinema */; return faixa + (cu < -10.f ? 0 : cu < 10.f ? 1 : 2); });
          TraceLog(LOG_INFO, "RJ: %s por dentro: %d mil triângulos, %d nós, %d lugares", planta->nome, tri / 1000, int(planta->nos.size()), int(planta->postos.size()));
        }
        planta->m = MeshData{};
      }
      for (std::size_t i = 0; i < n; ++i) {
        const Vector3 &a = pts[i], &b = pts[(i + 1) % n];
        // parede (visual + colisão) de a→b entre y0 e y1, com o u da fachada continuando ao longo do contorno
        const Fachada::Trecho &tr = trechos[i]; M.param = top - tr.chao;
        auto parede = [&](Vector3 pa, Vector3 pb, float y0, float y1, float d0) { // d0 = metros desde o começo da aresta
          const float lp = std::hypot(pb.x - pa.x, pb.z - pa.z), v0 = y0 - tr.chao, v1 = y1 - tr.chao, u0 = tr.u(d0), u1 = tr.u(d0 + lp);
          if (lp > 0.01f) M.quadUV({pa.x, y0, pa.z}, {pb.x, y0, pb.z}, {pb.x, y1, pb.z}, {pa.x, y1, pa.z}, {u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}, wall);
          const Vector3 ab{pa.x, y0, pa.z}, bb{pb.x, y0, pb.z}, bt{pb.x, y1, pb.z}, at{pa.x, y1, pa.z};
          const std::uint32_t k = std::uint32_t(o.cv.size() / 3);
          for (const Vector3 &q : {ab, bb, bt, at}) o.cv.insert(o.cv.end(), {q.x, q.y, q.z});
          o.ci.insert(o.ci.end(), {k, k + 1, k + 2, k, k + 2, k + 3});
        };
        const float Lw = std::hypot(b.x - a.x, b.z - a.z);
        if (float d0, d1; int(i) != portaAresta && !(planta && int(i) == ent.frente) && Lw > 3.f && !semMalhas && !(garagem && portasDaGaragem(mol, gar, a, b, d0, d1))) c.paredes.push_back({a.x, a.z, b.x, b.z, top});
        if (int(i) == portaAresta && Lw > 0.01f) { // fachada com o vão da porta
          const float d0 = portaU - InteriorGeo::PORTA_L * 0.5f, d1 = portaU + InteriorGeo::PORTA_L * 0.5f;
          const Vector3 p0{a.x + (b.x - a.x) * d0 / Lw, 0, a.z + (b.z - a.z) * d0 / Lw}, p1{a.x + (b.x - a.x) * d1 / Lw, 0, a.z + (b.z - a.z) * d1 / Lw};
          parede(a, p0, base, top, 0); parede(p1, b, base, top, d1);
          parede(p0, p1, chaoY + InteriorGeo::PORTA_H, top, d0); // verga
          parede(p0, p1, base, chaoY, d0);                       // degrau (abaixo do piso)
        } else if (planta && int(i) == ent.frente) { // a parede da entrada do shopping, com o vão vazado
          const auto em = [&](float d) { return Vector3{a.x + (b.x - a.x) * d / Lw, 0, a.z + (b.z - a.z) * d / Lw}; }; const float d0 = ent.meio - ent.meia, d1 = ent.meio + ent.meia;
          if (!semMalhas) { const Vector3 e0 = em(d0), e1 = em(d1); c.paredes.push_back({a.x, a.z, e0.x, e0.z, top}); c.paredes.push_back({e1.x, e1.z, b.x, b.z, top}); } // dos dois lados do vão continua tapando
          parede(a, em(d0), base, top, 0); parede(em(d1), b, base, top, d1); if (ent.terraco > 0) { parede(em(d0), em(d1), ent.chao + ent.alto, ent.chao + ent.terraco, d0); parede(em(d0), em(d1), ent.chao + ent.terraco + ent.alto, top, d0); } else parede(em(d0), em(d1), ent.chao + ent.alto, top, d0); parede(em(d0), em(d1), base, ent.chao, d0);
        } else if (float d0, d1; garagem && portasDaGaragem(mol, gar, a, b, d0, d1)) { // a parede da garagem: dois vãos por onde o carro passa
          const auto em = [&](float d) { return Vector3{a.x + (b.x - a.x) * d / Lw, 0, a.z + (b.z - a.z) * d / Lw}; }; const float pl = GaragemShopping::PORTA_L, y0 = std::min(base, gar.piso - 0.6f), y1 = gar.piso + GaragemShopping::PORTA_ALTO; float de = 0;
          for (const float d : {d0, d1}) { parede(em(de), em(d - pl), y0, top, de); parede(em(d - pl), em(d + pl), y1, top, d - pl); parede(em(d - pl), em(d + pl), y0, gar.piso - 0.02f, d - pl); de = d + pl; } parede(em(de), b, y0, top, de);
          if (!semMalhas) { const Vector3 e0 = em(d0 - pl), e1 = em(d1 + pl); c.paredes.push_back({a.x, a.z, e0.x, e0.z, top}); c.paredes.push_back({e1.x, e1.z, b.x, b.z, top}); }
        } else parede(a, b, base, top, 0);
      }
      // ---- letreiro com o nome real de cada loja, na fachada virada para a rua ----
      if (shopping >= 0) { const std::size_t antes = c.shoppings.size(); Shopping::fachada(dupla(c), o.cv, o.ci, pts, trechos, shopping, atePista, ter, top, ent, c); if (planta && c.shoppings.size() > antes) { c.shoppings.back().planta = std::move(planta); c.shoppings.back().f = mol; c.shoppings.back().patio = std::move(garagem); } }
      else if (!igreja) letreiros(c, {bp.x0, bp.z0, bp.x1, bp.z1}, pts, trechos, portaAresta, portaU, chaoY);
      // ---- telhado ----
      const bool antiga = !viagem && Cenario::comRamos && dc < 1400.f && floors <= 2 && zona == CASA && rnd(seed, 74) < 0.42f && std::any_of(trechos.begin(), trechos.end(), [](const Fachada::Trecho &t) { return t.rua && t.L > 4.f && t.L < 18.f; }); // rua antiga do Centro: a platibanda esconde o telhado
      const bool pitched = !antiga && zona == CASA && floors <= 2 && !real && area > 25 && area < 320 && n <= 6 && convexo(pts);
      const float kr = 0.8f + rnd(seed, 2) * 0.25f;
      if (pitched) {
        std::vector<Vector3> tp; Fachada::afastar(pts, 0.45f, tp); for (Vector3 &p : tp) p.y = top; // beiral
        Fachada::beiral(M, pts, tp, top);
        hipRoof(M, tp, top, Color{(unsigned char)(164 * kr), (unsigned char)((86 + 14 * rnd(seed, 22)) * kr), (unsigned char)((62 + 14 * rnd(seed, 23)) * kr), 255});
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
      if (!pitched && !igreja) Fachada::platibanda({c.relevo, c.propsLonge}, pts, float(1 + int(zona)), top, wall);
      if (!pitched && !viagem && Cenario::comRamos && floors <= 3 && !real && (zona == CASA || zona == COMERCIO) && (antiga || rnd(seed, 71) < (dc < 1400.f ? 0.62f : 0.20f))) // fachada antiga: frontão virado para a rua
        for (std::size_t i = 0; i < n; ++i) if (const float Lf = std::hypot(pts[(i + 1) % n].x - pts[i].x, pts[(i + 1) % n].z - pts[i].z); trechos[i].rua && Lf > 4.f && Lf < 18.f)
          Fachada::frontao({c.relevo, c.propsLonge}, pts[i], pts[(i + 1) % n], Lf, float(1 + int(zona)), top, wall, int(rnd(seed, 72) * 4.999f), 0.55f + 0.7f * rnd(seed, 73));
      if (zona == CASA || zona == COMERCIO) Fachada::relevo({c.relevo, c.propsLonge}, pts, trechos, zona == COMERCIO, floors, top, wall, {portaAresta, portaU, chaoY + 3.7f});
      detalhes(c, M, pts, trechos, zona == CASA || zona == COMERCIO, pitched, floors, gmin, top, wall, seed, Vector3{mx, top, mz}, area, {portaAresta, portaU, chaoY + 3.7f});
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
            torre(M, tx2, tz2, ex, ez, s2, portaAresta >= 0 ? top - 0.5f : base /* salão explorável embaixo: a torre só começa no telhado */, gmin, top + (catedral ? 16.f : 8.f), catedral ? 9.f : 5.f, wall, Color{78, 90, 87, 255});
          }
        }
      }
      M.mat = Mat::LISO; M.param = 0;
      bp.casa = zona == CASA && cats.empty();
      o.predios.push_back(std::move(bp));
      ++c.nBuildings;
    }
  }
  for (const std::vector<Vector3> &p : tapam) RecuoRua::cortar(p, c.roadPieces);
  if (!tapam.empty()) TraceLog(LOG_INFO, "RJ: %d prédio(s) em cima de rua no bloco (%d,%d): rua cortada", int(tapam.size()), c.cx, c.cz);
}

// ---------------- letreiros: um por loja (até 3 por prédio), na aresta mais perto da rua, sem encavalar ----------------
void ChunkBuilder::letreiros(ChunkData &c, const PredioBox &bp, const std::vector<Vector3> &pts, const std::vector<Fachada::Trecho> &trechos, int portaAresta, float portaU, float chaoY) {
  struct Usado { std::size_t aresta; float u, meia; } usados[3]; int nu = 0;
  for (const PlaceInfo &pl : c.places) {
    if (nu >= 3) break;
    if ((pl.lugar >= 0 && !pl.interior) || pl.nome.size() < 3 || pl.x < bp.x0 || pl.x > bp.x1 || pl.z < bp.z0 || pl.z > bp.z1) continue;
    bool in = false;
    for (std::size_t i = 0, n = pts.size(), j = n - 1; i < n; j = i++)
      if (((pts[i].z > pl.z) != (pts[j].z > pl.z)) && (pl.x < (pts[j].x - pts[i].x) * (pl.z - pts[i].z) / (pts[j].z - pts[i].z) + pts[i].x)) in = !in;
    if (!in) continue;
    // aresta: a de frente para uma rua (até 25 m), a mais perto do ponto do lugar entre as boas
    int melhor = -1; float bs = 1e9f, bu = 0, bL = 0;
    if (pl.interior && portaAresta >= 0) {
      const Vector3 &a = pts[std::size_t(portaAresta)], &b = pts[(std::size_t(portaAresta) + 1) % pts.size()];
      melhor = portaAresta; bu = portaU; bL = std::hypot(b.x - a.x, b.z - a.z);
    } else for (std::size_t i = 0, n = pts.size(); i < n; ++i) {
      const Vector3 &a = pts[i], &b = pts[(i + 1) % n];
      const float L = std::hypot(b.x - a.x, b.z - a.z);
      if (L < 3.f) continue;
      const float qx = (a.x + b.x) * 0.5f, qz = (a.z + b.z) * 0.5f;
      float dr = 25.f;
      for (const RoadPiece &r : c.roadPieces) {
        const float vx = r.bx - r.ax, vz = r.bz - r.az, l2 = vx * vx + vz * vz, t = l2 > 0 ? std::clamp(((qx - r.ax) * vx + (qz - r.az) * vz) / l2, 0.f, 1.f) : 0.f;
        const float ex = r.ax + vx * t - qx, ez = r.az + vz * t - qz, d = std::hypot(ex, ez);
        if (ex * -(b.z - a.z) + ez * (b.x - a.x) < 0) continue; // a rua fica do lado de dentro desta aresta: é outra fachada
        dr = std::min(dr, d);
      }
      if (dr >= 25.f) continue;
      const float u = std::clamp(((pl.x - a.x) * (b.x - a.x) + (pl.z - a.z) * (b.z - a.z)) / L, 0.f, L);
      const float dl = std::hypot(a.x + (b.x - a.x) * u / L - pl.x, a.z + (b.z - a.z) * u / L - pl.z);
      const float sc = dr * 1.5f + dl;
      if (sc < bs) { bs = sc; melhor = int(i); bu = u; bL = L; }
    }
    if (melhor < 0) continue;
    const float meia = std::min(std::min(bL * 0.46f, 3.2f), 0.6f + float(pl.nome.size()) * 0.13f);
    bu = std::clamp(bu, meia + 0.1f, std::max(meia + 0.1f, bL - meia - 0.1f));
    bool livre = true;
    for (int k = 0; k < nu; ++k) if (usados[k].aresta == std::size_t(melhor) && std::fabs(usados[k].u - bu) < usados[k].meia + meia + 0.2f) livre = false;
    if (!livre) continue;
    usados[nu++] = {std::size_t(melhor), bu, meia};
    const Vector3 &a = pts[std::size_t(melhor)], &b = pts[(std::size_t(melhor) + 1) % pts.size()];
    const float ex = (b.x - a.x) / bL, ez = (b.z - a.z) / bL; // contorno horário: para fora é (−ez, ex), como em Fachada::face
    LetreiroInfo l;
    l.nx = -ez; l.nz = ex; l.meia = meia;
    const bool aberto = pl.interior && portaAresta >= 0;
    const float px = a.x + ex * bu, pz = a.z + ez * bu, sai = aberto ? 0.14f : 0.07f;
    l.x = px + l.nx * sai; l.z = pz + l.nz * sai;
    l.y = aberto ? chaoY + 3.3f : std::max(trechos[std::size_t(melhor)].chao + 2.90f, ter.height(px, pz) + 1.3f) /* na testeira, acima do toldo */;
    l.placa = !aberto;
    l.cor = std::uint8_t(hashU(std::uint64_t(pl.nome.size() * 131 + std::uint8_t(pl.nome[0]) * 7 + std::uint8_t(pl.nome[pl.nome.size() / 2]))) % 6);
    std::snprintf(l.nome, sizeof l.nome, "%s", pl.nome.c_str());
    for (std::size_t n = std::strlen(l.nome); n > 0 && (std::uint8_t(l.nome[n - 1]) & 0xC0) == 0x80 && pl.nome.size() >= sizeof l.nome; --n) l.nome[n - 1] = 0; // não corta letra acentuada ao meio
    c.letreiros.push_back(l);
  }
}

// ---------------- detalhes do prédio: caixa-d'água, antena, ar-condicionado, varandas e platibanda ----------------
void ChunkBuilder::detalhes(ChunkData &c, MeshData &M, const std::vector<Vector3> &pts, const std::vector<Fachada::Trecho> &trechos, bool morada, bool telhado, int floors, float gmin, float top, Color wall, std::uint64_t seed, Vector3 centro, float area, Vao porta) {
  if (!morada) return;
  const auto naPorta = [&](std::size_t i, float u, float meia, float y) { return int(i) == porta.aresta && std::fabs(u - porta.u) < meia + 2.1f && y < porta.topo; }; // varanda ou aparelho no vão da porta
  // centro dentro do contorno? (prédio em L pode ter o centro para fora)
  bool in = false;
  for (std::size_t i = 0, n = pts.size(), j = n - 1; i < n; j = i++)
    if (((pts[i].z > centro.z) != (pts[j].z > centro.z)) && (centro.x < (pts[j].x - pts[i].x) * (centro.z - pts[i].z) / (pts[j].z - pts[i].z) + pts[i].x)) in = !in;
  if (!telhado && in && area > 40) {
    const float ang = PI * 2 * rnd(seed, 36);
    if (floors <= 3 && rnd(seed, 31) < 0.55f) {
      if (Mobiliario::tem(Mobiliario::CAIXA_DAGUA)) Mobiliario::colocar(c.props, &c.propsLonge, Mobiliario::CAIXA_DAGUA, centro.x, top + 0.02f, centro.z, std::sin(ang), std::cos(ang), 1.f, 0.f, 0.f, floors >= 2);
      else Cenario::caixaDagua(dupla(c), centro.x, top + 0.02f, centro.z, 0.62f + 0.25f * rnd(seed, 32));
    }
    if (rnd(seed, 33) < 0.35f && Mobiliario::tem(Mobiliario::ANTENA)) Mobiliario::colocar(c.props, nullptr, Mobiliario::ANTENA, centro.x + 1.4f, top, centro.z + 0.8f, 0.5646f, 0.8253f); // todas para o mesmo satélite
    else if (rnd(seed, 33) < 0.35f) Cenario::antena(c.props, centro.x + 1.4f, top, centro.z + 0.8f, 0.6f);
    if (floors >= 6) { // casa de máquinas do elevador
      M.mat = Mat::LISO; M.param = 0;
      const float h = 2.6f, r = std::min(3.f, std::sqrt(area) * 0.16f);
      const Vector3 q[4] = {{centro.x - r, 0, centro.z - r}, {centro.x + r, 0, centro.z - r}, {centro.x + r, 0, centro.z + r}, {centro.x - r, 0, centro.z + r}};
      for (int k = 0; k < 4; ++k) { const Vector3 &a = q[k], &b = q[(k + 1) % 4]; M.quadOut({a.x, top, a.z}, {b.x, top, b.z}, {b.x, top + h, b.z}, {a.x, top + h, a.z}, wall, {centro.x, top + h * 0.5f, centro.z}); }
      M.quadOut({q[0].x, top + h, q[0].z}, {q[1].x, top + h, q[1].z}, {q[2].x, top + h, q[2].z}, {q[3].x, top + h, q[3].z}, Color{140, 138, 132, 255}, {centro.x, top, centro.z});
    }
  }
  const float comVaranda = rnd(seed, 34), deVidro = rnd(seed, 35);
  for (std::size_t i = 0, n = pts.size(); i < n; ++i) {
    const Vector3 &a = pts[i], &b = pts[(i + 1) % n];
    const float L = std::hypot(b.x - a.x, b.z - a.z);
    if (L < 5.f) continue;
    const float ex = (b.x - a.x) / L, ez = (b.z - a.z) / L, nx = -ez, nz = ex; // para fora (no contorno horário, (ez,−ex) aponta para dentro)
    if (floors >= 4 && comVaranda < 0.6f && L > 7.f) { // prédio de apartamentos: colunas de varandas
      const int col = std::clamp(int(L / 9.f), 1, 4), andares = std::min(int((top - gmin - 0.7f) / 3.2f), 24);
      for (int k = 0; k < col; ++k) {
        const float mod = L / float(std::max(trechos[i].n, 1)), u = mod * (std::floor(float(trechos[i].n) * (float(k) + 0.5f) / float(col)) + 0.5f), meia = mod * 0.47f; // centrada numa janela
        const Vector3 p{a.x + ex * (u - meia), 0, a.z + ez * (u - meia)}, q{a.x + ex * (u + meia), 0, a.z + ez * (u + meia)};
        for (int f = 1; f < andares; ++f) if (!naPorta(i, u, 1.6f, gmin + 3.2f * float(f) - 0.3f)) Cenario::varanda(dupla(c), p, q, nx, nz, gmin + 3.2f * float(f) + 0.05f, wall, deVidro < 0.5f);
      }
    } else if (floors >= 2 && floors <= 8 && rnd(seed, 40 + int(i)) < 0.5f) {
      const int f = 1 + int(rnd(seed, 60 + int(i)) * float(floors - 1)); // um aparelho sob a janela
      const float u = std::floor(float(trechos[i].n) * 0.5f) * L / float(std::max(trechos[i].n, 1)) + 0.05f; // entre duas janelas
      if (u > 0.6f && u < L - 0.6f && !naPorta(i, u, 0.5f, gmin + 3.2f * float(f))) {
        const Vector3 q{a.x + ex * u, trechos[i].chao + 3.2f * float(f) + 0.6f, a.z + ez * u};
        if (Mobiliario::tem(Mobiliario::AR_CONDICIONADO)) Mobiliario::colocar(c.props, nullptr, Mobiliario::AR_CONDICIONADO, q.x, q.y, q.z, nx, nz, 1.f, 0.f, 0.f, f >= 2);
        else Cenario::arCondicionado(c.props, q, nx, nz);
      }
    }
  }
}

// ---------------- chão perto dos prédios: o alfa do terreno diz ao shader onde é quintal, não campo ----------------
void ChunkBuilder::urbanizar(ChunkData &c, const Obra &o) {
  constexpr int N = 161; constexpr float SP = ChunkData::SIZE / float(N - 1); // grade de 5 m
  std::vector<std::uint8_t> g(std::size_t(N) * N, 0);
  for (const Obra::Poly &q : o.predios) {
    if (q.terra) continue;
    const int i0 = std::max(0, int((q.x0 - 11.f - c.x0) / SP)), i1 = std::min(N - 1, int((q.x1 + 11.f - c.x0) / SP) + 1);
    const int j0 = std::max(0, int((q.z0 - 11.f - c.z0) / SP)), j1 = std::min(N - 1, int((q.z1 + 11.f - c.z0) / SP) + 1);
    for (int j = j0; j <= j1; ++j) for (int i = i0; i <= i1; ++i) {
      const float x = c.x0 + float(i) * SP, z = c.z0 + float(j) * SP;
      const float dx = std::max({q.x0 - x, 0.f, x - q.x1}), dz = std::max({q.z0 - z, 0.f, z - q.z1}), d = std::hypot(dx, dz);
      const float v = std::clamp(1.25f - d / 9.f, 0.f, 1.f);
      std::uint8_t &e = g[std::size_t(j) * N + std::size_t(i)]; e = std::max(e, std::uint8_t(v * 255.f));
    }
  }
  MeshData &T = c.terrain;
  constexpr int NT = ChunkData::GRID; constexpr float SPT = ChunkData::SIZE / float(NT - 1); // a malha do relevo passa por baixo das ruas (só o desenho: a física não muda)
  std::vector<std::uint8_t> vala(std::size_t(NT) * NT, 0);
  for (int j = 0; j < NT; ++j) for (int i = 0; i < NT; ++i) vala[std::size_t(j) * NT + std::size_t(i)] = o.naPista(c.x0 + float(i) * SPT, c.z0 + float(j) * SPT, 0.f);
  // Gramado: os triângulos dele são maiores que os do relevo, que furava a grama em faixas de outro verde. O desenho do relevo desce embaixo dela: pouco na beira, mais no miolo.
  constexpr float MIOLO = 0.7f; std::vector<std::uint8_t> verde(std::size_t(NT) * NT, 0);
  for (const Obra::Poly &q : o.gramados) {
    const int i0 = std::max(0, int((q.x0 - c.x0) / SPT)), i1 = std::min(NT - 1, int((q.x1 - c.x0) / SPT) + 1), j0 = std::max(0, int((q.z0 - c.z0) / SPT)), j1 = std::min(NT - 1, int((q.z1 - c.z0) / SPT) + 1);
    for (int j = j0; j <= j1; ++j) for (int i = i0; i <= i1; ++i) { std::uint8_t &e = verde[std::size_t(j) * NT + std::size_t(i)]; const float x = c.x0 + float(i) * SPT, z = c.z0 + float(j) * SPT; if (!e && q.dentro(x, z) && !o.dentroPredio(x, z)) e = 1; }
  }
  const auto miolo = [&](int i, int j) { for (int b = j - 1; b <= j + 1; ++b) for (int a = i - 1; a <= i + 1; ++a) if (a >= 0 && b >= 0 && a < NT && b < NT && !verde[std::size_t(b) * NT + std::size_t(a)]) return false; return true; };
  for (std::size_t v = 0; v < T.verts(); ++v) {
    const float fx = std::clamp((T.pos[v * 3] - c.x0) / SP, 0.f, float(N - 1)), fz = std::clamp((T.pos[v * 3 + 2] - c.z0) / SP, 0.f, float(N - 1));
    const int i = std::min(int(fx), N - 2), j = std::min(int(fz), N - 2); const float a = fx - float(i), b = fz - float(j);
    auto G = [&](int ii, int jj) { return float(g[std::size_t(jj) * N + std::size_t(ii)]); };
    const float u = (G(i, j) * (1 - a) + G(i + 1, j) * a) * (1 - b) + (G(i, j + 1) * (1 - a) + G(i + 1, j + 1) * a) * b;
    T.col[v * 4 + 3] = std::uint8_t(255.f - u);
    const int ti = std::clamp(int(std::lround((T.pos[v * 3] - c.x0) / SPT)), 0, NT - 1), tj = std::clamp(int(std::lround((T.pos[v * 3 + 2] - c.z0) / SPT)), 0, NT - 1);
    if (vala[std::size_t(tj) * NT + std::size_t(ti)]) T.pos[v * 3 + 1] -= Obra::VALA;
    else if (!o.lagos.empty() && o.naAgua(T.pos[v * 3], T.pos[v * 3 + 2])) { const float f = ter.lagos.leito(T.pos[v * 3], T.pos[v * 3 + 2]); T.pos[v * 3 + 1] -= f > 0 ? f : Obra::LEITO; }
    else if (verde[std::size_t(tj) * NT + std::size_t(ti)]) T.pos[v * 3 + 1] -= miolo(ti, tj) ? MIOLO : Obra::VALA;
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
      mat = car ? Mat::ASFALTO : Mat::CALCADA; if (str(cls, "track")) { mat = Mat::PEDREIRA; col = {116, 114, 106, 255}; } // terra batida: o mesmo chão solto da pedreira
    }
    // caminhos de pedestre ABAIXO das ruas (onde cruzam, a rua cobre; a faixa de pedestre é pintada pelo shader da rua)
    // degraus de centímetros: o relevo inclina as fitas de modo diferente e milímetros não bastam (máx. 0,23 m < meio-fio 0,26 m)
    const bool terra = !car && str(cls, "track");
    const float lift = terra ? 0.16f : car ? 0.10f + rank * 0.015f + float(nRua++ % 7) * 0.01f : 0.04f;
    const int flag = !car ? 0 : rank >= 3 ? 2 : rank >= 1 ? 1 : 0;
    int nomeIdx = -1;
    const int mao = car ? maoUnica(L, f) : 0;
    const auto trecho = [&](const Vector3 &a, const Vector3 &b) { return mao < 0 ? RoadPiece{b.x, b.z, a.x, a.z, w, nomeIdx, lift, true} : RoadPiece{a.x, a.z, b.x, b.z, w, nomeIdx, lift, mao > 0}; };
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
        if (car && std::max(p.x, q.x) >= c.x0 - 80 && std::min(p.x, q.x) < x1 + 80 && std::max(p.z, q.z) >= c.z0 - 80 && std::min(p.z, q.z) < z1 + 80) o.pistas.push_back(trecho(p, q));
        if (terra && mx > c.x0 - 60 && mx < x1 + 60 && mz > c.z0 - 60 && mz < z1 + 60) o.terras.push_back(trecho(p, q));
        if (mx < c.x0 || mx >= x1 || mz < c.z0 || mz >= z1) continue; // cada trecho pertence a um bloco só
        const float dx = q.x - p.x, dz = q.z - p.z, len = std::sqrt(dx * dx + dz * dz);
        if (len < 0.05f) continue;
        const float ux = dx / len, uz = dz / len, nx = -uz * w * 0.5f, nz = ux * w * 0.5f;
        if (car) c.roadPieces.push_back(trecho(p, q)); else if (terra) c.terras.push_back(trecho(p, q));
        const bool zA = esqA && i == 0 && len > 16, zB = esqB && i + 2 == pts.size() && len > 16;
        if (car && rank >= 1 && rank <= 4) o.calcadas.push_back({p.x, p.z, q.x, q.z, w, flag == 2, nRua, lift, zA, zB});
        R.mat = mat; R.param = float((mao && flag ? 3 : flag) + (zA ? 4 : 0) + (zB ? 8 : 0) + 16 * int(len));
        R.alpha = (unsigned char)std::min(255.f, w * 10.f);
        // emenda em ESQUADRIA com o trecho vizinho da mesma rua: as duas fitas dividem a mesma borda. (Esticar cada uma
        // por cima da outra deixava dois asfaltos na mesma altura, com faixas diferentes, "piscando" ao longe.)
        auto emenda = [&](const Vector3 &a, const Vector3 &b, float &ex, float &ez) { // a→b: o trecho vizinho, no mesmo sentido
          const float vx = b.x - a.x, vz = b.z - a.z, vl = std::sqrt(vx * vx + vz * vz);
          if (vl < 0.05f) return false;
          const float sx = ux + vx / vl, sz = uz + vz / vl, sl = std::sqrt(sx * sx + sz * sz), c2 = sl * 0.5f; // cosseno da metade do ângulo
          if (c2 < 0.62f) return false; // curva fechada demais: estica como antes
          ex = -sz / sl * w * 0.5f / c2; ez = sx / sl * w * 0.5f / c2; return true;
        };
        float e0x = nx, e0z = nz, e1x = nx, e1z = nz;
        const bool m0 = i > 0 && emenda(pts[i - 1], p, e0x, e0z), m1 = i + 2 < pts.size() && emenda(q, pts[i + 2], e1x, e1z);
        // ponta da rua: meia largura no cruzamento (fecha a esquina), só um palmo se é a mesma rua continuando em outro trecho
        const float ponta0 = m0 ? 0.f : i == 0 && car && grau[chave(p.x, p.z)] == 2 ? 0.4f : w * 0.5f, ponta1 = m1 ? 0.f : i + 2 == pts.size() && car && grau[chave(q.x, q.z)] == 2 ? 0.4f : w * 0.5f;
        // pedaços de até 8 m (o relevo deforma cada vértice)
        const int steps = std::max(1, int(std::ceil(len / 8.f)));
        for (int s = 0; s < steps; ++s) { const float i0 = float(s) / float(steps), i1 = float(s + 1) / float(steps); const int dob = terra ? 4 : ter.dobras(p.x + dx * i0, p.z + dz * i0, p.x + dx * i1, p.z + dz * i1, w * 0.5f);
        for (int e = 0; e < dob; ++e) {
          const bool pri = s == 0 && e == 0, ult = s == steps - 1 && e == dob - 1;
          const float t0 = pri ? -ponta0 / len : i0 + (i1 - i0) * float(e) / float(dob), t1 = ult ? 1 + ponta1 / len : i0 + (i1 - i0) * float(e + 1) / float(dob);
          const float ax = p.x + dx * t0, az = p.z + dz * t0, bx = p.x + dx * t1, bz = p.z + dz * t1;
          const float ox = pri ? e0x : nx, oz = pri ? e0z : nz, px = ult ? e1x : nx, pz = ult ? e1z : nz;
          const Vector3 A{ax + ox, ter.height(ax + ox, az + oz) + lift, az + oz}, B{ax - ox, ter.height(ax - ox, az - oz) + lift, az - oz};
          const Vector3 C{bx - px, ter.height(bx - px, bz - pz) + lift, bz - pz}, D{bx + px, ter.height(bx + px, bz + pz) + lift, bz + pz};
          // uv: x = metros através (A/D de um lado = 0, B/C do outro = w), y = metros ao longo desde p
          const Vector2 tA{0, t0 * len}, tB{w, t0 * len}, tC{w, t1 * len}, tD{0, t1 * len};
          const float cy = (B.z - A.z) * (C.x - A.x) - (B.x - A.x) * (C.z - A.z);
          if (cy > 0) R.quadUV(A, B, C, D, tA, tB, tC, tD, col); else R.quadUV(A, D, C, B, tA, tD, tC, tB, col);
        } }
      }
      ++c.nRoads;
    }
  }
  R.mat = Mat::LISO; R.param = 0; R.alpha = 255;
}

/** Caixa de colisão em pé (carro na garagem): eixo longo em (ex,ez). */
void ChunkBuilder::solido(Obra &o, float x, float y, float z, float ex, float ez, float hw, float hl, float h) {
  const std::uint32_t k = std::uint32_t(o.cv.size() / 3);
  for (float yy : {y - 0.2f, y + h}) for (int i = 0; i < 4; ++i) { const float a = i == 0 || i == 3 ? -hl : hl, b = i < 2 ? -hw : hw; o.cv.insert(o.cv.end(), {x + ex * a - ez * b, yy, z + ez * a + ex * b}); }
  for (std::uint32_t i = 0; i < 4; ++i) { const std::uint32_t j = (i + 1) % 4; o.ci.insert(o.ci.end(), {k + i, k + j, k + 4 + j, k + i, k + 4 + j, k + 4 + i, k + i, k + 4 + j, k + j, k + i, k + 4 + i, k + 4 + j}); }
  o.ci.insert(o.ci.end(), {k + 4, k + 5, k + 6, k + 4, k + 6, k + 7, k + 4, k + 6, k + 5, k + 4, k + 7, k + 6});
}

void ChunkBuilder::colocarSolto(ChunkData &c, Mobiliario::Peca p, float x, float y, float z, float fx, float fz, bool longe, float alto) {
  if (!Mobiliario::tem(p)) return;
  Solto s{x, y, z, fx, fz, std::uint8_t(p)}; s.alto = alto;
  s.v0[0] = std::uint32_t(c.props.verts()); s.v0[1] = std::uint32_t(c.propsLonge.verts());
  Mobiliario::colocar(c.props, longe ? &c.propsLonge : nullptr, p, x, y, z, fx, fz);
  s.v1[0] = std::uint32_t(c.props.verts()); s.v1[1] = std::uint32_t(c.propsLonge.verts());
  c.soltos.push_back(s);
}

/** Peça do Blender com a colisão dela. */
void ChunkBuilder::mobiliar(ChunkData &c, Obra &o, Mobiliario::Peca p, float x, float y, float z, float fx, float fz) {
  if (o.naEntrada(x, z, 0.9f)) return; // placa ou bomba bem na porta de um lugar
  if (Mobiliario::fixacao(p).massa > 0) { // solta: o corpo é de world/Objetos; a calçada continua desviando dela
    colocarSolto(c, p, x, y, z, fx, fz, true);
    if (float hw, hl, h, d; Mobiliario::colisor(p, hw, hl, h, d)) {
      const float ex = fz * hw, ez = -fx * hw, cx = x + fx * d, cz = z + fz * d;
      const Vector2 q[4] = {{cx - ex - fx * hl, cz - ez - fz * hl}, {cx + ex - fx * hl, cz + ez - fz * hl}, {cx + ex + fx * hl, cz + ez + fz * hl}, {cx - ex + fx * hl, cz - ez + fz * hl}};
      for (int k = 0; k < 4; ++k) c.barreiras.push_back({q[k].x, q[k].y, q[(k + 1) % 4].x, q[(k + 1) % 4].y});
    }
    return;
  }
  Mobiliario::colocar(c.props, &c.propsLonge, p, x, y, z, fx, fz);
  if (float hw, hl, h, d; Mobiliario::colisor(p, hw, hl, h, d)) solido(o, x + fx * d, y, z + fz * d, fx, fz, hw, hl, h);
}

/** Sinalização e peças da pista de um trecho: PARE, velocidade, faixa de pedestre com rampa, bueiros e lombada. */
void ChunkBuilder::mobiliarNaPista(ChunkData &c, Obra &o, std::size_t trecho, const std::function<bool(float, float, float)> &naPista) {
  using namespace Mobiliario;
  const Obra::Calcada &s = o.calcadas[trecho];
  const float dx = s.bx - s.ax, dz = s.bz - s.az, len = std::hypot(dx, dz), ux = dx / len, uz = dz / len, rx = -uz, rz = ux; // r: direita de quem vai de a para b
  const std::uint64_t sd = std::uint64_t(std::int64_t(s.ax * 3)) * 73856093u ^ std::uint64_t(std::int64_t(s.az * 3)) * 19349663u ^ std::uint64_t(std::int64_t(s.bx * 3)) * 83492791u;
  auto ponto = [&](float ao, float lado) { return Vector2{s.ax + ux * ao + rx * lado, s.az + uz * ao + rz * lado}; };
  const float borda = s.w * 0.5f;
  // peça deitada na pista: acompanha a inclinação do relevo medida em volta dela
  auto deitada = [&](Mobiliario::Peca p, Vector2 q, float lift, float fx, float fz, float largura, MeshData *longe) {
    const float ex = fz, ez = -fx, w = 0.45f * std::max(1.f, largura); // e: eixo x da peça no mundo
    const float sub = (ter.height(q.x + fx * 0.8f, q.y + fz * 0.8f) - ter.height(q.x - fx * 0.8f, q.y - fz * 0.8f)) / 1.6f;
    const float lat = (ter.height(q.x + ex * w, q.y + ez * w) - ter.height(q.x - ex * w, q.y - ez * w)) / (2.f * w);
    colocar(c.props, longe, p, q.x, ter.height(q.x, q.y) + lift, q.y, fx, fz, largura, sub, lat);
  };
  // placa na calçada, à direita de quem vai no sentido `sen` (+1: a→b); a frente olha para quem chega
  auto placa = [&](Mobiliario::Peca p, float ao, float sen) {
    const Vector2 q = ponto(ao, sen * (borda + 0.38f));
    if (o.dentroPredio(q.x, q.y) || naPista(q.x, q.y, 0.15f)) return;
    colocarSolto(c, p, q.x, ter.height(q.x, q.y) + 0.26f, q.y, -ux * sen, -uz * sen, true);
  };
  for (int ponta = 0; ponta < 2; ++ponta) {
    if (!(ponta ? s.zB : s.zA)) continue;
    const float zebra = ponta ? len - 6.f : 6.f, sen = ponta ? 1.f : -1.f; // sen: sentido de quem chega nesta esquina
    if (s.w < 7.5f) placa(PARE, zebra - sen * 2.6f, sen); // ruas largas têm semáforo (ai/Semaforos)
    else if (s.avenida) placa(PLACA_PEDESTRE, zebra - sen * 14.f, sen);
    for (float lado : {-1.f, 1.f}) { // rampa dos dois lados da faixa
      const Vector2 q = ponto(zebra, lado * borda), na = ponto(zebra, lado * (borda + 0.5f));
      if (o.dentroPredio(na.x, na.y) || naPista(na.x, na.y, 0.f)) continue;
      deitada(RAMPA, q, 0.10f, -rx * lado, -rz * lado, 1.f, nullptr);
    }
  }
  if (s.avenida && len > 60.f) for (float sen : {-1.f, 1.f}) if (rnd(sd, sen > 0 ? 5 : 6) < 0.6f) placa(s.w > 11.f ? PLACA_60 : PLACA_40, len * 0.5f + sen * 6.f, sen);
  for (float ao = 18.f + rnd(sd, 1) * 20.f; ao < len - 14.f; ao += 46.f) { // tampas de bueiro no meio de uma das faixas
    const Vector2 q = ponto(ao, (rnd(sd ^ std::uint64_t(ao), 2) < 0.5f ? -0.22f : 0.22f) * s.w);
    deitada(BUEIRO, q, s.lift, ux, uz, 1.f, nullptr);
  }
  for (float lado : {-1.f, 1.f}) if (len > 24.f && rnd(sd, lado > 0 ? 7 : 8) < 0.7f) { // boca de lobo na sarjeta, antes da faixa
    const Vector2 q = ponto(11.f, lado * borda), na = ponto(11.f, lado * (borda + 0.5f));
    if (!naPista(na.x, na.y, 0.f) && !o.dentroPredio(na.x, na.y)) deitada(BOCA_LOBO, q, s.lift, -rx * lado, -rz * lado, 1.f, nullptr);
  }
  if (!s.avenida && s.w < 8.f && len > 70.f && rnd(sd, 9) < 0.30f && tem(LOMBADA)) { // lombada no meio da quadra comprida
    deitada(LOMBADA, ponto(len * 0.5f, 0), s.lift + 0.01f, ux, uz, s.w - 0.4f, &c.propsLonge);
    // colisão: o mesmo perfil, sobre o chão da física (as rodas sobem e descem de verdade)
    constexpr float ALT[5] = {0.f, 0.057f, 0.08f, 0.057f, 0.f};
    const float hw = s.w * 0.5f - 0.2f;
    for (int k = 0; k < 4; ++k) {
      const std::uint32_t kk = std::uint32_t(o.cv.size() / 3);
      for (int j = 0; j < 4; ++j) { const int kj = k + (j == 1 || j == 2); const Vector2 v = ponto(len * 0.5f - 0.75f + 0.375f * float(kj), j < 2 ? -hw : hw); o.cv.insert(o.cv.end(), {v.x, ter.height(v.x, v.y) + ALT[kj], v.y}); }
      o.ci.insert(o.ci.end(), {kk, kk + 1, kk + 2, kk, kk + 2, kk + 3, kk, kk + 2, kk + 1, kk, kk + 3, kk + 2});
    }
  }
}

/** Cobertura de posto de gasolina (contorno `roof` do mapa): laje iluminada em pilares, bombas em ilhas e totem na ponta. */
void ChunkBuilder::posto(ChunkData &c, Obra &o, const std::vector<Vector3> &pts, bool comTotem) {
  // eixo comprido do contorno
  float melhor = 0, ex = 1, ez = 0, cx = 0, cz = 0;
  for (std::size_t i = 0; i < pts.size(); ++i) { const Vector3 &a = pts[i], &b = pts[(i + 1) % pts.size()]; const float l = std::hypot(b.x - a.x, b.z - a.z); if (l > melhor) { melhor = l; ex = (b.x - a.x) / l; ez = (b.z - a.z) / l; } cx += a.x; cz += a.z; }
  cx /= float(pts.size()); cz /= float(pts.size());
  float hl = 0, hw = 0;
  for (const Vector3 &p : pts) { const float a = (p.x - cx) * ex + (p.z - cz) * ez, b = -(p.x - cx) * ez + (p.z - cz) * ex; hl = std::max(hl, std::fabs(a)); hw = std::max(hw, std::fabs(b)); }
  if (hl < 4.f || hw < 3.f || hl > 22.f || hw > 14.f) return;
  auto em = [&](float a, float b) { return Vector2{cx + ex * a - ez * b, cz + ez * a + ex * b}; };
  float chao = -1e9f; for (float a : {-hl, 0.f, hl}) for (float b : {-hw, 0.f, hw}) { const Vector2 q = em(a, b); chao = std::max(chao, ter.height(q.x, q.y)); }
  auto bloco = [&](MeshData &m, float a, float b, float ha, float hb, float y0, float y1, Color cor, float mat) {
    Vector3 v[8]; for (int k = 0; k < 8; ++k) { const Vector2 q = em(a + ((k & 1) ? ha : -ha), b + ((k & 2) ? hb : -hb)); v[k] = {q.x, (k & 4) ? y1 : y0, q.y}; }
    const Vector2 cc = em(a, b); const Vector3 ctr{cc.x, (y0 + y1) * 0.5f, cc.y};
    m.mat = Mat::LISO; m.param = -1;
    m.quadOut(v[4], v[5], v[7], v[6], cor, ctr);
    for (const auto &f : {std::array<int, 4>{0, 1, 5, 4}, {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 3, 7, 5}}) m.quadOut(v[f[0]], v[f[1]], v[f[2]], v[f[3]], cor, ctr);
    m.mat = mat; m.quadOut(v[0], v[1], v[3], v[2], cor, ctr); m.mat = Mat::LISO; m.param = 0;
  };
  for (MeshData *m : {&c.props, &c.propsLonge}) {
    bloco(*m, 0, 0, hl, hw, chao + 4.9f, chao + 5.7f, Color{30, 128, 78, 255}, Mat::POSTE_LUZ); // o forro acende à noite
    bloco(*m, 0, 0, hl + 0.03f, hw + 0.03f, chao + 5.15f, chao + 5.35f, Color{240, 240, 236, 255}, Mat::LISO);
  }
  const int ilhas = std::max(1, int(hl * 2.f / 7.f));
  const auto naRua = [&](float x, float z) { // a cobertura pode passar por cima de uma rua: ali não vai pilar nem bomba
    for (const RoadPiece &r : o.pistas) {
      if (r.w < 6.f) continue;
      const float vx = r.bx - r.ax, vz = r.bz - r.az, l2 = vx * vx + vz * vz, t = l2 > 0 ? std::clamp(((x - r.ax) * vx + (z - r.az) * vz) / l2, 0.f, 1.f) : 0.f;
      if (std::hypot(x - r.ax - vx * t, z - r.az - vz * t) < r.w * 0.5f + 0.6f) return true;
    }
    return false;
  };
  for (int k = 0; k < ilhas; ++k) {
    const float a = (float(k) + 0.5f) / float(ilhas) * 2.f * hl - hl; const Vector2 q = em(a, 0); const float y = ter.height(q.x, q.y);
    for (float s : {-1.f, 1.f}) { // pilar de cada lado da bomba
      if (const Vector2 u = em(a, s * (hw - 1.2f)); naRua(u.x, u.y)) continue;
      bloco(c.props, a, s * (hw - 1.2f), 0.16f, 0.16f, y - 1.f, chao + 4.9f, Color{226, 226, 222, 255}, Mat::LISO);
      bloco(c.propsLonge, a, s * (hw - 1.2f), 0.16f, 0.16f, y - 1.f, chao + 4.9f, Color{226, 226, 222, 255}, Mat::LISO);
      const Vector2 p = em(a, s * (hw - 1.2f)); solido(o, p.x, y, p.y, ex, ez, 0.16f, 0.16f, 4.9f);
    }
    if (!naRua(q.x, q.y)) mobiliar(c, o, Mobiliario::BOMBA, q.x, y + 0.02f, q.y, ex, ez);
    c.luzes.push_back({q.x, chao + 4.8f, q.y});
  }
  if (comTotem) { const Vector2 q = em(hl + 2.5f, hw - 1.f); if (!o.dentroPredio(q.x, q.y)) mobiliar(c, o, Mobiliario::TOTEM, q.x, ter.height(q.x, q.y), q.y, ex, ez); }
}

// ---------------- terminal de ônibus: plataforma coberta ----------------
/** AJUSTE DOS VINHEDOS (dados). */
struct AjusteVinhedo { int porLugar = 6, porBloco = 14, fileiras = 7; float comp = 30.f, passo = 2.6f, raio = 260.f, desnivel = 7.f; };
static constexpr AjusteVinhedo AJUSTE_VINHEDO{};
void ChunkBuilder::vinhedos(ChunkData &c, Obra &o) {
  const AjusteVinhedo &A = AJUSTE_VINHEDO; std::vector<Vector2> feitos; const std::size_t n = c.places.size();
  const float meiaL = float(A.fileiras - 1) * A.passo * 0.5f + 1.2f, meiaC = A.comp * 0.5f + 1.2f;
  for (std::size_t i = 0; i < n && int(feitos.size()) < A.porBloco; ++i) {
    const PlaceInfo &pl = c.places[i]; const bool rota = pl.lugar >= 0 && guia && guia->lugares[std::size_t(pl.lugar)].id == "rota-vinho";
    if (!rota && pl.real.find("vinicola") == std::string::npos && pl.real.find("adega") == std::string::npos && pl.categoria.find("winery") == std::string::npos && pl.categoria.find("vineyard") == std::string::npos) continue;
    if (std::hypot(pl.x - cxJ, pl.z - czJ) < 2500.f) continue; // adega do Centro é loja, não sítio
    int meus = 0;
    for (float raio = 28.f; raio < A.raio && meus < A.porLugar; raio += 22.f) for (int a = 0; a < 14 && meus < A.porLugar; ++a) {
      const float g = float(a) * 0.4488f + raio * 0.013f, x = pl.x + std::cos(g) * raio, z = pl.z + std::sin(g) * raio;
      if (x < c.x0 + 24 || z < c.z0 + 24 || x > c.x0 + ChunkData::SIZE - 24 || z > c.z0 + ChunkData::SIZE - 24) continue;
      bool livre = true; for (const Vector2 &q : feitos) livre &= std::hypot(q.x - x, q.y - z) > 34.f;
      if (!livre) continue;
      const float hx = ter.height(x + 6.f, z) - ter.height(x - 6.f, z), hz = ter.height(x, z + 6.f) - ter.height(x, z - 6.f), hl = std::hypot(hx, hz);
      const float ux = hl > 0.05f ? -hz / hl : 1.f, uz = hl > 0.05f ? hx / hl : 0.f; // fileiras em curva de nível
      float lo = 1e9f, hi = -1e9f;
      for (float u = -meiaC; u <= meiaC + 0.1f && livre; u += meiaC * 0.25f) for (float v = -meiaL; v <= meiaL + 0.1f; v += meiaL * 0.25f) {
        const float px = x + ux * u - uz * v, pz = z + uz * u + ux * v, h = ter.height(px, pz); lo = std::min(lo, h); hi = std::max(hi, h);
        if (hi - lo > A.desnivel || o.naPista(px, pz, 4.f) || o.dentroPredio(px, pz) || o.naAgua(px, pz)) { livre = false; break; }
      }
      if (!livre) continue;
      feitos.push_back({x, z}); ++meus;
      for (int k = 0; k < A.fileiras; ++k) for (int s = 0; s < 3; ++s) { // três pedaços por fileira: acompanha o morro
        const float v = (float(k) - float(A.fileiras - 1) * 0.5f) * A.passo, u0 = A.comp * (float(s) / 3.f - 0.5f), u1 = u0 + A.comp / 3.f;
        const auto P = [&](float u) { const float px = x + ux * u - uz * v, pz = z + uz * u + ux * v; return Vector3{px, ter.height(px, pz), pz}; };
        Marcos::fileiraDeUva(dupla(c), P(u0), P(u1), std::uint32_t(std::int64_t(x * 7.f + z * 3.f)) + std::uint32_t(k * 31 + s));
      }
      for (float u = -A.comp * 0.5f; u <= A.comp * 0.5f; u += 6.f) for (float v = -meiaL + 3.f; v < meiaL; v += 6.f) o.vazios.push_back({x + ux * u - uz * v, 5.f, z + uz * u + ux * v}); // sem árvore no meio
    }
  }
  if (!feitos.empty()) TraceLog(LOG_INFO, "RJ: vinhedos: %d no bloco (%.0f, %.0f)", int(feitos.size()), double(c.x0), double(c.z0));
}
void ChunkBuilder::sitios(ChunkData &c, Obra &o) {
  constexpr float M = Sitios::MEIA + 1.f, F = Sitios::FUNDO + 1.f, ENTRE = 150.f, DESNIVEL = 7.f; constexpr int POR_BLOCO = 5; // m entre um e outro; m de subida dentro do terreno
  for (const RoadPiece &r : c.terras) {
    const float L = std::hypot(r.bx - r.ax, r.bz - r.az); if (L < 12.f) continue;
    for (float a = std::min(L * 0.5f, 20.f); a < L && int(c.sitios.size()) < POR_BLOCO; a += 30.f) for (const float lado : {1.f, -1.f}) {
      SitioInfo s; s.ux = (r.bx - r.ax) / L; s.uz = (r.bz - r.az) / L; s.nx = -s.uz * lado; s.nz = s.ux * lado; s.x = r.ax + s.ux * a; s.z = r.az + s.uz * a; if (lado < 0) { s.ux = -s.ux; s.uz = -s.uz; } // visto da estrada, u cresce sempre para o mesmo lado
      bool livre = true; for (const SitioInfo &q : c.sitios) livre &= std::hypot(q.x - s.x, q.z - s.z) > ENTRE;
      for (const float u : {-M, M}) for (const float d : {0.f, F}) { const float x = s.px(u, d), z = s.pz(u, d); livre &= x > c.x0 + 2.f && z > c.z0 + 2.f && x < c.x0 + ChunkData::SIZE - 2.f && z < c.z0 + ChunkData::SIZE - 2.f; }
      const float mx = s.px(0, F * 0.5f), mz = s.pz(0, F * 0.5f); if (!livre) continue;
      for (const Vector3 &v : o.vazios) livre &= std::hypot(mx - v.x, mz - v.z) > v.y + 34.f;
      for (const PlaceInfo &p : c.places) livre &= std::hypot(mx - p.x, mz - p.z) > 45.f;
      for (const Obra::Poly &p : o.gramados) livre &= !p.dentro(mx, mz); // praça, campo ou cemitério
      int casas = 0; for (const Obra::Poly &p : o.predios) casas += std::hypot((p.x0 + p.x1) * 0.5f - mx, (p.z0 + p.z1) * 0.5f - mz) < 90.f; if (casas > 5) continue; // bairro, não roça
      float lo = 1e9f, hi = -1e9f;
      for (float u = -M; u <= M + 0.1f && livre; u += M * 0.2f) for (float d = 2.9f; d <= F + 0.1f; d += (F - 2.9f) * 0.1f) {
        const float x = s.px(u, d), z = s.pz(u, d), h = ter.height(x, z); lo = std::min(lo, h); hi = std::max(hi, h);
        if (hi - lo > DESNIVEL || o.naPista(x, z, 3.f) || o.dentroPredio(x, z) || o.naAgua(x, z) || o.naTerra(x, z, d > 6.f ? 2.5f : 0.9f)) { livre = false; break; }
        if (!c.mata.empty()) { constexpr float Q = ChunkData::SIZE / float(ChunkData::MATA); livre &= c.mata[std::size_t(std::clamp(int((z - c.z0) / Q), 0, ChunkData::MATA - 1) * ChunkData::MATA + std::clamp(int((x - c.x0) / Q), 0, ChunkData::MATA - 1))] == ChunkData::SEM_MATA; } // na área protegida, não
      }
      if (!livre) continue;
      float c0 = 1e9f, c1 = -1e9f; for (const float u : {-1.f, 1.f}) for (const float d : {-1.f - Sitios::VARANDA / Sitios::CASA_HD, 1.f}) { const float h = ter.height(s.px(Sitios::CASA_U + u * Sitios::CASA_HU, Sitios::CASA_D + d * Sitios::CASA_HD), s.pz(Sitios::CASA_U + u * Sitios::CASA_HU, Sitios::CASA_D + d * Sitios::CASA_HD)); c0 = std::min(c0, h); c1 = std::max(c1, h); }
      if (c1 - c0 > 1.7f) continue; // a casa pede chão mais plano
      s.sem = std::uint32_t(o.sem.sortear(std::uint64_t(std::int64_t(s.x * 3.f)) * 83492791u ^ std::uint64_t(std::int64_t(s.z * 3.f))));
      s.piso = Sitios::pisoDaCasa(ter, s); Sitios::erguer(dupla(c), ter, s, [&](float x, float y, float z, float ex, float ez, float hw, float hl, float h) { solido(o, x, y, z, ex, ez, hw, hl, h); });
      for (float u = -15.f; u <= 15.f; u += 15.f) for (float d = 10.f; d <= 38.f; d += 14.f) o.vazios.push_back({s.px(u, d), 11.f, s.pz(u, d)});
      c.sitios.push_back(s); TraceLog(LOG_INFO, "RJ: sitio na estrada de terra em (%.0f, %.0f)", double(s.x), double(s.z));
    }
  }
}
void ChunkBuilder::terminais(ChunkData &c, Obra &o, const std::function<bool(float, float, float)> &naPista) {
  const std::size_t n = c.places.size();
  for (std::size_t i = 0; i < n; ++i) {
    const PlaceInfo &pl = c.places[i];
    if (pl.real.compare(0, 9, "terminal ") != 0 || pl.categoria.find("parking") != std::string::npos) continue;
    bool repetido = false; for (std::size_t k = 0; k < i; ++k) repetido |= c.places[k].real.compare(0, 9, "terminal ") == 0 && std::hypot(c.places[k].x - pl.x, c.places[k].z - pl.z) < 90.f;
    if (repetido) continue;
    float ex = 1, ez = 0, bd = 1e9f; // alinhado com a rua mais perto
    for (const RoadPiece &r : c.roadPieces) { const float d = std::hypot((r.ax + r.bx) * 0.5f - pl.x, (r.az + r.bz) * 0.5f - pl.z), L = std::hypot(r.bx - r.ax, r.bz - r.az); if (L > 4.f && d < bd) { bd = d; ex = (r.bx - r.ax) / L; ez = (r.bz - r.az) / L; } }
    bool feito = false;
    for (int mod : {6, 4}) for (float raio = 0; raio < 49.f && !feito; raio += 4.f) for (int a = 0; a < (raio > 0 ? 16 : 1) && !feito; ++a) for (int giro = 0; giro < 2 && !feito; ++giro) {
      const float x = pl.x + std::cos(float(a) * 0.3927f) * raio, z = pl.z + std::sin(float(a) * 0.3927f) * raio, ux = giro ? -ez : ex, uz = giro ? ex : ez, H = float(mod) * 2.5f;
      if (x < c.x0 + 20 || z < c.z0 + 20 || x > c.x0 + ChunkData::SIZE - 20 || z > c.z0 + ChunkData::SIZE - 20) continue;
      float lo = 1e9f, hi = -1e9f; bool livre = true;
      for (float u = -H - 1.f; u <= H + 1.01f && livre; u += 2.f) for (float v : {-3.4f, 0.f, 3.4f}) {
        const float px = x + ux * u - uz * v, pz = z + uz * u + ux * v, h = ter.height(px, pz);
        lo = std::min(lo, h); hi = std::max(hi, h);
        if (hi - lo > 1.8f || naPista(px, pz, 1.2f) || o.dentroPredio(px, pz)) { livre = false; break; }
      }
      if (!livre) continue;
      feito = true;
      TraceLog(LOG_INFO, "RJ: terminal de onibus: '%s' em %.0f, %.0f (%d modulos)", pl.nome.c_str(), double(x), double(z), mod);
      for (int k = 0; k < mod; ++k) {
        const float u = (float(k) + 0.5f) * 5.f - H, mx = x + ux * u, mz = z + uz * u;
        const auto chao = [&](float s) { float h = -1e9f; for (float v : {-2.4f, 0.f, 2.4f}) h = std::max(h, ter.height(mx + ux * s - uz * v, mz + uz * s + ux * v)); return h + 0.08f; };
        Cenario::terminalModulo(dupla(c), mx, mz, ux, uz, chao(-2.5f), chao(2.5f), hi + 3.3f, k % 2 == 0);
        c.troncos.push_back({mx, 0.2f, mz}); o.vazios.push_back({mx, 6.5f, mz});
        if (k % 2 == 0) c.pontosOnibus.push_back({mx - uz * 1.4f, mz + ux * 1.4f, std::atan2(-uz, ux)}); // gente esperando de frente para a pista
      }
    }
  }
}

// ---------------- calçadas com meio-fio, árvores e postes (depois de todos os prédios e ruas do bloco) ----------------
/** Casa em cima da calçada: em vez de sumir, a calçada fica com a largura que sobra até a parede (sem poste, árvore nem banco). */
void ChunkBuilder::calcadaEstreita(ChunkData &c, const Obra &o, std::size_t trecho, int lado, float t0, float t1) {
  const Obra::Calcada &s = o.calcadas[trecho];
  constexpr float MINIMA = 0.3f, PASSO = 0.1f, LARGURA = 2.4f, H = 0.26f; // H: o mesmo topo da calçada inteira
  const float dx = s.bx - s.ax, dz = s.bz - s.az, len = std::hypot(dx, dz), px = -dz / len * float(lado), pz = dx / len * float(lado), in = s.w * 0.5f;
  float vao = LARGURA;
  for (const float t : {t0, (t0 + t1) * 0.5f, t1}) for (float q = 0; q < vao; q += PASSO) if (o.dentroPredio(s.ax + dx * t + px * (in + q), s.az + dz * t + pz * (in + q))) vao = q;
  if (vao < MINIMA) return;
  const auto P = [&](float t, float off, float up) { const float x = s.ax + dx * t + px * off, z = s.az + dz * t + pz * off; return Vector3{x, ter.height(x, z) + up, z}; };
  const Vector3 a = P(t0, in, H), b = P(t1, in, H), f = P(t1, in + vao, H), d = P(t0, in + vao, H);
  c.roads.mat = Mat::CALCADA;
  if ((b.z - a.z) * (f.x - a.x) - (b.x - a.x) * (f.z - a.z) > 0) c.roads.quad(a, b, f, d, WHITE); else c.roads.quad(a, d, f, b, WHITE);
  c.props.mat = Mat::MEIO_FIO; c.props.param = 0;
  c.props.quadOut(P(t0, in, 0.08f), P(t1, in, 0.08f), b, a, WHITE, P((t0 + t1) * 0.5f, in + vao * 0.5f, H)); c.props.mat = Mat::LISO;
}

void ChunkBuilder::buildSidewalksAndTrees(ChunkData &c, Obra &o) {
  if (dom.ok) { // a área do Empório conta como prédio: árvore e poste não nascem no estacionamento
    Obra::Poly q{1e9f, 1e9f, -1e9f, -1e9f, {}};
    const float hx = DomCfg::W / 2 + DomCfg::LOT + 2, za = -DomCfg::D - 8, zb = DomCfg::SET - 7.f;
    const float cantos[4][2] = {{-hx, za}, {hx, za}, {hx, zb}, {-hx, zb}};
    for (const auto &k : cantos) {
      float wx, wz; dom.mundo(k[0], k[1], wx, wz);
      q.p.push_back({wx, wz}); q.x0 = std::min(q.x0, wx); q.z0 = std::min(q.z0, wz); q.x1 = std::max(q.x1, wx); q.z1 = std::max(q.z1, wz);
    }
    o.predios.push_back(std::move(q));
  }
  if (const Cava *cv = ter.cavado(); cv && !daCidade(c)) { // a pedreira também: nada nasce em cima da cava
    constexpr float H2 = Cava::MEIO + 3.f; Obra::Poly q{cv->x - H2, cv->z - H2, cv->x + H2, cv->z + H2, {}};
    q.p = {{cv->x - H2, cv->z - H2}, {cv->x + H2, cv->z - H2}, {cv->x + H2, cv->z + H2}, {cv->x - H2, cv->z + H2}}; q.terra = true; o.predios.push_back(std::move(q));
  }
  const auto naPista = [&](float x, float z, float pad) { return o.naPista(x, z, pad); }; // a calçada de uma rua não pode cobrir o asfalto de outra (esquinas)
  MeshData &W = c.roads;
  const float CW = 2.4f, H = 0.16f; // largura da calçada e altura do meio-fio
  const CityGenerator *const viagem = daCidade(c); const float maisArv = viagem ? viagem->receita().arvoresRua : 1.f, florida = viagem ? viagem->receita().florida : 0.f;
  int nArv = 0, nPoste = 0, viaPoste = -1, naFrente = 0;
  terminais(c, o, naPista);
  if (!viagem) vinhedos(c, o);
  float andouMob = 20.f; // metros de calçada desde o último banco, orelhão, hidrante…
  float andouMonte = 60.f; // idem, desde o último montinho de caixas e barris
  float andou = 1e9f; bool temUlt = false; Vector3 ultPoste{};
  std::uint64_t lote = 0;
  for (const Obra::Calcada &s : o.calcadas) {
    const float dx = s.bx - s.ax, dz = s.bz - s.az, len = std::hypot(dx, dz);
    if (len < 1.f) continue;
    const float ux = dx / len, uz = dz / len, px = -uz, pz = ux;
    const int steps = std::max(1, int(std::ceil(len / 4.f)));
    mobiliarNaPista(c, o, std::size_t(&s - o.calcadas.data()), naPista);
    for (int side = -1; side <= 1; side += 2) {
      const float in = s.w * 0.5f, out = in + CW;
      for (int k = 0; k < steps; ++k) {
        const float t0 = float(k) / steps, t1 = float(k + 1) / steps, tm = (t0 + t1) * 0.5f;
        const float cx = s.ax + dx * tm + px * side * (in + CW * 0.5f), cz = s.az + dz * tm + pz * side * (in + CW * 0.5f);
        { // esquina, canteiro entre pistas ou encostada no prédio: sem calçada (confere o meio e as duas bordas)
          const float ix = s.ax + dx * tm + px * side * (in + 0.3f), iz = s.az + dz * tm + pz * side * (in + 0.3f);
          const float ox = s.ax + dx * tm + px * side * (out + 0.6f), oz = s.az + dz * tm + pz * side * (out + 0.6f);
          if (naPista(cx, cz, 0.3f) || naPista(ix, iz, 0.f) || naPista(ox, oz, 0.f)) continue;
          if (o.dentroPredio(cx, cz)) { calcadaEstreita(c, o, std::size_t(&s - o.calcadas.data()), side, t0, t1); continue; }
        }
        auto P = [&](float t, float off, float up) { const float x = s.ax + dx * t + px * side * off, z = s.az + dz * t + pz * side * off; return Vector3{x, ter.height(x, z) + up, z}; };
        const Vector3 a = P(t0, in, 0.10f + H), b = P(t1, in, 0.10f + H), cc = P(t1, out, 0.10f + H), d = P(t0, out, 0.10f + H);
        W.mat = Mat::CALCADA;
        const float cy = (b.z - a.z) * (cc.x - a.x) - (b.x - a.x) * (cc.z - a.z);
        if (cy > 0) W.quad(a, b, cc, d, WHITE); else W.quad(a, d, cc, b, WHITE);
        // meio-fio: face vertical voltada para a rua
        c.props.mat = Mat::MEIO_FIO; c.props.param = 0; // só de perto: além de ~80 m é menos que um pixel
        const Vector3 a0 = P(t0, in, 0.08f), b0 = P(t1, in, 0.08f);
        const Vector3 ctrRua{s.ax + dx * tm, a.y, s.az + dz * tm};
        // a face aponta para o eixo da rua: quadOut a partir de um ponto do outro lado (centro da calçada)
        c.props.quadOut(a0, b0, b, a, WHITE, Vector3{cx, a.y, cz}); c.props.mat = Mat::LISO;
        (void)ctrRua;
        const std::uint64_t sd = std::uint64_t(std::int64_t(cx * 3)) * 73856093u ^ std::uint64_t(std::int64_t(cz * 3)) * 19349663u;
        const std::uint64_t sv = o.sem.sortear(sd); // o que muda com o mundo: árvore, lixeira, banco, montinho
        const float lx = px * float(side), lz = pz * float(side), passo = len / float(steps); // (lx,lz): da rua para o lote
        // parede a menos de 2,1 m da guia: só o poste; banco, hidrante, lixeira e árvore não deixariam passar
        bool apertada = false; for (const float q : {t0, tm, t1}) apertada = apertada || o.dentroPredio(s.ax + dx * q + lx * (in + 2.1f), s.az + dz * q + lz * (in + 2.1f));
        // poste de um lado só, a cada ~32 m, com os fios seguindo a rua
        bool posteAqui = false;
        if (s.via != viaPoste) { viaPoste = s.via; andou = 1e9f; temUlt = false; }
        if (side == ((s.via & 1) ? 1 : -1)) {
          andou += passo;
          if (andou > 32.f && nPoste < 700) {
            const float ax = s.ax + dx * tm + lx * (in + 0.35f), az = s.az + dz * tm + lz * (in + 0.35f), ay = ter.height(ax, az) + 0.25f;
            if (!o.dentroPredio(ax, az) && !naPista(ax, az, 0.1f) && !o.naEntrada(ax, az, 1.3f)) {
              c.troncos.push_back({ax, 0.2f, az});
              c.luzes.push_back(Cenario::poste(dupla(c), ax, ay, az, -lx, -lz));
              if (temUlt && std::hypot(ax - ultPoste.x, az - ultPoste.z) < 60.f) Cenario::fios(c.props, ultPoste, {ax, ay, az});
              ultPoste = {ax, ay, az}; temUlt = true; andou = 0; posteAqui = true; ++nPoste;
              if (!apertada && rnd(sv, 11) < 0.5f && !o.naEntrada(ax + ux * 0.8f, az + uz * 0.8f, 1.2f)) {
                if (Mobiliario::tem(Mobiliario::LIXEIRA)) colocarSolto(c, Mobiliario::LIXEIRA, ax + ux * 0.8f, ay, az + uz * 0.8f, lx, lz, false);
                else Cenario::lixeira(c.props, ax + ux * 0.8f, ay, az + uz * 0.8f);
              }
            }
          }
        }
        // ponto de ônibus nas avenidas (um a cada ~260 m de cada lado)
        bool pontoAqui = false;
        if (!apertada && s.avenida && passo > 3.f && rnd(sd, 12) < passo / 260.f && !posteAqui) {
          const float ax = s.ax + dx * tm + lx * (out - 0.95f), az = s.az + dz * tm + lz * (out - 0.95f), ay = ter.height(ax, az) + 0.26f;
          if (!o.dentroPredio(ax, az) && !naPista(ax, az, 0.8f) && !o.naEntrada(ax, az, 2.8f)) { Cenario::pontoOnibus(dupla(c), ax, ay, az, -lx, -lz); c.pontosOnibus.push_back({ax, az, std::atan2(-lx, -lz)}); pontoAqui = true; }
        }
        // banco, orelhão, hidrante, jardineira e bicicletário encostados no lote, de frente para a rua; mais nas avenidas
        bool mobAqui = false;
        andouMob += passo;
        if (!apertada && !posteAqui && !pontoAqui && passo > 3.f && andouMob > (s.avenida ? 40.f : 90.f) && rnd(sv, 21) < 0.45f) {
          const float r = rnd(sv, 22);
          const Mobiliario::Peca pc = r < (s.avenida ? 0.42f : 0.20f) ? Mobiliario::BANCO : r < 0.58f ? Mobiliario::JARDINEIRA : r < 0.74f ? Mobiliario::ORELHAO : r < 0.90f ? Mobiliario::HIDRANTE : Mobiliario::BICICLETARIO;
          const float recuo = pc == Mobiliario::HIDRANTE ? CW - 0.40f : 0.42f; // o hidrante fica junto à guia
          const float ax = s.ax + dx * tm + lx * (out - recuo), az = s.az + dz * tm + lz * (out - recuo), ay = ter.height(ax, az) + 0.10f + H;
          if (Mobiliario::tem(pc) && !o.dentroPredio(ax, az) && !naPista(ax, az, pc == Mobiliario::HIDRANTE ? 0.1f : 0.5f) && !o.naEntrada(ax, az, 1.9f)) {
            mobiliar(c, o, pc, ax, ay, az, -lx, -lz); mobAqui = true; andouMob = 0;
            if (pc == Mobiliario::BANCO) c.pontosOnibus.push_back({ax, az, std::atan2(-lx, -lz), true});
          }
        }
        // montinho encostado no lote: caixotes, tambores ou sobra de obra com cones (world/Objetos cuida da física)
        andouMonte += passo;
        if (!apertada && !posteAqui && !pontoAqui && !mobAqui && !s.avenida && passo > 3.f && andouMonte > 110.f && rnd(sv, 41) < 0.35f) {
          struct Item { Mobiliario::Peca p; float u, r, alto; };
          using namespace Mobiliario;
          static constexpr Item MONTES[4][4] = {{{CAIXA, -0.35f, 0.42f, 0}, {CAIXA, 0.30f, 0.44f, 0}, {CAIXA, -0.03f, 0.46f, 0.60f}, {CAIXA, 0.95f, 0.50f, 0}},
                                                {{CONE, -0.9f, 0.95f, 0}, {CONE, 0.0f, 1.0f, 0}, {CONE, 0.9f, 0.95f, 0}, {BARRIL, 0.2f, 0.42f, 0}},
                                                {{BARRIL, -0.4f, 0.42f, 0}, {BARRIL, 0.25f, 0.45f, 0}, {CAIXA, 0.95f, 0.45f, 0}, {CAIXA, 0.97f, 0.47f, 0.60f}},
                                                {{BARRIL_FOGO, -0.35f, 0.42f, 0}, {CAIXA, 0.40f, 0.44f, 0}, {CAIXA, 0.42f, 0.46f, 0.60f}, {CONE, -0.9f, 0.9f, 0}}};
          const float r = rnd(sv, 42); const Item *monte = MONTES[r < 0.38f ? 0 : r < 0.66f ? 1 : r < 0.86f ? 2 : 3];
          const auto ponto = [&](const Item &q) { return Vector2{s.ax + dx * tm + ux * q.u + lx * (out - q.r), s.az + dz * tm + uz * q.u + lz * (out - q.r)}; };
          bool cabe = true;
          for (int k = 0; k < 4; ++k) { const Vector2 q = ponto(monte[k]); cabe = cabe && tem(monte[k].p) && !o.dentroPredio(q.x, q.y) && !naPista(q.x, q.y, 0.5f) && !o.naEntrada(q.x, q.y, 2.2f); }
          if (cabe) {
            for (int k = 0; k < 4; ++k) {
              const Vector2 q = ponto(monte[k]); const float ay = ter.height(q.x, q.y) + 0.10f + H + monte[k].alto, g = (rnd(sv, 43 + k) - 0.5f) * 0.5f, cg = std::cos(g), sg = std::sin(g);
              if (monte[k].alto > 0) colocarSolto(c, monte[k].p, q.x, ay, q.y, -lx * cg - lz * sg, -lz * cg + lx * sg, true, monte[k].alto);
              else mobiliar(c, o, monte[k].p, q.x, ay, q.y, -lx * cg - lz * sg, -lz * cg + lx * sg);
            }
            mobAqui = true; andouMonte = 0;
          }
        }
        // árvore na beira da calçada (~1 a cada 14 m)
        if (!apertada && !posteAqui && !pontoAqui && !mobAqui && rnd(sv, 1) < passo / 14.f * 0.75f * maisArv * o.sem.verde(cx, cz) && nArv < 1600) {
          const float ax = s.ax + dx * tm + lx * (in + 0.55f), az = s.az + dz * tm + lz * (in + 0.55f);
          if (!o.dentroPredio(ax, az) && !naPista(ax, az, 0.4f) && !o.naEntrada(ax, az, 1.4f)) { c.troncos.push_back({ax, 0.3f, az}); Cenario::arvore(dupla(c), ax, ter.height(ax, az) + 0.25f, az, (0.75f + 0.45f * rnd(sv, 2)) * o.sem.porte(ax, az), rnd(sv, 31) < florida + o.sem.florada(ax, az) ? (std::floor(rnd(sv, 3) * 96.f) + 0.9f) / 97.f /* flor roxa: jacarandá */ : rnd(sv, 3), true); ++nArv; }
        }
        // frente do lote: muro, grade com mureta, portão, cerca-viva ou aberta com o carro na garagem
        if (s.avenida || passo < 2.f || pontoAqui) continue;
        const Obra::Poly *casa = nullptr; float recuo = 0;
        for (float r = 2.f; r <= 11.f && !casa; r += 1.5f) { casa = o.qualPredio(s.ax + dx * tm + lx * (out + r), s.az + dz * tm + lz * (out + r)); recuo = r; }
        if (!casa || !casa->casa) continue;
        const Vector3 fa = P(t0, out + 0.12f, 0.16f), fb = P(t1, out + 0.12f, 0.16f);
        if (naPista(fa.x, fa.z, 0.5f) || naPista(fb.x, fb.z, 0.5f) || o.dentroPredio(fa.x, fa.z) || o.dentroPredio(fb.x, fb.z)) continue;
        bool loja = false; // perto de lugar com nome a frente fica livre (porta, NPC, missão)
        for (const PlaceInfo &pl : c.places) if (std::fabs(pl.x - cx) < 22.f && std::fabs(pl.z - cz) < 22.f) { loja = true; break; }
        if (loja) continue;
        const std::uint64_t sc = std::uint64_t(std::int64_t(casa->x0 * 5)) * 2654435761u ^ std::uint64_t(std::int64_t(casa->z0 * 5)) * 40503u ^ std::uint64_t(side + 7); // o mesmo dono: a mesma frente
        const float fr = rnd(sc, 1); const int vez = lote == sc ? ++naFrente : (lote = sc, naFrente = 0);
        const Color cor = hex(HOUSE[hashU(sc + 3) % 10], 0.92f);
        if (vez == 1 && recuo >= 5.f && rnd(sc, 5) < 0.45f) { // entrada da garagem, com o carro
          static constexpr Color CORES[] = {{186, 188, 192, 255}, {38, 40, 44, 255}, {236, 236, 234, 255}, {148, 26, 28, 255}, {40, 68, 118, 255}, {112, 116, 120, 255}};
          const float ax = s.ax + dx * tm + lx * (out + 2.6f), az = s.az + dz * tm + lz * (out + 2.6f), cs = std::fabs(ter.height(ax + lx * 2, az + lz * 2) - ter.height(ax - lx * 2, az - lz * 2));
          if (cs < 0.35f) { Cenario::carro(dupla(c), ax, ter.height(ax, az) + 0.02f, az, std::atan2(lx, lz), CORES[hashU(sc + 9) % 6], rnd(sc, 6) < 0.35f); solido(o, ax, ter.height(ax, az), az, lx, lz, 0.9f, 2.1f, 1.3f); }
          continue;
        }
        if (fr > 0.74f) continue; // sem muro
        const Cenario::Frente tipo = vez == 0 ? Cenario::Frente::PORTAO : fr < 0.38f ? Cenario::Frente::MURO : fr < 0.62f ? Cenario::Frente::GRADE : Cenario::Frente::CERCA_VIVA;
        if (const float vao = std::hypot(fb.x - fa.x, fb.z - fa.z); tipo == Cenario::Frente::PORTAO && Mobiliario::tem(Mobiliario::PORTAO)) // a peça tem 1 m e estica até o vão, deitada na subida da rua
          Mobiliario::colocar(c.props, nullptr, Mobiliario::PORTAO, (fa.x + fb.x) * 0.5f, (fa.y + fb.y) * 0.5f, (fa.z + fb.z) * 0.5f, -lx, -lz, vao, 0.f,
                              (fb.y - fa.y) / std::max(vao, 0.1f) * ((fb.x - fa.x) * -lz + (fb.z - fa.z) * lx > 0 ? 1.f : -1.f));
        else Cenario::frente(tipo == Cenario::Frente::MURO || tipo == Cenario::Frente::CERCA_VIVA ? c.buildings : c.props, fa, fb, -lx, -lz, tipo, cor);
        { const float h = tipo == Cenario::Frente::CERCA_VIVA ? 1.1f : 1.9f; // colisão: um painel
          const float meia = tipo == Cenario::Frente::CERCA_VIVA ? 0.30f : 0.08f; // as duas faces do que é desenhado: com uma só, no meio, entrava-se meio corpo na folhagem
          for (const float e : {meia, -meia}) { const std::uint32_t kk = std::uint32_t(o.cv.size() / 3);
            for (const Vector3 &q : {Vector3{fa.x, fa.y - 0.4f, fa.z}, Vector3{fb.x, fb.y - 0.4f, fb.z}, Vector3{fb.x, fb.y + h, fb.z}, Vector3{fa.x, fa.y + h, fa.z}}) o.cv.insert(o.cv.end(), {q.x + lx * e, q.y, q.z + lz * e});
            o.ci.insert(o.ci.end(), {kk, kk + 1, kk + 2, kk, kk + 2, kk + 3, kk, kk + 2, kk + 1, kk, kk + 3, kk + 2}); } }
      }
    }
  }
  W.mat = Mat::LISO;
  for (const Vector3 &t : o.arvoresParque) {
    if (nArv >= 3200) break;
    constexpr float COPA = 2.4f; // a copa também não entra na parede
    bool ocupado = o.naEntrada(t.x, t.z, 1.6f);
    for (const Vector3 &v : o.vazios) ocupado |= std::hypot(t.x - v.x, t.z - v.z) < v.y;
    if (ocupado) continue;
    if (o.dentroPredio(t.x, t.z) || o.dentroPredio(t.x + COPA, t.z) || o.dentroPredio(t.x - COPA, t.z) || o.dentroPredio(t.x, t.z + COPA) || o.dentroPredio(t.x, t.z - COPA) || naPista(t.x, t.z, 1.5f) || o.naTerra(t.x, t.z, 0.6f)) continue;
    const std::uint64_t sd = o.sem.sortear(std::uint64_t(std::int64_t(t.x * 7)) * 83492791u ^ std::uint64_t(std::int64_t(t.z * 7)));
    c.troncos.push_back({t.x, 0.3f, t.z});
    Cenario::arvore(dupla(c), t.x, ter.height(t.x, t.z) + 0.05f, t.z, (0.85f + 0.6f * rnd(sd, 2)) * o.sem.porte(t.x, t.z), rnd(sd, 31) < o.sem.florada(t.x, t.z) ? (std::floor(rnd(sd, 3) * 96.f) + 0.9f) / 97.f : rnd(sd, 3), false);
    ++nArv;
  }
  if (!c.mata.empty()) { // mata da serra: na parte alta, árvores baixas a cada ~8 m; embaixo, mais altas e uma em cada cinco falta, com moitas entre uma e outra; a trilha e a estrada ficam livres
    constexpr float P = 8.f; const float mar = ter.origem(); constexpr float Q = ChunkData::SIZE / float(ChunkData::MATA);
    for (float gx = std::ceil(c.x0 / P) * P; gx < c.x0 + ChunkData::SIZE; gx += P) for (float gz = std::ceil(c.z0 / P) * P; gz < c.z0 + ChunkData::SIZE; gz += P) {
      const std::uint64_t sd = o.sem.sortear(std::uint64_t(std::int64_t(gx * 3)) * 83492791u ^ std::uint64_t(std::int64_t(gz * 3)));
      const float x = gx + rnd(sd, 1) * P * 0.9f, z = gz + rnd(sd, 2) * P * 0.9f;
      if (x >= c.x0 + ChunkData::SIZE || z >= c.z0 + ChunkData::SIZE) continue;
      const auto q = c.mata[std::size_t(std::min(ChunkData::MATA - 1, int((z - c.z0) / Q)) * ChunkData::MATA + std::min(ChunkData::MATA - 1, int((x - c.x0) / Q)))];
      if (q == ChunkData::SEM_MATA || o.dentroPredio(x, z) || naPista(x, z, 1.6f) || o.naTerra(x, z, 0.6f)) continue;
      bool clareira = false; for (const PlaceInfo &p : c.places) clareira |= std::hypot(p.x - x, p.z - z) < 9.f; // lugar com nome (o do vigia): chão livre em volta
      if (clareira) continue;
      const float y = ter.height(x, z);
      if (q == ChunkData::LAJEDO) { if (rnd(sd, 3) < 0.35f * o.sem.verde(x, z)) Cenario::pedra(dupla(c), x, y, z, 0.7f + 1.6f * rnd(sd, 4), rnd(sd, 5)); continue; }
      const bool alta = y + mar > ALT_ALTA + 50.f * (rnd(sd, 6) - 0.5f);
      for (int k = 0; k < 2; ++k) { // moitas
        const float mx = x + (rnd(sd, 7 + k * 20) - 0.5f) * 8.f, mz = z + (rnd(sd, 8 + k * 20) - 0.5f) * 8.f;
        if (mx >= c.x0 && mx < c.x0 + ChunkData::SIZE && mz >= c.z0 && mz < c.z0 + ChunkData::SIZE && !naPista(mx, mz, 1.6f)) Cenario::arbusto(dupla(c), mx, ter.height(mx, mz), mz, 0.6f + 1.1f * rnd(sd, 9 + k * 20), rnd(sd, 10 + k * 20));
      }
      if (!alta && rnd(sd, 11) < 0.2f * (2.f - o.sem.verde(x, z))) continue;
      c.arvoresMata.push_back({x, 0.35f, z});
      Cenario::arvoreMata(dupla(c), x, y, z, (0.78f + 0.5f * rnd(sd, 3)) * o.sem.porte(x, z), rnd(sd, 4), alta);
    }
  }
}

/** Pista, faixas de táxi e pátios do aeroporto: nenhuma árvore por cima nem ao alcance das asas. */
void ChunkBuilder::limparAerodromo(const ChunkData &c, const MVT::Layer &L, int z, int tx, int ty, Obra &o) {
  std::vector<MVT::Ring> g; std::vector<Vector3> pts;
  const auto vazio = [&](float x, float zz, float raio) { if (x > c.x0 - raio && x < c.x0 + ChunkData::SIZE + raio && zz > c.z0 - raio && zz < c.z0 + ChunkData::SIZE + raio) o.vazios.push_back({x, raio, zz}); };
  for (const MVT::Feature &f : L.features) {
    const MVT::Value *k = L.prop(f, "class"); if (!k || k->kind != MVT::Value::STR) continue;
    const bool patio = k->s == "apron" && f.type == 3; const float raio = k->s == "runway" ? 46.f : k->s == "taxiway" ? 17.f : 24.f; if (!patio && ((k->s != "runway" && k->s != "taxiway") || f.type != 2)) continue;
    MVT::geometry(f, g);
    for (const MVT::Ring &r : g) {
      toLocal(r, L.extent, z, tx, ty, pts); const std::size_t n = pts.size(); if (n < 2) continue;
      for (std::size_t i = 0; i + 1 < n; ++i) { const Vector3 a = pts[i], b = pts[i + 1]; const int m = std::max(1, int(std::hypot(b.x - a.x, b.z - a.z) / (raio * 0.6f))); for (int q = 0; q <= m; ++q) { const float t = float(q) / float(m); vazio(a.x + (b.x - a.x) * t, a.z + (b.z - a.z) * t, raio); } }
      if (!patio || n < 4) continue;
      float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f; for (const Vector3 &p : pts) { x0 = std::min(x0, p.x); x1 = std::max(x1, p.x); z0 = std::min(z0, p.z); z1 = std::max(z1, p.z); }
      for (float x = x0; x <= x1; x += 24.f) for (float zz = z0; zz <= z1; zz += 24.f) { bool d = false; for (std::size_t i = 0, j = n - 1; i < n; j = i++) if ((pts[i].z > zz) != (pts[j].z > zz) && x < (pts[j].x - pts[i].x) * (zz - pts[i].z) / (pts[j].z - pts[i].z) + pts[i].x) d = !d; if (d) vazio(x, zz, 20.f); }
    }
  }
}

// ---------------- parques e água: polígono triangulado e subdividido para acompanhar o relevo ----------------
void ChunkBuilder::lerLagos(float x0, float z0, float x1, float z1) {
  struct Pedaco { int tx, ty; Lagos::Contorno c; std::string id; bool cortado[4] = {}; float area = 0; }; // cortado: em que lados do ladrilho ele continua
  const auto texto = [](const MVT::Value *v) { return v && v->kind == MVT::Value::STR ? v->s : std::string(); };
  const auto ler = [&](int tx, int ty, std::vector<Pedaco> &out, const std::string *so) { // falso = ladrilho não veio
    const TileP t = tile(pmBase, "a", 13, tx, ty); if (!t) return false;
    const MVT::Layer *L = t->layer("water"); if (!L) return true;
    std::vector<MVT::Ring> rings; std::vector<Vector3> pts; const int E = int(L->extent);
    for (const MVT::Feature &f : L->features) {
      if (f.type != 3) continue;
      const std::string id = texto(L->prop(f, "id")), k = texto(L->prop(f, "class")) + "/" + texto(L->prop(f, "subtype"));
      if ((so && id != *so) || k.find("fountain") != std::string::npos) continue;
      MVT::geometry(f, rings);
      for (MVT::Ring &r : rings) {
        if (r.size() < 4 || MVT::ringArea(r) <= 0) continue;
        toLocal(r, L->extent, 13, tx, ty, pts); Pedaco q; q.tx = tx; q.ty = ty; q.id = id; float volta = 0, area = 0;
        for (std::size_t i = 0; i + 1 < pts.size(); ++i) {
          const MVT::Point a = r[i], b = r[i + 1]; const int lado = a.x == b.x && a.x < 0 ? 0 : a.x == b.x && a.x > E ? 1 : a.y == b.y && a.y < 0 ? 2 : a.y == b.y && a.y > E ? 3 : -1;
          if (lado >= 0) q.cortado[lado] = true;
          q.c.p.push_back({pts[i].x, pts[i].z}); q.c.corte.push_back(lado >= 0); volta += std::hypot(pts[i + 1].x - pts[i].x, pts[i + 1].z - pts[i].z); area += (pts[i].x * pts[i + 1].z - pts[i + 1].x * pts[i].z) * 0.5f;
        }
        q.area = std::fabs(area); q.c.piscina = k.find("pool") != std::string::npos;
        if (q.area < (q.c.piscina ? 24.f : 60.f)) continue;
        // rio (pelo tipo ou pela forma comprida) acompanha o relevo; lago, represa e lagoa ficam num nível só
        q.c.plano = !q.c.piscina && q.area > 150.f && k.find("river") == std::string::npos && k.find("stream") == std::string::npos && k.find("canal") == std::string::npos && volta * volta / q.area < 160.f;
        out.push_back(std::move(q));
      }
    }
    return true;
  };
  std::lock_guard<std::mutex> trava(lagosM);
  paraCadaTile(x0, z0, x1, z1, 13, [&](int tx, int ty) {
    const std::int64_t chave = (std::int64_t(tx) << 32) | std::uint32_t(ty); if (lagosLidos.count(chave)) return;
    std::vector<Pedaco> todos; if (!ler(tx, ty, todos, nullptr)) return; // sem rede: fica para o próximo bloco
    std::vector<Lagos::Contorno> prontos;
    for (Pedaco &q : todos) {
      if (q.c.plano) { // o nível sai do lago inteiro, também do que passa para o ladrilho vizinho: os dois lados têm de dar o mesmo número
        std::vector<Pedaco> partes{q}; std::set<std::pair<int, int>> vistos{{tx, ty}};
        for (std::size_t i = 0; i < partes.size() && partes.size() < 24; ++i) for (int lado = 0; lado < 4 && !q.id.empty(); ++lado) if (partes[i].cortado[lado]) {
          const int vx = partes[i].tx + (lado == 1) - (lado == 0), vy = partes[i].ty + (lado == 3) - (lado == 2); if (vistos.insert({vx, vy}).second) { std::vector<Pedaco> v; ler(vx, vy, v, &q.id); partes.insert(partes.end(), std::make_move_iterator(v.begin()), std::make_move_iterator(v.end())); } }
        std::vector<float> hs;
        for (const Pedaco &p : partes) {
          float a0 = 1e9f, a1 = -1e9f, b0 = 1e9f, b1 = -1e9f; for (const Vector2 &v : p.c.p) { a0 = std::min(a0, v.x); a1 = std::max(a1, v.x); b0 = std::min(b0, v.y); b1 = std::max(b1, v.y); }
          if (!ter.ensure(a0 - 20, b0 - 20, a1 + 20, b1 + 20)) { hs.clear(); break; }
          const float passo = std::clamp(std::sqrt(p.area) / 24.f, 4.f, 40.f);
          for (float x = std::ceil(a0 / passo) * passo; x < a1; x += passo) for (float z = std::ceil(b0 / passo) * passo; z < b1; z += passo) {
            bool in = false; for (std::size_t i = 0, n = p.c.p.size(), j = n - 1; i < n; j = i++) { const Vector2 &a = p.c.p[i], &b = p.c.p[j]; if ((a.y > z) != (b.y > z) && x < (b.x - a.x) * (z - a.y) / (b.y - a.y) + a.x) in = !in; }
            if (in) hs.push_back(ter.heightNatural(x, z));
          }
        }
        if (hs.empty()) q.c.plano = false; // sem relevo para medir: acompanha o terreno, como antes
        else { std::sort(hs.begin(), hs.end()); q.c.nivel = hs[hs.size() * 3 / 10]; }
      }
      prontos.push_back(std::move(q.c));
    }
    const double t0 = GetTime(); ter.lagos.juntar(prontos); lagosLidos.insert(chave);
    int planos = 0, piscinas = 0; for (const auto &q : prontos) { planos += q.plano; piscinas += q.piscina; }
    TraceLog(LOG_INFO, "RJ: agua do ladrilho %d,%d: %d lagos nivelados, %d piscinas, %d no total, %.0f ms", tx, ty, planos, piscinas, int(prontos.size()), (GetTime() - t0) * 1000);
  });
}

void ChunkBuilder::buildAreas(ChunkData &c, const MVT::Layer &L, int z, int tx, int ty, bool water, Obra &o) {
  std::vector<MVT::Ring> rings; std::vector<Vector3> pts; std::vector<Tri::P> poly; std::vector<std::uint32_t> tris;
  const float x1 = c.x0 + ChunkData::SIZE, z1 = c.z0 + ChunkData::SIZE;
  const Color col = water ? WATER : PARK; const CityGenerator *const viagem = daCidade(c);
  const float lift = water ? 0.06f : 0.05f;
  struct T3 { Tri::P a, b, c; };
  std::vector<T3> stack;
  std::vector<const Obra::Poly *> abertos; for (const Obra::Poly &q : o.predios) if (q.aberto) abertos.push_back(&q);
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
      if (cemiterio && !viagem && std::fabs(Tri::area(poly)) > 900.f) { // o bloco do centro monta os túmulos
        const Vector2 meio = Escombros::pontoDentro(poly);
        if (meio.x >= c.x0 && meio.x < x1 && meio.y >= c.z0 && meio.y < z1) {
          CampoSanto cs; const std::size_t v0 = c.props.verts();
          if (Jazigos::montar(poly, [&](float x, float z) { return !o.dentroPredio(x, z) && !o.naPista(x, z, 1.2f); }, [&](float x, float z) { return ter.height(x, z); }, c.props, o.cv, o.ci, cs)) { c.campos.push_back(cs); o.vazios.push_back({cs.x, 14.f, cs.z}); }
          anexarDesde(c.propsLonge, c.props, v0);
        }
      }
      // ---- parque vivo (world/Parques): área verde grande perto do Empório, montada pelo bloco onde fica o centro ----
      if (!water && !mata && parques && (dom.ok || viagem) && pts.size() >= 3 && !cemiterio) {
        float pcx = 0, pcz = 0; for (const Vector3 &p : pts) { pcx += p.x; pcz += p.z; }
        pcx /= float(pts.size()); pcz /= float(pts.size());
        const float areaP = std::fabs(Tri::area(poly));
        if (areaP >= parques->areaMin && (viagem || std::hypot(pcx - dom.regX, pcz - dom.regZ) < parques->raioMax())) {
          const bool meu = pcx >= c.x0 && pcx < x1 && pcz >= c.z0 && pcz < z1; // só o bloco do centro monta o parque; os vizinhos só precisam saber onde fica a estufa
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
          const auto reservar = [&](const ParqueInfo &q) { if (q.temEstufa) { o.vazios.push_back({q.pracaX, 11.f, q.pracaZ}); for (float a : {-6.f, 0.f, 6.f}) o.vazios.push_back({q.estufaX + a, 7.f, q.estufaZ}); } };
          if (!meu) {
            if (esp >= 0 && parques->especiais[std::size_t(esp)].estufa) { MeshData fora; std::vector<float> v0; std::vector<std::uint32_t> i0; if (ParqueGeo::montar(*parques, ter, pts, esp, std::uint32_t(pcx * 7 + pcz * 13), [&](float x, float z) { return !o.dentroPredio(x, z); }, fora, v0, i0, pinfo)) reservar(pinfo); }
            esp = -2;
          }
          const std::size_t vProps = c.props.verts();
          const std::size_t cv0 = o.cv.size(), ci0 = o.ci.size();
          const float raioP = esp >= 0 && parques->especiais[std::size_t(esp)].raio > 0 ? parques->especiais[std::size_t(esp)].raio : parques->raio;
          if (esp != -2 && (viagem || std::hypot(pcx - dom.regX, pcz - dom.regZ) < raioP) && ParqueGeo::montar(*parques, ter, pts, esp, std::uint32_t(pcx * 7 + pcz * 13), [&](float x, float z) { return !o.dentroPredio(x, z); }, c.props, o.cv, o.ci, pinfo)) {
            reservar(pinfo);
            if (pinfo.nome.empty()) pinfo.nome = nomeA;
            anexarDesde(c.propsLonge, c.props, vProps); // quadra, coreto e bancos também aparecem de longe
            c.parques.push_back(std::move(pinfo));
          } else { o.cv.resize(cv0); o.ci.resize(ci0); }
        }
      }
      if (viagem) { float ax0 = 1e9f, ax1 = -1e9f, az0 = 1e9f, az1 = -1e9f; for (const Tri::P &p : poly) { ax0 = std::min(ax0, p.x); ax1 = std::max(ax1, p.x); az0 = std::min(az0, p.z); az1 = std::max(az1, p.z); } if (ax1 < c.x0 || ax0 > x1 || az1 < c.z0 || az0 > z1) continue; }
      if (water && !viagem) { Obra::Poly q{1e9f, 1e9f, -1e9f, -1e9f, poly}; for (const Tri::P &p : poly) { q.x0 = std::min(q.x0, p.x); q.z0 = std::min(q.z0, p.z); q.x1 = std::max(q.x1, p.x); q.z1 = std::max(q.z1, p.z); } o.lagos.push_back(std::move(q)); }
      if (water && std::fabs(Tri::area(poly)) > 700.f) { const MVT::Value *cl = L.prop(f, "class"); const std::string k = cl && cl->kind == MVT::Value::STR ? cl->s : ""; const Obra::Poly *q = o.lagos.empty() ? nullptr : &o.lagos.back();
        if (!viagem && q && k.find("pool") == std::string::npos && k.find("fountain") == std::string::npos && q->x1 > c.x0 && q->x0 < x1 && q->z1 > c.z0 && q->z0 < z1) { std::vector<Vector2> v; v.reserve(poly.size()); for (const Tri::P &p : poly) v.push_back({p.x, p.z}); c.lagos.push_back(std::move(v)); } }
      tris.clear();
      if (!Tri::earcut(poly, tris)) continue;
      if (!water) { Obra::Poly q{1e9f, 1e9f, -1e9f, -1e9f, poly}; for (const Tri::P &p : poly) { q.x0 = std::min(q.x0, p.x); q.z0 = std::min(q.z0, p.z); q.x1 = std::max(q.x1, p.x); q.z1 = std::max(q.z1, p.z); } if (q.x1 > c.x0 && q.x0 < x1 && q.z1 > c.z0 && q.z0 < z1) o.gramados.push_back(std::move(q)); }
      for (std::size_t i = 0; i + 2 < tris.size(); i += 3) {
        stack.push_back({poly[tris[i]], poly[tris[i + 1]], poly[tris[i + 2]]});
        while (!stack.empty()) { // divide em 4 até os lados terem no máximo 30 m
          const T3 t = stack.back(); stack.pop_back();
          const float mx = (t.a.x + t.b.x + t.c.x) / 3, mz = (t.a.z + t.b.z + t.c.z) / 3;
          if (viagem && (std::max({t.a.x, t.b.x, t.c.x}) < c.x0 || std::min({t.a.x, t.b.x, t.c.x}) > x1 || std::max({t.a.z, t.b.z, t.c.z}) < c.z0 || std::min({t.a.z, t.b.z, t.c.z}) > z1)) continue; // lago enorme: só o que toca o bloco
          auto d2 = [](Tri::P u, Tri::P v) { return (u.x - v.x) * (u.x - v.x) + (u.z - v.z) * (u.z - v.z); };
          float lado2 = cemiterio && !viagem ? 64.f : 900.f; // cemitério: 8 m, para a grama acompanhar o chão onde as pessoas pisam
          if (!abertos.empty()) { // junto de um prédio aberto: triângulos pequenos, e nenhum por cima do piso do salão
            const float ax0 = std::min({t.a.x, t.b.x, t.c.x}), ax1 = std::max({t.a.x, t.b.x, t.c.x}), az0 = std::min({t.a.z, t.b.z, t.c.z}), az1 = std::max({t.a.z, t.b.z, t.c.z});
            for (const Obra::Poly *q : abertos) if (ax1 > q->x0 && ax0 < q->x1 && az1 > q->z0 && az0 < q->z1) lado2 = 16.f;
          }
          const float maior2 = std::max({d2(t.a, t.b), d2(t.b, t.c), d2(t.c, t.a)});
          if (lado2 > 49.f && maior2 > 49.f && o.naPista(mx, mz, std::sqrt(maior2) * 0.6f)) lado2 = 49.f; // perto de rua: pedaços de até 7 m
          if (water && !viagem && maior2 > 36.f && std::fabs(ter.lagos.margem(mx, mz)) < 6.f) lado2 = std::min(lado2, 36.f); // espuma e raso da margem
          if (!viagem && lado2 > 100.f && maior2 > 100.f && ((water && ter.lagos.margem(mx, mz) < 30.f) || (!o.lagos.empty() && (o.naAgua(mx, mz) || o.naAgua(t.a.x, t.a.z) || o.naAgua(t.b.x, t.b.z) || o.naAgua(t.c.x, t.c.z))))) lado2 = 100.f; // água e margem: até 10 m, acompanha o relevo
          const Cava *cv = viagem ? nullptr : ter.cavado(); const float raioT = std::sqrt(maior2); // a pedreira abre um vão nas áreas verdes: triângulo pequeno na beira, nenhum por cima
          if (cv && cv->dentro(mx, mz) > -raioT) lado2 = std::min(lado2, 30.f);
          if (maior2 > lado2) {
            const Tri::P ab{(t.a.x + t.b.x) / 2, (t.a.z + t.b.z) / 2}, bc{(t.b.x + t.c.x) / 2, (t.b.z + t.c.z) / 2}, ca{(t.c.x + t.a.x) / 2, (t.c.z + t.a.z) / 2};
            stack.push_back({t.a, ab, ca}); stack.push_back({ab, t.b, bc}); stack.push_back({ca, bc, t.c}); stack.push_back({ab, bc, ca});
            continue;
          }
          if (mx < c.x0 || mx >= x1 || mz < c.z0 || mz >= z1) continue;
          if (cv && std::max({cv->dentro(t.a.x, t.a.z), cv->dentro(t.b.x, t.b.z), cv->dentro(t.c.x, t.c.z)}) > 2.f) continue;
          if (lado2 < 900.f && o.dentroPredio(t.a.x, t.a.z) && o.dentroPredio(t.b.x, t.b.z) && o.dentroPredio(t.c.x, t.c.z)) continue;
          const bool ra = o.naPista(t.a.x, t.a.z, 0.2f), rb = o.naPista(t.b.x, t.b.z, 0.2f), rc = o.naPista(t.c.x, t.c.z, 0.2f);
          if (!water && ra && rb && rc && o.naPista(mx, mz, 0.f)) continue; // inteiro debaixo do asfalto
          const auto fundo = [&](Tri::P q) { return !water && !o.lagos.empty() && o.naAgua(q.x, q.z); };
          const bool la = fundo(t.a), lb = fundo(t.b), lc = fundo(t.c); if (la && lb && lc) continue; // grama debaixo do lago
          const auto alto = [&](Tri::P q, bool rua) { return Vector3{q.x, ter.height(q.x, q.z) + (rua ? lift - Obra::VALA : fundo(q) ? lift - (ter.lagos.leito(q.x, q.z) > 0 ? ter.lagos.leito(q.x, q.z) : Obra::LEITO) : lift), q.z}; };
          const Vector3 A = alto(t.a, ra), B = alto(t.b, rb), C = alto(t.c, rc);
          if (bool corta = false; !o.platos.empty() && !water) { // piso do shopping e do pátio: a grama sai dali
            for (const auto &pl : o.platos) corta |= pl.dentro(mx, mz, raioT); if (!corta) c.areas.tri(A, C, B, col);
            else { std::vector<std::array<Vector3, 3>> resta{{A, C, B}}, novo; for (const auto &pl : o.platos) { novo.clear(); for (const auto &r : resta) foraDoPlato(pl, r[0], r[1], r[2], [&](Vector3 x, Vector3 y, Vector3 zz) { novo.push_back({x, y, zz}); }); resta.swap(novo); }
              for (const auto &r : resta) if (Vector3LengthSqr(Vector3CrossProduct(Vector3Subtract(r[1], r[0]), Vector3Subtract(r[2], r[0]))) > 1e-6f) c.areas.tri(r[0], r[1], r[2], col); }
          } else if (water) { // o parâmetro do vértice leva a distância da margem até o shader (render/Agua): 1 + m/12
            const auto n0 = c.areas.inf.size(); c.areas.tri(A, C, B, col); int k = 0;
            for (const Vector3 &v : {A, C, B}) c.areas.inf[n0 + std::size_t(k++) * 2 + 1] = 1.f + (viagem ? 1.f : std::clamp(ter.lagos.margem(v.x, v.z), 0.f, 24.f) / 12.f);
          } else if (const int n = mata ? 1 : std::clamp(int(std::ceil(std::sqrt(maior2) / 5.f)), 1, 6); n > 1) { // gramado: até 5 m, para acompanhar o relevo e não cobrir a pista do parque (as árvores continuam sorteadas pelo triângulo grande)
            const auto no = [&](int i, int j) { const float u = float(i) / float(n), v = float(j) / float(n); const Tri::P q{t.a.x + (t.b.x - t.a.x) * u + (t.c.x - t.a.x) * v, t.a.z + (t.b.z - t.a.z) * u + (t.c.z - t.a.z) * v}; return alto(q, o.naPista(q.x, q.z, 0.2f)); };
            for (int i = 0; i < n; ++i) for (int j = 0; i + j < n; ++j) { c.areas.tri(no(i, j), no(i, j + 1), no(i + 1, j), col); if (i + j + 1 < n) c.areas.tri(no(i + 1, j), no(i, j + 1), no(i + 1, j + 1), col); }
          } else c.areas.tri(A, C, B, col); // anti-horário → invertido = para cima
          if (!water) { // árvores espalhadas: ~1 a cada 220 m² (mata: 1 a cada 60 m²)
            const float ar = std::fabs((t.b.x - t.a.x) * (t.c.z - t.a.z) - (t.c.x - t.a.x) * (t.b.z - t.a.z)) * 0.5f;
            const std::uint64_t sd = o.sem.sortear(std::uint64_t(std::int64_t(mx * 5)) * 2654435761u ^ std::uint64_t(std::int64_t(mz * 5)));
            const float esperado = ar / (mata ? 60.f : 220.f) * o.sem.verde(mx, mz);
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
    const bool viagem = daCidade(c) != nullptr; int lugar = guia && !viagem ? guia->match(nm->s) : -1; // cidade gerada: os nomes já são os dela
    if (lugar >= 0) { // faixa de distância do Centro (homônimos com endereço errado ficam de fora)
      const auto &Lg = guia->lugares[std::size_t(lugar)];
      const float dc = std::hypot(x - cxJ, zz - czJ) / 1000.f;
      if ((Lg.raioKm > 0 && dc > Lg.raioKm) || (Lg.raioMinKm > 0 && dc < Lg.raioMinKm)) lugar = -1;
    }
    const MVT::Value *cat = L.prop(f, "basic_category");
    if (double lo, la; lugar >= 0 && guia->lugares[std::size_t(lugar)].osmWay && PlacesIndex::doOsm(guia->lugares[std::size_t(lugar)].osmWay, false, lo, la)) continue; // o mapa marca no ponto errado: vai no certo (build)
    std::string categoria = cat && cat->kind == MVT::Value::STR ? cat->s : std::string(), real = Guia::semAcento(nm->s);
    std::string placa = lugar >= 0 ? guia->lugares[std::size_t(lugar)].nome : nomes && !viagem ? nomes->ficticio(real, nm->s, categoria) : nm->s;
    c.places.push_back({x, zz, lugar, std::move(placa), std::move(categoria), false, std::move(real)});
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

bool ChunkBuilder::acharPedreira(Cava &sai) {
  constexpr int R0 = 11, R1 = 16; /* blocos: de 9 a 13 km do início, longe da cidade e do aeroporto (pedido do dono) */ constexpr float S = ChunkData::SIZE, LONGE_CASA = 110.f, LONGE_RUA = 76.f, PERTO_RUA = 190.f, DESNIVEL = 13.f;
  struct B { int cx, cz; float d; }; std::vector<B> ordem;
  for (int a = -R1; a <= R1; ++a) for (int b = -R1; b <= R1; ++b) if (const float d = std::hypot(float(a) + 0.5f, float(b) + 0.5f); d >= float(R0) && d <= float(R1)) ordem.push_back({a, b, d});
  std::sort(ordem.begin(), ordem.end(), [](const B &p, const B &q) { return p.d < q.d; });
  std::vector<MVT::Ring> rings; std::vector<Vector3> pts;
  for (const B &q : ordem) {
    ChunkData c; c.x0 = float(q.cx) * S; c.z0 = float(q.cz) * S; Obra o;
    if (!ter.ensure(c.x0, c.z0, c.x0 + S, c.z0 + S)) return false; // sem rede: fica para a próxima vez
    int nTiles = 0;
    paraCadaTile(c.x0, c.z0, c.x0 + S, c.z0 + S, 14, [&](int tx, int ty) { if (TileP t = tile(pmTrans, "t", 14, tx, ty)) { ++nTiles; if (const MVT::Layer *L = t->layer("segment")) buildRoads(c, *L, 14, tx, ty, o); } });
    float km = 0; for (const RoadPiece &r : o.pistas) km += std::hypot(r.bx - r.ax, r.bz - r.az) * 0.001f;
    if (!nTiles || km < 0.3f || km > 6.5f) continue; // sem rua não se chega lá; com muita, é cidade
    std::vector<Vector2> casas; std::vector<std::vector<Vector2>> areas;
    paraCadaTile(c.x0, c.z0, c.x0 + S, c.z0 + S, 14, [&](int tx, int ty) {
      TileP t = tile(pmBuild, "b", 14, tx, ty); const MVT::Layer *L = t ? t->layer("building") : nullptr; if (!L) return;
      for (const MVT::Feature &f : L->features) { MVT::geometry(f, rings); if (rings.empty() || rings[0].empty()) continue; toLocal(rings[0], L->extent, 14, tx, ty, pts); casas.push_back({pts[0].x, pts[0].z}); }
    });
    paraCadaTile(c.x0, c.z0, c.x0 + S, c.z0 + S, 13, [&](int tx, int ty) {
      TileP t = tile(pmBase, "a", 13, tx, ty); if (!t) return;
      for (const char *nome : {"water", "land_use", "land"}) if (const MVT::Layer *L = t->layer(nome)) for (const MVT::Feature &f : L->features) {
        const MVT::Value *cl = L->prop(f, "class"), *sb = L->prop(f, "subtype"); const std::string k = (cl && cl->kind == MVT::Value::STR ? cl->s : "") + (sb && sb->kind == MVT::Value::STR ? " " + sb->s : "");
        if (nome[0] == 'l' && (k.find("farm") != std::string::npos || k.find("grass") != std::string::npos || k.find("meadow") != std::string::npos || k.find("scrub") != std::string::npos || k.find("shrub") != std::string::npos || k.find("land land") != std::string::npos)) continue; // campo aberto serve
        MVT::geometry(f, rings);
        for (const MVT::Ring &r : rings) { if (r.size() < 2) continue; toLocal(r, L->extent, 13, tx, ty, pts); std::vector<Vector2> a; a.push_back({f.type == 3 ? 1.f : 0.f, 0}); for (const Vector3 &p : pts) a.push_back({p.x, p.z}); areas.push_back(std::move(a)); }
      }
    });
    const auto ocupada = [&](float x, float z) { // alguma área com dono encosta no terreno?
      for (const auto &a : areas) {
        bool in = false; for (std::size_t i = 1; i < a.size(); ++i) {
          if (std::fabs(a[i].x - x) < 62.f && std::fabs(a[i].y - z) < 62.f) return true;
          const std::size_t j = i == 1 ? a.size() - 1 : i - 1; if ((a[i].y > z) != (a[j].y > z) && x < (a[j].x - a[i].x) * (z - a[i].y) / (a[j].y - a[i].y) + a[i].x) in = !in;
        }
        if (in && a[0].x > 0) return true;
      }
      return false;
    };
    float melhor = 1e9f; Cava m;
    for (float x = c.x0 + 64.f; x <= c.x0 + S - 64.f; x += 24.f) for (float z = c.z0 + 64.f; z <= c.z0 + S - 64.f; z += 24.f) {
      float rua = 1e9f, rx = 0, rz = 0;
      for (const RoadPiece &r : o.pistas) { const float vx = r.bx - r.ax, vz = r.bz - r.az, u = std::clamp(((x - r.ax) * vx + (z - r.az) * vz) / std::max(1e-3f, vx * vx + vz * vz), 0.f, 1.f), px = r.ax + vx * u, pz = r.az + vz * u, d = std::hypot(px - x, pz - z); if (d < rua) { rua = d; rx = px; rz = pz; } }
      if (rua < LONGE_RUA || rua > PERTO_RUA || rua >= melhor) continue;
      if (std::any_of(casas.begin(), casas.end(), [&](const Vector2 &p) { return std::hypot(p.x - x, p.y - z) < LONGE_CASA; }) || ocupada(x, z)) continue;
      float lo = 1e9f, hi = -1e9f; for (int a = -2; a <= 2; ++a) for (int b = -2; b <= 2; ++b) { const float h = ter.heightNatural(x + float(a) * 24.f, z + float(b) * 24.f); lo = std::min(lo, h); hi = std::max(hi, h); }
      if (hi - lo > DESNIVEL || hi + ter.origem() > ALT_MATA - 20.f) continue;
      const bool noX = std::fabs(rx - x) > std::fabs(rz - z); melhor = rua; m = {true, x, z, ter.heightNatural(x, z) - 9.f, noX ? (rx > x ? 1.f : -1.f) : 0.f, noX ? 0.f : (rz > z ? 1.f : -1.f)};
    }
    if (!m.ok) continue;
    sai = m; TraceLog(LOG_INFO, "RJ: pedreira (lugar ficticio): campo vazio a %.1f km do inicio, rua a %.0f m", std::hypot(double(m.x), double(m.z)) * 0.001, double(melhor)); return true;
  }
  TraceLog(LOG_WARNING, "RJ: pedreira: nenhum campo vazio serviu"); return false;
}

void ChunkBuilder::prebaixar(float x0, float z0, float x1, float z1, int camada) {
  if (const CityGenerator *g = cidade.load(); g && g->dentro((x0 + x1) * 0.5f, (z0 + z1) * 0.5f)) return; // cidade gerada: nada a baixar
  std::vector<std::uint8_t> bytes; // só baixa para o cache em disco (sem decodificar): a montagem lê de lá depois
  switch (camada) {
  case 0: ter.ensure(x0, z0, x1, z1); break;
  case 1: paraCadaTile(x0, z0, x1, z1, 14, [&](int tx, int ty) { pmPlaces.tile(14, tx, ty, bytes); }); break;
  case 2: paraCadaTile(x0, z0, x1, z1, 14, [&](int tx, int ty) { pmBuild.tile(14, tx, ty, bytes); }); break;
  case 3: paraCadaTile(x0, z0, x1, z1, 14, [&](int tx, int ty) { pmTrans.tile(14, tx, ty, bytes); }); break;
  default: paraCadaTile(x0, z0, x1, z1, 13, [&](int tx, int ty) { pmBase.tile(13, tx, ty, bytes); }); break;
  }
}

/** Beira da água de uma cidade gerada: mureta baixa (a vista fica livre) com uma barreira mais alta que não se vê. Onde uma avenida cruza a água, a
 *  mureta abre e continua dos dois lados da pista: a ponte. */
void ChunkBuilder::margemDaAgua(ChunkData &c, const CityGenerator &g, Obra &o) {
  constexpr float PASSEIO = 2.9f; // m do asfalto até o parapeito da ponte
  MeshData &M = c.props; const Color pedra{176, 172, 162, 255}, topo{204, 200, 190, 255}; M.mat = Mat::LISO; M.param = 0;
  const auto mureta = [&](float x, float z, float ux, float uz, float len) {
    if (x < c.x0 || x >= c.x0 + ChunkData::SIZE || z < c.z0 || z >= c.z0 + ChunkData::SIZE) return;
    const float y = ter.height(x, z); solido(o, x, y, z, ux, uz, 0.25f, len * 0.5f + 0.1f, 2.6f);
    const auto V = [&](float a2, float b2, float h) { return Vector3{x + ux * a2 - uz * b2, y + h, z + uz * a2 + ux * b2}; }; const float e = len * 0.5f + 0.02f; const Vector3 dentro{x, y + 0.3f, z};
    M.quadOut(V(-e, 0.22f, -0.3f), V(e, 0.22f, -0.3f), V(e, 0.22f, 0.62f), V(-e, 0.22f, 0.62f), pedra, dentro); M.quadOut(V(-e, -0.22f, -0.3f), V(e, -0.22f, -0.3f), V(e, -0.22f, 0.62f), V(-e, -0.22f, 0.62f), pedra, dentro); M.quadOut(V(-e, -0.22f, 0.62f), V(e, -0.22f, 0.62f), V(e, 0.22f, 0.62f), V(-e, 0.22f, 0.62f), topo, dentro);
  };
  for (const auto &a : g.receita().agua) for (std::size_t i = 0, n = a.p.size(); i < n; ++i) {
    const Vector2 p = g.mundo(a.p[i].x, a.p[i].y), q = g.mundo(a.p[(i + 1) % n].x, a.p[(i + 1) % n].y); const float L = std::hypot(q.x - p.x, q.y - p.y); if (L < 1.f) continue;
    if (std::max(p.x, q.x) < c.x0 || std::min(p.x, q.x) >= c.x0 + ChunkData::SIZE || std::max(p.y, q.y) < c.z0 || std::min(p.y, q.y) >= c.z0 + ChunkData::SIZE) continue;
    const float ux = (q.x - p.x) / L, uz = (q.y - p.y) / L; const int m = std::max(1, int(L / 8.f)); const float len = L / float(m);
    for (int k = 0; k < m; ++k) {
      const float u = (float(k) + 0.5f) * len, x = p.x + ux * u, z = p.y + uz * u;
      if (g.naAgua(x - uz * 2.f, z + ux * 2.f) && g.naAgua(x + uz * 2.f, z - ux * 2.f)) continue; // emenda entre dois pedaços da mesma água
      if (g.ateRua(x, z, 16.f) > PASSEIO + len * 0.5f) { mureta(x, z, ux, uz, len); continue; }
      for (int s = 0; s < 8; ++s) { const float v = u + ((float(s) + 0.5f) / 8.f - 0.5f) * len, xs = p.x + ux * v, zs = p.y + uz * v; if (g.ateRua(xs, zs, 16.f) > PASSEIO) mureta(xs, zs, ux, uz, len / 8.f); }
    }
  }
  for (const auto &r : g.ruas()) { // parapeito das pontes
    if (std::max(r.a.x, r.b.x) + 12 < c.x0 || std::min(r.a.x, r.b.x) - 12 >= c.x0 + ChunkData::SIZE || std::max(r.a.y, r.b.y) + 12 < c.z0 || std::min(r.a.y, r.b.y) - 12 >= c.z0 + ChunkData::SIZE) continue;
    const float L = std::hypot(r.b.x - r.a.x, r.b.y - r.a.y); if (L < 1.f) continue; const float ux = (r.b.x - r.a.x) / L, uz = (r.b.y - r.a.y) / L, fora = r.w * 0.5f + PASSEIO; const int m = std::max(1, int(L / 4.f)); const float len = L / float(m);
    for (int k = 0; k < m; ++k) for (const float lado : {1.f, -1.f}) { const float u = (float(k) + 0.5f) * len, x = r.a.x + ux * u - uz * fora * lado, z = r.a.y + uz * u + ux * fora * lado; if (g.naAgua(x, z) && g.ateRua(x, z, 16.f) > PASSEIO - 0.3f) mureta(x, z, ux, uz, len); }
  }
}

/** O mapa passa ruas de serviço por baixo ou por dentro do prédio: no miolo aberto do shopping saem o asfalto, a calçada, o trânsito e as placas de loja do mapa. */
template <class O> static void limparMiolo(ChunkData &c, O &o, const Terrain &ter, Vector2 porta) {
  for (int k = 0; k < 8; ++k) if (const Terrain::Plato *q = ter.piso(k)) {
    const auto cruza = [&](float ax, float az, float bx, float bz, float folga) { const float L = std::hypot(bx - ax, bz - az); const int n = 1 + int(L); for (int i = 0; i <= n; ++i) if (const float t = float(i) / float(n); q->dentro(ax + (bx - ax) * t, az + (bz - az) * t, folga)) return true; return false; };
    // o trecho que passa por dentro some; na ala nova e na galeria, o que fica do lado de fora continua valendo (senão a rua de serviço inteira perderia a pista e ganharia árvore)
    const auto cortar = [&](auto &lista, auto &&folga) {
      using R = std::decay_t<decltype(lista[0])>; std::vector<R> sobra; if (k >= 4) for (const R &r : lista) if (cruza(r.ax, r.az, r.bx, r.bz, folga(r))) {
        const float L = std::hypot(r.bx - r.ax, r.bz - r.az); const int n = 1 + int(L); int de = -1; const auto em = [&](int i) { const float t = float(i) / float(n); return Vector2{r.ax + (r.bx - r.ax) * t, r.az + (r.bz - r.az) * t}; };
        for (int i = 0; i <= n + 1; ++i) { const bool fora = i <= n && !q->dentro(em(i).x, em(i).y, folga(r)); if (fora && de < 0) de = i; if (!fora && de >= 0) { if (i - 1 - de >= 3) { R x = r; const Vector2 u = em(de), v = em(i - 1); x.ax = u.x; x.az = u.y; x.bx = v.x; x.bz = v.y; sobra.push_back(x); } de = -1; } }
      }
      std::erase_if(lista, [&](const R &r) { return cruza(r.ax, r.az, r.bx, r.bz, folga(r)); }); lista.insert(lista.end(), sobra.begin(), sobra.end());
    };
    cortar(c.roadPieces, [](const RoadPiece &) { return 1.f; }); cortar(o.calcadas, [](const auto &r) { return r.w * 0.5f + 2.f; });
    if (const Terrain::Plato *e = ter.piso(k % 2)) for (PlaceInfo &p : c.places) if (p.lugar >= 0 && q->dentro(p.x, p.z)) { p.x = e->x + e->ex * porta.x + e->ix * porta.y; p.z = e->z + e->ez * porta.x + e->iz * porta.y; p.naPorta = true; } // a placa e quem atende ficam ao lado da porta
    std::erase_if(c.places, [&](const PlaceInfo &p) { return p.lugar < 0 && q->dentro(p.x, p.z); });
    MeshData &R = c.roads; const std::size_t nT = R.verts() / 3; MeshData novo; bool mexeu = false; novo.mat = R.mat;
    const auto P = [&](std::size_t v) { return Vector3{R.pos[v * 3], R.pos[v * 3 + 1], R.pos[v * 3 + 2]}; };
    for (std::size_t t = 0; t < nT && !mexeu; ++t) { const Vector3 a = P(t * 3), b = P(t * 3 + 1), d = P(t * 3 + 2); mexeu = cruza(a.x, a.z, b.x, b.z, 0) || cruza(b.x, b.z, d.x, d.z, 0) || cruza(d.x, d.z, a.x, a.z, 0); }
    if (!mexeu) continue;
    for (std::size_t t = 0; t < nT; ++t) {
      Vector3 p[3]; Vector2 uv[3]; for (std::size_t i = 0; i < 3; ++i) { const std::size_t v = t * 3 + i; p[i] = P(v); uv[i] = {R.uv[v * 2], R.uv[v * 2 + 1]}; if (q->dentro(p[i].x, p[i].z) && std::fabs(p[i].y - q->y) < 0.4f) p[i].y += ter.heightRelevo(p[i].x, p[i].z) - q->y; } // a ponta que caiu no piso volta à ladeira antes do corte
      const std::size_t v0 = t * 3; novo.mat = R.inf[v0 * 2]; novo.param = R.inf[v0 * 2 + 1]; novo.alpha = R.col[v0 * 4 + 3]; const Color cor{R.col[v0 * 4], R.col[v0 * 4 + 1], R.col[v0 * 4 + 2], 255};
      const float det = (p[1].x - p[0].x) * (p[2].z - p[0].z) - (p[2].x - p[0].x) * (p[1].z - p[0].z); if (std::fabs(det) < 1e-5f) continue;
      const auto em = [&](const Vector3 &x) { const float b = ((x.x - p[0].x) * (p[2].z - p[0].z) - (p[2].x - p[0].x) * (x.z - p[0].z)) / det, d = ((p[1].x - p[0].x) * (x.z - p[0].z) - (x.x - p[0].x) * (p[1].z - p[0].z)) / det; return Vector2{uv[0].x + (uv[1].x - uv[0].x) * b + (uv[2].x - uv[0].x) * d, uv[0].y + (uv[1].y - uv[0].y) * b + (uv[2].y - uv[0].y) * d}; };
      foraDoPlato(*q, p[0], p[1], p[2], [&](Vector3 x, Vector3 y, Vector3 z) { novo.triUV(x, y, z, em(x), em(y), em(z), cor); });
    }
    novo.mat = Mat::LISO; novo.param = 0; novo.alpha = 255; R = std::move(novo);
  }
}


/** Um shopping na divisa: o prédio é do bloco onde fica o centro, mas o relevo, a grama e as árvores do bloco ao lado também saem dali. */
void ChunkBuilder::cortesDoVizinho(ChunkData &c, Obra &o) {
  const float x1 = c.x0 + ChunkData::SIZE, z1 = c.z0 + ChunkData::SIZE; std::vector<std::array<int, 2>> donos; std::vector<MVT::Ring> aneis; std::vector<Vector3> pts;
  constexpr float M = 150.f; paraCadaTile(c.x0 - M, c.z0 - M, x1 + M, z1 + M, 14, [&](int tx, int ty) { const TileP t = tile(pmBuild, "b", 14, tx, ty); const MVT::Layer *L = t ? t->layer("building") : nullptr; if (!L) return;
    for (const MVT::Feature &f : L->features) { const MVT::Value *nv = L->prop(f, "@name"); if (f.type != 3 || !nv || nv->kind != MVT::Value::STR || Guia::semAcento(nv->s).find("shopping") == std::string::npos) continue;
      MVT::geometry(f, aneis); for (MVT::Ring &r : aneis) { if (r.size() < 4 || MVT::ringArea(r) <= 0 || !divisa(r, int(L->extent))) continue; toLocal(r, L->extent, 14, tx, ty, pts); pts.pop_back(); if (pts.size() < 3) continue;
        float mx = 0, mz = 0, a0 = 1e9f, a1 = -1e9f, b0 = 1e9f, b1 = -1e9f; for (const Vector3 &p : pts) { mx += p.x / float(pts.size()); mz += p.z / float(pts.size()); a0 = std::min(a0, p.x); a1 = std::max(a1, p.x); b0 = std::min(b0, p.z); b1 = std::max(b1, p.z); }
        constexpr float F = 26.f; if ((a1 - a0) * (b1 - b0) < 2500.f || a1 + F < c.x0 || a0 - F > x1 || b1 + F < c.z0 || b0 - F > z1) continue; // F: a rampa da garagem ou o pátio na frente
        const std::array<int, 2> d{int(std::floor(mx / ChunkData::SIZE)), int(std::floor(mz / ChunkData::SIZE))}; if ((d[0] != c.cx || d[1] != c.cz) && std::find(donos.begin(), donos.end(), d) == donos.end()) donos.push_back(d); } } });
  for (const auto &d : donos) {
    std::shared_ptr<const CorteDeBloco> q; { std::lock_guard<std::mutex> l(cortesM); for (const auto &k : cortes) if (k.first == d) q = k.second; }
    if (!q) { const double t0 = GetTime(); auto v = std::make_unique<ChunkData>(); v->cx = d[0]; v->cz = d[1]; v->soPlano = true; build(*v); q = v->cortes; TraceLog(LOG_INFO, "RJ: shopping do bloco %d, %d visto do vizinho em %.0f ms", d[0], d[1], (GetTime() - t0) * 1000.0); if (!q) continue; std::lock_guard<std::mutex> l(cortesM); cortes.emplace_back(d, q); }
    o.platos.insert(o.platos.end(), q->platos.begin(), q->platos.end()); o.vazios.insert(o.vazios.end(), q->vazios.begin(), q->vazios.end()); o.entradas.insert(o.entradas.end(), q->entradas.begin(), q->entradas.end());
  }
}

bool ChunkBuilder::build(ChunkData &c) {
  c.x0 = c.cx * ChunkData::SIZE; c.z0 = c.cz * ChunkData::SIZE;
  const float x1 = c.x0 + ChunkData::SIZE, z1 = c.z0 + ChunkData::SIZE;
  ter.ensure(c.x0 - 20, c.z0 - 20, x1 + 20, z1 + 20);
  if (!daCidade(c)) lerLagos(c.x0 - 100, c.z0 - 100, x1 + 100, z1 + 100);
  c.versaoRuinas = ruinas.versao(); c.ruinas = ruinas.no(c.x0 - 60, c.z0 - 60, x1 + 60, z1 + 60);
  lerMata(c);
  Obra o;
  const CityGenerator *const viagem = daCidade(c); c.mundo = mundo; if (!viagem) o.sem = Semente(c.mundo); // a cidade de viagem tem a semente dela
  // cidade gerada: um "ladrilho" só, com tudo o que toca o bloco e a folga em volta
  auto faixa = [&](int z, auto &&fn) { if (!viagem) { paraCadaTile(c.x0, c.z0, x1, z1, z, fn); return; } double lon, lat; proj.toLonLat(c.x0 + ChunkData::SIZE * 0.5f, c.z0 + ChunkData::SIZE * 0.5f, lon, lat); fn(int(TileMath::lon2x(lon, z)), int(TileMath::lat2y(lat, z))); };
  auto tile = [&](PMTiles &pm, const char *qual, int z, int tx, int ty) { return viagem ? viagem->camada(qual[0], c.x0 - 100, c.z0 - 100, x1 + 100, z1 + 100, z, tx, ty) : this->tile(pm, qual, z, tx, ty); };
  // 1º os lugares (dizem o que é cada prédio), 2º prédios, ruas e áreas, 3º calçadas e árvores
  faixa(14, [&](int tx, int ty) { if (TileP t = tile(pmPlaces, "p", 14, tx, ty)) if (const MVT::Layer *L = t->layer("place")) buildPlaces(c, *L, 14, tx, ty); });
  for (std::size_t i = 0; guia && !viagem && i < guia->lugares.size(); ++i) if (const Lugar &Lg = guia->lugares[i]; Lg.osmWay) {
    double lo, la; if (!PlacesIndex::doOsm(Lg.osmWay, false, lo, la)) continue;
    float qx, qz; proj.toXZ(lo, la, qx, qz);
    if (qx >= c.x0 && qx < x1 && qz >= c.z0 && qz < z1) c.places.push_back({qx, qz, int(i), Lg.nome, Lg.categoria, false, Guia::semAcento(Lg.nome)});
  }
  // ruas antes dos prédios: a porta dos prédios exploráveis fica na fachada virada para a rua mais perto
  faixa(14, [&](int tx, int ty) { if (TileP t = tile(pmTrans, "t", 14, tx, ty)) if (const MVT::Layer *L = t->layer("segment")) buildRoads(c, *L, 14, tx, ty, o); });
  o.montarPistas(c.x0, c.z0);
  if (interiores && dom.ok && dom.regX >= c.x0 && dom.regX < x1 && dom.regZ >= c.z0 && dom.regZ < z1) {
    faixa(14, [&](int tx, int ty) { if (TileP t = tile(pmBuild, "b", 14, tx, ty)) if (const MVT::Layer *L = t->layer("building")) candidatasCasa(c, *L, 14, tx, ty); });
    std::sort(c.casas.begin(), c.casas.end(), [](const Vector3 &a, const Vector3 &b) { return a.y < b.y; });
    if (c.casas.size() > 40) c.casas.resize(40);
  }
  faixa(14, [&](int tx, int ty) { if (TileP t = tile(pmBuild, "b", 14, tx, ty)) if (const MVT::Layer *L = t->layer("building")) buildBuildings(c, *L, 14, tx, ty, o); });
  patioDoShopping(c, o);
  if (c.soPlano) { c.cortes = std::make_shared<const CorteDeBloco>(CorteDeBloco{std::move(o.platos), std::move(o.vazios), std::move(o.entradas)}); return true; }
  if (shoppings && !viagem) { cortesDoVizinho(c, o); limparMiolo(c, o, ter, {5.6f, -PlantaShopping::RECUO - 1.6f}); }
  buildTerrain(c, o); // depois dos prédios: o shopping aberto corta o relevo embaixo dele
  faixa(13, [&](int tx, int ty) {
    if (TileP t = tile(pmBase, "a", 13, tx, ty)) {
      if (const MVT::Layer *L = t->layer("infrastructure")) limparAerodromo(c, *L, 13, tx, ty, o);
      if (const MVT::Layer *L = t->layer("water")) buildAreas(c, *L, 13, tx, ty, true, o); // antes da grama: ela precisa saber onde é lago
      if (const MVT::Layer *L = t->layer("land_use")) buildAreas(c, *L, 13, tx, ty, false, o);
      if (const MVT::Layer *L = t->layer("water"); L && !c.mata.empty()) buildCorregos(c, *L, 13, tx, ty);
    }
  });
  if (viagem) margemDaAgua(c, *viagem, o);
  particionar(c.relevo, Peca::PROPS, c.x0, c.z0, ChunkData::CELULAS_PROPS, c.pecas); c.relevo = {}; // antes das árvores: cada malha solta na sua vez
  if (!viagem) sitios(c, o); // antes das árvores: reserva o terreno
  buildSidewalksAndTrees(c, o);
  urbanizar(c, o);
  std::vector<float> &cv = o.cv; std::vector<std::uint32_t> &ci = o.ci;
  { // barreiras das calçadas: corta cada triângulo da colisão 0,9 m acima do chão e guarda o que cai perto de uma rua
    constexpr float C = 4.f, M = 48.f; const int n = int(std::ceil((ChunkData::SIZE + 2 * M) / C)); // M: o prédio é do bloco do centro dele e avança no vizinho
    const float gx = c.x0 - M, gz = c.z0 - M;
    std::vector<char> perto(std::size_t(n * n), 0);
    for (const RoadPiece &r : o.pistas) { // com as ruas dos blocos vizinhos: a calçada delas passa rente aos prédios da divisa
      const float L = std::hypot(r.bx - r.ax, r.bz - r.az); const int passos = 1 + int(L / 3.f), al = int(std::ceil((r.w * 0.5f + 3.2f) / C));
      for (int k = 0; k <= passos; ++k) {
        const float u = float(k) / float(passos); const int ix = int(std::floor((r.ax + (r.bx - r.ax) * u - gx) / C)), iz = int(std::floor((r.az + (r.bz - r.az) * u - gz) / C));
        for (int z = std::max(0, iz - al); z <= std::min(n - 1, iz + al); ++z) for (int x = std::max(0, ix - al); x <= std::min(n - 1, ix + al); ++x) perto[std::size_t(z * n + x)] = 1;
      }
    }
    std::vector<std::uint32_t> tr;
    for (const Obra::Poly &b : o.predios) {
      bool junto = false;
      const int ix0 = std::max(0, int((b.x0 - gx) / C)), iz0 = std::max(0, int((b.z0 - gz) / C)), ix1 = std::min(n - 1, int((b.x1 - gx) / C)), iz1 = std::min(n - 1, int((b.z1 - gz) / C));
      for (int z = iz0; z <= iz1 && !junto; ++z) for (int x = ix0; x <= ix1 && !junto; ++x) junto = perto[std::size_t(z * n + x)];
      tr.clear();
      if (!junto || !Tri::earcut(b.p, tr)) continue;
      for (std::size_t i = 0; i + 2 < tr.size(); i += 3) c.macicos.push_back({b.p[tr[i]].x, b.p[tr[i]].z, b.p[tr[i + 1]].x, b.p[tr[i + 1]].z, b.p[tr[i + 2]].x, b.p[tr[i + 2]].z});
    }
    for (std::size_t i = 0; i + 2 < ci.size(); i += 3) {
      const float *q[3] = {&cv[ci[i] * 3], &cv[ci[i + 1] * 3], &cv[ci[i + 2] * 3]};
      bool junto = false;
      for (const float *a : q) { const int ix = int(std::floor((a[0] - gx) / C)), iz = int(std::floor((a[2] - gz) / C)); junto |= ix >= 0 && iz >= 0 && ix < n && iz < n && perto[std::size_t(iz * n + ix)]; }
      if (!junto) continue;
      float d[3]; for (int k = 0; k < 3; ++k) d[k] = q[k][1] - ter.height(q[k][0], q[k][2]) - 0.9f;
      float s[4]; int m = 0;
      for (int k = 0; k < 3 && m < 4; ++k) { const int j = (k + 1) % 3; if ((d[k] < 0) != (d[j] < 0)) { const float u = d[k] / (d[k] - d[j]); s[m++] = q[k][0] + (q[j][0] - q[k][0]) * u; s[m++] = q[k][2] + (q[j][2] - q[k][2]) * u; } }
      if (m == 4 && std::hypot(s[2] - s[0], s[3] - s[1]) > 0.05f) c.barreiras.push_back({s[0], s[1], s[2], s[3]});
    }
  }
  if (!ci.empty()) { // colisão dos prédios: uma MeshShape por bloco
    JPH::VertexList V; JPH::IndexedTriangleList I;
    V.reserve(cv.size() / 3); I.reserve(ci.size() / 3);
    for (std::size_t i = 0; i < cv.size(); i += 3) V.push_back(JPH::Float3(cv[i], cv[i + 1], cv[i + 2]));
    for (std::size_t i = 0; i < ci.size(); i += 3) I.push_back(JPH::IndexedTriangle(ci[i], ci[i + 1], ci[i + 2], 0));
    auto r = JPH::MeshShapeSettings(V, I).Create();
    if (r.IsValid()) c.buildShape = r.Get();
  }
  // divide as malhas em células de 200 m (recorte fino no desenho e na sombra) e solta as malhas inteiras
  // o que fica por cima vai primeiro (rua, grama, relevo): o que está embaixo nem chega a ser pintado
  MeshData solo = std::move(c.roads);
  anexar(solo, c.areas); anexar(solo, c.terrain);
  c.areas = {}; c.roads = {};
  particionar(solo, Peca::SOLO, c.x0, c.z0, ChunkData::CELULAS, c.pecas); solo = {};
  particionar(c.buildings, Peca::PREDIOS, c.x0, c.z0, ChunkData::CELULAS, c.pecas); c.buildings = {};
  particionar(c.props, Peca::PROPS, c.x0, c.z0, ChunkData::CELULAS_PROPS, c.pecas, &c.soltos, 0); c.props = {};
  particionar(c.propsLonge, Peca::PROPS_LONGE, c.x0, c.z0, ChunkData::CELULAS_PROPS, c.pecas, &c.soltos, 1);
  particionar(c.ramos, Peca::RAMOS, c.x0, c.z0, ChunkData::CELULAS_PROPS, c.pecas); c.ramos = {};
  c.terrain = {}; c.areas = {}; c.roads = {}; c.buildings = {}; c.props = {}; c.propsLonge = {};
  c.ok = c.groundShape != nullptr;
  return c.ok;
}
