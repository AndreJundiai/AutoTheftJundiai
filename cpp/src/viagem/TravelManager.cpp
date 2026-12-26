#include "viagem/TravelManager.hpp"
#include "core/Log.hpp"
#include <nlohmann/json.hpp>

bool TravelConfig::carregar(const std::string &arquivo) {
  char *t = LoadFileText(arquivo.c_str()); if (!t) return false; const nlohmann::json j = nlohmann::json::parse(t, nullptr, false); UnloadFileText(t); if (!j.is_object()) return false;
  debug = j.value("debug", debug); cidades = j.value("cidades", cidades); esperaNaturalS = j.value("esperaNaturalS", esperaNaturalS);
  if (const auto p = j.find("primeiraViagem"); p != j.end()) { primeiraGratis = p->value("gratis", true); primeiraIdaEVolta = p->value("idaEVolta", true); primeiraQualquerCidade = p->value("qualquerCidade", true); primeiraTraslado = p->value("incluiTraslado", true); }
  if (const auto v = j.find("voo"); v != j.end()) { vooMinimoS = v->value("minimoS", vooMinimoS); vooMaximoS = v->value("maximoS", vooMaximoS); }
  return true;
}
void TravelManager::carregar(const std::string &configuracao, const std::string &pastaCidades) {
  if (!config.carregar(configuracao)) { Log::info("ATJ: viagem: sem %s", configuracao.c_str()); return; }
  for (const std::string &id : config.cidades) { CityRecipe r; std::string erro; if (r.carregar(pastaCidades + "/" + id + ".json", &erro)) receitas.push_back(std::move(r)); else Log::info("ATJ: viagem: receita %s recusada: %s", id.c_str(), erro.c_str()); }
}
bool TravelManager::escolherPorId(const Projection &p, const std::string &id) { for (std::size_t i = 0; i < receitas.size(); ++i) if (receitas[i].id == id) { escolher(p, int(i)); return true; } return false; }
void TravelManager::escolher(const Projection &p, int i) {
  escolha = i; if (i < 0) return; // o gerador fica guardado: escolher de novo a mesma cidade é imediato
  if (!gerador || gerador->receita().id != receitas[std::size_t(i)].id) { gerador = std::make_unique<CityGenerator>(p, receitas[std::size_t(i)]); inicio = 0; }
}
void TravelManager::passo() {
  if (escolha < 0 || !gerador || gerador->pronta()) return;
  const double t = GetTime(); const int e = gerador->etapa(); gerador->passo(); const double d = (GetTime() - t) * 1000.0; inicio += d; Log::info("ATJ: viagem: %s: %s em %.0f ms", nome(), CityGenerator::nomeEtapa(e), d);
  if (gerador->pronta()) { const auto &r = gerador->relatorio(); Log::info("ATJ: viagem: %s pronta em %.0f ms: %d ruas (%.0f km), %d predios, %d lugares, conferida: %s", nome(), inicio, r.ruas, double(r.km), r.predios, r.lugares, r.ok ? "sim" : "NAO"); }
}
