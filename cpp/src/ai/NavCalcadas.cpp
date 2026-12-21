#include "ai/NavCalcadas.hpp"
#include "core/AllocCounter.hpp"
#include "core/Perfil.hpp"
#include "raylib.h"
#include "Recast.h"
#include "DetourNavMesh.h"
#include "DetourNavMeshBuilder.h"
#include "DetourNavMeshQuery.h"
#include "DetourCrowd.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

namespace {
// ---- parâmetros da malha (metros) ----
constexpr float RAIO_AREA = 400.f;   // metade do lado do quadrado montado em volta do jogador
constexpr float REFAZER_A = 150.f;   // jogador a esta distância do centro → monta outra
constexpr float CS = 0.4f, CH = 0.2f; // célula do voxel (horizontal, vertical)
constexpr int TILE = 128;            // células por lado do ladrilho (51,2 m)
constexpr float AG_ALTURA = 1.8f, AG_RAIO = 0.3f, AG_DEGRAU = 0.4f;
constexpr float RUA_MIN = 5.5f;      // vias mais estreitas que isso não têm calçada (vielas, trilhas)
constexpr float CALC_DENTRO = 0.3f, CALC_FORA = 2.8f; // faixa da calçada, medida a partir da borda do leito
constexpr float ESQUINA = 7.f;       // quanto a calçada passa da ponta do trecho: liga as esquinas e vira a faixa de pedestre
constexpr unsigned short FLAG_ANDAR = 1;

/** Triângulos planos (y = 0) das calçadas: a altura de verdade vem do relevo na hora de desenhar. */
struct Geo {
  std::vector<float> v;   // x,y,z
  std::vector<int> t;     // 3 índices por triângulo
  std::vector<float> bb;  // caixa (minx,minz,maxx,maxz) por triângulo
  void quad(float x0, float z0, float x1, float z1, float x2, float z2, float x3, float z3) {
    const int b = int(v.size() / 3);
    const float p[12] = {x0, 0, z0, x1, 0, z1, x2, 0, z2, x3, 0, z3};
    v.insert(v.end(), p, p + 12);
    int idx[6] = {b, b + 1, b + 2, b, b + 2, b + 3};
    for (int k = 0; k < 2; ++k) {
      int *q = idx + k * 3;
      // o Recast só marca como chão o triângulo com normal para cima (n.y = e0.z·e1.x − e0.x·e1.z > 0): acerta o sentido
      const float e0x = v[q[1] * 3] - v[q[0] * 3], e0z = v[q[1] * 3 + 2] - v[q[0] * 3 + 2];
      const float e1x = v[q[2] * 3] - v[q[0] * 3], e1z = v[q[2] * 3 + 2] - v[q[0] * 3 + 2];
      if (e0z * e1x - e0x * e1z < 0) std::swap(q[1], q[2]);
      float mnx = 1e30f, mnz = 1e30f, mxx = -1e30f, mxz = -1e30f;
      for (int j = 0; j < 3; ++j) { mnx = std::min(mnx, v[q[j] * 3]); mxx = std::max(mxx, v[q[j] * 3]); mnz = std::min(mnz, v[q[j] * 3 + 2]); mxz = std::max(mxz, v[q[j] * 3 + 2]); }
      t.insert(t.end(), q, q + 3);
      const float c[4] = {mnx, mnz, mxx, mxz};
      bb.insert(bb.end(), c, c + 4);
    }
  }
};

/** Contexto do Recast sem saída de log (os erros viram falta de ladrilho, não travam o jogo). */
struct Ctx : rcContext { Ctx() : rcContext(false) {} };

/** Monta UM ladrilho (tx,tz) da malha; devolve os dados do Detour (ou nullptr se não tem calçada nele). */
unsigned char *montarLadrilho(Ctx &ctx, const Geo &geo, const float orig[3], int tx, int tz, int &tamanho) {
  rcConfig cfg{};
  cfg.cs = CS; cfg.ch = CH;
  cfg.walkableSlopeAngle = 50.f;
  cfg.walkableHeight = int(std::ceil(AG_ALTURA / CH));
  cfg.walkableClimb = int(std::floor(AG_DEGRAU / CH));
  cfg.walkableRadius = int(std::ceil(AG_RAIO / CS));
  cfg.maxEdgeLen = int(12.f / CS);
  cfg.maxSimplificationError = 1.3f;
  cfg.minRegionArea = 4;            // células²: some com sobra minúscula
  cfg.mergeRegionArea = 400;
  cfg.maxVertsPerPoly = 6;
  cfg.tileSize = TILE;
  cfg.borderSize = cfg.walkableRadius + 3;
  cfg.width = cfg.height = TILE + cfg.borderSize * 2;
  cfg.detailSampleDist = CS * 6.f;
  cfg.detailSampleMaxError = CH;
  const float lado = TILE * CS, borda = cfg.borderSize * CS;
  cfg.bmin[0] = orig[0] + tx * lado - borda; cfg.bmin[1] = -2.f; cfg.bmin[2] = orig[2] + tz * lado - borda;
  cfg.bmax[0] = orig[0] + (tx + 1) * lado + borda; cfg.bmax[1] = 2.f; cfg.bmax[2] = orig[2] + (tz + 1) * lado + borda;

  // triângulos que tocam o ladrilho (com a borda)
  static thread_local std::vector<int> tris;
  static thread_local std::vector<unsigned char> areas;
  tris.clear();
  const int nt = int(geo.t.size() / 3);
  for (int i = 0; i < nt; ++i) {
    const float *b = &geo.bb[std::size_t(i) * 4];
    if (b[2] < cfg.bmin[0] || b[0] > cfg.bmax[0] || b[3] < cfg.bmin[2] || b[1] > cfg.bmax[2]) continue;
    tris.insert(tris.end(), &geo.t[std::size_t(i) * 3], &geo.t[std::size_t(i) * 3] + 3);
  }
  if (tris.empty()) return nullptr;
  const int n = int(tris.size() / 3);
  areas.assign(std::size_t(n), 0);

  unsigned char *dados = nullptr;
  rcHeightfield *hf = rcAllocHeightfield();
  rcCompactHeightfield *chf = nullptr;
  rcContourSet *cset = nullptr;
  rcPolyMesh *pm = nullptr;
  rcPolyMeshDetail *dm = nullptr;
  const int nv = int(geo.v.size() / 3);
  do {
    if (!hf || !rcCreateHeightfield(&ctx, *hf, cfg.width, cfg.height, cfg.bmin, cfg.bmax, cfg.cs, cfg.ch)) break;
    rcMarkWalkableTriangles(&ctx, cfg.walkableSlopeAngle, geo.v.data(), nv, tris.data(), n, areas.data());
    if (!rcRasterizeTriangles(&ctx, geo.v.data(), nv, tris.data(), areas.data(), n, *hf, cfg.walkableClimb)) break;
    rcFilterLowHangingWalkableObstacles(&ctx, cfg.walkableClimb, *hf);
    rcFilterLedgeSpans(&ctx, cfg.walkableHeight, cfg.walkableClimb, *hf);
    rcFilterWalkableLowHeightSpans(&ctx, cfg.walkableHeight, *hf);
    chf = rcAllocCompactHeightfield();
    if (!chf || !rcBuildCompactHeightfield(&ctx, cfg.walkableHeight, cfg.walkableClimb, *hf, *chf)) break;
    if (!rcErodeWalkableArea(&ctx, cfg.walkableRadius, *chf)) break;
    if (!rcBuildDistanceField(&ctx, *chf)) break;
    if (!rcBuildRegions(&ctx, *chf, cfg.borderSize, cfg.minRegionArea, cfg.mergeRegionArea)) break;
    cset = rcAllocContourSet();
    if (!cset || !rcBuildContours(&ctx, *chf, cfg.maxSimplificationError, cfg.maxEdgeLen, *cset)) break;
    if (cset->nconts == 0) break;
    pm = rcAllocPolyMesh();
    if (!pm || !rcBuildPolyMesh(&ctx, *cset, cfg.maxVertsPerPoly, *pm)) break;
    dm = rcAllocPolyMeshDetail();
    if (!dm || !rcBuildPolyMeshDetail(&ctx, *pm, *chf, cfg.detailSampleDist, cfg.detailSampleMaxError, *dm)) break;
    if (pm->nverts == 0 || pm->nverts >= 0xffff || pm->npolys == 0) break;
    for (int i = 0; i < pm->npolys; ++i) pm->flags[i] = pm->areas[i] == RC_WALKABLE_AREA ? FLAG_ANDAR : 0;
    dtNavMeshCreateParams p{};
    p.verts = pm->verts; p.vertCount = pm->nverts;
    p.polys = pm->polys; p.polyAreas = pm->areas; p.polyFlags = pm->flags; p.polyCount = pm->npolys; p.nvp = pm->nvp;
    p.detailMeshes = dm->meshes; p.detailVerts = dm->verts; p.detailVertsCount = dm->nverts;
    p.detailTris = dm->tris; p.detailTriCount = dm->ntris;
    p.walkableHeight = AG_ALTURA; p.walkableRadius = AG_RAIO; p.walkableClimb = AG_DEGRAU;
    p.tileX = tx; p.tileY = tz; p.tileLayer = 0;
    std::memcpy(p.bmin, pm->bmin, sizeof p.bmin); std::memcpy(p.bmax, pm->bmax, sizeof p.bmax);
    p.cs = cfg.cs; p.ch = cfg.ch; p.buildBvTree = true;
    if (!dtCreateNavMeshData(&p, &dados, &tamanho)) dados = nullptr;
  } while (false);
  rcFreePolyMeshDetail(dm); rcFreePolyMesh(pm); rcFreeContourSet(cset); rcFreeCompactHeightfield(chf); rcFreeHeightField(hf);
  return dados;
}

int potencia2(int v) { int p = 1; while (p < v) p <<= 1; return p; }
int log2i(int v) { int r = 0; while ((1 << r) < v) ++r; return r; }
}

/** O que a thread entrega: a malha pronta e números para o log. */
struct NavCalcadas::Resultado {
  dtNavMesh *nav = nullptr;
  int ladrilhos = 0, triangulos = 0;
  float ms = 0, cx = 0, cz = 0;
};

NavCalcadas::~NavCalcadas() { parar(); }

void NavCalcadas::parar() {
  parando = true;
  if (th.joinable()) th.join();
  if (res) { dtFreeNavMesh(res->nav); delete res; res = nullptr; }
  dtFreeCrowd(crowd); crowd = nullptr; filtro = nullptr;
  dtFreeNavMeshQuery(query); query = nullptr;
  dtFreeNavMesh(nav); nav = nullptr;
  montando = false; parando = false;
}

bool NavCalcadas::ponto(float x, float z, float raio, dtPolyRef &ref, float out[3]) const {
  if (!query) return false;
  const float c[3] = {x, 0, z}, ext[3] = {raio, 3.f, raio};
  ref = 0;
  return dtStatusSucceed(query->findNearestPoly(c, ext, filtro, &ref, out)) && ref != 0;
}

bool NavCalcadas::update(const RoadGraph &g, float px, float pz) {
  if (montando) {
    if (!pronto.load(std::memory_order_acquire)) return false;
    const Perfil::Medida med(Perfil::OP_CALCADAS);
    th.join();
    montando = false;
    trocar();
    return true;
  }
  if (g.empty()) return false;
  const bool longe = std::fabs(px - cx) > REFAZER_A || std::fabs(pz - cz) > REFAZER_A;
  if (g.version == grafoVer && !longe) return false;
  const Perfil::Medida med(Perfil::OP_CALCADAS);
  // cópia das ruas que interessam (quadro de carregamento: pode alocar)
  // O bloco que entrou pode estar longe: a malha só é refeita se as ruas DENTRO da área dela mudaram. A assinatura é
  // uma soma (não depende da ordem dos trechos, que muda a cada rebuild do grafo), medida em volta do mesmo centro.
  grafoVer = g.version;
  if (longe) { cx = px; cz = pz; }
  px = cx; pz = cz;
  std::vector<float> &ruas = ruasTmp;
  ruas.clear();
  std::uint64_t soma = 0;
  const float lim = RAIO_AREA + 20.f;
  for (const RoadGraph::Edge &e : g.edges) {
    if (e.w < RUA_MIN) continue;
    const RoadGraph::Node &a = g.nodes[e.a], &b = g.nodes[e.b];
    if (std::max(a.x, b.x) < px - lim || std::min(a.x, b.x) > px + lim || std::max(a.z, b.z) < pz - lim || std::min(a.z, b.z) > pz + lim) continue;
    const float r[5] = {a.x, a.z, b.x, b.z, e.w};
    ruas.insert(ruas.end(), r, r + 5);
    std::uint64_t k = 1469598103934665603ull;
    for (float f : r) { std::uint32_t u; std::memcpy(&u, &f, 4); k = (k ^ u) * 1099511628211ull; }
    soma += k ^ (k >> 29);
  }
  if (!longe && soma == ruasHash) return true;
  ruasHash = soma;
  pronto.store(false);
  montando = true;
  th = std::thread([this, r = ruas, x = px, z = pz]() mutable { montar(std::move(r), x, z); });
  return true;
}

void NavCalcadas::montar(std::vector<float> ruas, float x0, float z0) {
  Alloc::threadDeFundo();
  const auto t0 = std::chrono::steady_clock::now();
  Resultado *r = new Resultado;
  r->cx = x0; r->cz = z0;
  // 1) calçadas: duas faixas por trecho, passando da ponta para fechar as esquinas (e atravessar na esquina)
  Geo geo;
  geo.v.reserve(ruas.size() / 5 * 24); geo.t.reserve(ruas.size() / 5 * 12); geo.bb.reserve(ruas.size() / 5 * 16);
  for (std::size_t i = 0; i + 4 < ruas.size(); i += 5) {
    const float ax = ruas[i], az = ruas[i + 1], bx = ruas[i + 2], bz = ruas[i + 3], w = ruas[i + 4];
    const float dx = bx - ax, dz = bz - az, L = std::sqrt(dx * dx + dz * dz);
    if (L < 0.5f) continue;
    const float ux = dx / L, uz = dz / L, nx = -uz, nz = ux; // direção e normal (esquerda)
    const float sx = ax - ux * ESQUINA, sz = az - uz * ESQUINA, ex = bx + ux * ESQUINA, ez = bz + uz * ESQUINA;
    for (int lado = -1; lado <= 1; lado += 2) {
      const float d0 = (w * 0.5f + CALC_DENTRO) * float(lado), d1 = (w * 0.5f + CALC_FORA) * float(lado);
      const float p0x = sx + nx * d0, p0z = sz + nz * d0, p1x = ex + nx * d0, p1z = ez + nz * d0;
      const float p2x = ex + nx * d1, p2z = ez + nz * d1, p3x = sx + nx * d1, p3z = sz + nz * d1;
      geo.quad(p0x, p0z, p1x, p1z, p2x, p2z, p3x, p3z);
    }
  }
  r->triangulos = int(geo.t.size() / 3);
  // 2) malha em ladrilhos: quadrado de 2·RAIO_AREA em volta do centro
  const float lado = TILE * CS;
  const int nl = int(std::ceil(2.f * RAIO_AREA / lado));
  const float orig[3] = {x0 - nl * lado * 0.5f, -2.f, z0 - nl * lado * 0.5f};
  dtNavMeshParams np{};
  np.orig[0] = orig[0]; np.orig[1] = orig[1]; np.orig[2] = orig[2];
  np.tileWidth = np.tileHeight = lado;
  const int tileBits = std::min(log2i(potencia2(nl * nl)), 14);
  np.maxTiles = 1 << tileBits;
  np.maxPolys = 1 << (22 - tileBits);
  dtNavMesh *nav = dtAllocNavMesh();
  if (nav && dtStatusSucceed(nav->init(&np))) {
    Ctx ctx;
    for (int tz = 0; tz < nl && !parando.load(); ++tz)
      for (int tx = 0; tx < nl && !parando.load(); ++tx) {
        int tam = 0;
        unsigned char *d = montarLadrilho(ctx, geo, orig, tx, tz, tam);
        if (!d) continue;
        if (dtStatusFailed(nav->addTile(d, tam, DT_TILE_FREE_DATA, 0, nullptr))) dtFree(d);
        else ++r->ladrilhos;
      }
  } else { dtFreeNavMesh(nav); nav = nullptr; }
  r->nav = nav;
  r->ms = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t0).count();
  res = r;
  pronto.store(true, std::memory_order_release);
}

void NavCalcadas::trocar() {
  Resultado *r = res; res = nullptr;
  if (!r) return;
  if (!r->nav || r->ladrilhos == 0) { // sem calçada nenhuma por perto: mantém a malha velha (se houver)
    dtFreeNavMesh(r->nav); delete r; return;
  }
  dtFreeCrowd(crowd); crowd = nullptr;
  dtFreeNavMeshQuery(query); query = nullptr;
  dtFreeNavMesh(nav);
  nav = r->nav;
  query = dtAllocNavMeshQuery();
  crowd = dtAllocCrowd();
  if (!query || dtStatusFailed(query->init(nav, 2048)) || !crowd || !crowd->init(MAX_AGENTES, 0.6f, nav)) {
    dtFreeCrowd(crowd); crowd = nullptr; dtFreeNavMeshQuery(query); query = nullptr; filtro = nullptr;
    TraceLog(LOG_WARNING, "ATJ: calçadas: falhou ao iniciar a multidão do Detour");
  } else {
    // desvio de qualidade média (tipo 0) para todos: barato com ~40 agentes
    dtObstacleAvoidanceParams oa = *crowd->getObstacleAvoidanceParams(0);
    oa.velBias = 0.5f; oa.adaptiveDivs = 5; oa.adaptiveRings = 2; oa.adaptiveDepth = 2;
    crowd->setObstacleAvoidanceParams(0, &oa);
    filtro = crowd->getFilter(0);
    ++ver;
  }
  TraceLog(LOG_INFO, "ATJ: calçadas (Recast): %d ladrilhos, %d triângulos de calçada, montada em %.0f ms", r->ladrilhos, r->triangulos, double(r->ms));
  delete r;
}
