#pragma once
#include "raylib.h"
#include <cstdio>
/**
 * PERFIL DO QUADRO: quanto cada parte do laço gasta (ms por quadro, média). Mede com GetTime entre marcas;
 * sem alocação. Vai para o log a cada 60 s (`Perfil::linha`) e para o resumo dos testes — é o "antes e depois"
 * de toda mudança de desempenho. TELA = EndDrawing (troca de tela + espera da GPU/vsync): se ela domina, o gargalo
 * é a placa de vídeo (desenho); se FISICA/MAPA/IA dominam, é a CPU.
 */
namespace Perfil {
enum Secao { ENTRADA, FISICA, MAPA, IA, CAMERA, SOMBRA, CENA, HUD, TELA, N };
inline const char *NOMES[N] = {"entrada", "fisica", "mapa", "ia", "camera", "sombra", "cena", "hud", "tela"};
inline double soma[N], ult = 0;
inline int quadros = 0;
/** Começo do quadro. */
inline void inicio() { ult = GetTime(); ++quadros; }
/** Fecha a seção `s` (tempo desde a última marca). */
inline void marca(Secao s) { const double t = GetTime(); soma[s] += t - ult; ult = t; }
/** Médias em ms por quadro desde o último `zerar`, numa linha (buffer do chamador). */
inline const char *linha(char *b, int cap) {
  int n = std::snprintf(b, std::size_t(cap), "perfil (ms/quadro):");
  const double q = quadros > 0 ? quadros : 1;
  for (int i = 0; i < N && n < cap; ++i) n += std::snprintf(b + n, std::size_t(cap - n), " %s %.2f", NOMES[i], soma[i] * 1000.0 / q);
  return b;
}
inline void zerar() { for (double &s : soma) s = 0; quadros = 0; }
}
