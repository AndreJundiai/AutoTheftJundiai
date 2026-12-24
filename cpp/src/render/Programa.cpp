#include "render/Programa.hpp"
#include "raylib.h"
#include "rlgl.h"
#if defined(ATJ_GLES)
#include <GLES3/gl3.h>
#endif

namespace Programa {
#if defined(ATJ_GLES)
static void soltar(unsigned int id) { // o raylib já soltou os shaders dele depois de ligar; aqui saem os da troca anterior
  GLuint v[4]; GLsizei n = 0; glGetAttachedShaders(id, 4, &n, v);
  for (GLsizei i = 0; i < n; ++i) glDetachShader(id, v[i]);
}
static void anexar(unsigned int id, unsigned int s) { glAttachShader(id, s); }
static void desanexar(unsigned int id, unsigned int s) { glDetachShader(id, s); glDeleteShader(s); }
static bool ligar(unsigned int id) { GLint ok = 0; glLinkProgram(id); glGetProgramiv(id, GL_LINK_STATUS, &ok); return ok != 0; }
#else // PC: as funções vêm do contexto já aberto (ligar direto na libGL obrigaria a tê-la até para os testes sem janela)
#if defined(_WIN32)
#define ATJ_GL __stdcall
#else
#define ATJ_GL
#endif
template <class F> static F gl(const char *nome) { return reinterpret_cast<F>(rlGetProcAddress(nome)); }
using F1 = void(ATJ_GL *)(unsigned int);
using F2 = void(ATJ_GL *)(unsigned int, unsigned int);
using Fiv = void(ATJ_GL *)(unsigned int, unsigned int, int *);
static void soltar(unsigned int) {}
static void anexar(unsigned int id, unsigned int s) { gl<F2>("glAttachShader")(id, s); }
static void desanexar(unsigned int id, unsigned int s) { gl<F2>("glDetachShader")(id, s); gl<F1>("glDeleteShader")(s); }
static bool ligar(unsigned int id) { constexpr unsigned int LINK_STATUS = 0x8B82; int ok = 0; gl<F1>("glLinkProgram")(id); gl<Fiv>("glGetProgramiv")(id, LINK_STATUS, &ok); return ok != 0; }
#endif

bool religar(unsigned int id, const char *vs, const char *fs) {
  rlDrawRenderBatchActive();
  const unsigned int v = rlLoadShader(vs, RL_VERTEX_SHADER), f = rlLoadShader(fs, RL_FRAGMENT_SHADER);
  if (!v || !f) { TraceLog(LOG_ERROR, "ATJ: shader: a variante não compilou"); return false; }
  soltar(id); anexar(id, v); anexar(id, f);
  const bool ok = ligar(id);
  desanexar(id, v); desanexar(id, f);
  if (!ok) TraceLog(LOG_ERROR, "ATJ: shader: a variante não ligou");
  return ok;
}
}
