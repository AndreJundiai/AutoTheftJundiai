#include "viagem/TravelManager.hpp"
#include "core/AllocCounter.hpp"
#include "core/Log.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <nlohmann/json.hpp>

bool TravelConfig::carregar(const std::string &arquivo) {
  char *t = LoadFileText(arquivo.c_str()); if (!t) return false; const nlohmann::json j = nlohmann::json::parse(t, nullptr, false); UnloadFileText(t); if (!j.is_object()) return false;
  debug = j.value("debug", debug); cidades = j.value("cidades", cidades); esperaNaturalS = j.value("esperaNaturalS", esperaNaturalS);
  if (const auto p = j.find("primeiraViagem"); p != j.end()) { primeiraGratis = p->value("gratis", true); primeiraIdaEVolta = p->value("idaEVolta", true); primeiraQualquerCidade = p->value("qualquerCidade", true); primeiraTraslado = p->value("incluiTraslado", true); }
  if (const auto v = j.find("voo"); v != j.end()) { vooMinimoS = v->value("minimoS", vooMinimoS); vooMaximoS = v->value("maximoS", vooMaximoS); kmPorHora = std::max(100.f, v->value("kmPorHora", kmPorHora)); horasNoChao = v->value("horasNoChao", horasNoChao); }
  if (const auto q = j.find("preco"); q != j.end()) { precoBase = q->value("base", precoBase); precoPorKm = q->value("porKm", precoPorKm); }
  return true;
}
void TravelManager::carregar(const std::string &configuracao, const std::string &pastaCidades) {
  if (!config.carregar(configuracao)) { Log::info("ATJ: viagem: sem %s", configuracao.c_str()); return; }
  for (const std::string &id : config.cidades) { CityRecipe r; std::string erro; if (r.carregar(pastaCidades + "/" + id + ".json", &erro)) receitas.push_back(std::move(r)); else Log::info("ATJ: viagem: receita %s recusada: %s", id.c_str(), erro.c_str()); }
}
float TravelManager::preco(int destino) const { return gratis(destino) ? 0.f : std::round((config.precoBase + config.precoPorKm * km(destino)) / 5.f) * 5.f; }

void TravelManager::embarcou(const Projection &p, float valor) {
  if (bolso == NENHUMA) return;
  emVoo = bolso; bolso = NENHUMA; pago = valor; voltaAntes = voltaGratis;
  if (emVoo >= 0) { voltaGratis = idas == 0 && config.primeiraGratis && config.primeiraIdaEVolta; ++idas; escolher(p, emVoo); } else voltaGratis = false;
}
float TravelManager::cancelou() {
  const float v = pago; if (emVoo >= 0) { --idas; escolha = pedida = NENHUMA; } voltaGratis = voltaAntes; bolso = NENHUMA; emVoo = NENHUMA; pago = 0; return v;
}
bool TravelManager::comecarEm(const Projection &p, int i) { if (i < 0 || i >= quantas()) return false; onde = i; escolher(p, i); return true; }

void TravelManager::escolher(const Projection &p, int i) { proj = &p; escolha = pedida = i; passo(); }
void TravelManager::passo() {
  if (th.joinable() && acabou) { // já terminou: juntar a thread não espera nada
    th.join(); const auto &r = gerador->relatorio(); Log::info("ATJ: viagem: %s pronta: %d ruas (%.0f km), %d predios, %d lugares, conferida: %s", gerador->receita().nome.c_str(), r.ruas, double(r.km), r.predios, r.lugares, r.ok ? "sim" : "NAO");
  }
  if (pedida < 0 || th.joinable()) return;
  const CityRecipe &r = receitas[std::size_t(pedida)]; pedida = NENHUMA; if (gerador && gerador->receita().id == r.id) return;
  gerador = std::make_unique<CityGenerator>(*proj, r); acabou = false;
  th = std::thread([this, g = gerador.get()] { Alloc::threadDeFundo(); for (;;) { const double t = GetTime(); const int e = g->etapa(); if (!g->passo()) break; Log::info("ATJ: viagem: %s em %.0f ms", CityGenerator::nomeEtapa(e), (GetTime() - t) * 1000.0); } acabou = true; });
}
bool TravelManager::liberar() { if (th.joinable()) { passo(); if (th.joinable()) return false; } gerador.reset(); escolha = NENHUMA; return true; }

std::string TravelManager::salvo() const {
  const bool noAr = emVoo != NENHUMA; char b[160]; std::snprintf(b, sizeof b, "%s,%d,%d,%s", idDe(onde).c_str(), noAr && emVoo >= 0 ? idas - 1 : idas, int(noAr ? voltaAntes : voltaGratis), idDe(noAr ? emVoo : bolso).c_str()); return b;
}
void TravelManager::abrir(const std::string &s) {
  recomecar(); char a[64] = "", b[64] = ""; int n = 0, g = 0; if (std::sscanf(s.c_str(), "%63[^,],%d,%d,%63s", a, &n, &g, b) != 4) return; // arquivo de antes das viagens
  const auto ler = [&](const char *q, int seNao) { const int i = std::string(q) == "-" ? int(JUNDIAI) : acharId(q); return i == NENHUMA ? seNao : i; };
  onde = ler(a, JUNDIAI); idas = std::max(0, n); voltaGratis = g != 0; bolso = ler(b, NENHUMA); if (bolso == onde || (onde >= 0 && bolso >= 0)) bolso = NENHUMA;
}
