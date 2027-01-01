#include "platform/Plataforma.hpp"
#include <cstdio>
#include <cstring>
#include "raylib.h"
#if defined(__ANDROID__)
#include <android_native_app_glue.h>
extern "C" struct android_app *GetAndroidApp(void); // do raylib (rcore_android.c)
#endif
#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif

#include <cstdlib>
#if defined(_WIN32)
// só o que se usa daqui: o windows.h inteiro briga com os nomes do raylib (CloseWindow, Rectangle…)
extern "C" __declspec(dllimport) void *__stdcall GetCurrentThread(void);
extern "C" __declspec(dllimport) int __stdcall SetThreadPriority(void *, int);
#elif defined(__linux__) && !defined(__EMSCRIPTEN__)
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace Plataforma {
bool celular() {
#if defined(__ANDROID__)
  return true;
#elif defined(__EMSCRIPTEN__)
  // navegador: celular/tablet = tela de toque sem mouse fino (a página define Module.atjCelular)
  static const bool c = std::getenv("ATJ_CELULAR") != nullptr || EM_ASM_INT({ return (Module.atjCelular ? 1 : 0); }) != 0;
  return c;
#else
  static const bool c = std::getenv("ATJ_CELULAR") != nullptr;
  return c;
#endif
}
void progresso(int porcento, const char *texto) {
#if defined(__EMSCRIPTEN__)
  static int ult = -1; static char ultT[200] = "";
  if (porcento == ult && !std::strncmp(texto, ultT, sizeof ultT - 1)) return; // só quando muda
  ult = porcento; std::snprintf(ultT, sizeof ultT, "%s", texto);
  EM_ASM({ if (Module.atjProgresso) Module.atjProgresso($0, UTF8ToString($1)); }, porcento, texto);
#else
  (void)porcento; (void)texto;
#endif
}
const std::string &pastaGravavel() {
  static const std::string p = [] {
#if defined(__ANDROID__)
    const char *d = GetAndroidApp()->activity->internalDataPath;
    return std::string(d ? d : ".") + "/";
#elif defined(__EMSCRIPTEN__)
    return std::string("/salvo/"); // IndexedDB do navegador (IDBFS, montado pela página)
#else
    return std::string(GetApplicationDirectory());
#endif
  }();
  return p;
}

const std::string &pastaExterna() {
#if defined(__ANDROID__)
  static const std::string p = [] {
    const char *d = GetAndroidApp()->activity->externalDataPath;
    return d ? std::string(d) + "/" : pastaGravavel();
  }();
  return p;
#else
  return pastaGravavel();
#endif
}

bool baixar(const char *arq, const char *nome) {
#if defined(__EMSCRIPTEN__)
  EM_ASM({ try { var b = new Blob([FS.readFile(UTF8ToString($0))], {type: 'image/png'}); var a = document.createElement('a'); a.href = URL.createObjectURL(b); a.download = UTF8ToString($1); document.body.appendChild(a); a.click(); a.remove(); setTimeout(function() { URL.revokeObjectURL(a.href); }, 20000); } catch (e) { console.log('foto: ' + e); } }, arq, nome);
  return true;
#else
  (void)arq; (void)nome; return false;
#endif
}

void prioridadeBaixa() {
#if defined(_WIN32)
  SetThreadPriority(GetCurrentThread(), -1); // THREAD_PRIORITY_BELOW_NORMAL
#elif defined(__linux__) && !defined(__EMSCRIPTEN__) // Linux e Android: o "nice" vale por thread
  setpriority(PRIO_PROCESS, id_t(syscall(SYS_gettid)), 10);
#endif
}

bool existe(const char *caminho) {
#if defined(__ANDROID__)
  std::FILE *f = std::fopen(caminho, "rb"); if (f) std::fclose(f); // o fopen do jogo passa pelo AAssetManager (-Wl,--wrap=fopen, do raylib)
  return f != nullptr;
#else
  return FileExists(caminho);
#endif
}

std::string arquivoDados(const char *nome, const char *pastaRepo) {
#if defined(__ANDROID__)
  (void)pastaRepo;
  return nome; // caminho relativo = arquivo dentro do APK (assets/)
#elif defined(__EMSCRIPTEN__)
  (void)pastaRepo;
  return std::string("/assets/") + nome; // pacote de dados baixado junto com o jogo (--preload-file)
#else
  const std::string pac = std::string(GetApplicationDirectory()) + "assets/" + nome;
  return FileExists(pac.c_str()) ? pac : std::string(pastaRepo) + "/" + nome;
#endif
}
}
