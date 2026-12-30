#include "render/Materiais.hpp"
#include "platform/Plataforma.hpp"
#include "rlgl.h"
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>
#if defined(ATJ_GLES)
#include <GLES3/gl3.h>
#endif

namespace Materiais {
namespace {
/** A ordem é contrato com CAMADAS de tools/texturas/materiais.py e com camadaDe() (Materiais.hpp). */
constexpr const char *NOMES[CAMADAS] = {"reboco", "tijolo", "concreto", "pedra", "telha", "asfalto", "calcada", "grama",
                                        "terra", "madeira", "metal", "casca", "folhagem", "cascalho", "ramo", "ramo_flor", "capim",
                                        "rocha", "terra_solta", "asfalto_gasto", "reboco_velho", "agua"};
unsigned texCor = 0, texRel = 0;
int nivel = -1; // -1 = nada carregado, 0 = completo, 1 = leve

constexpr unsigned PILHA = 0x8C1A /* TEXTURE_2D_ARRAY */, RGBA = 0x1908, RGBA8 = 0x8058, BYTE = 0x1401, UNIDADE0 = 0x84C0;
constexpr unsigned MIN = 0x2801, MAG = 0x2800, MIP_LINEAR = 0x2703, MIP_PERTO = 0x2701 /* bilinear: metade das leituras */, LINEAR = 0x2601, ANISO = 0x84FE;
#if defined(ATJ_GLES)
void criar(unsigned &t) { glGenTextures(1, &t); }
void apagar(unsigned t) { glDeleteTextures(1, &t); }
void prender(int unid, unsigned t) { glActiveTexture(UNIDADE0 + unsigned(unid)); glBindTexture(PILHA, t); glActiveTexture(UNIDADE0); }
void enviar(int unid, int lado, const void *px, int aniso, bool simples) {
  glActiveTexture(UNIDADE0 + unsigned(unid));
  glTexImage3D(PILHA, 0, RGBA8, lado, lado, CAMADAS, 0, RGBA, BYTE, px); glGenerateMipmap(PILHA);
  glTexParameteri(PILHA, MIN, simples ? MIP_PERTO : MIP_LINEAR); glTexParameteri(PILHA, MAG, LINEAR); if (aniso > 1) glTexParameteri(PILHA, ANISO, aniso);
  while (glGetError() != GL_NO_ERROR) {} // sem filtro anisotrópico: segue com o trilinear
  glActiveTexture(UNIDADE0);
}
#else // PC: funções do contexto já aberto (mesmo motivo de render/Programa.cpp)
#if defined(_WIN32)
#define ATJ_GL __stdcall
#else
#define ATJ_GL
#endif
template <class F> F gl(const char *nome) { return reinterpret_cast<F>(rlGetProcAddress(nome)); }
using F1 = void(ATJ_GL *)(unsigned);
using F2 = void(ATJ_GL *)(unsigned, unsigned);
using FP = void(ATJ_GL *)(unsigned, unsigned, int);
using FN = void(ATJ_GL *)(int, unsigned *);
using FD = void(ATJ_GL *)(int, const unsigned *);
using FI = void(ATJ_GL *)(unsigned, int, int, int, int, int, int, unsigned, unsigned, const void *);
using FE = unsigned(ATJ_GL *)();
void criar(unsigned &t) { if (auto f = gl<FN>("glGenTextures")) f(1, &t); }
void apagar(unsigned t) { if (auto f = gl<FD>("glDeleteTextures")) f(1, &t); }
void prender(int unid, unsigned t) { const auto at = gl<F1>("glActiveTexture"); at(UNIDADE0 + unsigned(unid)); gl<F2>("glBindTexture")(PILHA, t); at(UNIDADE0); }
void enviar(int unid, int lado, const void *px, int aniso, bool simples) {
  const auto at = gl<F1>("glActiveTexture"); const auto par = gl<FP>("glTexParameteri"); const auto erro = gl<FE>("glGetError");
  at(UNIDADE0 + unsigned(unid));
  gl<FI>("glTexImage3D")(PILHA, 0, int(RGBA8), lado, lado, CAMADAS, 0, RGBA, BYTE, px); gl<F1>("glGenerateMipmap")(PILHA);
  par(PILHA, MIN, int(simples ? MIP_PERTO : MIP_LINEAR)); par(PILHA, MAG, int(LINEAR)); if (aniso > 1) par(PILHA, ANISO, aniso);
  while (erro && erro() != 0) {}
  at(UNIDADE0);
}
#endif

/** Põe a imagem na camada `k`, reduzida à metade (média de 2 x 2) quantas vezes for preciso. Falso = arquivo faltando ou de outro tamanho. */
bool camada(std::vector<std::uint8_t> &px, int lado, int k, const std::string &arq) {
  if (!Plataforma::existe(arq.c_str())) return false;
  Image im = LoadImage(arq.c_str());
  if (!im.data) return false;
  ImageFormat(&im, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
  const int f = im.width / lado; const bool ok = im.width == im.height && f >= 1 && lado * f == im.width;
  if (ok) {
    const std::uint8_t *a = static_cast<const std::uint8_t *>(im.data); std::uint8_t *d = px.data() + std::size_t(k) * std::size_t(lado * lado * 4);
    for (int y = 0; y < lado; ++y) for (int x = 0; x < lado; ++x) for (int c = 0; c < 4; ++c) {
      int s = 0; for (int j = 0; j < f; ++j) for (int i = 0; i < f; ++i) s += a[((y * f + j) * im.width + x * f + i) * 4 + c];
      d[(y * lado + x) * 4 + c] = std::uint8_t(s / (f * f));
    }
  }
  UnloadImage(im);
  return ok;
}
unsigned pilha(const std::string &pasta, const char *fim, int lado, int unid, std::uint8_t b, int aniso, bool simples) {
  std::vector<std::uint8_t> px(std::size_t(lado * lado * 4) * CAMADAS);
  for (std::size_t i = 0; i < px.size(); i += 4) { px[i] = px[i + 1] = 128; px[i + 2] = b; px[i + 3] = 255; }
  int achadas = 0;
  for (int k = 0; k < CAMADAS; ++k) achadas += camada(px, lado, k, pasta + "/" + NOMES[k] + fim + ".jpg") || camada(px, lado, k, pasta + "/" + NOMES[k] + fim + ".png");
  TraceLog(LOG_INFO, "RJ: materiais%s: %d de %d camadas (%d px)", fim, achadas, CAMADAS, lado);
  unsigned t = 0; criar(t); prender(unid, t); enviar(unid, lado, px.data(), aniso, simples);
  return t;
}
}

void carregar(const char *pasta, bool leve, bool emulada) {
  if (nivel == int(leve)) return;
  soltar(); rlDrawRenderBatchActive(); nivel = int(leve);
  texCor = pilha(pasta, "_cor", leve ? 256 : 512, UNID_COR, 128, emulada || leve ? 1 : 8, leve);
  if (!leve) texRel = pilha(pasta, "_rel", 512, UNID_REL, 255, emulada ? 1 : 4, false);
}
void ligar(const Shader &sh) {
  SetShaderValue(sh, GetShaderLocation(sh, "uMatCor"), &UNID_COR, SHADER_UNIFORM_INT);
  if (const int l = GetShaderLocation(sh, "uMatRel"); l >= 0) SetShaderValue(sh, l, &UNID_REL, SHADER_UNIFORM_INT);
}
void soltar() { if (texCor) apagar(texCor); if (texRel) apagar(texRel); texCor = texRel = 0; nivel = -1; }
}
