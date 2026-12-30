#include "ai/TiposRua.hpp"
#include "render/Acessorios.hpp"
#include "render/Multidao.hpp"
#include <cstdlib>
#include <fstream>
#include <nlohmann/json.hpp>

bool TiposRua::carregar(const std::string &caminho, const Multidao &md) {
  quantos = 0;
  std::ifstream f(caminho);
  const nlohmann::json j = f ? nlohmann::json::parse(f, nullptr, false) : nlohmann::json();
  if (!j.is_object() || !j.contains("tipos")) { TraceLog(LOG_WARNING, "RJ: tipos da rua: chave 'tipos' ausente em %s", caminho.c_str()); return false; }
  const char *so = std::getenv("ATJ_TIPO"); soEste = so != nullptr; // capturas: um tipo só na rua
  for (const auto &[id, q] : j["tipos"].items()) {
    if (!q.is_object() || quantos >= MAX) continue;
    if (so && id != so) continue;
    TipoRua t; t.id = id;
    for (const auto &m : q.at("modelos")) if (const int k = md.indice(m.get<std::string>().c_str()); k >= 0 && t.nModelos < int(t.modelos.size())) t.modelos[std::size_t(t.nModelos++)] = k;
    if (t.nModelos == 0) { TraceLog(LOG_WARNING, "RJ: tipos da rua: %s sem modelo", id.c_str()); continue; }
    t.objeto = Acessorios::porNome(q.value("objeto", std::string()).c_str());
    t.peso = q.value("peso", 1); t.maximo = q.value("maximo", 2);
    if (const auto v = q.value("velocidade", std::vector<float>{}); v.size() == 2) { t.vMin = v[0]; t.vMax = v[1]; }
    if (const auto v = q.value("horas", std::vector<float>{}); v.size() == 2) { t.de = v[0]; t.ate = v[1]; }
    if (const auto v = q.value("para", std::vector<float>{}); v.size() == 2) { t.paraMin = v[0]; t.paraMax = v[1]; }
    if (const auto v = q.value("anda", std::vector<float>{}); v.size() == 2) { t.andaMin = v[0]; t.andaMax = v[1]; }
    t.corre = q.value("corre", false); t.ocupado = q.value("ocupado", false);
    t.gesto = Multidao::clipePorNome(q.value("gesto", std::string("parado")).c_str());
    t.falas = q.value("falas", std::vector<std::string>{});
    tipos[std::size_t(quantos++)] = std::move(t);
  }
  TraceLog(LOG_INFO, "RJ: tipos da rua: %d", quantos);
  return quantos > 0;
}

int TiposRua::sortear(float hora, const std::array<int, MAX> &na, float sorte) const {
  if (soEste && quantos > 0) return 0;
  if (sorte >= PARTE) return -1;
  float soma = 0;
  const auto vale = [&](int t) { return tipos[std::size_t(t)].naHora(hora) && na[std::size_t(t)] < tipos[std::size_t(t)].maximo; };
  for (int t = 0; t < quantos; ++t) if (vale(t)) soma += float(tipos[std::size_t(t)].peso) * aqui[std::size_t(t)];
  float k = sorte / PARTE * soma;
  for (int t = 0; t < quantos; ++t) if (vale(t) && (k -= float(tipos[std::size_t(t)].peso) * aqui[std::size_t(t)]) < 0) return t;
  return -1;
}
