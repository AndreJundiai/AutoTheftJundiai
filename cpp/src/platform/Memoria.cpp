#include "platform/Memoria.hpp"
#include "raylib.h"
#include "rlgl.h"
#include <algorithm>
#include <cstdlib>
#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#include <emscripten/heap.h>
#include <malloc.h>
#endif

namespace Memoria {
int economia() {
  static const int n = [] {
    if (const char *e = std::getenv("ATJ_ECONOMIA")) return std::atoi(e);
#if defined(__EMSCRIPTEN__)
    return int(EM_ASM_INT({ return Module.atjEconomia | 0; }));
#else
    return 0;
#endif
  }();
  return n;
}

void etapa(const char *nome) {
#if defined(__EMSCRIPTEN__)
  const int usa = int(mallinfo().uordblks >> 20), tem = int(emscripten_get_heap_size() >> 20);
  TraceLog(LOG_INFO, "ATJ: etapa: %s (jogo usa %d de %d MB)", nome, usa, tem);
  EM_ASM({ if (Module.atjEtapa) Module.atjEtapa(UTF8ToString($0), $1); }, nome, tem);
#else
  TraceLog(LOG_INFO, "ATJ: etapa: %s", nome);
#endif
}

template <class T> static void solta(T *&p) { if (p) MemFree(p); p = nullptr; }
void soltarCopia(Mesh &m) {
  if (!m.vboId || (m.vaoId == 0)) return; // sem VAO o raylib religa os atributos pelos ponteiros
  solta(m.vertices); solta(m.texcoords); solta(m.texcoords2); solta(m.normals); solta(m.tangents); solta(m.colors);
  solta(m.boneWeights); solta(m.boneIndices); solta(m.animVertices); solta(m.animNormals);
  if (m.indices) m.indices = static_cast<unsigned short *>(MemRealloc(m.indices, sizeof(unsigned short))); // o DrawMesh só olha se é nulo
}

void reduzir(Texture &t, int vezes) {
  if (t.id == 0 || t.width != t.height || t.mipmaps <= vezes || vezes <= 0) return;
  constexpr unsigned LER = 0x8CA8, ESCREVER = 0x8CA9; constexpr int COR = 0x4000; // GL_READ_FRAMEBUFFER, GL_DRAW_FRAMEBUFFER, GL_COLOR_BUFFER_BIT
  const int lado = t.width >> vezes;
  rlDrawRenderBatchActive();
  const unsigned nova = rlLoadTexture(nullptr, lado, lado, RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, 1), de = rlLoadFramebuffer(), para = rlLoadFramebuffer();
  rlFramebufferAttach(de, t.id, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, vezes); // o mipmap já é a média
  rlFramebufferAttach(para, nova, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0);
  const bool ok = nova && rlFramebufferComplete(de) && rlFramebufferComplete(para);
  if (ok) { rlBindFramebuffer(LER, de); rlBindFramebuffer(ESCREVER, para); rlBlitFramebuffer(0, 0, lado, lado, 0, 0, lado, lado, COR); }
  rlDisableFramebuffer();
  // solta só os framebuffers: o rlUnloadFramebuffer do raylib também apagaria uma profundidade anexa, e aqui não há
  rlUnloadFramebuffer(de); rlUnloadFramebuffer(para);
  if (!ok) { TraceLog(LOG_WARNING, "ATJ: textura %d não reduziu: fica com %d px", int(t.id), t.width); if (nova) rlUnloadTexture(nova); return; }
  rlUnloadTexture(t.id);
  t = Texture{nova, lado, lado, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
  GenTextureMipmaps(&t); SetTextureFilter(t, TEXTURE_FILTER_BILINEAR);
}
}
