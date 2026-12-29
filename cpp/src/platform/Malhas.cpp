#include "platform/Malhas.hpp"
#include "meshoptimizer.h"
#include <cstring>
#if !defined(ATJ_SO_FORMATO) // a ferramenta usa só o formato, sem o raylib
#include "raylib.h"
#include <cstdio>
#endif

namespace Malhas {
bool compactado(const unsigned char *d, std::size_t n) { return n > 12 && !std::memcmp(d, "ATJM", 4); }
std::size_t tamanho(const unsigned char *d) { unsigned t; std::memcpy(&t, d + 4, 4); return t; }

bool expandir(const unsigned char *d, std::size_t n, unsigned char *saida, std::size_t cabe) {
  unsigned trechos; std::memcpy(&trechos, d + 8, 4);
  std::size_t le = 12, escreve = 0;
  for (unsigned k = 0; k < trechos; ++k) {
    Cabeca c; if (le + sizeof c > n) return false;
    std::memcpy(&c, d + le, sizeof c); le += sizeof c;
    const std::size_t bytes = std::size_t(c.itens) * c.passo;
    if (le + c.gravados > n || escreve + bytes > cabe) return false;
    unsigned char *para = saida + escreve; const unsigned char *de = d + le;
    if (c.tipo == CRU) { if (bytes != c.gravados) return false; std::memcpy(para, de, bytes); }
    else if (c.tipo == INDICES) { if (meshopt_decodeIndexBuffer(para, c.itens, c.passo, de, c.gravados)) return false; }
    else {
      if (meshopt_decodeVertexBuffer(para, c.itens, c.passo, de, c.gravados)) return false;
      if (c.tipo == VERTICES_EXP) meshopt_decodeFilterExp(para, c.itens, c.passo);
    }
    le += (c.gravados + 3u) & ~3u; escreve += bytes;
  }
  return escreve == cabe;
}

#if !defined(ATJ_SO_FORMATO)
static unsigned char *abrir(const char *arq, int *tam) {
  *tam = 0;
  std::FILE *f = std::fopen(arq, "rb");
  if (!f) { TraceLog(LOG_WARNING, "FILEIO: [%s] Failed to open file", arq); return nullptr; }
  std::fseek(f, 0, SEEK_END); const long n = std::ftell(f); std::fseek(f, 0, SEEK_SET);
  unsigned char *d = n > 0 ? static_cast<unsigned char *>(MemAlloc(unsigned(n))) : nullptr;
  const bool leu = d && std::fread(d, 1, std::size_t(n), f) == std::size_t(n);
  std::fclose(f);
  if (!leu) { if (d) MemFree(d); return nullptr; }
  if (!compactado(d, std::size_t(n))) { *tam = int(n); return d; }
  const std::size_t t = tamanho(d); unsigned char *g = static_cast<unsigned char *>(MemAlloc(unsigned(t)));
  const bool ok = g && expandir(d, std::size_t(n), g, t);
  MemFree(d);
  if (!ok) { TraceLog(LOG_ERROR, "ATJ: modelo compactado estragado: %s", arq); if (g) MemFree(g); return nullptr; }
  *tam = int(t); return g;
}
void instalar() {
#if !defined(__ANDROID__) // no APK os arquivos são lidos pelo AssetManager e vão sem compactar (o APK já é um zip)
  SetLoadFileDataCallback(abrir);
#endif
}
#endif
}
