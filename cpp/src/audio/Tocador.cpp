#include "audio/Tocador.hpp"
#include "platform/Plataforma.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
// o filtro roda na thread de áudio, sem contexto: um par de números por vaga e uma função para cada
constexpr int VAGAS = 4; std::atomic<float> corte[VAGAS]; bool usada[VAGAS]; float memo[VAGAS][4];
template <int V> void filtro(void *buf, unsigned n) { // dois polos por canal
  float *x = static_cast<float *>(buf), *q = memo[V]; const float k = corte[V].load(std::memory_order_relaxed); if (k > 0.98f) return;
  for (unsigned i = 0; i < n; ++i) for (int c = 0; c < 2; ++c) { float &a = q[c], &b = q[2 + c]; a += (x[i * 2 + unsigned(c)] - a) * k; b += (a - b) * k; x[i * 2 + unsigned(c)] = b; }
}
constexpr AudioCallback FILTRO[VAGAS] = {filtro<0>, filtro<1>, filtro<2>, filtro<3>};
}

float Tocador::duracao(const std::string &arquivo) {
  if (!Plataforma::existe(arquivo.c_str())) return 0;
  if (!IsAudioDeviceReady()) return 60.f; // sem som (servidor de testes): o relógio da rádio anda assim mesmo
  const Music q = LoadMusicStream(arquivo.c_str()); if (!IsMusicValid(q)) return 0;
  const float d = GetMusicTimeLength(q); UnloadMusicStream(q); return d;
}

bool Tocador::abrir(const char *pasta, const char *arquivo, float de, bool repete) {
  char c[512]; std::snprintf(c, sizeof c, "%s%s", pasta, arquivo); fechar(); if (!IsAudioDeviceReady() || !Plataforma::existe(c)) return false;
  SetAudioStreamBufferSizeDefault(16384); m = LoadMusicStream(c); SetAudioStreamBufferSizeDefault(1024); // folga: o arquivo só é lido uma vez por quadro
  if (!IsMusicValid(m)) return false;
  m.looping = repete; for (int i = 0; i < VAGAS && vaga < 0; ++i) if (!usada[i]) { usada[i] = true; vaga = i; for (float &q : memo[i]) q = 0; corte[i] = 1.f; }
  if (vaga >= 0) AttachAudioStreamProcessor(m.stream, FILTRO[vaga]);
  SetMusicVolume(m, 0); vol = 0; PlayMusicStream(m); if (de > 0.05f) SeekMusicStream(m, std::min(de, std::max(0.f, GetMusicTimeLength(m) - 0.2f))); ligado = true; return true;
}

void Tocador::fechar() {
  if (!ligado) return;
  StopMusicStream(m); if (vaga >= 0) { DetachAudioStreamProcessor(m.stream, FILTRO[vaga]); usada[vaga] = false; vaga = -1; }
  UnloadMusicStream(m); m = Music{}; ligado = false; vol = 0;
}

void Tocador::update(float dt, float volume, float abafado) {
  if (!ligado) return;
  vol += std::clamp(volume - vol, -dt * 1.6f, dt * 1.6f); SetMusicVolume(m, vol); if (vaga >= 0) corte[vaga].store(1.f - 0.955f * std::clamp(abafado, 0.f, 1.f), std::memory_order_relaxed);
  UpdateMusicStream(m);
}
