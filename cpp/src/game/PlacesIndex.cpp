#include "game/PlacesIndex.hpp"
#include "viagem/CityGenerator.hpp"
#include "core/AllocCounter.hpp"
#include "map/MapConfig.hpp"
#include "map/MVT.hpp"
#include "map/PMTiles.hpp"
#include "net/Http.hpp"
#include <nlohmann/json.hpp>
#include <cmath>

const Aerodromo *PlacesIndex::pista() const { if (const CityGenerator *c = cidade) return c->pista().ok ? &c->pista() : nullptr; return fin && aero.ok ? &aero : nullptr; }
bool PlacesIndex::get(int i, float &x, float &z) const {
  if (cidade.load()) return false;
  std::lock_guard<std::mutex> lk(m);
  if (i < 0 || std::size_t(i) >= pos.size() || !pos[std::size_t(i)].ok) return false;
  x = pos[std::size_t(i)].x; z = pos[std::size_t(i)].z;
  return true;
}
bool PlacesIndex::publico(int tipo, float &x, float &z) const {
  if (const CityGenerator *c = cidade) { if (!cat || tipo < 0) return false; const std::string &id = cat->tipos[std::size_t(tipo)].id; return c->maisPerto(id == "delegacia" ? "police_station" : id.c_str(), x, z); }
  std::lock_guard<std::mutex> lk(m); float bd = 1e18f; int b = -1;
  for (int i = 0; i < nPub; ++i) if (pub[i].tipo == tipo) { const float d = (pub[i].x - x) * (pub[i].x - x) + (pub[i].z - z) * (pub[i].z - z); if (d < bd) { bd = d; b = i; } }
  if (b < 0) return false;
  x = pub[b].x; z = pub[b].z; return true;
}
int PlacesIndex::found() const { std::lock_guard<std::mutex> lk(m); int n = 0; for (const P &p : pos) n += p.ok; return n; }

bool PlacesIndex::doOsm(long long way, bool baixar, double &lon, double &lat) {
  const std::string id = std::to_string(way), arq = Http::cacheDir() + "/osm/way-" + id + ".json";
  std::vector<std::uint8_t> bytes;
  const bool doCache = Http::readFile(arq, bytes);
  if (!doCache && (!baixar || Http::get("https://api.openstreetmap.org/api/0.6/way/" + id + "/full.json", bytes) != 200)) return false;
  const nlohmann::json j = nlohmann::json::parse(bytes.begin(), bytes.end(), nullptr, false);
  int n = 0; lon = lat = 0; // meio dos pontos do objeto
  if (j.is_object() && j.contains("elements")) for (const auto &e : j["elements"]) if (e.value("type", "") == "node") { lat += e.value("lat", 0.0); lon += e.value("lon", 0.0); ++n; }
  if (!n) return false;
  lon /= n; lat /= n;
  if (!doCache) Http::writeFile(arq, bytes);
  return true;
}

bool PlacesIndex::porNome(int i, float &x, float &z) const {
  if (const CityGenerator *c = cidade) { if (i != aeroI || !c->pista().ok) return false; x = c->terminal().x; z = c->terminal().y; return true; }
  if (i < 0 || i >= int(nom.size()) || !fin) return false; // só no fim da varredura: o lugar não muda depois de escolhido
  std::lock_guard<std::mutex> lk(m); const P &p = nom[std::size_t(i)].p; if (p.ok) { x = p.x; z = p.z; } return p.ok;
}

bool PlacesIndex::rua(int i, float &x, float &z) const {
  if (cidade.load() || i < 0 || i >= int(pontoRua.size())) return false;
  std::lock_guard<std::mutex> lk(m); const P &p = pontoRua[std::size_t(i)]; if (p.ok) { x = p.x; z = p.z; } return p.ok;
}

bool PlacesIndex::aeroporto(float &x, float &z) const {
  if (cidade.load() || fin) return porNome(aeroI, x, z);
  if (aeroI < 0 || aeroI >= int(nom.size())) return false;
  std::lock_guard<std::mutex> lk(m); const P &p = nom[std::size_t(aeroI)].p; if (p.ok) { x = p.x; z = p.z; } return p.ok;
}

void PlacesIndex::run() {
  Alloc::threadDeFundo();
  PMTiles pm(MapConfig::overtureUrl("places"), "overture/places");
  const int z = 14;
  const int x0 = int(TileMath::lon2x(MapConfig::OESTE, z)), x1 = int(TileMath::lon2x(MapConfig::LESTE, z));
  const int y0 = int(TileMath::lat2y(MapConfig::NORTE, z)), y1 = int(TileMath::lat2y(MapConfig::SUL, z));
  total = (x1 - x0 + 1) * (y1 - y0 + 1);
  float cxJ, czJ; proj.toXZ(MapConfig::CENTRO_LON, MapConfig::CENTRO_LAT, cxJ, czJ);
  std::vector<std::uint8_t> bytes; std::vector<MVT::Ring> pts; MVT::Tile t;
  // do Centro para fora: os lugares mais usados aparecem primeiro
  const int cx = int(TileMath::lon2x(MapConfig::CENTRO_LON, z)), cy = int(TileMath::lat2y(MapConfig::CENTRO_LAT, z));
  for (int r = 0; r <= std::max(x1 - x0, y1 - y0) && !stop; ++r)
    for (int tx = cx - r; tx <= cx + r && !stop; ++tx) for (int ty = cy - r; ty <= cy + r && !stop; ++ty) {
      if (std::max(std::abs(tx - cx), std::abs(ty - cy)) != r || tx < x0 || tx > x1 || ty < y0 || ty > y1) continue;
      ++done;
      if (!pm.tile(z, tx, ty, bytes) || !MVT::decode(bytes, t)) continue;
      const MVT::Layer *L = t.layer("place");
      if (!L) continue;
      for (const MVT::Feature &f : L->features) {
        const MVT::Value *nm = L->prop(f, "@name");
        if (f.type != 1 || !nm || nm->kind != MVT::Value::STR) continue;
        const int i = guia.match(nm->s);
        int tp = -1;
        if (cat && nPub < MAX_PUB) { // hospital e delegacia de verdade, pelo mesmo critério que abre o prédio (ChunkBuilder)
          const MVT::Value *ct = L->prop(f, "basic_category");
          tp = cat->tipoDe(ct && ct->kind == MVT::Value::STR ? ct->s : std::string(), Guia::semAcento(nm->s));
          if (tp >= 0 && cat->tipos[std::size_t(tp)].id != "hospital" && cat->tipos[std::size_t(tp)].id != "delegacia") tp = -1;
        }
        int nq = -1; if (!nom.empty()) { const std::string sem = Guia::semAcento(nm->s); for (std::size_t q = 0; q < nom.size() && nq < 0; ++q) for (const std::string &b : nom[q].nomes) if (sem.find(b) != std::string::npos) { nq = int(q); break; } }
        int nr = -1; // rua procurada: o endereço do lugar, só os de Jundiaí
        if (const MVT::Value *en = chaveRua.empty() ? nullptr : L->prop(f, "addresses"); en && en->kind == MVT::Value::STR) {
          const auto j = nlohmann::json::parse(en->s, nullptr, false); char ch[96];
          if (j.is_array() && !j.empty() && j[0].is_object() && j[0].contains("freeform") && j[0]["freeform"].is_string() && j[0].contains("locality") && j[0]["locality"].is_string() && Guia::semAcento(j[0]["locality"].get<std::string>()) == "jundiai") {
            Guia::chaveRua(j[0]["freeform"].get_ref<const std::string &>().c_str(), ch, sizeof ch); for (std::size_t q = 0; q < chaveRua.size() && nr < 0; ++q) if (chaveRua[q] == ch && !pontoRua[q].ok) nr = int(q);
          }
        }
        if (i < 0 && tp < 0 && nq < 0 && nr < 0) continue;
        MVT::geometry(f, pts);
        if (pts.empty() || pts[0].empty()) continue;
        const double lon = TileMath::x2lon(tx + double(pts[0][0].x) / L->extent, z), lat = TileMath::y2lat(ty + double(pts[0][0].y) / L->extent, z);
        float x, zz; proj.toXZ(lon, lat, x, zz);
        if (tp >= 0) { std::lock_guard<std::mutex> lk(m); if (nPub < MAX_PUB) pub[nPub++] = {tp, x, zz}; }
        if (nq >= 0) { std::lock_guard<std::mutex> lk(m); P &p = nom[std::size_t(nq)].p; if (!p.ok || nm->s.size() < p.len) { p = {true, x, zz, nm->s.size(), 0}; TraceLog(LOG_INFO, "RJ: lugar pelo nome: %s", nm->s.c_str()); } }
        if (nr >= 0) { std::lock_guard<std::mutex> lk(m); pontoRua[std::size_t(nr)] = {true, x, zz, 0, 0}; }
        if (i < 0) continue;
        const Lugar &Lg = guia.lugares[std::size_t(i)];
        const float dc = std::hypot(x - cxJ, zz - czJ) / 1000.f;
        if ((Lg.raioKm > 0 && dc > Lg.raioKm) || (Lg.raioMinKm > 0 && dc < Lg.raioMinKm)) continue;
        std::lock_guard<std::mutex> lk(m);
        P &p = pos[std::size_t(i)];
        // nome mais curto vence (o lugar em si, não uma loja dentro dele); empate: mais perto do Centro
        if (!p.ok || nm->s.size() < p.len || (nm->s.size() == p.len && dc < p.dc)) p = {true, x, zz, nm->s.size(), dc};
      }
    }
  for (std::size_t i = 0; i < guia.lugares.size() && !stop; ++i) if (guia.lugares[i].osmWay) { // o ponto do Overture está noutro lugar
    double lon, lat; if (!doOsm(guia.lugares[i].osmWay, true, lon, lat)) continue; // sem rede: fica o ponto do mapa
    float x, zz; proj.toXZ(lon, lat, x, zz);
    std::lock_guard<std::mutex> lk(m); pos[i] = {true, x, zz, 0, 0};
  }
  if (aeroI >= 0 && nom[std::size_t(aeroI)].p.ok && !stop) { const P &p = nom[std::size_t(aeroI)].p; if (aero.procurar(proj, p.x, p.z, 1800.f)) TraceLog(LOG_INFO, "RJ: aeroporto: pista de %.0f m no mapa, %d faixas de taxi, %d patios", double(aero.comprimento()), int(aero.taxis.size()), int(aero.patios.size())); }
  fin = true;
}
