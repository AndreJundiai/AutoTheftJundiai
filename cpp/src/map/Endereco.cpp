#include "map/Endereco.hpp"
#include "core/AllocCounter.hpp"
#include "game/Guia.hpp"
#include "game/PlacesIndex.hpp"
#include "map/MapConfig.hpp"
#include "map/MVT.hpp"
#include "map/Projection.hpp"
#include "net/Http.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <nlohmann/json.hpp>

namespace {
constexpr int ZE = 14; // endereços e ruas: só existem no z14

std::string urlCodificar(const std::string &s) {
  static const char *hx = "0123456789ABCDEF";
  std::string r;
  for (unsigned char c : s) {
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.') r += char(c);
    else if (c == ' ') r += '+';
    else { r += '%'; r += hx[c >> 4]; r += hx[c & 15]; }
  }
  return r;
}
double agoraS() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
/** Distância (m) aproximada entre dois pontos próximos. */
double distM(double lon0, double lat0, double lon1, double lat1) {
  const double kx = 111320.0 * std::cos(lat0 * ATJ_PI / 180.0), kz = 110540.0;
  return std::hypot((lon1 - lon0) * kx, (lat1 - lat0) * kz);
}
void copiar(char *dst, std::size_t cap, const std::string &s) { std::snprintf(dst, cap, "%s", s.c_str()); }
/** "SN (CONJUNTO ...)" / "S/N" → "s/n"; o resto como veio. */
std::string numeroBonito(const std::string &n) {
  const std::string a = Guia::semAcento(n);
  if (a.rfind("sn", 0) == 0 || a.rfind("s/n", 0) == 0 || a.rfind("s n", 0) == 0) return "s/n";
  return n;
}
int tileX(double lon) { return int(std::floor(Merc::x(lon) * double(1 << ZE))); }
int tileY(double lat) { return int(std::floor(Merc::y(lat) * double(1 << ZE))); }
}

// ---------------------------------------------------------------------------------------------------------------
std::string BuscaEndereco::normalizarRua(const std::string &s) {
  const std::string b = Guia::semAcento(s); // minúsculas, sem acento
  std::string pal, r;
  static const char *abrev[][2] = {{"r", "rua"}, {"av", "avenida"}, {"avda", "avenida"}, {"al", "alameda"}, {"tv", "travessa"}, {"trav", "travessa"},
                                   {"pc", "praca"}, {"pca", "praca"}, {"pq", "parque"}, {"estr", "estrada"}, {"rod", "rodovia"}, {"dr", "doutor"},
                                   {"dra", "doutora"}, {"prof", "professor"}, {"profa", "professora"}, {"eng", "engenheiro"}, {"cel", "coronel"},
                                   {"sen", "senador"}, {"dep", "deputado"}, {"pres", "presidente"}, {"sta", "santa"}, {"sto", "santo"},
                                   {"cap", "capitao"}, {"gen", "general"}, {"mal", "marechal"}, {"ten", "tenente"}, {"vl", "vila"}, {"jd", "jardim"}};
  auto fecha = [&] {
    if (pal.empty()) return;
    for (const auto &a : abrev) if (pal == a[0]) { pal = a[1]; break; }
    if (pal != "de" && pal != "da" && pal != "do" && pal != "dos" && pal != "das" && pal != "e") { if (!r.empty()) r += ' '; r += pal; }
    pal.clear();
  };
  for (char c : b) {
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) pal += c;
    else fecha();
  }
  fecha();
  return r;
}

std::string BuscaEndereco::tituloRua(const std::string &s) {
  std::string r, pal;
  auto fecha = [&] {
    if (pal.empty()) return;
    std::string p = Guia::semAcento(pal);
    if (!r.empty() && (p == "de" || p == "da" || p == "do" || p == "dos" || p == "das" || p == "e")) r += p;
    else { for (std::size_t i = 0; i < pal.size(); ++i) r += i == 0 ? pal[i] : char(std::tolower((unsigned char)pal[i])); }
    pal.clear();
  };
  for (char c : s) {
    if (c == ' ') { fecha(); r += ' '; continue; }
    pal += c;
  }
  fecha();
  return r;
}

BuscaEndereco::BuscaEndereco(const EstiloMapa &e, const Guia *g, const PlacesIndex *idx, const Projection *p)
    : est(e), guia(g), lugares(idx), proj(p), pmEnd(MapConfig::overtureUrl("addresses"), "overture/addresses"),
      pmTrans(MapConfig::overtureUrl("transportation"), "overture/transportation") {}

BuscaEndereco::~BuscaEndereco() { parar(); }

void BuscaEndereco::iniciar() {
  if (th.joinable()) return;
  fim = acabou = false;
  th = std::thread([this] { Alloc::threadDeFundo(); laco(); acabou = true; });
}

void BuscaEndereco::mandarParar() {
  { std::lock_guard<std::mutex> lk(m); fim = true; }
  cv.notify_all();
}

void BuscaEndereco::parar() {
  mandarParar();
  if (th.joinable()) th.join();
}

void BuscaEndereco::buscar(const char *texto) {
  { std::lock_guard<std::mutex> lk(m); pedidoBusca = texto; temBusca = true; }
  cv.notify_all();
}

void BuscaEndereco::ondeFica(double lon, double lat) {
  { std::lock_guard<std::mutex> lk(m); revLon = lon; revLat = lat; temRev = true; revPronto = false; }
  cv.notify_all();
}

int BuscaEndereco::resultados(Resultado *out, int max) {
  std::lock_guard<std::mutex> lk(m);
  const int n = std::min(max, nRes);
  for (int i = 0; i < n; ++i) out[i] = res[i];
  return n;
}

bool BuscaEndereco::reverso(Resultado &out) {
  std::lock_guard<std::mutex> lk(m);
  if (!revPronto) return false;
  out = rev; revPronto = false;
  return true;
}

void BuscaEndereco::laco() {
  while (true) {
    std::string q; double lon = 0, lat = 0; bool b = false, r = false;
    {
      std::unique_lock<std::mutex> lk(m);
      cv.wait(lk, [&] { return fim.load() || temBusca || temRev; });
      if (fim) return;
      if (temRev) { r = true; lon = revLon; lat = revLat; temRev = false; }
      else if (temBusca) { b = true; q = pedidoBusca; temBusca = false; }
    }
    trabalhando = true;
    if (r) fazerReverso(lon, lat);
    if (b) fazerBusca(q);
    trabalhando = false;
  }
}

// ---------------------------------------------------------------------------------------------------------------
// Endereços do Overture (z14): rua, número, CEP
// ---------------------------------------------------------------------------------------------------------------
const std::vector<BuscaEndereco::Endereco> *BuscaEndereco::tileEnderecos(int x, int y) {
  const std::uint64_t k = (std::uint64_t(x) << 32) | std::uint32_t(y);
  if (auto it = cacheEnd.find(k); it != cacheEnd.end()) return &it->second;
  std::vector<std::uint8_t> bytes; MVT::Tile t;
  std::vector<Endereco> v;
  if (pmEnd.tile(ZE, x, y, bytes) && MVT::decode(bytes, t))
    if (const MVT::Layer *ly = t.layer("address")) {
      std::vector<MVT::Ring> g;
      v.reserve(ly->features.size());
      for (const MVT::Feature &f : ly->features) {
        const MVT::Value *rua = ly->prop(f, "street"), *num = ly->prop(f, "number"), *cep = ly->prop(f, "postcode");
        if (!rua || rua->kind != MVT::Value::STR || !num) continue;
        g.clear(); MVT::geometry(f, g);
        if (g.empty() || g[0].empty()) continue;
        Endereco e;
        e.lon = float(Merc::lon((double(x) + double(g[0][0].x) / ly->extent) / double(1 << ZE)));
        e.lat = float(Merc::lat((double(y) + double(g[0][0].y) / ly->extent) / double(1 << ZE)));
        e.rua = rua->s; e.ruaNorm = normalizarRua(rua->s);
        e.numero = num->kind == MVT::Value::STR ? num->s : std::to_string(long(num->d));
        if (cep && cep->kind == MVT::Value::STR) e.cep = cep->s;
        v.push_back(std::move(e));
      }
    }
  cacheEnd[k] = std::move(v); ordemEnd.push_back(k);
  if (ordemEnd.size() > 10) { cacheEnd.erase(ordemEnd.front()); ordemEnd.erase(ordemEnd.begin()); }
  return &cacheEnd[k];
}

/** Número `numero` da rua `ruaNorm` perto de (lon, lat): exato, senão o mais perto do mesmo lado (par/ímpar). */
bool BuscaEndereco::acharNumero(const std::string &ruaNorm, int numero, double lon, double lat, Resultado &r) {
  auto mesmaRua = [&](const std::string &a) {
    if (a == ruaNorm) return true;
    // sem o tipo de via de um dos lados ("retiro" x "rua retiro")
    const std::size_t pa = a.find(' '), pb = ruaNorm.find(' ');
    return (pa != std::string::npos && a.compare(pa + 1, std::string::npos, ruaNorm) == 0) ||
           (pb != std::string::npos && ruaNorm.compare(pb + 1, std::string::npos, a) == 0);
  };
  const Endereco *melhor = nullptr; int dif = 1 << 30; bool achouRua = false;
  const int tx = tileX(lon), ty = tileY(lat);
  for (int anel = 0; anel <= 1 && dif != 0; ++anel) // o tile do ponto e, se a rua continuar, os 8 vizinhos
    for (int dy = -anel; dy <= anel; ++dy)
      for (int dx = -anel; dx <= anel; ++dx) {
        if (anel == 1 && dx == 0 && dy == 0) continue;
        if (anel == 1 && !achouRua) continue; // a rua nem aparece aqui: não baixa os vizinhos
        const std::vector<Endereco> *v = tileEnderecos(tx + dx, ty + dy);
        if (!v) continue;
        for (const Endereco &e : *v) {
          if (!mesmaRua(e.ruaNorm)) continue;
          achouRua = true;
          const int n = std::atoi(e.numero.c_str());
          if (n <= 0) continue;
          int d = std::abs(n - numero);
          if ((n & 1) != (numero & 1)) d += 100000; // outro lado da rua: só se não houver do mesmo lado
          if (d < dif) { dif = d; melhor = &e; }
        }
      }
  if (!melhor) return false;
  r.lon = melhor->lon; r.lat = melhor->lat; r.exato = dif == 0;
  const std::string rua = tituloRua(melhor->rua);
  if (dif == 0) std::snprintf(r.titulo, sizeof r.titulo, "%s, %d", rua.c_str(), numero);
  else std::snprintf(r.titulo, sizeof r.titulo, "%s, %d (perto do nº %s)", rua.c_str(), numero, melhor->numero.c_str());
  std::snprintf(r.sub, sizeof r.sub, "%s%s%sJundiaí · endereço do mapa", melhor->cep.empty() ? "" : "CEP ", melhor->cep.c_str(), melhor->cep.empty() ? "" : " · ");
  return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Busca por texto
// ---------------------------------------------------------------------------------------------------------------
void BuscaEndereco::fazerBusca(const std::string &q0) {
  Resultado out[MAX_RES]; int n = 0;
  auto dentro = [&](double lon, double lat) { return lon >= est.oeste && lon <= est.leste && lat >= est.sul && lat <= est.norte; };
  // número da casa: o último grupo de dígitos ("Rua do Retiro, 663" / "rua do retiro 663")
  std::string q = q0, rua = q0; int numero = 0;
  {
    std::size_t fimN = q.find_last_of("0123456789");
    if (fimN != std::string::npos) {
      std::size_t ini = fimN; while (ini > 0 && std::isdigit((unsigned char)q[ini - 1])) --ini;
      bool noFim = true; // só conta como número da casa se vier no fim ("Av. 9 de Julho" não é o nº 9)
      for (std::size_t i = fimN + 1; i < q.size(); ++i) if (std::isalnum((unsigned char)q[i])) noFim = false;
      if (noFim && fimN - ini < 6 && ini > 0) { numero = std::atoi(q.substr(ini, fimN - ini + 1).c_str()); rua = q.substr(0, ini); }
    }
    while (!rua.empty() && (rua.back() == ' ' || rua.back() == ',' || rua.back() == '-' || rua.back() == '.')) rua.pop_back();
    if (rua.size() > 3 && Guia::semAcento(rua.substr(rua.size() - 2)) == "n") rua.resize(rua.size() - 2);
  }
  const std::string qa = Guia::semAcento(q0);
  // 1) lugares do Guia de Jundiaí (os do jogo) cujo nome tem o texto
  if (float x, z; lugares && proj && qa.size() >= 4 && std::string("aeroporto de jundiai").find(qa) != std::string::npos && lugares->aeroporto(x, z) && n < 3) {
    Resultado &r = out[n++]; proj->toLonLat(x, z, r.lon, r.lat); copiar(r.titulo, sizeof r.titulo, std::string("Aeroporto de Jundiaí")); std::snprintf(r.sub, sizeof r.sub, "Viagens para outras cidades"); r.exato = true;
  }
  if (guia && lugares && proj && qa.size() >= 3)
    for (std::size_t i = 0; i < guia->lugares.size() && n < 3; ++i) {
      const Lugar &l = guia->lugares[i];
      if (Guia::semAcento(l.nome).find(qa) == std::string::npos) continue;
      float x, z;
      if (!lugares->get(int(i), x, z)) continue;
      Resultado &r = out[n++];
      proj->toLonLat(x, z, r.lon, r.lat);
      copiar(r.titulo, sizeof r.titulo, l.nome);
      std::snprintf(r.sub, sizeof r.sub, "%s · Guia de Jundiaí", l.categoria.c_str());
      r.exato = true;
    }
  // 2) geocodificador (OpenStreetMap), no máximo 1 pedido por segundo
  if (!est.geocodificar.empty()) {
    const double espera = 1.1 - (agoraS() - ultimoPedido);
    if (espera > 0) std::this_thread::sleep_for(std::chrono::milliseconds(int(espera * 1000)));
    ultimoPedido = agoraS();
    std::vector<std::uint8_t> b;
    const long cod = Http::get(est.geocodificar + urlCodificar(q0 + est.sufixoBusca), b);
    nlohmann::json j = cod == 200 ? nlohmann::json::parse(b.begin(), b.end(), nullptr, false) : nlohmann::json();
    if ((!j.is_array() || j.empty()) && numero > 0 && cod == 200) { // com o número o OSM às vezes não acha: só a rua
      const double e2 = 1.1 - (agoraS() - ultimoPedido);
      if (e2 > 0) std::this_thread::sleep_for(std::chrono::milliseconds(int(e2 * 1000)));
      ultimoPedido = agoraS(); b.clear();
      if (Http::get(est.geocodificar + urlCodificar(rua + est.sufixoBusca), b) == 200) j = nlohmann::json::parse(b.begin(), b.end(), nullptr, false);
    }
    if (j.is_array()) {
      int refinados = 0;
      for (const auto &it : j) {
        if (n >= MAX_RES) break;
        const double lat = std::atof(it.value("lat", "0").c_str()), lon = std::atof(it.value("lon", "0").c_str());
        if (!dentro(lon, lat)) continue;
        const nlohmann::json ad = it.contains("address") && it["address"].is_object() ? it["address"] : nlohmann::json::object();
        const std::string via = ad.value("road", ad.value("pedestrian", ad.value("footway", "")));
        const std::string bairro = ad.value("suburb", ad.value("neighbourhood", ad.value("city_district", ad.value("quarter", ""))));
        const std::string casa = ad.value("house_number", "");
        std::string nome = it.value("name", "");
        // comércio tem dono e marca: do que não é rua, bairro ou lugar público aparece só o endereço
        if (const std::string cl = it.value("category", it.value("class", "")); cl != "place" && cl != "boundary" && cl != "highway" && cl != "natural" && cl != "waterway" && cl != "railway" && cl != "historic" && it.value("type", "") != "park") nome.clear();
        Resultado r{};
        r.lon = lon; r.lat = lat; r.exato = !casa.empty();
        // 3) número da casa no Overture: o ponto exato do imóvel (o OSM quase nunca tem os números de Jundiaí)
        if (numero > 0 && !via.empty() && casa.empty() && refinados < 2) {
          ++refinados;
          Resultado e{};
          if (acharNumero(normalizarRua(via), numero, lon, lat, e)) {
            r = e;
            if (e.exato) std::snprintf(r.titulo, sizeof r.titulo, "%s, %d", via.c_str(), numero); // com acento, do OSM
            if (!bairro.empty()) { char s2[256]; std::snprintf(s2, sizeof s2, "%s · %s", bairro.c_str(), r.sub); copiar(r.sub, sizeof r.sub, s2); }
          }
        }
        if (!r.titulo[0]) {
          if (!nome.empty() && nome != via) std::snprintf(r.titulo, sizeof r.titulo, "%s", nome.c_str());
          else if (!via.empty()) std::snprintf(r.titulo, sizeof r.titulo, "%s%s%s", via.c_str(), casa.empty() ? "" : ", ", casa.c_str());
          else copiar(r.titulo, sizeof r.titulo, nome.empty() ? (bairro.empty() ? std::string("Lugar no mapa") : bairro) : nome);
          std::snprintf(r.sub, sizeof r.sub, "%s%s%s%sJundiaí", (!nome.empty() && nome != via) ? via.c_str() : "", (!nome.empty() && nome != via && !via.empty()) ? " · " : "",
                        bairro.c_str(), bairro.empty() ? "" : " · ");
        }
        bool repetido = false; // o OSM devolve a mesma rua em vários trechos
        for (int i = 0; i < n; ++i) if (std::strcmp(out[i].titulo, r.titulo) == 0) repetido = true;
        if (!repetido) out[n++] = r;
      }
    } else if (cod != 200 && n == 0) {
      Resultado &r = out[n++];
      r = Resultado{}; r.lon = r.lat = 0; r.exato = false;
      copiar(r.titulo, sizeof r.titulo, "Sem resposta da busca");
      copiar(r.sub, sizeof r.sub, "Sem internet? Toque no mapa para escolher o lugar");
    }
  }
  std::lock_guard<std::mutex> lk(m);
  nRes = n;
  for (int i = 0; i < n; ++i) res[i] = out[i];
  ver++;
}

// ---------------------------------------------------------------------------------------------------------------
// Toque no mapa → endereço
// ---------------------------------------------------------------------------------------------------------------
void BuscaEndereco::fazerReverso(double lon, double lat) {
  Resultado r{}; r.lon = lon; r.lat = lat; r.exato = false;
  const Endereco *melhor = nullptr; double dm = est.raioEndereco;
  const int tx = tileX(lon), ty = tileY(lat);
  if (const std::vector<Endereco> *v = tileEnderecos(tx, ty))
    for (const Endereco &e : *v) { const double d = distM(lon, lat, e.lon, e.lat); if (d < dm) { dm = d; melhor = &e; } }
  if (melhor) {
    std::snprintf(r.titulo, sizeof r.titulo, "%s, %s", tituloRua(melhor->rua).c_str(), numeroBonito(melhor->numero).c_str());
    std::snprintf(r.sub, sizeof r.sub, "%s%s%sJundiaí", melhor->cep.empty() ? "" : "CEP ", melhor->cep.c_str(), melhor->cep.empty() ? "" : " · ");
    r.exato = true;
  } else { // sem imóvel perto: o nome da rua mais perto (tile de ruas do mapa)
    std::vector<std::uint8_t> bytes; MVT::Tile t; double dr = 45; std::string nome;
    if (pmTrans.tile(ZE, tx, ty, bytes) && MVT::decode(bytes, t))
      if (const MVT::Layer *ly = t.layer("segment")) {
        std::vector<MVT::Ring> g;
        const double ex = double(ly->extent);
        for (const MVT::Feature &f : ly->features) {
          const MVT::Value *nm = ly->prop(f, "@name");
          if (f.type != 2 || !nm || nm->kind != MVT::Value::STR || nm->s.empty()) continue;
          g.clear(); MVT::geometry(f, g);
          for (const MVT::Ring &rg : g)
            for (const MVT::Point &p : rg) {
              const double plon = Merc::lon((tx + p.x / ex) / double(1 << ZE)), plat = Merc::lat((ty + p.y / ex) / double(1 << ZE));
              const double d = distM(lon, lat, plon, plat);
              if (d < dr) { dr = d; nome = nm->s; }
            }
        }
      }
    if (!nome.empty()) { copiar(r.titulo, sizeof r.titulo, nome); copiar(r.sub, sizeof r.sub, "Jundiaí"); }
    else {
      copiar(r.titulo, sizeof r.titulo, "Ponto no mapa");
      std::snprintf(r.sub, sizeof r.sub, "%.5f, %.5f · Jundiaí", lat, lon);
    }
  }
  std::lock_guard<std::mutex> lk(m);
  rev = r; revPronto = true;
}
