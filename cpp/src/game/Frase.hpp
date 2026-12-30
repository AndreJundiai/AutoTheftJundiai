#pragma once
#include <cstddef>
#include <cstring>
#include <string>
#include <vector>
#include "game/Guia.hpp"
/** Texto do jogador preparado para procurar palavras-chave: " minúsculo sem acento " com a pontuação virando espaço. Não aloca. */
namespace Frase {
inline void limpa(const char *t, char *out, std::size_t cap) {
  out[0] = ' '; const std::size_t n = 1 + Guia::semAcento(t, std::strlen(t), out + 1, cap - 2);
  for (std::size_t k = 1; k < n; ++k) if (!((out[k] >= 'a' && out[k] <= 'z') || (out[k] >= '0' && out[k] <= '9'))) out[k] = ' ';
  out[n] = ' '; out[n + 1] = 0;
}
/** Alguma chave aparece no começo de uma palavra. */
inline bool tem(const char *frase, const std::vector<std::string> &chaves) {
  for (const std::string &c : chaves) for (const char *p = std::strstr(frase, c.c_str()); p; p = std::strstr(p + 1, c.c_str())) if (p != frase && p[-1] == ' ') return true;
  return false;
}
}
