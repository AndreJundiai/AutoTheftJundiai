#include "live/Noticias.hpp"

#include "raylib.h"
#include "map/MapConfig.hpp"
#include "net/Http.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <map>
#include <vector>

namespace Live {

const char *nomeTipo(TipoEvento t) {
  switch (t) {
  case TipoEvento::Acidente: return "Acidente";
  case TipoEvento::Roubo: return "Ocorrência policial";
  case TipoEvento::Transito: return "Trânsito";
  case TipoEvento::Alagamento: return "Alagamento";
  case TipoEvento::Incendio: return "Incêndio";
  default: return "Notícia";
  }
}

namespace {

// ---------------------------------------------------------------------------------------------------------------
// Configuração (cpp/data/noticias.json). Tudo isto roda só na thread das notícias (pode alocar à vontade).
// ---------------------------------------------------------------------------------------------------------------
struct Tipo { TipoEvento id; std::string rotulo; std::vector<std::string> palavras; };
struct Config {
  int atualizarMin = 10, idadeMaxH = 48, maxEventos = 8;
  std::vector<std::pair<std::string, std::string>> fontes; // nome, url
  std::vector<std::pair<std::string, std::string>> proprias; // tipo, manchete inventada (vale quando não há fonte de fora)
  std::vector<std::string> cidade, foraDaCidade, excluir, prefixos;
  std::vector<Tipo> tipos;
  std::string geocodificar;
  std::vector<std::pair<std::string, std::string>> lugaresPorPalavra; // palavra (minúsculas) → lugar
};

TipoEvento tipoDeId(const std::string &s) {
  if (s == "acidente") return TipoEvento::Acidente;
  if (s == "roubo") return TipoEvento::Roubo;
  if (s == "transito") return TipoEvento::Transito;
  if (s == "alagamento") return TipoEvento::Alagamento;
  if (s == "incendio") return TipoEvento::Incendio;
  return TipoEvento::N;
}

bool lerConfig(const std::string &caminho, Config &c) {
  char *texto = LoadFileText(caminho.c_str()); // raylib: no Android lê de dentro do APK
  if (!texto) return false;
  const nlohmann::json j = nlohmann::json::parse(texto, nullptr, false);
  UnloadFileText(texto);
  if (j.is_discarded()) return false;
  c.atualizarMin = std::max(2, j.value("atualizarMinutos", 10));
  c.idadeMaxH = std::max(1, j.value("idadeMaximaHoras", 48));
  c.maxEventos = std::clamp(j.value("maxEventos", 8), 1, MAX_EVENTOS);
  for (const auto &f : j.value("fontes", nlohmann::json::array())) c.fontes.emplace_back(f.value("nome", ""), f.value("url", ""));
  for (const auto &s : j.value("cidade", nlohmann::json::array())) c.cidade.push_back(s.get<std::string>());
  for (const auto &s : j.value("foraDaCidade", nlohmann::json::array())) c.foraDaCidade.push_back(s.get<std::string>());
  for (const auto &s : j.value("excluir", nlohmann::json::array())) c.excluir.push_back(s.get<std::string>());
  for (const auto &s : j.value("prefixosLugar", nlohmann::json::array())) c.prefixos.push_back(s.get<std::string>());
  for (const auto &t : j.value("tipos", nlohmann::json::array())) {
    Tipo tp{tipoDeId(t.value("id", "")), t.value("rotulo", ""), {}};
    if (tp.id == TipoEvento::N) continue;
    for (const auto &p : t.value("palavras", nlohmann::json::array())) tp.palavras.push_back(p.get<std::string>());
    c.tipos.push_back(std::move(tp));
  }
  c.geocodificar = j.value("geocodificar", "");
  if (j.contains("lugaresPorPalavra") && j["lugaresPorPalavra"].is_object())
    for (const auto &[k, v] : j["lugaresPorPalavra"].items()) if (k[0] != '_' && v.is_string()) c.lugaresPorPalavra.emplace_back(k, v.get<std::string>());
  for (const auto &p : j.value("proprias", nlohmann::json::array())) c.proprias.emplace_back(p.value("tipo", ""), p.value("titulo", ""));
  return !c.fontes.empty() || !c.proprias.empty();
}

// ---------------------------------------------------------------------------------------------------------------
// Texto
// ---------------------------------------------------------------------------------------------------------------
/** Minúsculas em UTF-8 para o português: ASCII e as maiúsculas acentuadas Latin-1 (Á, Ç, Õ...). */
std::string minusculas(const std::string &s) {
  std::string r = s;
  for (std::size_t i = 0; i < r.size(); ++i) {
    unsigned char c = static_cast<unsigned char>(r[i]);
    if (c >= 'A' && c <= 'Z') r[i] = char(c + 32);
    else if (c == 0xC3 && i + 1 < r.size()) {
      const unsigned char d = static_cast<unsigned char>(r[i + 1]);
      if (d >= 0x80 && d <= 0x9E && d != 0x97) r[i + 1] = char(d + 0x20);
      ++i;
    }
  }
  return r;
}

/** Começa com maiúscula (ASCII ou acentuada) ou dígito? (início de nome próprio / número de rodovia) */
bool comecaMaiuscula(const std::string &w) {
  if (w.empty()) return false;
  const unsigned char c = static_cast<unsigned char>(w[0]);
  if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return true;
  return c == 0xC3 && w.size() > 1 && static_cast<unsigned char>(w[1]) >= 0x80 && static_cast<unsigned char>(w[1]) <= 0x9E;
}

/** Tira CDATA e decodifica as entidades HTML mais comuns. */
std::string limpar(std::string s) {
  if (s.rfind("<![CDATA[", 0) == 0) { s = s.substr(9); const auto p = s.rfind("]]>"); if (p != std::string::npos) s.resize(p); }
  static const std::pair<const char *, const char *> ent[] = {
      {"&amp;", "&"}, {"&quot;", "\""}, {"&#39;", "'"}, {"&apos;", "'"}, {"&lt;", "<"}, {"&gt;", ">"}, {"&nbsp;", " "}};
  for (const auto &e : ent) for (std::size_t p; (p = s.find(e.first)) != std::string::npos;) s.replace(p, std::strlen(e.first), e.second);
  while (!s.empty() && (s.back() == ' ' || s.back() == '\n' || s.back() == '\r' || s.back() == '\t')) s.pop_back();
  std::size_t i = 0;
  while (i < s.size() && (s[i] == ' ' || s[i] == '\n' || s[i] == '\r' || s[i] == '\t')) ++i;
  return s.substr(i);
}

/** Conteúdo da primeira <tag ...>...</tag> dentro de [ini, fim) do texto. */
std::string tag(const std::string &x, std::size_t ini, std::size_t fim, const char *nome) {
  const std::string a = std::string("<") + nome, b = std::string("</") + nome + ">";
  std::size_t p = x.find(a, ini);
  while (p != std::string::npos && p < fim) {
    const char depois = x[p + a.size()];
    if (depois == '>' || depois == ' ') break; // evita <titleX>
    p = x.find(a, p + 1);
  }
  if (p == std::string::npos || p >= fim) return "";
  const std::size_t q = x.find('>', p);
  const std::size_t r = x.find(b, q);
  if (q == std::string::npos || r == std::string::npos || r > fim) return "";
  return limpar(x.substr(q + 1, r - q - 1));
}

/** "Wed, 10 Dec 2026 14:03:00 GMT" (ou "-0300") → time_t UTC; 0 se não entendeu. */
std::time_t dataRss(const std::string &s) {
  static const char *meses[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  int d = 0, a = 0, h = 0, mi = 0, se = 0; char mes[4] = "", zona[8] = "";
  const char *v = std::strchr(s.c_str(), ',');
  if (std::sscanf(v ? v + 1 : s.c_str(), "%d %3s %d %d:%d:%d %7s", &d, mes, &a, &h, &mi, &se, zona) < 6) return 0;
  int m = -1;
  for (int i = 0; i < 12; ++i) if (std::strcmp(mes, meses[i]) == 0) m = i;
  if (m < 0) return 0;
  std::tm t{}; t.tm_year = a - 1900; t.tm_mon = m; t.tm_mday = d; t.tm_hour = h; t.tm_min = mi; t.tm_sec = se;
#if defined(_WIN32)
  std::time_t r = _mkgmtime(&t);
#else
  std::time_t r = timegm(&t);
#endif
  if ((zona[0] == '+' || zona[0] == '-') && std::strlen(zona) == 5) { // fuso "-0300"
    const int hh = (zona[1] - '0') * 10 + (zona[2] - '0'), mm = (zona[3] - '0') * 10 + (zona[4] - '0');
    r -= (zona[0] == '+' ? 1 : -1) * (hh * 3600 + mm * 60);
  }
  return r;
}

std::uint32_t fnv1a(const std::string &s) {
  std::uint32_t h = 2166136261u;
  for (unsigned char c : s) { h ^= c; h *= 16777619u; }
  return h;
}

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

/** Quebra em palavras pelos espaços (pontuação colada fica na palavra; quem usa decide). */
std::vector<std::string> palavras(const std::string &s) {
  std::vector<std::string> r; std::string w;
  for (char c : s) { if (c == ' ') { if (!w.empty()) r.push_back(w); w.clear(); } else w += c; }
  if (!w.empty()) r.push_back(w);
  return r;
}

/**
 * Acha o lugar citado na manchete: um prefixo (rua, avenida, bairro, vila...) seguido de um nome próprio
 * (palavra com maiúscula). Leva até 5 palavras, para em pontuação ou palavras como "em", "após", "com".
 * Ex.: "Batida na Avenida Jundiaí deixa feridos" → "Avenida Jundiaí". Vazio se não achou.
 */
std::string acharLugar(const std::string &titulo, const std::vector<std::string> &prefixos) {
  static const char *paradas[] = {"em", "após", "apos", "com", "e", "para", "durante", "que", "deixa", "nesta", "neste", "na", "no",
                                  "nas", "nos", "-", "–", "é", "foi", "são", "tem", "por"};
  const std::vector<std::string> w = palavras(titulo);
  for (std::size_t i = 0; i < w.size(); ++i) {
    std::string p = minusculas(w[i]);
    while (!p.empty() && (p.back() == ',' || p.back() == ':')) p.pop_back();
    if (std::find(prefixos.begin(), prefixos.end(), p) == prefixos.end()) continue;
    const bool soPrefixo = p == "centro" || p == "marginal";
    if (!soPrefixo && (i + 1 >= w.size() || !comecaMaiuscula(w[i + 1]))) continue; // "na rua" genérico: não é lugar
    std::string r = (p == "bairro") ? "" : w[i];
    if (p == "av.") r = "Avenida";
    for (std::size_t k = i + 1, n = 0; k < w.size() && n < 5; ++k, ++n) {
      std::string x = w[k];
      bool fimAqui = false;
      while (!x.empty() && (x.back() == ',' || x.back() == '.' || x.back() == ';' || x.back() == ':' || x.back() == ')')) { x.pop_back(); fimAqui = true; }
      const std::string xl = minusculas(x);
      bool para = false;
      for (const char *q : paradas) if (xl == q) para = true;
      // "de/da/do/dos/das" só continuam se a próxima for nome próprio (Rua Barão de Jundiaí)
      const bool liga = xl == "de" || xl == "da" || xl == "do" || xl == "dos" || xl == "das";
      if (para && !liga) break;
      if (liga && (k + 1 >= w.size() || !comecaMaiuscula(w[k + 1]))) break;
      if (!liga && !comecaMaiuscula(x)) break;
      if (!r.empty()) r += ' ';
      r += x;
      if (fimAqui) break;
    }
    if (!r.empty() && (soPrefixo || r.find(' ') != std::string::npos || p == "bairro")) return r;
  }
  return "";
}

/** Copia uma string para um char[] de tamanho fixo (cortando com segurança em UTF-8). */
template <std::size_t N> void copiar(char (&dst)[N], const std::string &s) {
  std::size_t n = std::min(s.size(), N - 1);
  while (n > 0 && n < s.size() && (static_cast<unsigned char>(s[n]) & 0xC0) == 0x80) --n; // não corta no meio de um acento
  std::memcpy(dst, s.data(), n);
  dst[n] = 0;
}

// ---------------------------------------------------------------------------------------------------------------
// Geocodificação (Nominatim / OpenStreetMap) com cache em disco e no máximo 1 pedido por segundo (regra do serviço)
// ---------------------------------------------------------------------------------------------------------------
struct Geo {
  std::map<std::string, std::pair<double, double>> cache; // consulta → (lon, lat); (0,0) = não achou
  std::string arq;
  std::chrono::steady_clock::time_point ultimo{};
  bool mudou = false;

  void carregar() {
    arq = Http::cacheDir() + "/noticias-geo.json";
    std::vector<std::uint8_t> b;
    if (!Http::readFile(arq, b)) return;
    const nlohmann::json j = nlohmann::json::parse(b.begin(), b.end(), nullptr, false);
    if (!j.is_object()) return;
    for (auto it = j.begin(); it != j.end(); ++it)
      if (it.value().is_array() && it.value().size() == 2) cache[it.key()] = {it.value()[0].get<double>(), it.value()[1].get<double>()};
  }
  void salvar() {
    if (!mudou) return;
    nlohmann::json j = nlohmann::json::object();
    for (const auto &[k, v] : cache) j[k] = {v.first, v.second};
    const std::string s = j.dump();
    Http::writeFile(arq, std::vector<std::uint8_t>(s.begin(), s.end()));
    mudou = false;
  }
  bool achar(const std::string &urlBase, const std::string &lugar, double &lon, double &lat) {
    const std::string q = lugar + ", Jundiaí, SP";
    if (auto it = cache.find(q); it != cache.end()) { lon = it->second.first; lat = it->second.second; return lon != 0 || lat != 0; }
    if (urlBase.empty()) return false;
    const auto agora = std::chrono::steady_clock::now();
    if (agora - ultimo < std::chrono::milliseconds(1100)) std::this_thread::sleep_for(std::chrono::milliseconds(1100) - (agora - ultimo));
    ultimo = std::chrono::steady_clock::now();
    std::vector<std::uint8_t> b;
    const long cod = Http::get(urlBase + urlCodificar(q), b);
    if (cod != 200) return false; // falha de rede: não guarda (tenta de novo na próxima)
    lon = lat = 0;
    const nlohmann::json j = nlohmann::json::parse(b.begin(), b.end(), nullptr, false);
    if (j.is_array() && !j.empty()) {
      lat = std::atof(j[0].value("lat", "0").c_str());
      lon = std::atof(j[0].value("lon", "0").c_str());
    }
    cache[q] = {lon, lat}; mudou = true;
    return lon != 0 || lat != 0;
  }
};

/** Posição aproximada (estável pela manchete) para notícia sem lugar achável: anel de 0,3 a 1,5 km do Centro. */
void posicaoAproximada(const Projection &proj, std::uint32_t id, float &x, float &z) {
  float cx, cz; proj.toXZ(MapConfig::CENTRO_LON, MapConfig::CENTRO_LAT, cx, cz);
  const float ang = float(id % 3600u) * 0.0017453f, r = 300.f + float((id / 3600u) % 1200u);
  x = cx + std::cos(ang) * r; z = cz + std::sin(ang) * r;
}

} // namespace

// ---------------------------------------------------------------------------------------------------------------
bool Noticias::iniciar(const std::string &arquivoConfig, const Projection &proj) {
  if (th_.joinable()) return true;
  if (const char *e = std::getenv("ATJ_SEM_NOTICIAS"); e && e[0] != '0') return false; // testes: sem rede
  proj_ = proj;
  config_ = arquivoConfig;
  parar_ = false;
  th_ = std::thread([this] { laco(); });
  return true;
}

void Noticias::parar() {
  if (!th_.joinable()) return;
  { std::lock_guard<std::mutex> l(mx_); parar_ = true; }
  cv_.notify_all();
  th_.join();
}

bool Noticias::sincronizar(int &novos) {
  novos = 0;
  const std::uint32_t v = versao_.load(std::memory_order_acquire);
  if (v == vista_) return false;
  std::unique_lock<std::mutex> l(mx_, std::try_to_lock);
  if (!l.owns_lock()) return false; // a thread está publicando: pega no próximo quadro
  for (int i = 0; i < nPub_; ++i) {
    bool ja = false;
    for (int k = 0; k < n; ++k) if (eventos[std::size_t(k)].id == pub_[std::size_t(i)].id) ja = true;
    if (!ja) ++novos;
  }
  eventos = pub_;
  n = nPub_;
  vista_ = v;
  return true;
}

void Noticias::laco() {
  Config cfg;
  if (!lerConfig(config_, cfg)) return;
  Geo geo;
  geo.carregar();
  std::string ultimoResumo;

  while (true) {
    struct Cand { std::time_t quando; EventoReal ev; std::string desc, link; };
    std::vector<Cand> cands;
    int lidas = 0, daCidade = 0, semLugar = 0;
    if (cfg.fontes.empty()) for (std::size_t k = 0, n = cfg.proprias.size(), dia = std::size_t(std::time(nullptr) / 86400); k < std::min(n, std::size_t(cfg.maxEventos)); ++k) { // o dia de verdade roda a lista
      const auto &[id, titulo] = cfg.proprias[(dia * std::size_t(cfg.maxEventos) + k) % n];
      for (const Tipo &t : cfg.tipos) if (t.id == tipoDeId(id)) { Cand c{std::time(nullptr), {}, "", ""}; c.ev.tipo = t.id; c.ev.id = fnv1a(titulo); copiar(c.ev.titulo, titulo); copiar(c.ev.fonte, std::string("Rádio Jornal da Terra")); copiar(c.ev.rotulo, t.rotulo); cands.push_back(c); break; }
    }
    for (const auto &[nomeFonte, url] : cfg.fontes) {
      { std::lock_guard<std::mutex> l(mx_); if (parar_) return; }
      std::vector<std::uint8_t> b;
      if (Http::get(url, b) != 200) continue;
      const std::string x(b.begin(), b.end());
      for (std::size_t p = x.find("<item"); p != std::string::npos; p = x.find("<item", p + 5)) {
        const std::size_t fim = x.find("</item>", p);
        if (fim == std::string::npos) break;
        ++lidas;
        std::string titulo = tag(x, p, fim, "title"), fonte = tag(x, p, fim, "source"), desc = tag(x, p, fim, "description");
        // a descrição pode vir com HTML (tags): fica só o texto
        for (std::size_t a; (a = desc.find('<')) != std::string::npos;) { const std::size_t b2 = desc.find('>', a); desc.replace(a, b2 == std::string::npos ? desc.size() - a : b2 - a + 1, " "); }
        const std::time_t quando = dataRss(tag(x, p, fim, "pubDate"));
        if (titulo.empty()) continue;
        if (quando > 0 && std::difftime(std::time(nullptr), quando) > cfg.idadeMaxH * 3600.0) continue;
        // "Manchete - Fonte" (Google Notícias): separa a fonte
        if (const std::size_t s = titulo.rfind(" - "); s != std::string::npos && s > 20) {
          if (fonte.empty()) fonte = titulo.substr(s + 3);
          titulo.resize(s);
        }
        const std::string tl = minusculas(titulo);
        bool cidade = false, fora = false;
        for (const auto &c : cfg.cidade) if (tl.find(c) != std::string::npos) cidade = true;
        for (const auto &c : cfg.foraDaCidade) if (tl.find(c) != std::string::npos) fora = true;
        if (!cidade || fora) continue;
        // respeito às vítimas: mortes e crimes contra pessoas não viram cena de jogo
        bool sensivel = false;
        const std::string dl = minusculas(desc);
        for (const auto &w : cfg.excluir) if (tl.find(w) != std::string::npos || dl.find(w) != std::string::npos) sensivel = true;
        if (sensivel) continue;
        ++daCidade;
        if (titulo.rfind("JJ: ", 0) == 0) titulo = titulo.substr(4); // prefixo do Jornal de Jundiaí
        // tipo: o primeiro da lista com alguma palavra-chave na manchete
        const Tipo *tipo = nullptr;
        for (const auto &t : cfg.tipos) {
          for (const auto &w : t.palavras) if (tl.find(w) != std::string::npos) { tipo = &t; break; }
          if (tipo) break;
        }
        if (!tipo) continue;
        Cand c{quando, {}, desc, tag(x, p, fim, "link")};
        c.ev.tipo = tipo->id;
        c.ev.id = fnv1a(tl);
        copiar(c.ev.titulo, titulo);
        copiar(c.ev.fonte, fonte.empty() ? nomeFonte : fonte);
        copiar(c.ev.rotulo, tipo->rotulo);
        bool dup = false;
        for (const auto &o : cands) if (o.ev.id == c.ev.id) dup = true;
        if (!dup) cands.push_back(c);
      }
    }
    std::sort(cands.begin(), cands.end(), [](const Cand &a, const Cand &b) { return a.quando > b.quando; });
    if (int(cands.size()) > cfg.maxEventos) cands.resize(std::size_t(cfg.maxEventos));
    // lugar → coordenadas (só para os que ficaram)
    for (auto &c : cands) {
      { std::lock_guard<std::mutex> l(mx_); if (parar_) return; }
      std::string lugar = acharLugar(c.ev.titulo, cfg.prefixos);
      if (lugar.empty()) lugar = acharLugar(c.desc, cfg.prefixos); // o lugar às vezes só aparece no resumo
      if (lugar.empty() && c.link.find("g1.globo.com") != std::string::npos) { // g1: lê o texto da matéria
        std::vector<std::uint8_t> pg;
        if (Http::get(c.link, pg) == 200) {
          std::string tx;
          tx.reserve(pg.size() / 3);
          bool dentro = false; // tira as tags HTML (fica só o texto)
          for (std::uint8_t ch : pg) { if (ch == '<') { dentro = true; tx += ' '; } else if (ch == '>') dentro = false; else if (!dentro) tx += char(ch); }
          const std::size_t a = tx.find("Jundia"); // começa perto da primeira menção à cidade (pula o menu)
          if (a != std::string::npos) lugar = acharLugar(tx.substr(a > 600 ? a - 600 : 0, 12000), cfg.prefixos);
        }
      }
      if (lugar.empty()) { // palavra que aponta um lugar conhecido (rodovia, estação, centro...)
        const std::string tl2 = minusculas(std::string(c.ev.titulo) + " " + c.desc);
        for (const auto &[pal, lug] : cfg.lugaresPorPalavra) if (tl2.find(pal) != std::string::npos) { lugar = lug; break; }
      }
      double lon = 0, lat = 0;
      if (!lugar.empty() && geo.achar(cfg.geocodificar, lugar, lon, lat)) {
        proj_.toXZ(lon, lat, c.ev.x, c.ev.z);
        c.ev.localExato = true;
        copiar(c.ev.lugar, lugar);
      } else {
        posicaoAproximada(proj_, c.ev.id, c.ev.x, c.ev.z);
        ++semLugar;
      }
    }
    geo.salvar();
    {
      std::lock_guard<std::mutex> l(mx_);
      if (parar_) return;
      nPub_ = 0;
      for (const auto &c : cands) pub_[std::size_t(nPub_++)] = c.ev;
      versao_.fetch_add(1, std::memory_order_release);
    }
    (void)lidas; (void)daCidade; (void)semLugar;
    std::unique_lock<std::mutex> l(mx_);
    cv_.wait_for(l, std::chrono::minutes(cfg.atualizarMin), [this] { return parar_; });
    if (parar_) return;
  }
}

} // namespace Live
