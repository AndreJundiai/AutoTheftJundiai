#pragma once
#include "core/EventBus.hpp"
#include <array>
#include <cstdio>
#include <fstream>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>
/**
 * NOTICIÁRIO: o que o jogador fez e virou assunto na cidade. A TV (canal 1) e a Rádio Jornal da Terra leem daqui. Os textos ficam em
 * data/radio/noticias.json e cada um tem a voz gravada em data/radio/noticia_*.ogg. Só fatos do próprio jogo, com nomes fictícios.
 */
class Noticiario {
public:
  enum Acao : int { PRESO, FUGA, ADVERTIDO, ATROPELO, BRIGA, MORTE, MISSAO, CASA, INTERNADO, VOO, PISTA, QUEDA, ENTERRO, N_ACOES };
  static constexpr int N = 6;
  struct Item { std::string texto, som; int acao = -1; }; // acao: qual do enum; -1 = notícia da cidade
  bool carregar(const std::string &pasta) {
    static const char *const ID[N_ACOES] = {"preso", "fuga", "advertido", "atropelo", "briga", "morte", "missao", "casa", "internado", "voo", "pista", "queda", "enterro"};
    std::ifstream f(pasta + "/noticias.json"); if (!f) return false;
    const auto j = nlohmann::json::parse(f, nullptr, false); if (j.is_discarded()) return false;
    for (int i = 0; i < N_ACOES; ++i) acoes[std::size_t(i)] = {j["acoes"].value(ID[i], ""), std::string("noticia_acao_") + ID[i] + ".ogg", i};
    leves.clear(); for (const auto &t : j["leves"]) leves.push_back({t.get<std::string>(), "noticia_leve_" + std::to_string(leves.size() + 1) + ".ogg"});
    tempo[0] = {j["tempo"].value("sol", ""), "noticia_tempo_sol.ogg"}; tempo[1] = {j["tempo"].value("chuva", ""), "noticia_tempo_chuva.ogg"}; return !leves.empty();
  }
  void anotar(Acao a) { if (n && ult[0] == a) return; for (int k = std::min(n, N - 1); k > 0; --k) ult[std::size_t(k)] = ult[std::size_t(k - 1)]; ult[0] = a; if (n < N) ++n; ++total; } // a mais nova na frente
  void evento(const Event &e) {
    switch (e.type) {
    case Ev::Preso: anotar(PRESO); break;
    case Ev::PoliciaPerdeu: anotar(FUGA); break;
    case Ev::Advertido: anotar(ADVERTIDO); break;
    case Ev::Atropelou: anotar(ATROPELO); break;
    case Ev::Derrubou: anotar(e.a > 0.5f ? MORTE : BRIGA); break;
    case Ev::MissaoOk: anotar(MISSAO); break;
    default: break;
    }
  }
  /** Troca o texto da tela de uma notícia (a voz continua a gravada): endereço e números do que aconteceu. */
  void detalhar(Acao a, const char *t) { acoes[std::size_t(a)].texto = t; }
  int quantas() const { return n; }
  /** A `k`-ésima notícia da programação: duas do jogador para cada uma da cidade. `dele`: foi o jogador. */
  const Item *da(int k, bool *dele = nullptr) const {
    if (leves.empty()) return nullptr;
    const bool d = n > 0 && k % 3 != 2; if (dele) *dele = d;
    return d ? &acoes[std::size_t(ult[std::size_t((k - k / 3) % n)])] : &leves[std::size_t(k / (n ? 3 : 1)) % leves.size()];
  }
  const Item &previsao(bool chuva) const { return tempo[chuva]; }
  int total = 0;
private:
  std::array<Item, N_ACOES> acoes; std::array<Item, 2> tempo; std::vector<Item> leves; std::array<int, N> ult{}; int n = 0;
};
