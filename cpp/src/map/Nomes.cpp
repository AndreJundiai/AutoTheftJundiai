#include "map/Nomes.hpp"
#include "raylib.h"
#include <cctype>
#include <cstdint>
#include <fstream>
#include <nlohmann/json.hpp>

namespace {
std::uint32_t semente(const std::string &s) { std::uint32_t h = 2166136261u; for (unsigned char c : s) { h ^= c; h *= 16777619u; } h ^= h >> 15; h *= 0x85ebca6bu; return h ^ h >> 13; }
bool acha(const std::string &t, const std::string &p, bool inteira) {
  for (std::size_t k = t.find(p); k != std::string::npos; k = t.find(p, k + 1)) {
    if (!inteira) return true;
    if ((k == 0 || !std::isalnum((unsigned char)t[k - 1])) && (k + p.size() >= t.size() || !std::isalnum((unsigned char)t[k + p.size()]))) return true;
  }
  return false;
}
std::vector<std::string> lista(const nlohmann::json &j, const char *k) { std::vector<std::string> v; for (const auto &s : j.value(k, nlohmann::json::array())) v.push_back(s.get<std::string>()); return v; }
}

bool Nomes::carregar(const std::string &caminho) {
  std::ifstream f(caminho);
  const nlohmann::json j = f ? nlohmann::json::parse(f, nullptr, false) : nlohmann::json();
  if (!j.is_object() || !j.contains("apelidos")) { TraceLog(LOG_WARNING, "ATJ: nomes ficticios: nao achei %s", caminho.c_str()); return false; }
  publicos = lista(j, "publicos"); padrao = lista(j, "padrao"); apelidos = lista(j, "apelidos");
  for (const auto &g : j.value("grupos", nlohmann::json::array())) grupos.push_back({lista(g, "palavras"), lista(g, "prefixos"), g.value("inteira", false)});
  if (padrao.empty()) padrao.push_back("Casa");
  return !apelidos.empty();
}

std::string Nomes::ficticio(const std::string &real, const std::string &mostrar, const std::string &categoria) const {
  const std::vector<std::string> *pre = &padrao;
  if (apelidos.empty()) return "Comércio"; // sem a lista, nenhum nome real aparece
  for (const std::string &p : publicos) if (acha(categoria, p, true)) return mostrar; // palavra inteira: "parking" não é parque
  const std::string t = categoria + ' ' + real;
  for (const Grupo &g : grupos) {
    bool ok = false;
    for (const std::string &p : g.palavras) if (acha(t, p, g.inteira)) { ok = true; break; }
    if (ok && !g.prefixos.empty()) { pre = &g.prefixos; break; }
  }
  const std::uint32_t h = semente(real);
  return (*pre)[h % pre->size()] + ' ' + apelidos[(h >> 8) % apelidos.size()];
}
