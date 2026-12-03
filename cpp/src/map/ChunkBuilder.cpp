#include "map/ChunkBuilder.hpp"
#include "map/MapConfig.hpp"
#include "map/Triangulate.hpp"
#include "game/Guia.hpp"
#include <Jolt/Physics/Collision/Shape/HeightFieldShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <algorithm>
#include <cmath>
#include <cstring>

using JPH::Vec3;

namespace {
// ---- tabelas de dados (cores e larguras) ----
constexpr Color WALLS[] = {{232, 216, 190, 255}, {218, 200, 170, 255}, {244, 241, 234, 255}, {231, 185, 155, 255}, {201, 219, 224, 255},
                           {214, 226, 196, 255}, {189, 183, 173, 255}, {240, 201, 135, 255}, {227, 193, 193, 255}, {250, 250, 250, 255}};
constexpr Color ROOF_TILE{156, 74, 50, 255}, ROOF_SLAB{138, 138, 134, 255}, ROOF_METAL{163, 170, 176, 255};
constexpr Color GLASS{58, 70, 86, 255}, ASPHALT{58, 60, 64, 255}, WALKWAY{150, 146, 136, 255}, RAIL{96, 80, 66, 255};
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
  std::vector<float> h(std::size_t(N) * N);
  for (int iz = 0; iz < N; ++iz) for (int ix = 0; ix < N; ++ix) h[std::size_t(iz) * N + ix] = ter.height(c.x0 + ix * sp, c.z0 + iz * sp);
  auto P = [&](int ix, int iz) { return Vector3{c.x0 + ix * sp, h[std::size_t(iz) * N + ix], c.z0 + iz * sp}; };
  for (int iz = 0; iz < N - 1; ++iz) for (int ix = 0; ix < N - 1; ++ix) {
    const Vector3 a = P(ix, iz), b = P(ix + 1, iz), cc = P(ix + 1, iz + 1), d = P(ix, iz + 1);
    // capim com manchas de terra nas encostas (inclinação) e variação leve por célula
    const float slope = std::fabs(a.y - cc.y) / sp, v = rnd(std::uint64_t(c.cx * 7919 + ix) * 104729 + std::uint64_t(c.cz * 31 + iz), 1);
    const float k = std::min(1.f, slope * 1.6f);
    Color g{(unsigned char)(86 + 50 * k + v * 14), (unsigned char)(122 - 10 * k + v * 12), (unsigned char)(62 + 20 * k), 255};
    c.terrain.tri(a, d, cc, g); c.terrain.tri(a, cc, b, g); // normais para cima
  }
  JPH::HeightFieldShapeSettings hs(h.data(), Vec3(c.x0, 0, c.z0), Vec3(sp, 1, sp), std::uint32_t(N));
  auto r = hs.Create();
  if (r.IsValid()) c.groundShape = r.Get();
}

// ---------------- prédios: contorno real extrudado, telhado triangulado, janelas por andar ----------------
void ChunkBuilder::buildBuildings(ChunkData &c, const MVT::Layer &L, int z, int tx, int ty, std::vector<float> &cv, std::vector<std::uint32_t> &ci) {
  std::vector<MVT::Ring> rings; std::vector<Vector3> pts; std::vector<Tri::P> poly; std::vector<std::uint32_t> tris;
  const float x1 = c.x0 + ChunkData::SIZE, z1 = c.z0 + ChunkData::SIZE;
  for (const MVT::Feature &f : L.features) {
    if (f.type != 3) continue;
    const MVT::Value *und = L.prop(f, "is_underground");
    if ((und && und->kind == MVT::Value::BOOL && und->b) || str(L.prop(f, "class"), "roof")) continue; // marquise de posto etc.
    MVT::geometry(f, rings);
    for (const MVT::Ring &r : rings) {
      if (r.size() < 4 || MVT::ringArea(r) <= 0) continue; // só anel externo
      toLocal(r, L.extent, z, tx, ty, pts);
      pts.pop_back(); // o último repete o primeiro
      float mx = 0, mz = 0; for (const Vector3 &p : pts) { mx += p.x; mz += p.z; }
      mx /= float(pts.size()); mz /= float(pts.size());
      if (mx < c.x0 || mx >= x1 || mz < c.z0 || mz >= z1) continue; // o prédio é do bloco onde fica o centro
      poly.clear(); for (const Vector3 &p : pts) poly.push_back({p.x, p.z});
      float A = Tri::area(poly);
      if (A > 0) { std::reverse(pts.begin(), pts.end()); std::reverse(poly.begin(), poly.end()); A = -A; } // horário: paredes para fora
      const float area = -A;
      if (area < 6) continue;
      // altura: dado real (height / num_floors) ou estimativa típica de Jundiaí (casas 1–2 andares, Centro mais alto)
      const std::uint64_t seed = f.id ? f.id : std::uint64_t(mx * 13 + mz * 7);
      const MVT::Value *hv = L.prop(f, "height"), *fv = L.prop(f, "num_floors");
      float H; int floors;
      if (hv && hv->kind == MVT::Value::NUM && hv->d > 2) { H = float(hv->d); floors = std::max(1, int(H / 3.2f)); }
      else if (fv && fv->kind == MVT::Value::NUM && fv->d >= 1) { floors = int(fv->d); H = floors * 3.2f + 0.6f; }
      else {
        const float dc = std::hypot(mx - cxJ, mz - czJ);
        floors = area < 300 ? 1 + (rnd(seed, 3) < (dc < 900 ? 0.65f : 0.35f)) : dc < 900 ? 2 + int(rnd(seed, 4) * 4) : 1 + (rnd(seed, 4) < 0.35f);
        if (area > 1500 && dc > 1800) floors = 2; // galpão
        H = floors * 3.2f + 0.6f;
      }
      float gmin = 1e9f, gmax = -1e9f;
      for (Vector3 &p : pts) { p.y = ter.height(p.x, p.z); gmin = std::min(gmin, p.y); gmax = std::max(gmax, p.y); }
      const float base = gmin - 0.6f, top = gmax + H;
      const Color wall = WALLS[hashU(seed) % 10];
      const Color roof = floors >= 3 ? ROOF_SLAB : area > 1500 ? ROOF_METAL : ROOF_TILE;
      const std::size_t n = pts.size();
      for (std::size_t i = 0; i < n; ++i) {
        const Vector3 &a = pts[i], &b = pts[(i + 1) % n];
        const Vector3 ab{a.x, base, a.z}, bb{b.x, base, b.z}, bt{b.x, top, b.z}, at{a.x, top, a.z};
        c.buildings.quad(ab, bb, bt, at, wall);
        c.buildingsFar.quad(ab, bb, bt, at, wall);
        // colisão: as mesmas paredes
        const std::uint32_t k = std::uint32_t(cv.size() / 3);
        for (const Vector3 &q : {ab, bb, bt, at}) cv.insert(cv.end(), {q.x, q.y, q.z});
        ci.insert(ci.end(), {k, k + 1, k + 2, k, k + 2, k + 3});
        // janelas: uma faixa de vidro por andar, um pouco para fora da parede
        const float ex = b.x - a.x, ez = b.z - a.z, len = std::sqrt(ex * ex + ez * ez);
        if (len < 3.f) continue;
        const float ox = -ez / len * 0.05f, oz = ex / len * 0.05f, ux = ex / len, uz = ez / len, in = 0.7f;
        for (int fl = 0; fl < floors; ++fl) {
          const float y0 = gmax + fl * 3.2f + 0.95f, y1 = y0 + 1.25f;
          if (y1 > top - 0.4f) break;
          const Vector3 wa{a.x + ux * in + ox, y0, a.z + uz * in + oz}, wb{b.x - ux * in + ox, y0, b.z - uz * in + oz};
          c.buildings.quad(wa, wb, {wb.x, y1, wb.z}, {wa.x, y1, wa.z}, GLASS);
        }
      }
      tris.clear();
      if (Tri::earcut(poly, tris)) {
        for (std::size_t i = 0; i + 2 < tris.size(); i += 3) {
          const Tri::P &p0 = poly[tris[i]], &p1 = poly[tris[i + 1]], &p2 = poly[tris[i + 2]];
          const Vector3 A3{p0.x, top, p0.z}, B3{p1.x, top, p1.z}, C3{p2.x, top, p2.z};
          c.buildings.tri(A3, C3, B3, roof); // earcut devolve anti-horário: invertido = para cima
          c.buildingsFar.tri(A3, C3, B3, roof);
          const std::uint32_t k = std::uint32_t(cv.size() / 3);
          for (const Vector3 &q : {A3, C3, B3}) cv.insert(cv.end(), {q.x, q.y, q.z});
          ci.insert(ci.end(), {k, k + 1, k + 2});
        }
      }
      ++c.nBuildings;
    }
  }
}

// ---------------- ruas: faixas com a largura do tipo de via, acompanhando o relevo ----------------
void ChunkBuilder::buildRoads(ChunkData &c, const MVT::Layer &L, int z, int tx, int ty) {
  std::vector<MVT::Ring> lines; std::vector<Vector3> pts;
  const float x1 = c.x0 + ChunkData::SIZE, z1 = c.z0 + ChunkData::SIZE;
  for (const MVT::Feature &f : L.features) {
    if (f.type != 2) continue;
    const MVT::Value *sub = L.prop(f, "subtype"), *cls = L.prop(f, "class"), *subcls = L.prop(f, "subclass");
    float w; int rank; bool car; Color col;
    if (str(sub, "rail")) { w = 3; rank = 0; car = false; col = RAIL; }
    else {
      if (!cls || cls->kind != MVT::Value::STR) continue;
      roadStyle(str(subcls, "sidewalk") || str(subcls, "crosswalk") ? std::string("sidewalk") : cls->s, w, rank, car);
      if (w <= 0) continue;
      col = car ? ASPHALT : WALKWAY;
    }
    const float lift = 0.10f + rank * 0.012f + (car ? 0.f : 0.03f);
    MVT::geometry(f, lines);
    for (const MVT::Ring &ln : lines) {
      toLocal(ln, L.extent, z, tx, ty, pts);
      for (std::size_t i = 0; i + 1 < pts.size(); ++i) {
        const Vector3 &p = pts[i], &q = pts[i + 1];
        const float mx = (p.x + q.x) * 0.5f, mz = (p.z + q.z) * 0.5f;
        if (mx < c.x0 || mx >= x1 || mz < c.z0 || mz >= z1) continue; // cada trecho pertence a um bloco só
        const float dx = q.x - p.x, dz = q.z - p.z, len = std::sqrt(dx * dx + dz * dz);
        if (len < 0.05f) continue;
        const float ux = dx / len, uz = dz / len, nx = -uz * w * 0.5f, nz = ux * w * 0.5f;
        if (car) c.roadPieces.push_back({p.x, p.z, q.x, q.z, w});
        // pedaços de até 8 m (o relevo deforma cada vértice), esticados meia largura nas pontas (fecha as esquinas)
        const int steps = std::max(1, int(std::ceil(len / 8.f)));
        for (int s = 0; s < steps; ++s) {
          const float t0 = (s == 0 ? -w * 0.5f / len : float(s) / steps), t1 = (s == steps - 1 ? 1 + w * 0.5f / len : float(s + 1) / steps);
          const float ax = p.x + dx * t0, az = p.z + dz * t0, bx = p.x + dx * t1, bz = p.z + dz * t1;
          const Vector3 A{ax + nx, ter.height(ax + nx, az + nz) + lift, az + nz}, B{ax - nx, ter.height(ax - nx, az - nz) + lift, az - nz};
          const Vector3 C{bx - nx, ter.height(bx - nx, bz - nz) + lift, bz - nz}, D{bx + nx, ter.height(bx + nx, bz + nz) + lift, bz + nz};
          // ordem que deixa a face para cima
          const float cy = (B.z - A.z) * (C.x - A.x) - (B.x - A.x) * (C.z - A.z);
          if (cy > 0) c.roads.quad(A, B, C, D, col); else c.roads.quad(A, D, C, B, col);
        }
      }
      ++c.nRoads;
    }
  }
}

// ---------------- parques e água: polígono triangulado e subdividido para acompanhar o relevo ----------------
void ChunkBuilder::buildAreas(ChunkData &c, const MVT::Layer &L, int z, int tx, int ty, bool water) {
  std::vector<MVT::Ring> rings; std::vector<Vector3> pts; std::vector<Tri::P> poly; std::vector<std::uint32_t> tris;
  const float x1 = c.x0 + ChunkData::SIZE, z1 = c.z0 + ChunkData::SIZE;
  const Color col = water ? WATER : PARK;
  const float lift = water ? 0.06f : 0.05f;
  struct T3 { Tri::P a, b, c; };
  std::vector<T3> stack;
  for (const MVT::Feature &f : L.features) {
    if (f.type != 3) continue;
    if (!water) {
      const MVT::Value *sub = L.prop(f, "subtype"), *cls = L.prop(f, "class");
      const std::string k = (sub && sub->kind == MVT::Value::STR ? sub->s : "") + "/" + (cls && cls->kind == MVT::Value::STR ? cls->s : "");
      if (k.find("park") == std::string::npos && k.find("grass") == std::string::npos && k.find("recreation") == std::string::npos &&
          k.find("garden") == std::string::npos && k.find("cemetery") == std::string::npos && k.find("forest") == std::string::npos) continue;
    }
    MVT::geometry(f, rings);
    for (const MVT::Ring &r : rings) {
      if (r.size() < 4 || MVT::ringArea(r) <= 0) continue;
      toLocal(r, L.extent, z, tx, ty, pts);
      pts.pop_back();
      poly.clear(); for (const Vector3 &p : pts) poly.push_back({p.x, p.z});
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
        }
      }
    }
  }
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

bool ChunkBuilder::build(ChunkData &c) {
  c.x0 = c.cx * ChunkData::SIZE; c.z0 = c.cz * ChunkData::SIZE;
  const float x1 = c.x0 + ChunkData::SIZE, z1 = c.z0 + ChunkData::SIZE;
  ter.ensure(c.x0 - 20, c.z0 - 20, x1 + 20, z1 + 20);
  buildTerrain(c);
  double lonA, latA, lonB, latB;
  proj.toLonLat(c.x0, z1, lonA, latA); proj.toLonLat(x1, c.z0, lonB, latB); // canto sudoeste e nordeste
  std::vector<float> cv; std::vector<std::uint32_t> ci;
  for (int z : {14, 13}) {
    const int tx0 = int(TileMath::lon2x(lonA, z)), tx1 = int(TileMath::lon2x(lonB, z));
    const int ty0 = int(TileMath::lat2y(latB, z)), ty1 = int(TileMath::lat2y(latA, z));
    for (int tx = tx0; tx <= tx1; ++tx) for (int ty = ty0; ty <= ty1; ++ty) {
      if (z == 14) {
        if (TileP t = tile(pmBuild, "b", 14, tx, ty)) if (const MVT::Layer *L = t->layer("building")) buildBuildings(c, *L, 14, tx, ty, cv, ci);
        if (TileP t = tile(pmTrans, "t", 14, tx, ty)) if (const MVT::Layer *L = t->layer("segment")) buildRoads(c, *L, 14, tx, ty);
        if (TileP t = tile(pmPlaces, "p", 14, tx, ty)) if (const MVT::Layer *L = t->layer("place")) buildPlaces(c, *L, 14, tx, ty);
      } else if (TileP t = tile(pmBase, "a", 13, tx, ty)) {
        if (const MVT::Layer *L = t->layer("land_use")) buildAreas(c, *L, 13, tx, ty, false);
        if (const MVT::Layer *L = t->layer("water")) buildAreas(c, *L, 13, tx, ty, true);
      }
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
  c.ok = c.groundShape != nullptr;
  return c.ok;
}
