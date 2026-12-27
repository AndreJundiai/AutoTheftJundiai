#include "viagem/CityRecipe.hpp"
#include <cmath>
#include <nlohmann/json.hpp>
using json = nlohmann::json;

namespace {
std::string str(const json &j, const char *k, const char *padrao = "") { const auto i = j.find(k); return i != j.end() && i->is_string() ? i->get<std::string>() : std::string(padrao); }
float num(const json &j, const char *k, float padrao = 0) { const auto i = j.find(k); return i != j.end() && i->is_number() ? i->get<float>() : padrao; }
const json &lista(const json &j, const char *k) { static const json vazia = json::array(); const auto i = j.find(k); return i != j.end() && i->is_array() ? *i : vazia; }
const json &objeto(const json &j, const char *k) { static const json vazio = json::object(); const auto i = j.find(k); return i != j.end() && i->is_object() ? *i : vazio; }
std::vector<Vector2> pontos(const json &j, const char *k) { std::vector<Vector2> v; for (const json &q : lista(j, k)) if (q.is_array() && q.size() == 2 && q[0].is_number() && q[1].is_number()) v.push_back({q[0].get<float>(), q[1].get<float>()}); return v; }
Color cor(const std::string &s, Color padrao) { if (s.size() != 7 || s[0] != '#') return padrao; const unsigned long v = std::strtoul(s.c_str() + 1, nullptr, 16); return {(unsigned char)(v >> 16), (unsigned char)(v >> 8), (unsigned char)v, 255}; }
}

bool CityRecipe::carregar(const std::string &arquivo, std::string *erro) {
  const auto falha = [&](const char *q) { if (erro) *erro = q; return false; };
  char *txt = LoadFileText(arquivo.c_str()); if (!txt) return falha("arquivo não encontrado");
  const json j = json::parse(txt, nullptr, false); UnloadFileText(txt); if (!j.is_object()) return falha("JSON inválido");
  *this = {};
  id = str(j, "id"); nome = str(j, "nome"); estado = str(j, "estado"); pais = str(j, "pais"); idioma = str(j, "idioma"); sotaque = str(j, "sotaque"); clima = str(j, "clima"); maoDeDirecao = str(j, "maoDeDirecao", "direita"); policia = str(j, "policia");
  versao = int(num(j, "versao", 1)); seed = std::uint32_t(num(j, "seed", 1)); precos = num(j, "precos", 1); fuso = num(j, "fuso"); escala = num(j, "escala", 0.4f); distanciaKm = num(j, "distanciaKm", 500); simbolo = str(objeto(j, "moeda"), "simbolo", "R$"); porReal = num(objeto(j, "moeda"), "porReal", 1);
  for (const json &c : lista(j, "ruas")) if (c.is_string()) ruas.push_back(c.get<std::string>());
  for (const json &c : lista(j, "cores")) if (c.is_string()) cores.push_back(cor(c.get<std::string>(), LIGHTGRAY));
  const json &vg = objeto(j, "vegetacao"); arvoresRua = num(vg, "rua", 1); florida = num(vg, "florida"); flor = cor(str(vg, "flor"), flor);
  const json &rl = objeto(j, "relevo"); base = num(rl, "base", 3); margem = num(rl, "margem", 250); for (const json &m : lista(rl, "morros")) morros.push_back({num(m, "x"), num(m, "z"), num(m, "alt"), std::fmax(20.f, num(m, "raio", 200))});
  const auto areas = [&](const char *k, std::vector<Area> &v) { for (const json &a : lista(j, k)) { Area q{str(a, "nome"), pontos(a, "pontos")}; if (q.p.size() >= 3) v.push_back(std::move(q)); } }; areas("agua", agua); areas("parques", parques);
  for (const json &a : lista(j, "avenidas")) { Via v{str(a, "nome"), str(a, "classe", "secondary"), pontos(a, "pontos")}; if (v.p.size() >= 2) avenidas.push_back(std::move(v)); }
  for (const json &b : lista(j, "bairros")) {
    Bairro q; q.nome = str(b, "nome"); q.x = num(b, "x"); q.z = num(b, "z"); q.raio = std::fmax(60.f, num(b, "raio", 300)); q.angulo = num(b, "angulo") * DEG2RAD; q.densidade = num(b, "densidade", 0.9f); q.comercio = num(b, "comercio", 0.4f);
    if (const auto p = pontos(json{{"q", json::array({b.value("quadra", json::array({110, 80}))})}}, "q"); !p.empty()) { q.quadraU = std::fmax(50.f, p[0].x); q.quadraV = std::fmax(50.f, p[0].y); }
    if (const auto p = pontos(json{{"q", json::array({b.value("andares", json::array({1, 4}))})}}, "q"); !p.empty()) { q.andMin = std::max(1, int(p[0].x)); q.andMax = std::max(q.andMin, int(p[0].y)); }
    static const char *T[] = {"casa", "sobrado", "misto", "predio", "torre", "galpao"}; const std::string t = str(b, "tipo", "misto"); for (int i = 0; i < 6; ++i) if (t == T[i]) q.tipo = Bairro::Tipo(i);
    bairros.push_back(std::move(q));
  }
  for (const json &a : lista(j, "aeroportos")) {
    Aeroporto q; q.nome = str(a, "nome"); q.codigo = str(a, "codigo"); q.municipio = str(a, "municipio"); q.regiao = str(a, "regiao"); q.tipo = str(a, "tipo"); q.porte = str(a, "porte"); q.direcao = num(a, "direcao"); q.distanciaKm = num(a, "distanciaKm"); q.confirmado = a.value("confirmado", false);
    for (const json &s : lista(a, "acessos")) if (s.is_string()) q.acessos.push_back(s.get<std::string>());
    const json &t = objeto(a, "terminal"); q.tx = num(t, "x"); q.tz = num(t, "z"); q.tl = num(t, "larg", 100); q.tp = num(t, "prof", 40); q.ta = num(t, "alt", 12); q.giro = num(t, "giro") * DEG2RAD;
    q.pista = pontos(a, "pista"); q.taxi = pontos(a, "taxi"); q.patio = pontos(a, "patio"); q.area = pontos(a, "area"); aeroportos.push_back(std::move(q));
  }
  for (const json &m : lista(j, "pontosMarcantes")) {
    Marco q; q.nome = str(m, "nome"); q.tipo = str(m, "tipo"); q.x = num(m, "x"); q.z = num(m, "z"); q.giro = num(m, "giro") * DEG2RAD;
    for (const json &p : lista(m, "partes")) { Parte w; w.x = num(p, "x"); w.z = num(p, "z"); w.l = num(p, "l"); w.p = num(p, "p"); w.r = num(p, "r"); w.alt = num(p, "alt", 6); w.classe = str(p, "classe"); if (const json &an = lista(p, "anel"); an.size() == 2) { w.rExt = an[0].get<float>(); w.rInt = an[1].get<float>(); } q.partes.push_back(w); }
    marcos.push_back(std::move(q));
  }
  for (const json &s : lista(j, "servicos")) servicos.push_back({str(s, "nome"), str(s, "categoria"), num(s, "x"), num(s, "z"), num(s, "l", 20), num(s, "p", 16), int(num(s, "andares", 2))});
  for (const json &c : lista(j, "comercios")) { Comercio q; q.categoria = str(c, "categoria"); q.peso = std::max(1, int(num(c, "peso", 1))); for (const json &n : lista(c, "nomes")) if (n.is_string()) q.nomes.push_back(n.get<std::string>()); if (!q.nomes.empty()) comercios.push_back(std::move(q)); }
  if (id.empty() || nome.empty()) return falha("sem id ou nome");
  if (bairros.empty() || avenidas.empty()) return falha("sem bairros ou avenidas");
  return true;
}
