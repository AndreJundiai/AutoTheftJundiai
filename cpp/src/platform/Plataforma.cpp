#include "platform/Plataforma.hpp"
#include "raylib.h"
#if defined(__ANDROID__)
#include <android_native_app_glue.h>
extern "C" struct android_app *GetAndroidApp(void); // do raylib (rcore_android.c)
#endif

#include <cstdlib>

namespace Plataforma {
bool celular() {
#if defined(__ANDROID__)
  return true;
#else
  static const bool c = std::getenv("ATJ_CELULAR") != nullptr;
  return c;
#endif
}
const std::string &pastaGravavel() {
  static const std::string p = [] {
#if defined(__ANDROID__)
    const char *d = GetAndroidApp()->activity->internalDataPath;
    return std::string(d ? d : ".") + "/";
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

std::string arquivoDados(const char *nome, const char *pastaRepo) {
#if defined(__ANDROID__)
  (void)pastaRepo;
  return nome; // caminho relativo = arquivo dentro do APK (assets/)
#else
  const std::string pac = std::string(GetApplicationDirectory()) + "assets/" + nome;
  return FileExists(pac.c_str()) ? pac : std::string(pastaRepo) + "/" + nome;
#endif
}
}
