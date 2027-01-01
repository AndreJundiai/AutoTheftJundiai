#pragma once
#include <cmath>
#include <cstdio>
#include <cstring>
/** DINHEIRO NA TELA: um só jeito de escrever, no padrão brasileiro ("R$ 1.234,56"). Usar sempre este, nunca "R$ %.2f" (sai com ponto). */
namespace Hud {
/** Texto pronto num de 8 buffers que se revezam: dá para usar vários na mesma frase; não guarde o ponteiro. Só na thread do jogo. */
inline const char *reais(float v) {
  static char anel[8][40]; static unsigned vez = 0; char *b = anel[vez++ % 8];
  const long long c = (long long)std::llround(std::fabs(double(v)) * 100.0);
  const long long inteiro = c / 100; const int cent = int(c % 100);
  char t[24]; std::snprintf(t, sizeof t, "%lld", inteiro);
  char m[32]; std::size_t n = 0; const std::size_t L = std::strlen(t);
  for (std::size_t i = 0; i < L; ++i) { m[n++] = t[i]; if ((L - i - 1) % 3 == 0 && i + 1 < L) m[n++] = '.'; }
  m[n] = 0;
  std::snprintf(b, sizeof anel[0], "%sR$ %s,%02d", v < 0 && c > 0 ? "-" : "", m, cent);
  return b;
}
}
