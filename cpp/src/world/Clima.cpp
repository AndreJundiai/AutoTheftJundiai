#include "world/Clima.hpp"
#include "render/Glsl.hpp"
#include "rlgl.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace {
// cada pingo: 4 vértices no mesmo ponto sorteado da caixa; texcoord = lado (-1/1) e ponta (0/1); cor.a = sorteio de quem aparece
const char *VS = R"(#version 330
in vec3 vertexPosition; in vec2 vertexTexCoord; in vec4 vertexColor;
uniform mat4 mvp; uniform vec3 uOlho; uniform float uTempo; uniform float uForca; uniform float uPerto;
out float vA;
void main() {
  const vec3 CX = vec3(26.0, 14.0, 26.0);
  float vel = 9.5 + 3.0 * vertexColor.r;
  vec3 q = vertexPosition + vec3(uTempo * 1.4, -uTempo * vel, uTempo * 0.4);     // cai com um pouco de vento
  vec3 p = uOlho + mod(q - uOlho, CX) - CX * vec3(0.5, 0.42, 0.5);               // a caixa acompanha a câmera sem carregar os pingos
  vec3 d = p - uOlho; float r = length(d);
  vec3 cai = normalize(vec3(1.4, -vel, 0.5)), lado = normalize(cross(cai, d));
  float some = step(vertexColor.a, uForca * 0.98) * step(uPerto, r);
  float larg = 0.0035 + 0.0011 * r;                                              // de longe não vira menos que um pixel
  p += lado * vertexTexCoord.x * larg * some - cai * vertexTexCoord.y * (0.34 + 0.25 * vertexColor.g) * some;
  vA = (1.0 - smoothstep(7.0, 13.0, r)) * some * (0.45 + 0.55 * vertexColor.g) * (1.0 - vertexTexCoord.y * 0.8);
  gl_Position = mvp * vec4(p, 1.0);
})";
const char *FS = R"(#version 330
in float vA; uniform vec3 uCor; out vec4 finalColor;
void main() { if (vA < 0.01) discard; finalColor = vec4(uCor, vA * 0.42); })";
float sorteio(std::uint32_t n) { n = (n ^ 61u) ^ (n >> 16); n *= 9u; n ^= n >> 4; n *= 0x27d4eb2du; n ^= n >> 15; return float(n & 0xffffffu) / 16777216.f; }
/** Chuva (0..1) do bloco de 3 h: ~1 em 5 tem chuva; meio de dezembro, garoa ou temporal. */
float doBloco(int b) { const float s = sorteio(std::uint32_t(b) * 2654435761u + 77u); return s > 0.20f ? 0.f : 0.35f + 0.65f * sorteio(std::uint32_t(b) * 40503u + 5u); }
}

float Clima::previsao(const void *, float horas) { return doBloco(int(std::floor(horas / 3.f))); }

void Clima::carregar() {
  const Shader sh = LoadShaderFromMemory(Glsl::fonte(VS).c_str(), Glsl::fonte(FS).c_str());
  locTempo = GetShaderLocation(sh, "uTempo"); locCor = GetShaderLocation(sh, "uCor"); locForca = GetShaderLocation(sh, "uForca"); locPerto = GetShaderLocation(sh, "uPerto"); locOlho = GetShaderLocation(sh, "uOlho");
  mat = LoadMaterialDefault(); mat.shader = sh;
  malha.vertexCount = PINGOS * 4; malha.triangleCount = PINGOS * 2;
  malha.vertices = static_cast<float *>(MemAlloc(PINGOS * 12 * sizeof(float)));
  malha.texcoords = static_cast<float *>(MemAlloc(PINGOS * 8 * sizeof(float)));
  malha.colors = static_cast<unsigned char *>(MemAlloc(PINGOS * 16));
  malha.indices = static_cast<unsigned short *>(MemAlloc(PINGOS * 6 * sizeof(unsigned short)));
  for (int i = 0; i < PINGOS; ++i) {
    const std::uint32_t k = std::uint32_t(i) * 7u;
    const float p[3] = {sorteio(k) * 26.f, sorteio(k + 1) * 14.f, sorteio(k + 2) * 26.f};
    const unsigned char c[4] = {static_cast<unsigned char>(sorteio(k + 3) * 255.f), static_cast<unsigned char>(sorteio(k + 4) * 255.f), 0, static_cast<unsigned char>(i * 255 / PINGOS)};
    constexpr float UV[8] = {-1, 0, 1, 0, 1, 1, -1, 1};
    for (int v = 0; v < 4; ++v) {
      for (int j = 0; j < 3; ++j) malha.vertices[(i * 4 + v) * 3 + j] = p[j];
      for (int j = 0; j < 4; ++j) malha.colors[(i * 4 + v) * 4 + j] = c[j];
      malha.texcoords[(i * 4 + v) * 2] = UV[v * 2]; malha.texcoords[(i * 4 + v) * 2 + 1] = UV[v * 2 + 1];
    }
    constexpr int T[6] = {0, 1, 2, 0, 2, 3};
    for (int j = 0; j < 6; ++j) malha.indices[i * 6 + j] = static_cast<unsigned short>(i * 4 + T[j]);
  }
  UploadMesh(&malha, false);
}

void Clima::descarregar() {
  if (!malha.vertexCount) return;
  UnloadMesh(malha); UnloadMaterial(mat); malha = Mesh{};
}

void Clima::fixar(float c) { fixo = c; if (c >= 0) { chuva_ = std::min(c, 1.f); molhado_ = c > 0 ? std::min(1.f, 0.45f + c) : 0.f; } }

void Clima::atualizar(float horas, float dtHoras) {
  if (fixo >= 0 || pediu) return;
  const float alvo = doBloco(int(std::floor(horas / 3.f)));
  const float passo = dtHoras * 2.5f; // ~25 min de jogo para fechar o tempo
  chuva_ += std::clamp(alvo - chuva_, -passo, passo);
  const float m = chuva_ > 0.02f ? std::min(1.f, 0.45f + chuva_) : 0.f;
  molhado_ += std::clamp(m - molhado_, -dtHoras * 0.7f, dtHoras * 4.f); // molha rápido, seca em ~1 h 30
}

void Clima::pedir(float c, float dt) {
  if (c < 0) { if (pediu) { pediu = false; if (fixo >= 0) fixar(fixo); } return; }
  pediu = true; const float passo = dt / 12.f, m = c > 0 ? std::min(1.f, 0.45f + c) : 0.f;
  chuva_ += std::clamp(c - chuva_, -passo, passo); molhado_ += std::clamp(m - molhado_, -passo, passo);
}

float Clima::tempestade(float dt, bool semClarao) {
  tClarao += dt; clarao = semClarao || tClarao > 0.45f ? 0.f : forca * (tClarao < 0.07f ? 1.f : tClarao < 0.13f ? 0.15f : std::max(0.f, 0.8f - (tClarao - 0.13f) * 2.6f)); // dois lampejos e some
  if (chuva_ > 0.55f && (tRaio -= dt) <= 0) {
    const auto sorte = [this] { rngRaio = rngRaio * 1103515245u + 12345u; return float((rngRaio >> 16) & 1023u) / 1023.f; };
    const float longe = 300.f + 3200.f * sorte(); forca = std::clamp(1.15f - longe / 3600.f, 0.2f, 1.f); tClarao = 0; tTrovao = longe / 340.f; tRaio = 11.f + 22.f * sorte(); // o próximo só depois deste trovão chegar
  }
  if (tTrovao >= 0 && (tTrovao -= dt) < 0) return forca;
  return 0;
}
void Clima::colorir(Timecyc::Amostra &a) const {
  if (clarao > 0.01f) { const Vector3 b{0.75f, 0.82f, 1.f}; a.skyTop = Vector3Lerp(a.skyTop, b, clarao * 0.45f); a.horizon = Vector3Lerp(a.horizon, b, clarao * 0.35f); a.ambSky = Vector3Lerp(a.ambSky, b, clarao * 0.6f); a.ambI += clarao * 0.7f; }
  if (chuva_ < 0.005f) return;
  const float k = std::min(1.f, chuva_ * 1.25f);
  auto cinza = [&](Vector3 c, float ganho) { const float l = (c.x * 0.3f + c.y * 0.59f + c.z * 0.11f) * ganho; return Vector3Lerp(c, Vector3{l * 0.95f, l, l * 1.05f}, k * 0.88f); };
  a.skyTop = cinza(a.skyTop, 1.05f); a.horizon = cinza(a.horizon, 0.78f); a.ambSky = cinza(a.ambSky, 0.94f); a.sun = cinza(a.sun, 0.9f);
  a.sunI *= 1.f - 0.80f * k; a.ambI = std::min(a.ambI * (1.f + 0.55f * k * (1.f - a.night)), std::max(a.ambI, 1.95f)); // nuvem espalha a luz do sol: menos sombra, não noite; no fim da tarde, que já tem luz ambiente alta, as paredes claras estouravam
}

void Clima::desenhar(const Camera3D &cam, float tempo, const Timecyc::Amostra &a, float perto) const {
  if (chuva_ < 0.02f || !malha.vertexCount) return;
  const Shader &sh = mat.shader;
  const float t = std::fmod(tempo, 910.f), olho[3] = {cam.position.x, cam.position.y, cam.position.z}; // 910 s: volta sem salto visível
  const float l = 0.30f + 0.55f * (a.horizon.x + a.horizon.y + a.horizon.z) / 3.f, cor[3] = {l * 0.95f, l, l * 1.06f};
  SetShaderValue(sh, locTempo, &t, SHADER_UNIFORM_FLOAT); SetShaderValue(sh, locForca, &chuva_, SHADER_UNIFORM_FLOAT);
  SetShaderValue(sh, locPerto, &perto, SHADER_UNIFORM_FLOAT); SetShaderValue(sh, locOlho, olho, SHADER_UNIFORM_VEC3); SetShaderValue(sh, locCor, cor, SHADER_UNIFORM_VEC3);
  rlDisableBackfaceCulling(); rlDisableDepthMask();
  DrawMesh(malha, mat, MatrixIdentity());
  rlDrawRenderBatchActive(); rlEnableDepthMask(); rlEnableBackfaceCulling();
}
