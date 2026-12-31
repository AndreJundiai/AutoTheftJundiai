#include "world/Regioes.hpp"
#include "game/Guia.hpp"
#include "game/PlacesIndex.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <nlohmann/json.hpp>

bool Regioes::carregar(const std::string &arq, const Guia &g, const TiposRua &tr) {
  lista.clear(); std::ifstream a(arq); if (!a) return false; const auto j = nlohmann::json::parse(a, nullptr, false); if (!j.is_object() || !j.contains("regioes") || !j["regioes"].is_array()) return false;
  constexpr const char *CARRO[] = {"sedan", "hatch", "picape", "taxi", "esportivo", "suv", "furgao", "viatura", "ambulancia", "onibus", "caminhao", "moto", "trator", "versonao", "bicicleta"}; // na ordem de CarType
  for (const auto &r : j["regioes"]) {
    Regiao o; o.id = r.value("id", ""); o.nome = r.value("nome", ""); o.gente = std::clamp(r.value("gente", 1.f), 0.1f, 1.f); o.carros = std::clamp(r.value("carros", 1.f), 0.1f, 1.f); o.mata = std::clamp(r.value("mata", 0.f), 0.f, 1.f); o.frota.fill(1.f); o.frota[std::size_t(CarType::TRATOR)] = 0; o.tipos.fill(1.f);
    if (r.contains("frota")) for (const auto &[k, v] : r["frota"].items()) { bool achou = false; for (std::size_t c = 0; c < std::size(CARRO); ++c) if (k == CARRO[c]) { o.frota[c] = std::max(0.f, v.get<float>()); achou = true; } if (!achou) { std::printf("regioes: carro desconhecido em %s: %s\n", o.id.c_str(), k.c_str()); return false; } }
    if (r.contains("pessoas")) for (const auto &[k, v] : r["pessoas"].items()) for (int t2 = 0; t2 < tr.n(); ++t2) if (tr[t2].id == k) o.tipos[std::size_t(t2)] = std::max(0.f, v.get<float>());
    if (r.contains("lugares")) for (const auto &[k, v] : r["lugares"].items()) { int i = -1; for (int q = 0; q < int(g.lugares.size()); ++q) if (g.lugares[std::size_t(q)].id == k) i = q; if (i < 0) { std::printf("regioes: lugar desconhecido em %s: %s\n", o.id.c_str(), k.c_str()); return false; } o.onde.push_back({i, v.get<float>()}); }
    lista.push_back(o);
  }
  return !lista.empty();
}
int Regioes::qual(float x, float z, const PlacesIndex &onde) const { // a de centro mais perto em relação ao próprio raio
  int b = -1; float bd = 1.f; for (std::size_t r = 0; r < lista.size(); ++r) for (const Perto &p : lista[r].onde) if (float lx, lz; onde.get(p.guia, lx, lz)) if (const float d = std::hypot(lx - x, lz - z) / p.raio; d < bd) { bd = d; b = int(r); } return b;
}
bool Regioes::update(float dt, float x, float z, const PlacesIndex &onde, bool fora) {
  bool mudou = false; if ((t -= dt) <= 0) { t = 1.f; const int q = fora ? -1 : qual(x, z, onde); mudou = q != atual; atual = q; }
  const Regiao *r = aqui(); const float k = std::min(1.f, dt * 0.5f); gente += ((r ? r->gente : 1.f) - gente) * k; carros += ((r ? r->carros : 1.f) - carros) * k; mata += ((r ? r->mata : 0.f) - mata) * k; return mudou;
}
