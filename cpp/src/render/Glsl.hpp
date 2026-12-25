#pragma once
#include <string>
/**
 * Os shaders são escritos em GLSL 330 (PC). No celular (OpenGL ES 3.0) o mesmo texto vale com outro cabeçalho:
 * "#version 300 es" e precisão padrão. Só troca a 1ª linha; usado uma vez, ao carregar (nunca no laço).
 */
namespace Glsl {
inline std::string fonte(const char *src) {
#if defined(ATJ_GLES) // Android, ou PC compilado com -DOPENGL_VERSION="ES 3.0" (mesmo caminho do celular)
  std::string s(src);
  const std::string pc = "#version 330";
  if (s.compare(0, pc.size(), pc) == 0) s.replace(0, pc.size(), "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\nprecision highp sampler2DArray;");
  return s;
#else
  return src;
#endif
}
}
