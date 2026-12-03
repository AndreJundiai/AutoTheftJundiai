#pragma once
#include "raylib.h"
/**
 * Shader único do mundo: cor do vértice (luz do sol já gravada) × textura (o Nathan) × cor do material,
 * misturada com a cor do céu pela distância (névoa exponencial²). Esconde a borda dos blocos carregados.
 * GLSL 330 (desktop); a versão GLES para web/Android entra na fase 5.
 */
namespace Fog {
inline const char *VS = R"(#version 330
in vec3 vertexPosition; in vec2 vertexTexCoord; in vec4 vertexColor;
uniform mat4 mvp; uniform mat4 matModel;
out vec2 fragTexCoord; out vec4 fragColor; out vec3 fragPos;
void main() {
  fragTexCoord = vertexTexCoord; fragColor = vertexColor;
  fragPos = (matModel * vec4(vertexPosition, 1.0)).xyz;
  gl_Position = mvp * vec4(vertexPosition, 1.0);
})";
inline const char *FS = R"(#version 330
in vec2 fragTexCoord; in vec4 fragColor; in vec3 fragPos;
uniform sampler2D texture0; uniform vec4 colDiffuse;
uniform vec3 camPos; uniform vec3 fogColor; uniform float fogDensity;
out vec4 finalColor;
void main() {
  vec4 c = texture(texture0, fragTexCoord) * colDiffuse * fragColor;
  float d = length(fragPos - camPos) * fogDensity;
  finalColor = vec4(mix(c.rgb, fogColor, clamp(1.0 - exp(-d * d), 0.0, 1.0)), c.a);
})";
struct State { Shader sh{}; int locCam = -1, locColor = -1, locDensity = -1; };
inline State load(Color sky, float density) {
  State s; s.sh = LoadShaderFromMemory(VS, FS);
  s.sh.locs[SHADER_LOC_MATRIX_MODEL] = GetShaderLocation(s.sh, "matModel");
  s.locCam = GetShaderLocation(s.sh, "camPos"); s.locColor = GetShaderLocation(s.sh, "fogColor"); s.locDensity = GetShaderLocation(s.sh, "fogDensity");
  const float c[3] = {sky.r / 255.f, sky.g / 255.f, sky.b / 255.f};
  SetShaderValue(s.sh, s.locColor, c, SHADER_UNIFORM_VEC3);
  SetShaderValue(s.sh, s.locDensity, &density, SHADER_UNIFORM_FLOAT);
  return s;
}
/** Todo quadro: posição da câmera (sem alocação). */
inline void frame(const State &s, Vector3 cam) { const float p[3] = {cam.x, cam.y, cam.z}; SetShaderValue(s.sh, s.locCam, p, SHADER_UNIFORM_VEC3); }
}
