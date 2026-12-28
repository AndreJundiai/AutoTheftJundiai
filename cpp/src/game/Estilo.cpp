#include "game/Estilo.hpp"
#include <algorithm>
#include <cstdio>
#include <nlohmann/json.hpp>

namespace {
constexpr const char *IDS[Estilo::GRUPOS] = {"camisa", "calca", "tenis", "bone", "oculos", "cabelo", "barba", "tatuagem"};
constexpr const char *PADROES[Estilo::N_PADROES] = {"liso", "listras", "faixa", "ombros", "raspado", "feita", "cheia", "cavanhaque", "uva", "tribal", "faixas"};
bool cor(const nlohmann::json &j, const char *campo, Color &c) {
  const std::string t = j.value(campo, std::string()); if (t.empty()) return true;
  unsigned v = 0; if (t.size() != 7 || std::sscanf(t.c_str(), "#%6x", &v) != 1) return false;
  c = {(unsigned char)(v >> 16), (unsigned char)(v >> 8 & 255u), (unsigned char)(v & 255u), 255}; return true;
}
}

bool Estilo::carregar(const std::string &arquivo) {
  char *txt = LoadFileText(arquivo.c_str()); if (!txt) return false;
  const auto j = nlohmann::json::parse(txt, nullptr, false); UnloadFileText(txt);
  std::vector<Dados> n; bool certo = j.is_object();
  try {
    if (certo) for (const auto &g : j.at("grupos")) {
      Dados d; d.id = g.at("id"); d.nome = g.at("nome"); d.roupa = g.at("onde") == "roupas";
      for (const auto &i : g.at("itens")) {
        Item q; q.nome = i.at("nome"); q.preco = i.at("preco"); q.missao = i.value("missao", std::string()); certo = certo && cor(i, "cor", q.cor) && cor(i, "cor2", q.cor2) && q.preco >= 0;
        const std::string p = i.value("padrao", std::string("liso")); q.padrao = -1; for (int k = 0; k < N_PADROES; ++k) if (p == PADROES[k]) q.padrao = k;
        certo = certo && q.padrao >= 0; d.itens.push_back(std::move(q));
      }
      certo = certo && n.size() < GRUPOS && d.id == IDS[n.size()] && !d.itens.empty() && d.itens.size() <= std::size_t(MAX_ITENS) && d.itens[0].preco == 0; n.push_back(std::move(d));
    }
  } catch (const nlohmann::json::exception &e) { TraceLog(LOG_WARNING, "ATJ: visual.json: %s", e.what()); return false; }
  if (!certo || n.size() != GRUPOS) { TraceLog(LOG_WARNING, "ATJ: visual.json com valor fora do esperado"); return false; }
  grupos = std::move(n); return true;
}

bool Estilo::escolher(int g, int i, float &dinheiro, bool liberado) {
  if (g < 0 || std::size_t(g) >= grupos.size() || i < 0 || std::size_t(i) >= grupos[std::size_t(g)].itens.size() || usa_[std::size_t(g)] == i) return false;
  if (!tem(g, i)) {
    const float p = grupos[std::size_t(g)].itens[std::size_t(i)].preco; if (!liberado || dinheiro < p) return false;
    dinheiro -= p; tem_[std::size_t(g)] |= 1u << i;
  }
  usa_[std::size_t(g)] = i; ++versao; return true;
}

std::string Estilo::salvo() const { // "1;<um dígito por grupo>;<o que tem, em hexadecimal, por grupo>"
  std::string t = "1;"; for (const int u : usa_) t += char('0' + u); t += ';';
  for (const std::uint32_t m : tem_) { char b[4]; std::snprintf(b, sizeof b, "%02x", unsigned(m & 0xffu)); t += b; }
  return t;
}

void Estilo::abrir(const std::string &t) {
  usa_ = {}; tem_ = {}; ++versao; if (t.size() != std::size_t(3 + GRUPOS * 3) || t.compare(0, 2, "1;") != 0 || t[std::size_t(2 + GRUPOS)] != ';') return;
  for (std::size_t g = 0; g < GRUPOS && g < grupos.size(); ++g) {
    unsigned m = 0; if (std::sscanf(t.substr(3 + GRUPOS + g * 2, 2).c_str(), "%2x", &m) != 1) { usa_ = {}; tem_ = {}; return; }
    tem_[g] = m & ((1u << grupos[g].itens.size()) - 1u) & ~1u; const int u = t[2 + g] - '0'; usa_[g] = u >= 0 && u < int(grupos[g].itens.size()) && tem(int(g), u) ? u : 0;
  }
}
