#include "game/Economia.hpp"
#include "raylib.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <nlohmann/json.hpp>

bool Economia::carregar(const std::string &arquivo) {
  char *txt = LoadFileText(arquivo.c_str()); if (!txt) return false;
  const auto j = nlohmann::json::parse(txt, nullptr, false); UnloadFileText(txt);
  if (!j.is_object()) { TraceLog(LOG_WARNING, "RJ: economia.json com erro de escrita"); return false; }
  Economia n;
  try {
    n.conserto = j.at("conserto"); n.pintura = j.at("pintura"); n.diasGuardados = j.at("diasGuardados"); const auto &c = j.at("casaCentro"); n.casaCentro = {c.at("preco"), c.at("missao"), c.at("perto"), c.at("afastado")};
    { const auto &f = j.at("fome"); n.fome = {f.at("horas"), f.at("aviso"), f.at("perdaPorHora"), f.at("vidaMinima"), f.at("restoDoSono")}; }
    { const auto &p = j.at("pena"); n.pena = {p.at("estrelas"), p.at("dias"), p.at("diasRendido"), p.at("advogado"), p.at("comAdvogado"), p.at("comDefensor"), p.at("horasPorSegundo")}; }
    bool certo = n.pena.estrelas >= 2 && n.pena.estrelas <= 5 && n.pena.diasRendido > 0 && n.pena.dias >= n.pena.diasRendido && n.pena.advogado > 0 && n.pena.comAdvogado > 0 && n.pena.comAdvogado < n.pena.comDefensor && n.pena.comDefensor <= 1 && n.pena.horasPorSegundo > 0 && n.fome.horas >= 4 && n.fome.vidaMinima >= 10 && n.fome.perdaPorHora >= 0 && n.casaCentro.preco > 0 && n.conserto >= 0 && n.pintura >= 0 && n.diasGuardados > 0;
    for (const auto &p : j.at("pecas")) {
      DadosPeca d; d.id = p.at("id"); d.nome = p.at("nome"); d.missao = p.at("missao"); d.preco = p.at("preco").get<std::array<float, NIVEIS>>(); d.fator = p.at("fator").get<std::array<float, NIVEIS>>();
      for (std::size_t k = 0; k < NIVEIS; ++k) certo = certo && d.preco[k] > 0 && d.fator[k] > 0 && d.fator[k] < 2;
      n.pecas.push_back(std::move(d));
    }
    for (const auto &g : j.at("negocios")) { Negocio d; d.id = g.at("id"); d.nome = g.at("nome"); d.missao = g.at("missao"); d.preco = g.at("preco"); d.renda = g.at("renda"); d.base = d.preco; certo = certo && d.preco > 0 && d.renda > 0; n.negocios.push_back(std::move(d)); }
    for (const auto &q : j.value("escolhas", nlohmann::json::array())) {
      Escolha d; d.missao = q.at("missao"); d.fator = q.at("fator").get<std::array<float, 2>>(); certo = certo && d.fator[0] > 0 && d.fator[1] > 0;
      for (const auto &i : q.at("negocios")) { const int k = n.indice(i.get<std::string>().c_str()); certo = certo && k >= 0; d.itens.push_back(k); }
      n.escolhas.push_back(std::move(d));
    }
    if (!certo || n.pecas.size() != PECAS) { TraceLog(LOG_WARNING, "RJ: economia.json com valor fora do esperado"); return false; }
  } catch (const nlohmann::json::exception &e) { TraceLog(LOG_WARNING, "RJ: economia.json: %s", e.what()); return false; }
  n.dias_.assign(n.negocios.size(), 0); *this = std::move(n);
  return true;
}

void Economia::aplicarEscolhas(int (*decisao)(void *, const char *), void *quem) {
  for (Negocio &g : negocios) g.preco = g.base;
  for (const Escolha &e : escolhas) if (const int d = decisao(quem, e.missao.c_str()); d == 1 || d == 2) for (const int k : e.itens) negocios[std::size_t(k)].preco = std::round(negocios[std::size_t(k)].preco * e.fator[std::size_t(d - 1)] / 50.f) * 50.f;
}

Economia::Compra Economia::melhorar(int veiculo, Peca p, float &dinheiro, bool liberado) {
  if (!valido(veiculo) || std::size_t(p) >= pecas.size() || !liberado) return Compra::BLOQUEADO;
  const float preco = precoPeca(veiculo, p);
  if (preco < 0) return Compra::JA_TEM;
  if (dinheiro < preco) return Compra::SEM_DINHEIRO;
  dinheiro -= preco; ++niveis_[std::size_t(veiculo)][std::size_t(p)];
  return Compra::FEITA;
}

Economia::Compra Economia::comprar(int negocio, float &dinheiro, int dia, bool liberado) {
  if (negocio < 0 || negocio >= int(negocios.size()) || !liberado) return Compra::BLOQUEADO;
  if (dono(negocio)) return Compra::JA_TEM;
  const float preco = negocios[std::size_t(negocio)].preco;
  if (dinheiro < preco) return Compra::SEM_DINHEIRO;
  dinheiro -= preco; dias_[std::size_t(negocio)] = std::max(1, dia); // o primeiro dia de renda é o seguinte
  return Compra::FEITA;
}

float Economia::noCaixa(int negocio, int dia) const {
  if (!dono(negocio)) return 0;
  return negocios[std::size_t(negocio)].renda * float(std::clamp(dia - dias_[std::size_t(negocio)], 0, diasGuardados));
}

float Economia::recolher(int negocio, int dia) {
  const float v = noCaixa(negocio, dia);
  if (v > 0) dias_[std::size_t(negocio)] = dia;
  return v;
}

std::string Economia::salvo() const { // "1;<8×4 níveis>;<dia de cada negócio>": sem espaço, porque o salvo é separado por espaços
  std::string t = "1;";
  for (const auto &v : niveis_) for (const int n : v) t += char('0' + n);
  t += ';';
  for (std::size_t i = 0; i < dias_.size(); ++i) { if (i) t += ','; t += std::to_string(dias_[i]); }
  return t;
}

void Economia::abrir(const std::string &t) {
  niveis_ = {}; std::fill(dias_.begin(), dias_.end(), 0);
  if (t.rfind("1;", 0) != 0) return; const std::size_t fim0 = t.find(';', 2); if (fim0 == std::string::npos) return;
  const std::size_t N = fim0 - 2; if (N % PECAS || N > std::size_t(VEICULOS) * PECAS) return; // jogo salvo com menos veículos: os novos vêm sem peças
  for (std::size_t i = 0; i < N; ++i) if (t[2 + i] < '0' || t[2 + i] > '0' + NIVEIS) return;
  for (std::size_t i = 0; i < N; ++i) niveis_[i / PECAS][i % PECAS] = t[2 + i] - '0';
  const char *p = t.c_str() + 3 + N;
  for (std::size_t i = 0; i < dias_.size() && *p; ++i) { char *fim = nullptr; const long d = std::strtol(p, &fim, 10); if (fim == p) break; dias_[i] = int(std::clamp(d, 0L, 1000000L)); p = *fim == ',' ? fim + 1 : fim; }
}
