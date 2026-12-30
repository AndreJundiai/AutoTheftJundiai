#include "game/Conversas.hpp"
#include "raylib.h"
#include <algorithm>
#include <fstream>
#include <nlohmann/json.hpp>

int Conversas::carregar(const std::string &caminho) {
  assunto.fill(-1); com.fill(-1); roteiro.fill(-1);
  std::ifstream f(caminho); const nlohmann::json j = f ? nlohmann::json::parse(f, nullptr, false) : nlohmann::json();
  if (!j.is_object() || !j.contains("conversas")) { TraceLog(LOG_WARNING, "RJ: conversas ausentes em %s", caminho.c_str()); return 0; }
  const auto &c = j["conversas"];
  const auto ler = [](const nlohmann::json &lista, std::vector<Roteiro> &out) {
    for (const auto &q : lista) {
      Roteiro r; if (q.contains("hora")) { r.de = q["hora"][0].get<float>(); r.ate = q["hora"][1].get<float>(); }
      r.chuva = q.value("chuva", -1); const std::string v = q.value("viu", ""); r.viu = v == "batida" ? BATIDA : v == "crime" ? CRIME : NADA;
      for (const auto &s : q["falas"]) r.falas.push_back(s.get<std::string>());
      if (!r.falas.empty()) out.push_back(std::move(r));
    }
  };
  ler(c.value("duplas", nlohmann::json::array()), dupla); ler(c.value("comigo", nlohmann::json::array()), comigo);
  constexpr const char *CH[N_LEMBRA] = {"esbarrao", "procurado", "crime", "de_novo", "tchau"};
  for (int k = 0; k < N_LEMBRA; ++k) for (const auto &s : c["lembra"].value(CH[k], nlohmann::json::array())) lembra[k].push_back(s.get<std::string>());
  return int(dupla.size() + comigo.size());
}

void Conversas::passar(float dt) {
  for (std::size_t i = 0; i < std::size_t(MAX); ++i) {
    if (tMem[i] > 0 && (tMem[i] -= dt) <= 0) memoria[i] = NADA;
    if (passo[i] == FIM && (tVolta[i] -= dt) <= 0) { passo[i] = 0; assunto[i] = -1; } // já dá para conversar de novo, com outro assunto
  }
}

void Conversas::esquecer(int k) {
  const auto i = std::size_t(k); assunto[i] = com[i] = roteiro[i] = -1; passo[i] = passoD[i] = 0; memoria[i] = NADA; tMem[i] = tVolta[i] = 0; foiEle[i] = cobrou[i] = bateu[i] = falou[i] = false;
}

void Conversas::viu(int k, Viu v, bool jogador) {
  const auto i = std::size_t(k); if (memoria[i] == CRIME && v == BATIDA) return; // o mais grave fica
  memoria[i] = v; tMem[i] = LEMBRANCA; if (jogador && v == CRIME && !foiEle[i]) { foiEle[i] = true; cobrou[i] = false; }
}

void Conversas::trombou(int k) { bateu[std::size_t(k)] = true; }

bool Conversas::serve(const Roteiro &r, const Agora &q, Viu v) {
  const bool hora = (q.hora >= r.de && q.hora < r.ate) || (r.ate > 24.f && q.hora + 24.f < r.ate);
  return hora && (r.chuva < 0 || (r.chuva == 1) == q.chove) && (r.viu == NADA || r.viu == v);
}

/** Sorteia entre os que servem agora: o que combina com a situação vale mais, e os últimos usados não voltam. */
int Conversas::sortear(const std::vector<Roteiro> &de, const Agora &q, Viu v, std::array<int, 4> &ult, int &nUlt) {
  for (int volta = 0; volta < 2; ++volta) {
    std::uint32_t total = 0; int escolhido = -1;
    for (std::size_t k = 0; k < de.size(); ++k) {
      if (!serve(de[k], q, v) || (volta == 0 && std::find(ult.begin(), ult.end(), int(k)) != ult.end())) continue;
      const std::uint32_t peso = de[k].viu != NADA ? 12u : de[k].chuva == 1 ? 8u : de[k].ate - de[k].de < 24.f ? 3u : 1u;
      total += peso; if (sorte(total) < peso) escolhido = int(k);
    }
    if (escolhido >= 0) { ult[std::size_t(nUlt)] = escolhido; nUlt = (nUlt + 1) % 4; return escolhido; }
  }
  return -1;
}

bool Conversas::juntar(int a, int b, const Agora &q) {
  const auto i = std::size_t(a), j = std::size_t(b); const int r = sortear(dupla, q, std::max(memoria[i], memoria[j]), ultD, nD); if (r < 0) return false;
  roteiro[i] = r; passoD[i] = 0; com[i] = b; roteiro[j] = -1; return true;
}

const char *Conversas::seguir(int a, int &quem) {
  const auto i = std::size_t(a); if (roteiro[i] < 0) return nullptr;
  const auto &f = dupla[std::size_t(roteiro[i])].falas; if (passoD[i] >= int(f.size())) { roteiro[i] = -1; return nullptr; }
  quem = passoD[i] % 2 ? com[i] : a; return f[std::size_t(passoD[i]++)].c_str();
}

const char *Conversas::lembrar(Lembra l, int i) { const auto &v = lembra[l]; return v.empty() ? "" : v[std::size_t(i) % v.size()].c_str(); }

const char *Conversas::comJogador(int k, const Agora &q) {
  const auto i = std::size_t(k);
  if (foiEle[i]) { passo[i] = FIM; tVolta[i] = VOLTA; return lembrar(VIU_CRIME, k); } // viu o que ele fez: não quer papo
  if (q.procurado) return lembrar(PROCURADO, k);
  if (bateu[i]) { bateu[i] = false; return lembrar(ESBARRAO, falou[i] ? 1 : 0); }
  if (passo[i] == FIM) { tVolta[i] = std::max(tVolta[i], 20.f); return lembrar(TCHAU, k); }
  if (assunto[i] < 0) { assunto[i] = sortear(comigo, q, memoria[i], ultC, nC); passo[i] = 0; if (assunto[i] < 0) return lembrar(TCHAU, k); if (falou[i]) return lembrar(DE_NOVO, k); }
  falou[i] = true;
  const auto &f = comigo[std::size_t(assunto[i])].falas; if (passo[i] >= int(f.size())) { passo[i] = FIM; tVolta[i] = VOLTA; return lembrar(TCHAU, k); }
  return f[std::size_t(passo[i]++)].c_str();
}
