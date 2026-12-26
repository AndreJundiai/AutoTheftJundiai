#include "map/MapaTiles.hpp"
#include "platform/Memoria.hpp"
#include "core/AllocCounter.hpp"
#include "map/MapConfig.hpp"
#include "map/Projection.hpp"
#include "render/Pintor.hpp"
#include "net/Http.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <nlohmann/json.hpp>

using namespace MapaEstilo;

// ---------------------------------------------------------------------------------------------------------------
// Estilo (cpp/data/mapa.json)
// ---------------------------------------------------------------------------------------------------------------
namespace {
Color corJ(const nlohmann::json &j, const char *k, Color padrao) {
  if (!j.contains(k) || !j[k].is_string()) return padrao;
  const std::string s = j[k].get<std::string>();
  if (s.size() != 7 || s[0] != '#') return padrao;
  const unsigned v = unsigned(std::stoul(s.substr(1), nullptr, 16));
  return Color{(unsigned char)(v >> 16), (unsigned char)(v >> 8), (unsigned char)v, 255};
}
}

bool EstiloMapa::carregar(const std::string &arquivo) {
  // padrões (o mapa funciona mesmo sem o arquivo)
  fill[PEDESTRE] = {233, 229, 222, 255}; fill[TRILHO] = {179, 174, 166, 255}; fill[RUA] = WHITE; fill[AVENIDA] = WHITE;
  fill[PRINCIPAL] = {253, 226, 147, 255}; fill[RODOVIA] = {248, 200, 108, 255};
  borda[PEDESTRE] = borda[TRILHO] = Color{0, 0, 0, 0}; borda[RUA] = {217, 214, 208, 255}; borda[AVENIDA] = {201, 197, 189, 255};
  borda[PRINCIPAL] = {236, 196, 106, 255}; borda[RODOVIA] = {217, 164, 65, 255};
  for (const char *c : {"residential", "unclassified", "living_street", "service", "unknown"}) classe[c] = RUA;
  for (const char *c : {"secondary", "tertiary"}) classe[c] = AVENIDA;
  for (const char *c : {"primary"}) classe[c] = PRINCIPAL;
  for (const char *c : {"motorway", "trunk"}) classe[c] = RODOVIA;
  for (const char *c : {"footway", "pedestrian", "path", "steps", "cycleway", "track"}) classe[c] = PEDESTRE;
  for (const char *c : {"park", "garden", "grass", "recreation_ground", "pitch", "cemetery"}) classe[c] = PARQUE;
  for (const char *c : {"forest", "wood", "shrub"}) classe[c] = MATA;
  geocodificar = "https://nominatim.openstreetmap.org/search?format=jsonv2&limit=6&addressdetails=1&countrycodes=br"
                 "&viewbox=-47.05,-23.05,-46.75,-23.35&bounded=1&q=";
  std::vector<std::uint8_t> b;
  FILE *f = std::fopen(arquivo.c_str(), "rb");
  if (!f) return false;
  char buf[4096]; std::size_t n;
  while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) b.insert(b.end(), buf, buf + n);
  std::fclose(f);
  const nlohmann::json j = nlohmann::json::parse(b.begin(), b.end(), nullptr, false);
  if (!j.is_object()) return false;
  zoomMin = j.value("zoom_min", zoomMin); zoomMax = j.value("zoom_max", zoomMax); zoomInicial = j.value("zoom_inicial", zoomInicial);
  if (j.contains("limite")) {
    const auto &l = j["limite"];
    oeste = l.value("oeste", oeste); sul = l.value("sul", sul); leste = l.value("leste", leste); norte = l.value("norte", norte);
  }
  geocodificar = j.value("geocodificar", geocodificar);
  sufixoBusca = j.value("sufixo_busca", sufixoBusca);
  raioEndereco = j.value("raio_endereco_m", raioEndereco);
  if (j.contains("cores")) {
    const auto &c = j["cores"];
    fundo = corJ(c, "fundo", fundo); parque = corJ(c, "parque", parque); mata = corJ(c, "mata", mata);
    agua = corJ(c, "agua", agua); aguaBorda = corJ(c, "agua_borda", aguaBorda);
    predio = corJ(c, "predio", predio); predioBorda = corJ(c, "predio_borda", predioBorda);
    fill[RUA] = corJ(c, "rua", fill[RUA]); borda[RUA] = corJ(c, "rua_borda", borda[RUA]);
    fill[AVENIDA] = corJ(c, "avenida", fill[AVENIDA]); borda[AVENIDA] = corJ(c, "avenida_borda", borda[AVENIDA]);
    fill[PRINCIPAL] = corJ(c, "principal", fill[PRINCIPAL]); borda[PRINCIPAL] = corJ(c, "principal_borda", borda[PRINCIPAL]);
    fill[RODOVIA] = corJ(c, "rodovia", fill[RODOVIA]); borda[RODOVIA] = corJ(c, "rodovia_borda", borda[RODOVIA]);
    fill[TRILHO] = corJ(c, "trilho", fill[TRILHO]); fill[PEDESTRE] = corJ(c, "pedestre", fill[PEDESTRE]);
    textoRua = corJ(c, "texto_rua", textoRua); pino = corJ(c, "pino", pino); azul = corJ(c, "azul", azul);
  }
  if (j.contains("larguras")) {
    const auto &l = j["larguras"];
    const char *nomes[6] = {"pedestre", "trilho", "rua", "avenida", "principal", "rodovia"};
    for (int i = 0; i < 6; ++i) largura[i] = l.value(nomes[i], largura[i]);
    bordaLarg = l.value("borda", bordaLarg);
  }
  if (j.contains("classes")) {
    const char *nomes[8] = {"pedestre", "trilho", "rua", "avenida", "principal", "rodovia", "parque", "mata"};
    for (int i = 0; i < 8; ++i)
      if (j["classes"].contains(nomes[i]))
        for (const auto &c : j["classes"][nomes[i]]) if (c.is_string()) classe[c.get<std::string>()] = std::uint8_t(i);
  }
  return true;
}

std::uint8_t EstiloMapa::categoria(const char *cls) const {
  if (!cls || !*cls) return NENHUMA;
  const auto it = classe.find(cls);
  return it == classe.end() ? std::uint8_t(NENHUMA) : it->second;
}

double Merc::x(double lon) { return (lon + 180.0) / 360.0; }
double Merc::y(double lat) { const double r = lat * ATJ_PI / 180.0; return (1.0 - std::log(std::tan(r) + 1.0 / std::cos(r)) / ATJ_PI) / 2.0; }
double Merc::lon(double mx) { return mx * 360.0 - 180.0; }
double Merc::lat(double my) { const double n = ATJ_PI - 2.0 * ATJ_PI * my; return 180.0 / ATJ_PI * std::atan(0.5 * (std::exp(n) - std::exp(-n))); }

// ---------------------------------------------------------------------------------------------------------------
// Thread de desenho
// ---------------------------------------------------------------------------------------------------------------
MapaTiles::MapaTiles(const EstiloMapa &e)
    : est(e), pmTrans(MapConfig::overtureUrl("transportation"), "overture/transportation"), pmBase(MapConfig::overtureUrl("base"), "overture/base"),
      pmBuild(MapConfig::overtureUrl("buildings"), "overture/buildings") {}

MapaTiles::~MapaTiles() { parar(); }

void MapaTiles::iniciar() {
  if (th.joinable()) return;
  fim = acabou = false;
  th = std::thread([this] { Alloc::threadDeFundo(); laco(); acabou = true; });
}

void MapaTiles::parar() {
  fim = true;
  if (th.joinable()) th.join();
}

void MapaTiles::desejar(const Chave *ks, int n) {
  std::lock_guard<std::mutex> lk(m);
  quero.assign(ks, ks + n);
}

bool MapaTiles::pegar(Pronto &out) {
  std::lock_guard<std::mutex> lk(m);
  if (prontos.empty()) return false;
  out = std::move(prontos.front());
  prontos.pop_front();
  return true;
}

MapaTiles::TileP MapaTiles::fonte(PMTiles &pm, int tema, int z, int x, int y) {
  const std::uint64_t k = (std::uint64_t(tema) << 60) | (std::uint64_t(z) << 52) | (std::uint64_t(x) << 26) | std::uint64_t(y);
  if (auto it = cacheFonte.find(k); it != cacheFonte.end()) return it->second;
  if (fim) return nullptr; // já mandaram parar: não baixa mais nada
  std::vector<std::uint8_t> bytes;
  auto t = std::make_shared<MVT::Tile>();
  if (!pm.tile(z, x, y, bytes) || !MVT::decode(bytes, *t)) t = nullptr;
  cacheFonte[k] = t; ordemFonte.push_back(k);
  while (ordemFonte.size() > (Memoria::economia() ? 6u : 14u)) { cacheFonte.erase(ordemFonte.front()); ordemFonte.pop_front(); } // só esta thread usa
  return t;
}

void MapaTiles::laco() {
  while (!fim) {
    Chave k{-1, 0, 0};
    {
      std::lock_guard<std::mutex> lk(m);
      for (const Chave &q : quero) {
        bool feito = false;
        for (const Pronto &p : prontos) if (p.k == q) { feito = true; break; }
        if (!feito) { k = q; break; }
      }
      fazendo = k;
    }
    if (k.L < 0) { std::this_thread::sleep_for(std::chrono::milliseconds(15)); continue; }
    Pronto p;
    desenhar(k, p);
    std::lock_guard<std::mutex> lk(m);
    // tira da lista (a principal manda a lista de novo no próximo quadro, já sem ele)
    for (std::size_t i = 0; i < quero.size(); ++i) if (quero[i] == k) { quero.erase(quero.begin() + std::ptrdiff_t(i)); break; }
    prontos.push_back(std::move(p));
    fazendo = {-1, 0, 0};
  }
}

namespace {
/** Converte pontos de um tile-fonte (zs, sx, sy) para pixels do ladrilho (L, x, y). */
struct Transf {
  double esc, ox, oy; // px = (u·esc + ox), py = (v·esc + oy)
  Transf(int L, int x, int y, int zs, int sx, int sy, std::uint32_t extent) {
    const double k = std::ldexp(1.0, L - zs); // ladrilhos do nível L por tile-fonte
    esc = k * MapaTiles::LADO / double(extent);
    ox = (double(sx) * k - double(x)) * MapaTiles::LADO;
    oy = (double(sy) * k - double(y)) * MapaTiles::LADO;
  }
};
}

void MapaTiles::desenhar(const Chave &k, Pronto &out) {
  static thread_local Pintor pin(LADO);
  static thread_local std::vector<MVT::Ring> aneis;
  static thread_local std::vector<float> xy;
  static thread_local std::vector<int> ini;
  static thread_local std::vector<float> anel;
  out.k = k;
  pin.limpar(est.fundo);
  const float f = float(std::pow(2.0, (k.L - 15) * 0.8)) * float(LADO) / 256.f; // largura das linhas por nível
  const float d = float(LADO) / 256.f; // pixels por ponto de tela

  auto paraPixels = [&](const MVT::Ring &r, const Transf &t) {
    for (const MVT::Point &q : r) { xy.push_back(float(q.x * t.esc + t.ox)); xy.push_back(float(q.y * t.esc + t.oy)); }
  };
  auto foraDoLadrilho = [&](const MVT::Ring &r, const Transf &t, float margem) {
    float x0 = 1e30f, y0 = 1e30f, x1 = -1e30f, y1 = -1e30f;
    for (const MVT::Point &q : r) {
      const float px = float(q.x * t.esc + t.ox), py = float(q.y * t.esc + t.oy);
      x0 = std::min(x0, px); x1 = std::max(x1, px); y0 = std::min(y0, py); y1 = std::max(y1, py);
    }
    return x1 < -margem || y1 < -margem || x0 > LADO + margem || y0 > LADO + margem;
  };
  // ---- fundo: parques, mata e água (base, até z13) ----
  {
    const int zs = std::min(k.L, 13), sx = k.x >> (k.L - zs), sy = k.y >> (k.L - zs);
    if (TileP t = fonte(pmBase, 0, zs, sx, sy)) {
      for (const char *nome : {"land_cover", "land", "land_use", "water"}) {
        const MVT::Layer *ly = t->layer(nome);
        if (!ly) continue;
        const Transf tf(k.L, k.x, k.y, zs, sx, sy, ly->extent);
        const bool agua = std::strcmp(nome, "water") == 0;
        for (const MVT::Feature &ft : ly->features) {
          Color c;
          if (agua) {
            const MVT::Value *cl = ly->prop(ft, "class");
            if (cl && cl->kind == MVT::Value::STR && cl->s == "swimming_pool" && k.L < 16) continue;
            c = est.agua;
          } else {
            const MVT::Value *cl = ly->prop(ft, "class"), *st = ly->prop(ft, "subtype");
            std::uint8_t cat = cl && cl->kind == MVT::Value::STR ? est.categoria(cl->s.c_str()) : std::uint8_t(NENHUMA);
            if (cat == NENHUMA && st && st->kind == MVT::Value::STR) cat = est.categoria(st->s.c_str());
            if (cat == PARQUE) c = est.parque; else if (cat == MATA) c = est.mata; else continue;
          }
          aneis.clear(); MVT::geometry(ft, aneis);
          if (ft.type == 3) {
            xy.clear(); ini.clear();
            for (const MVT::Ring &r : aneis) { ini.push_back(int(xy.size() / 2)); paraPixels(r, tf); }
            pin.poligono(xy.data(), ini.data(), int(ini.size()), int(xy.size() / 2), c);
          } else if (ft.type == 2 && agua) {
            for (const MVT::Ring &r : aneis) { xy.clear(); paraPixels(r, tf); pin.linha(xy.data(), int(xy.size() / 2), std::max(1.2f * d, 2.2f * f), c); }
          }
        }
      }
    }
  }
  // ---- prédios (z14, de perto) ----
  if (k.L >= 15) {
    const int zs = 14, sx = k.x >> (k.L - zs), sy = k.y >> (k.L - zs);
    if (TileP t = fonte(pmBuild, 1, zs, sx, sy))
      if (const MVT::Layer *ly = t->layer("building")) {
        const Transf tf(k.L, k.x, k.y, zs, sx, sy, ly->extent);
        for (const MVT::Feature &ft : ly->features) {
          if (ft.type != 3) continue;
          aneis.clear(); MVT::geometry(ft, aneis);
          if (aneis.empty() || foraDoLadrilho(aneis[0], tf, 2)) continue;
          xy.clear(); ini.clear();
          for (const MVT::Ring &r : aneis) { ini.push_back(int(xy.size() / 2)); paraPixels(r, tf); }
          pin.poligono(xy.data(), ini.data(), int(ini.size()), int(xy.size() / 2), est.predio);
          if (k.L >= 16) { // contorno fino, como nos mapas de celular
            const int nTot = int(xy.size() / 2);
            for (std::size_t r = 0; r < ini.size(); ++r) {
              const int i0 = ini[r], i1 = r + 1 < ini.size() ? ini[r + 1] : nTot;
              if (i1 - i0 < 3) continue;
              anel.assign(xy.begin() + 2 * i0, xy.begin() + 2 * i1);
              anel.push_back(xy[std::size_t(2 * i0)]); anel.push_back(xy[std::size_t(2 * i0 + 1)]); // fecha o anel
              pin.linha(anel.data(), int(anel.size() / 2), 0.9f * d, est.predioBorda);
            }
          }
        }
      }
  }
  // ---- ruas (z14; nos níveis baixos, o tile do próprio nível, com menos ruas e menos classes) ----
  const int zs = std::min(k.L, 14), sx = k.x >> (k.L - zs), sy = k.y >> (k.L - zs);
  TileP t = fonte(pmTrans, 2, zs, sx, sy);
  const MVT::Layer *ly = t ? t->layer("segment") : nullptr;
  if (!ly) return;
  const Transf tf(k.L, k.x, k.y, zs, sx, sy, ly->extent);
  auto catDe = [&](const MVT::Feature &ft) -> std::uint8_t {
    const MVT::Value *cl = ly->prop(ft, "class"), *st = ly->prop(ft, "subtype");
    if (st && st->kind == MVT::Value::STR && st->s == "rail") return TRILHO;
    if (st && st->kind == MVT::Value::STR && st->s == "water") return NENHUMA;
    std::uint8_t c = cl && cl->kind == MVT::Value::STR ? est.categoria(cl->s.c_str()) : std::uint8_t(NENHUMA);
    if (cl && cl->kind == MVT::Value::STR && (cl->s == "standard_gauge" || cl->s == "subway" || cl->s == "tram" || cl->s == "light_rail")) return TRILHO;
    if (c == NENHUMA) c = RUA; // nos níveis baixos o Overture tira as classes
    if (c == PEDESTRE && k.L < 16) return NENHUMA;
    if (c == RUA && k.L < 13 && cl) return NENHUMA; // de longe: só a malha simplificada e as vias principais
    return c;
  };
  auto largura = [&](std::uint8_t c) {
    const float minimo[6] = {0.6f, 0.8f, 0.7f, 1.0f, 1.5f, 1.9f};
    return std::max(minimo[c] * d, est.largura[c] * f);
  };
  // casca (borda) e miolo por categoria, da menor para a maior (as maiores passam por cima nos cruzamentos)
  for (std::uint8_t c = PEDESTRE; c <= RODOVIA; ++c) {
    const bool casca = est.borda[c].a > 0 && k.L >= 13;
    for (int passo = casca ? 0 : 1; passo < 2; ++passo) {
      const float w = largura(c) + (passo == 0 ? 2.f * est.bordaLarg * d * std::min(1.f, f / d + 0.35f) : 0.f);
      const Color cor = passo == 0 ? est.borda[c] : est.fill[c];
      for (const MVT::Feature &ft : ly->features) {
        if (ft.type != 2 || catDe(ft) != c) continue;
        aneis.clear(); MVT::geometry(ft, aneis);
        for (const MVT::Ring &r : aneis) {
          if (foraDoLadrilho(r, tf, w)) continue;
          xy.clear(); paraPixels(r, tf);
          pin.linha(xy.data(), int(xy.size() / 2), w, cor);
        }
      }
    }
  }
  // ---- nomes das ruas (de perto): o trecho reto mais comprido de cada rua dentro do ladrilho ----
  if (k.L >= 14) {
    for (const MVT::Feature &ft : ly->features) {
      if (ft.type != 2 || out.nRot >= MAX_ROTULOS) continue;
      const std::uint8_t c = catDe(ft);
      if (c == NENHUMA || c == PEDESTRE || c == TRILHO || (k.L < 15 && c < AVENIDA)) continue;
      const MVT::Value *nm = ly->prop(ft, "@name");
      if (!nm || nm->kind != MVT::Value::STR || nm->s.empty()) continue;
      aneis.clear(); MVT::geometry(ft, aneis);
      float melhor = 0, bx = 0, by = 0, ba = 0;
      for (const MVT::Ring &r : aneis)
        for (std::size_t i = 0; i + 1 < r.size(); ++i) {
          const float x0 = float(r[i].x * tf.esc + tf.ox), y0 = float(r[i].y * tf.esc + tf.oy);
          const float x1 = float(r[i + 1].x * tf.esc + tf.ox), y1 = float(r[i + 1].y * tf.esc + tf.oy);
          const float mx = (x0 + x1) * 0.5f, my = (y0 + y1) * 0.5f;
          if (mx < 0 || my < 0 || mx >= LADO || my >= LADO) continue;
          const float l = std::hypot(x1 - x0, y1 - y0);
          if (l > melhor) { melhor = l; bx = mx; by = my; ba = std::atan2(y1 - y0, x1 - x0); }
        }
      if (melhor < 40.f) continue;
      // a mesma rua em várias partes: fica a mais comprida
      int ja = -1;
      for (int i = 0; i < out.nRot; ++i) if (std::strncmp(out.rot[i].nome, nm->s.c_str(), sizeof out.rot[i].nome - 1) == 0) { ja = i; break; }
      if (ja >= 0 && out.rot[ja].comp >= melhor) continue;
      Rotulo &R = ja >= 0 ? out.rot[ja] : out.rot[out.nRot++];
      std::snprintf(R.nome, sizeof R.nome, "%s", nm->s.c_str());
      R.x = bx; R.y = by; R.ang = ba; R.comp = melhor; R.cat = c;
    }
  }
  const std::uint8_t *src = pin.dados();
  out.rgba.assign(src, src + std::size_t(LADO) * LADO * 4u);
}
