#pragma once
#include "raylib.h"
#include <cstdio>
/**
 * PERFIL DO QUADRO: quanto cada parte do laço gasta (ms por quadro, média) e o PIOR quadro de cada parte — a média
 * esconde as travadas. Mede com GetTime entre marcas; sem alocação. Vai para o log a cada 60 s (`linha` e `piores`)
 * e para o resumo dos testes — é o "antes e depois" de toda mudança de desempenho. TELA = EndDrawing (troca de tela +
 * espera da GPU/vsync): se ela domina, o gargalo é a placa de vídeo (desenho); se FISICA/MAPA/IA dominam, é a CPU.
 * OPERAÇÕES são trabalhos raros da thread principal (bloco do mapa entrando/saindo): os suspeitos de sempre de travada.
 */
namespace Perfil {
enum Secao { ENTRADA, FISICA, MAPA, IA, CAMERA, SOMBRA, CENA, HUD, TELA, N };
inline const char *NOMES[N] = {"entrada", "fisica", "mapa", "ia", "camera", "sombra", "cena", "hud", "tela"};
enum Operacao { OP_MALHAS, OP_CORPOS, OP_ENTRA, OP_DESCARGA, OP_GRAFO, OP_CALCADAS, OP_NPCS, OP_N };
inline const char *NOMES_OP[OP_N] = {"malhas", "corpos", "entra", "descarga", "grafo", "calcadas", "npcs"};
inline double soma[N], pior[N], ult = 0, piorOp[OP_N];
inline int quadros = 0, vezesOp[OP_N];
inline long long desenhos = 0, triangulos = 0, tapados = 0, sombrasFixas = 0; // tapados: malhas escondidas atrás dos prédios; sombrasFixas: vezes em que a sombra do mapa foi refeita · // malhas do mapa mandadas à GPU (cena + sombra), somadas
/** Começo do quadro. */
inline void inicio() { ult = GetTime(); ++quadros; }
/** Fecha a seção `s` (tempo desde a última marca). */
inline void marca(Secao s) { const double t = GetTime(), d = t - ult; soma[s] += d; if (d > pior[s]) pior[s] = d; ult = t; }
/** Mede uma operação rara: do construtor ao fim do escopo. */
struct Medida {
  Operacao op; double t0;
  explicit Medida(Operacao o) : op(o), t0(GetTime()) {}
  Medida(const Medida &) = delete;
  Medida &operator=(const Medida &) = delete;
  ~Medida() { const double d = GetTime() - t0; if (d > piorOp[op]) piorOp[op] = d; ++vezesOp[op]; }
};
/** Médias em ms por quadro desde o último `zerar`, numa linha (buffer do chamador). */
inline const char *linha(char *b, int cap) {
  int n = std::snprintf(b, std::size_t(cap), "perfil (ms/quadro):");
  const double q = quadros > 0 ? quadros : 1;
  for (int i = 0; i < N && n < cap; ++i) n += std::snprintf(b + n, std::size_t(cap - n), " %s %.2f", NOMES[i], soma[i] * 1000.0 / q);
  if (n < cap) std::snprintf(b + n, std::size_t(cap - n), " | mapa: %.0f desenhos (%.0f tapados), %.0f mil triangulos, sombra refeita em %.0f%% dos quadros", double(desenhos) / q, double(tapados) / q, double(triangulos) / q / 1000.0, 100.0 * double(sombrasFixas) / q);
  return b;
}
/** Pior quadro (ms) de cada seção e de cada operação do mapa (com quantas vezes ela rodou), numa linha. */
inline const char *piores(char *b, int cap) {
  int n = std::snprintf(b, std::size_t(cap), "piores (ms):");
  for (int i = 0; i < N && n < cap; ++i) n += std::snprintf(b + n, std::size_t(cap - n), " %s %.1f", NOMES[i], pior[i] * 1000.0);
  if (n < cap) n += std::snprintf(b + n, std::size_t(cap - n), " |");
  for (int i = 0; i < OP_N && n < cap; ++i) if (vezesOp[i]) n += std::snprintf(b + n, std::size_t(cap - n), " %s %.1f (%dx)", NOMES_OP[i], piorOp[i] * 1000.0, vezesOp[i]);
  return b;
}
inline void zerar() {
  for (double &s : soma) s = 0;
  for (double &s : pior) s = 0;
  for (double &s : piorOp) s = 0;
  for (int &v : vezesOp) v = 0;
  quadros = 0; desenhos = triangulos = tapados = sombrasFixas = 0;
}
}
