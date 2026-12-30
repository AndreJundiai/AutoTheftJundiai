#include "game/Multiverso.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <nlohmann/json.hpp>

namespace {
/** Sorteio 0..1 que depende só de (mundo, dia, item): recarregar o jogo não muda a história. */
float sorte(int semente, int dia, int item) { std::uint32_t h = std::uint32_t(semente) * 73856093u ^ std::uint32_t(dia) * 19349663u ^ std::uint32_t(item) * 83492791u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15; return float(h & 0xFFFFFFu) / 16777216.f; }
float rumo(float v, float alvo, float k) { return std::clamp(v + (alvo - v) * k, 0.f, 100.f); }
constexpr float META_SALARIO = 10.f, GASTO = 7.2f, GASTO_CARRO = 1.4f, GASTO_FESTA = 0.6f, PASSAGEM = 0.5f;
}

bool Multiverso::carregar(const nlohmann::json &j) { // quem chama trata a exceção de dado faltando
  Multiverso n; const auto lista = [](const nlohmann::json &q) { return q.get<std::vector<std::string>>(); };
  n.nomes = lista(j.at("moradores")); n.medidas = lista(j.at("medidas"));
  for (const auto &q : j.at("regras")) { n.regras.push_back(q.at("nome")); n.seRegra.push_back(q.at("se")); n.chavesRegra.push_back(lista(q.at("chaves"))); }
  for (const auto &q : j.at("mundos")) { Mundo w; w.nome = q.at("nome"); w.sobre = q.at("sobre"); w.chaves = lista(q.at("chaves")); w.semente = int(n.mundos.size()) * 101 + 7; for (int r : q.at("regras")) w.regras |= 1 << r; w.regrasDeInicio = w.regras; n.mundos.push_back(std::move(w)); }
  for (const auto &q : j.at("acontecimentos")) { Acontecimento a; a.texto = q.at("texto"); a.medida = q.value("medida", -1); a.de = q.value("de", 0.f); a.ate = q.value("ate", 100.f); a.regra = q.value("regra", -1); a.efeito = q.value("efeito", -1); a.quanto = q.value("quanto", 0.f); n.fatos.push_back(std::move(a)); }
  if (int(n.nomes.size()) != GENTE || int(n.regras.size()) != REGRAS || int(n.medidas.size()) != MEDIDAS || n.mundos.empty() || int(n.mundos.size()) > MUNDOS || n.fatos.empty()) return false;
  for (Mundo &w : n.mundos) n.nascer(w);
  *this = std::move(n); adiantar(30); return true; // o jogador já encontra os mundos vivendo
}

void Multiverso::nascer(Mundo &w) { for (int i = 0; i < GENTE; ++i) { const auto k = std::size_t(i); w.humor[k] = 45.f + 20.f * sorte(w.semente, -1, i); w.dinheiro[k] = 35.f + 40.f * sorte(w.semente, -2, i); w.temCarro[k] = sorte(w.semente, -3, i) < 0.62f; w.modo[k] = FICA; } }

bool Multiverso::umDia(Mundo &w) {
  ++w.dias; const bool semCarro = tem(w, SEM_CARRO), eletrico = tem(w, ELETRICO), semGas = tem(w, SEM_GASOLINA) && !eletrico, chuva = tem(w, SO_CHUVA), festa = tem(w, FESTA), gratis = tem(w, ONIBUS_GRATIS);
  // 1) como cada um vai trabalhar
  int carros = 0, onibus = 0; for (int i = 0; i < GENTE; ++i) {
    const auto k = std::size_t(i); const float s = sorte(w.semente, w.dias, i); Modo m = FICA;
    if (s < (chuva ? 0.86f : 0.97f)) { const float g = sorte(w.semente, w.dias, 100 + i); if (w.temCarro[k] && !semCarro && !semGas && g > (gratis ? 0.45f : 0.08f)) m = CARRO; else m = gratis || (w.dinheiro[k] > 12.f && g > 0.3f) ? ONIBUS : A_PE; }
    w.modo[k] = m; carros += m == CARRO; onibus += m == ONIBUS;
  }
  // 2) o que isso faz com a cidade
  const float c = float(carros) / float(GENTE), o = float(onibus) / float(GENTE);
  w.m[TRANSITO] = rumo(w.m[TRANSITO], 100.f - 105.f * std::pow(c, 1.2f) - 14.f * o - (chuva ? 9.f : 0.f), 0.45f);
  w.m[AR] = rumo(w.m[AR], 88.f - 82.f * c * (eletrico ? 0.12f : 1.f) - 10.f * o + (tem(w, ARVORES) ? 12.f : 0.f) + (chuva ? 6.f : 0.f), 0.25f);
  // 3) o que a cidade faz com cada um
  float humor = 0, grana = 0; for (int i = 0; i < GENTE; ++i) {
    const auto k = std::size_t(i); const auto m = w.modo[k]; const float atraso = m == A_PE ? 0.86f : 0.72f + 0.28f * w.m[TRANSITO] / 100.f;
    float d = (m == FICA ? 0.f : META_SALARIO * atraso * (0.85f + 0.3f * w.m[MOVIMENTO] / 100.f)) - GASTO - (festa ? GASTO_FESTA : 0.f) - (m == CARRO ? (eletrico ? 0.5f : 1.f) * GASTO_CARRO : m == ONIBUS && !gratis ? PASSAGEM : 0.f);
    if (w.dinheiro[k] > 60.f) d -= (w.dinheiro[k] - 60.f) * 0.06f; // quem tem sobra gasta mais
    w.dinheiro[k] = std::clamp(w.dinheiro[k] + d, 0.f, 100.f);
    const float alvo = 12.f + 0.24f * w.m[TRANSITO] + 0.22f * w.m[AR] + 0.3f * w.dinheiro[k] + (festa ? 11.f : 0.f) - (chuva ? 10.f : 0.f) + (m == A_PE && chuva ? -8.f : 0.f) + 12.f * (sorte(w.semente, w.dias, 200 + i) - 0.5f);
    w.humor[k] = rumo(w.humor[k], alvo, 0.3f); humor += w.humor[k]; grana += w.dinheiro[k];
  }
  w.m[HUMOR] = humor / float(GENTE); w.m[DINHEIRO] = grana / float(GENTE);
  w.m[MOVIMENTO] = rumo(w.m[MOVIMENTO], 12.f + 0.6f * w.m[HUMOR] + (festa ? 18.f : 0.f) - (chuva ? 22.f : 0.f), 0.35f);
  // 4) acontecimentos
  if (sorte(w.semente, w.dias, 300) < 0.3f) {
    const int n = int(fatos.size()), de = int(sorte(w.semente, w.dias, 301) * float(n)), ultimo = w.nFatos ? w.fatos[std::size_t(w.nFatos - 1)].qual : -1;
    for (int k = 0; k < n; ++k) { const int q = (de + k) % n; const Acontecimento &a = fatos[std::size_t(q)]; if (q == ultimo || (a.regra >= 0 && !tem(w, a.regra)) || (a.medida >= 0 && (w.m[std::size_t(a.medida)] < a.de || w.m[std::size_t(a.medida)] > a.ate))) continue;
      const int quem = std::min(GENTE - 1, int(sorte(w.semente, w.dias, 302) * float(GENTE))); if (w.nFatos == HISTORIA) { std::move(w.fatos.begin() + 1, w.fatos.end(), w.fatos.begin()); --w.nFatos; } w.fatos[std::size_t(w.nFatos++)] = {w.dias, quem, q};
      if (a.efeito == HUMOR) for (float &h : w.humor) h = std::clamp(h + a.quanto, 0.f, 100.f); else if (a.efeito == DINHEIRO) w.dinheiro[std::size_t(quem)] = std::clamp(w.dinheiro[std::size_t(quem)] + a.quanto, 0.f, 100.f);
      break; }
  }
  // 5) fim de uma medição: o antes e o depois viram experiência
  if (w.testando < 0 || --w.faltam > 0) return false;
  const int r = w.testando; const float sinal = tem(w, r) ? 1.f : -1.f; Efeito &e = aprendeu[std::size_t(r)]; for (int k = 0; k < MEDIDAS; ++k) e.soma[std::size_t(k)] += sinal * (w.m[std::size_t(k)] - w.antes[std::size_t(k)]); ++e.vezes;
  w.testando = -1; concluiu = r; if (w.cobaia) { w.regras ^= 1 << r; w.cobaia = false; } return true;
}

bool Multiverso::dia() { bool novo = false; for (Mundo &w : mundos) novo = umDia(w) || novo; return novo; }
void Multiverso::adiantar(int dias) { for (int k = std::min(dias, 60); k > 0; --k) dia(); }

void Multiverso::mudar(int i, int r, bool cobaia) { if (i < 0 || i >= int(mundos.size()) || r < 0 || r >= REGRAS) return; Mundo &w = mundos[std::size_t(i)]; if (w.cobaia) { w.regras ^= 1 << w.testando; w.cobaia = false; } w.regras ^= 1 << r; w.testando = r; w.faltam = TESTE; w.antes = w.m; w.cobaia = cobaia; }
int Multiverso::duvida() const { int q = 0; for (int r = 1; r < REGRAS; ++r) if (aprendeu[std::size_t(r)].vezes < aprendeu[std::size_t(q)].vezes) q = r; return q; }
int Multiverso::conclusoes(int vezes) const { int n = 0; for (const Efeito &e : aprendeu) n += e.vezes >= vezes; return n; }
int Multiverso::maiorEfeito(int r) const { const Efeito &e = aprendeu[std::size_t(r)]; if (!e.vezes) return -1; int k = 0; for (int i = 1; i < MEDIDAS; ++i) if (std::fabs(e.soma[std::size_t(i)]) > std::fabs(e.soma[std::size_t(k)])) k = i; return k; }
int Multiverso::melhor(int medida) const { int q = 0; for (int i = 1; i < int(mundos.size()); ++i) if (mundos[std::size_t(i)].m[std::size_t(medida)] > mundos[std::size_t(q)].m[std::size_t(medida)]) q = i; return q; }

void Multiverso::contar(const Mundo &, const Fato &f, char *out, std::size_t cap) const {
  if (f.qual < 0 || f.qual >= int(fatos.size())) { out[0] = 0; return; }
  const std::string &t = fatos[std::size_t(f.qual)].texto; const std::size_t p = t.find("{nome}"); if (p == std::string::npos) std::snprintf(out, cap, "%s", t.c_str()); else std::snprintf(out, cap, "%.*s%s%s", int(p), t.c_str(), nomes[std::size_t(f.quem)].c_str(), t.c_str() + p + 6);
}

// Guarda só o que o jogador e o Craudinho mudaram: as regras, os dias e as conclusões. Os moradores são refeitos dia a dia ao abrir.
std::string Multiverso::salvo() const {
  std::string s; char b[80]; for (const Mundo &w : mundos) { std::snprintf(b, sizeof b, "%d,%d/", w.cobaia ? w.regras ^ (1 << w.testando) : w.regras, w.dias); s += b; }
  s += ';'; for (const Efeito &e : aprendeu) { std::snprintf(b, sizeof b, "%d", e.vezes); s += b; for (float v : e.soma) { std::snprintf(b, sizeof b, ",%.0f", double(v)); s += b; } s += '/'; }
  return s;
}
void Multiverso::abrir(const char *s) {
  if (mundos.empty()) return;
  for (Mundo &w : mundos) { int r, d, n = 0; if (std::sscanf(s, "%d,%d/%n", &r, &d, &n) != 2 || !n) break; s += n; const std::string nome = std::move(w.nome), sobre = std::move(w.sobre); auto chaves = std::move(w.chaves); const int sem = w.semente, ini = w.regrasDeInicio; w = Mundo{}; w.nome = nome; w.sobre = sobre; w.chaves = std::move(chaves); w.semente = sem; w.regrasDeInicio = ini; w.regras = std::clamp(r, 0, (1 << REGRAS) - 1); nascer(w); w.dias = std::max(0, d - 40); for (int k = std::max(0, d) - w.dias; k > 0; --k) umDia(w); }
  while (*s && *s != ';') ++s;
  if (*s == ';') { ++s; for (Efeito &e : aprendeu) { int v, n = 0; float q[MEDIDAS]; if (std::sscanf(s, "%d,%f,%f,%f,%f,%f/%n", &v, q, q + 1, q + 2, q + 3, q + 4, &n) != 6 || !n) break; e.vezes = std::max(0, v); std::copy_n(q, MEDIDAS, e.soma.begin()); s += n; } }
}
