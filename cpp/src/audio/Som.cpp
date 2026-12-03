#include "audio/Som.hpp"
#include "raylib.h"
#include <atomic>
#include <cmath>

namespace {
constexpr int RATE = 44100;
std::atomic<float> aRpm{0}, aAcel{0}, aVolMotor{0}, aSirene{0}, aBuzina{0}, aBatida{0};
AudioStream motor{}, efeitos{};
bool ok = false;
std::uint32_t ruido = 22222u;
inline float noise() { ruido = ruido * 1664525u + 1013904223u; return float(int(ruido >> 9) - (1 << 22)) / float(1 << 22); }

// MOTOR: fundamental pela rotação + 3 harmônicos com waveshaper (ronco) + ruído de admissão, filtro passa-baixa
void cbMotor(void *buf, unsigned int frames) {
  static float ph = 0, lp = 0;
  float *o = static_cast<float *>(buf);
  const float rpm = aRpm.load(), acel = aAcel.load(), vol = aVolMotor.load();
  const float f = 32.f + rpm * 0.028f; // 800 rpm ≈ 54 Hz … 6000 rpm ≈ 200 Hz
  for (unsigned i = 0; i < frames; ++i) {
    ph += f / RATE; if (ph > 1) ph -= 1;
    const float w = 2 * 3.14159265f * ph;
    float s = std::sin(w) + 0.55f * std::sin(2 * w + 0.3f) + 0.32f * std::sin(3 * w) + 0.18f * std::sin(5 * w);
    s = std::tanh(s * (1.2f + acel * 1.8f));
    s += noise() * (0.05f + acel * 0.12f);
    lp += (s - lp) * (0.18f + acel * 0.2f);
    o[i] = lp * vol * 0.35f;
  }
}

// EFEITOS: sirene brasileira (dois tons alternando ~2×/s), buzina (dois tons), pancada (ruído que decai)
void cbEfeitos(void *buf, unsigned int frames) {
  static float t = 0, p1 = 0, p2 = 0, h1 = 0, h2 = 0, bat = 0;
  float *o = static_cast<float *>(buf);
  const float sv = aSirene.load(), bz = aBuzina.load();
  const float nb = aBatida.exchange(0.f); if (nb > bat) bat = nb;
  for (unsigned i = 0; i < frames; ++i) {
    t += 1.f / RATE;
    float s = 0;
    if (sv > 0) { const float f = std::fmod(t, 0.5f) < 0.25f ? 960.f : 770.f; p1 += f / RATE; if (p1 > 1) p1 -= 1; s += (p1 < 0.5f ? 0.6f : -0.6f) * sv * 0.25f; }
    if (bz > 0) { h1 += 400.f / RATE; h2 += 500.f / RATE; if (h1 > 1) h1 -= 1; if (h2 > 1) h2 -= 1; s += ((h1 < 0.5f ? 0.5f : -0.5f) + (h2 < 0.5f ? 0.5f : -0.5f)) * 0.18f; }
    if (bat > 0.001f) { p2 += 55.f / RATE; s += (noise() * 0.7f + std::sin(p2 * 6.2832f) * 0.6f) * bat * 0.6f; bat *= 0.9993f; }
    o[i] = s;
  }
}
}

namespace Som {
void init() {
  InitAudioDevice();
  ok = IsAudioDeviceReady();
  if (!ok) { TraceLog(LOG_WARNING, "ATJ: sem placa de som — jogo mudo"); return; }
  SetAudioStreamBufferSizeDefault(1024);
  motor = LoadAudioStream(RATE, 32, 1); SetAudioStreamCallback(motor, cbMotor); PlayAudioStream(motor);
  efeitos = LoadAudioStream(RATE, 32, 1); SetAudioStreamCallback(efeitos, cbEfeitos); PlayAudioStream(efeitos);
}
void shutdown() { if (!ok) return; UnloadAudioStream(motor); UnloadAudioStream(efeitos); CloseAudioDevice(); ok = false; }
bool ativo() { return ok; }
void update(float vel, float acel, bool dirigindo, float sirene, bool buzina) {
  if (!ok) return;
  // rotação "com câmbio": sobe e cai a cada marcha conforme a velocidade
  const float v = std::fabs(vel) * 3.6f, marcha = std::fmin(5.f, std::floor(v / 28.f));
  const float rpm = dirigindo ? 850.f + (v - marcha * 28.f) / 28.f * 4200.f + acel * 600.f : 0.f;
  aRpm = rpm; aAcel = acel; aVolMotor = dirigindo ? 1.f : 0.f;
  aSirene = sirene >= 0 ? std::fmax(0.f, 1.f - sirene / 160.f) : 0.f;
  aBuzina = buzina ? 1.f : 0.f;
}
void batida(float k) { if (ok) aBatida = std::fmin(1.f, k); }
}
