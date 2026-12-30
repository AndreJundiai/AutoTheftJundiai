#include "game/Aprendizado.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

void Aprendizado::fez(int r, unsigned long long queria, int faltou) {
  if (r < 0 || r >= RAMOS) return;
  if (faltou >= 0 && faltou < PALAVRAS) queria |= 1ull << faltou; // reclamação de visitante também é pista
  ++feitos[std::size_t(r)]; for (int p = 0; p < PALAVRAS; ++p) viu[std::size_t(r)][std::size_t(p)] += int(queria >> p & 1);
}
int Aprendizado::padroes() const { int n = 0; for (int r = 0; r < RAMOS; ++r) for (int p = 0; p < PALAVRAS; ++p) n += sabe(r, p); return n; }
int Aprendizado::vocabulario() const { int n = 0; for (int k = 0; k < nNovas; ++k) n += novas[std::size_t(k)].vezes >= NOVA_COM; return n; }

void Aprendizado::ouviu(const char *t, int palavra) {
  if (std::strlen(t) >= std::size_t(TAM)) return;
  for (int k = 0; k < nNovas; ++k) if (Nova &v = novas[std::size_t(k)]; v.palavra == palavra && std::strcmp(v.t, t) == 0) { v.vezes = std::min(99, v.vezes + 1); return; }
  int k = nNovas; if (k == NOVAS) { k = 0; for (int i = 1; i < NOVAS; ++i) if (novas[std::size_t(i)].vezes < novas[std::size_t(k)].vezes) k = i; if (novas[std::size_t(k)].vezes >= NOVA_COM) return; } else ++nNovas; // cheio: esquece a menos ouvida
  Nova &v = novas[std::size_t(k)]; std::snprintf(v.t, sizeof v.t, "%s", t); v.palavra = palavra; v.vezes = 1;
}
int Aprendizado::traduz(const char *t) const { int melhor = -1, n = NOVA_COM - 1; for (int k = 0; k < nNovas; ++k) if (const Nova &v = novas[std::size_t(k)]; v.vezes > n && std::strcmp(v.t, t) == 0) { melhor = v.palavra; n = v.vezes; } return melhor; }

// "visitantes;ramo:feitos,palavra.vezes,…/ramo:…;texto=palavra,vezes/…" — sem espaço, para caber numa linha do jogo salvo
std::string Aprendizado::salvo() const {
  std::string s = std::to_string(visitantes) + ";"; char b[64];
  for (int r = 0; r < RAMOS; ++r) if (feitos[std::size_t(r)]) { std::snprintf(b, sizeof b, "%d:%d", r, feitos[std::size_t(r)]); s += b; for (int p = 0; p < PALAVRAS; ++p) if (const int v = viu[std::size_t(r)][std::size_t(p)]) { std::snprintf(b, sizeof b, ",%d.%d", p, v); s += b; } s += '/'; }
  s += ';'; for (int k = 0; k < nNovas; ++k) { const Nova &v = novas[std::size_t(k)]; std::snprintf(b, sizeof b, "%s=%d,%d/", v.t, v.palavra, v.vezes); s += b; }
  return s;
}
void Aprendizado::abrir(const char *s) {
  *this = Aprendizado{}; char *f = nullptr; visitantes = std::max(0, int(std::strtol(s, &f, 10))); if (*f != ';') return; s = f + 1;
  while (*s && *s != ';') {
    const long r = std::strtol(s, &f, 10); if (f == s || *f != ':') return; s = f + 1; const long n = std::strtol(s, &f, 10); if (f == s) return; s = f; const bool vale = r >= 0 && r < RAMOS && n >= 0; if (vale) feitos[std::size_t(r)] = int(n);
    while (*s == ',') { const long p = std::strtol(s + 1, &f, 10); if (*f != '.') return; s = f + 1; const long v = std::strtol(s, &f, 10); if (f == s) return; s = f; if (vale && p >= 0 && p < PALAVRAS) viu[std::size_t(r)][std::size_t(p)] = int(std::clamp(v, 0L, n)); }
    if (*s == '/') ++s; else break;
  }
  if (*s != ';') return;
  for (++s; *s && nNovas < NOVAS;) { char t[TAM]; int p, v, lidos = 0; if (std::sscanf(s, "%15[a-z0-9]=%d,%d/%n", t, &p, &v, &lidos) != 3 || !lidos) return; if (p >= 0 && p < PALAVRAS && v > 0) { Nova &q = novas[std::size_t(nNovas++)]; std::memcpy(q.t, t, sizeof t); q.palavra = p; q.vezes = v; } s += lidos; }
}
