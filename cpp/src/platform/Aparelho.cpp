#include "platform/Aparelho.hpp"
#include "platform/Plataforma.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <thread>
#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif
#include "rlgl.h"
#if defined(_WIN32)
extern "C" __declspec(dllimport) int __stdcall GetPhysicallyInstalledSystemMemory(unsigned long long *); // kernel32: sem o windows.h inteiro
#endif
#if defined(ATJ_GLES)
#include <GLES3/gl3.h>
#endif
#if defined(__linux__) && !defined(__EMSCRIPTEN__)
#include <unistd.h>
#endif

namespace Aparelho {
/** GL_RENDERER. No PC a função vem do contexto já aberto, como o raylib faz: ligar direto na libGL obrigaria a tê-la até para o --teste-dados. */
static const char *placaDeVideo() {
#if defined(__EMSCRIPTEN__)
  // GL_RENDERER aqui é sempre "WebKit WebGL": o nome verdadeiro só vem pela extensão. Sem ela (navegador que esconde), fica o genérico.
  constexpr GLenum RENDERER_REAL = 0x9246; // UNMASKED_RENDERER_WEBGL
  const bool conta = EM_ASM_INT({ return GLctx.getExtension('WEBGL_debug_renderer_info') ? 1 : 0; }) != 0;
  auto p = conta ? glGetString(RENDERER_REAL) : nullptr;
  if (!p || !*p) p = glGetString(GL_RENDERER);
#elif defined(ATJ_GLES)
  const auto p = glGetString(GL_RENDERER);
#else
  constexpr unsigned int RENDERER = 0x1F01;
#if defined(_WIN32)
  using Funcao = const unsigned char *(__stdcall *)(unsigned int);
#else
  using Funcao = const unsigned char *(*)(unsigned int);
#endif
  const auto f = reinterpret_cast<Funcao>(rlGetProcAddress("glGetString"));
  const auto p = f ? f(RENDERER) : nullptr;
#endif
  return p ? reinterpret_cast<const char *>(p) : "";
}

Ficha ler() {
  Ficha f;
  f.nucleos = int(std::thread::hardware_concurrency());
  f.tipo = Plataforma::celular() ? Tipo::CELULAR : Tipo::PC;
  f.placa = placaDeVideo();
#if defined(__EMSCRIPTEN__)
  f.tipo = Tipo::NAVEGADOR; f.toque = Plataforma::celular();
  f.memoriaGB = float(EM_ASM_DOUBLE({ return navigator.deviceMemory || 0; })); // arredondado pelo navegador: 2, 4, 8…
#elif defined(_WIN32)
  if (unsigned long long kb = 0; GetPhysicallyInstalledSystemMemory(&kb)) f.memoriaGB = float(double(kb) / (1024. * 1024.));
#elif defined(__linux__)
  if (const long pag = sysconf(_SC_PHYS_PAGES), tam = sysconf(_SC_PAGE_SIZE); pag > 0 && tam > 0) f.memoriaGB = float(double(pag) * double(tam) / (1024. * 1024. * 1024.));
#endif
  return f;
}

/** Número logo depois de `prefixo` no nome da placa ("Adreno (TM) 610" → 610); -1 se não for dela. */
static int modelo(const char *placa, const char *prefixo) {
  const char *p = std::strstr(placa, prefixo);
  if (!p) return -1;
  for (p += std::strlen(prefixo); *p && (*p < '0' || *p > '9'); ++p) {}
  return *p ? std::atoi(p) : -1;
}
static bool tem(const char *placa, std::initializer_list<const char *> nomes) {
  return std::any_of(nomes.begin(), nomes.end(), [placa](const char *n) { return std::strstr(placa, n) != nullptr; });
}

bool semPlaca(const Ficha &f) { return tem(f.placa, {"llvmpipe", "softpipe", "SwiftShader", "GDI Generic", "Basic Render"}); }

int qualidadeInicial(const Ficha &f) {
  if (semPlaca(f)) return 0;
  if (f.tipo == Tipo::PC) {
    if (f.memoriaGB > 0 && f.memoriaGB < 5.5f) return 1;
    if (tem(f.placa, {"Intel"}) && !tem(f.placa, {"Iris", "Arc"})) return 1; // vídeo integrado antigo
    return 2;
  }
  // Celular e navegador: nunca acima do MÉDIO por conta própria.
  if (f.memoriaGB > 0 && f.memoriaGB < 3.3f) return 0; // um aparelho de "3 GB" informa ~2,8
  if (f.tipo == Tipo::NAVEGADOR) return f.toque ? 0 : 1; // celular: BAIXO mesmo com placa forte (mais lento que o aplicativo); computador: MÉDIO
  // celular: BAIXO, que é o que tem de ficar fluido; MÉDIO só com placa reconhecida como forte e memória de sobra
  if (f.memoriaGB > 5.5f && (modelo(f.placa, "Adreno") >= 640 || tem(f.placa, {"Mali-G76", "Mali-G77", "Mali-G78", "Mali-G61", "Mali-G71", "Mali-G72", "Immortalis", "Xclipse"}))) return 1;
  return 0;
}
}
