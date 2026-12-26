#include "map/Aerodromo.hpp"
#include "map/MapConfig.hpp"
#include "map/MVT.hpp"
#include "map/PMTiles.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>

float Aerodromo::comprimento() const { return std::hypot(b.x - a.x, b.y - a.y); }

bool Aerodromo::procurar(const Projection &proj, float x, float z, float raio) {
  constexpr int Z = 13; PMTiles pm(MapConfig::overtureUrl("base"), "overture/base"); double o, n, l, s; proj.toLonLat(x - raio, z - raio, o, n); proj.toLonLat(x + raio, z + raio, l, s);
  std::vector<Linha> pistas; std::vector<std::uint8_t> bytes; MVT::Tile t; std::vector<MVT::Ring> g; taxis.clear(); patios.clear(); ok = false;
  for (int tx = int(TileMath::lon2x(o, Z)); tx <= int(TileMath::lon2x(l, Z)); ++tx) for (int ty = int(TileMath::lat2y(n, Z)); ty <= int(TileMath::lat2y(s, Z)); ++ty) {
    if (!pm.tile(Z, tx, ty, bytes) || !MVT::decode(bytes, t)) continue;
    const MVT::Layer *L = t.layer("infrastructure"); if (!L) continue;
    for (const MVT::Feature &f : L->features) {
      const MVT::Value *c = L->prop(f, "class"); if (!c || c->kind != MVT::Value::STR) continue;
      std::vector<Linha> *para = c->s == "runway" && f.type == 2 ? &pistas : c->s == "taxiway" && f.type == 2 ? &taxis : c->s == "apron" && f.type == 3 ? &patios : nullptr; if (!para) continue;
      MVT::geometry(f, g);
      for (const MVT::Ring &r : g) {
        Linha q; for (const auto &p : r) { float px, pz; proj.toXZ(TileMath::x2lon(tx + double(p.x) / L->extent, Z), TileMath::y2lat(ty + double(p.y) / L->extent, Z), px, pz); q.p.push_back({px, pz}); }
        if (q.p.size() > (f.type == 3 ? 2u : 1u) && std::fabs(q.p[0].x - x) < raio && std::fabs(q.p[0].y - z) < raio) para->push_back(std::move(q));
        if (f.type == 3) break; // só o contorno de fora
      }
    }
  }
  // a pista pode vir em pedaços (um por ladrilho): junta os alinhados com o maior e fica com as pontas
  float maior = 0; Vector2 d{}; for (const Linha &q : pistas) if (const float c = std::hypot(q.p.back().x - q.p[0].x, q.p.back().y - q.p[0].y); c > maior) { maior = c; a = q.p[0]; b = q.p.back(); }
  if (maior < 150.f) return false;
  d = {(b.x - a.x) / maior, (b.y - a.y) / maior}; float m0 = 0, m1 = maior; const Vector2 a0 = a;
  for (const Linha &q : pistas) for (const Vector2 &p : q.p) { const float u = (p.x - a0.x) * d.x + (p.y - a0.y) * d.y, v = (p.x - a0.x) * d.y - (p.y - a0.y) * d.x; if (std::fabs(v) < 25.f) { m0 = std::min(m0, u); m1 = std::max(m1, u); } }
  a = {a0.x + d.x * m0, a0.y + d.y * m0}; b = {a0.x + d.x * m1, a0.y + d.y * m1}; return ok = true;
}
