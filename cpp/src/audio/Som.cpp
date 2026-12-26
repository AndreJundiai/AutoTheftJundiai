#include "audio/Som.hpp"
#include "raylib.h"
#include <cstdint>
#include <atomic>
#include <cmath>

namespace {
constexpr int RATE = 44100;
std::atomic<float> aChuva{0.f}, aMata{0};
std::atomic<float> aRpm{0}, aAcel{0}, aVolMotor{0}, aSirene{0}, aBuzina{0}, aBatida{0}, aRaspao{0}, aPneu{0}, aMoeda{0}, aPe{0}, aAmb{0}, aPassaro{0};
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
  static float t = 0, p1 = 0, p2 = 0, h1 = 0, h2 = 0, bat = 0, rasp = 0, r1 = 0, r2 = 0, rp = 0;
  // ambiente: ruído grave filtrado (cidade ao longe); passos: estalo curto de ruído; passarinho: piado em varredura
  static float ch1 = 0, ch2 = 0, amb1 = 0, amb2 = 0, passoFase = 0, passoEnv = 0, passoLp = 0, passaroT = 2.f, pioT = -1, pioF = 0, pioPh = 0;
  static float mt1 = 0, mt2 = 0, cig = 0;
  static float pn = 0, pn1 = 0, pn2 = 0, pf1 = 0, pf2 = 0, moeT = 9, moeF = 0, moePh = 0;
  static int pios = 0;
  float *o = static_cast<float *>(buf);
  const float sv = aSirene.load(), bz = aBuzina.load();
  const float nb = aBatida.exchange(0.f); if (nb > bat) bat = nb;
  if (const float m = aMoeda.exchange(0.f); m != 0) { moeT = 0; moeF = m; }
  for (unsigned i = 0; i < frames; ++i) {
    t += 1.f / RATE;
    float s = 0;
    if (sv > 0) { const float f = std::fmod(t, 0.5f) < 0.25f ? 960.f : 770.f; p1 += f / RATE; if (p1 > 1) p1 -= 1; s += (p1 < 0.5f ? 0.6f : -0.6f) * sv * 0.25f; }
    if (bz > 0) { h1 += 400.f / RATE; h2 += 500.f / RATE; if (h1 > 1) h1 -= 1; if (h2 > 1) h2 -= 1; s += ((h1 < 0.5f ? 0.5f : -0.5f) + (h2 < 0.5f ? 0.5f : -0.5f)) * 0.18f; }
    if (bat > 0.001f) { p2 += 55.f / RATE; s += (noise() * 0.7f + std::sin(p2 * 6.2832f) * 0.6f) * bat * 0.6f; bat *= 0.9993f; }
    if (const float vr = aRaspao.load(std::memory_order_relaxed); vr > 0.01f || rasp > 0.001f) { // lata: ruído agudo que treme
      rasp += (vr - rasp) * 0.002f; const float n = noise(); r1 += (n - r1) * 0.55f; r2 += (r1 - r2) * 0.12f; rp += (1450.f + 300.f * std::sin(t * 37.f)) / RATE; if (rp > 1) rp -= 1;
      s += ((r1 - r2) * 0.30f + std::sin(rp * 6.2832f) * (r1 - r2) * 0.25f) * rasp;
    }
    if (const float vp = aPneu.load(std::memory_order_relaxed); vp > 0.01f || pn > 0.001f) { // pneu: dois tons roucos quase juntos, que sobem com o deslize, e chiado
      pn += (vp - pn) * 0.0015f; const float n = noise(); pn1 += (n - pn1) * 0.4f; pn2 += (pn1 - pn2) * 0.1f;
      const float f = 620.f + 260.f * pn + 60.f * pn2; pf1 += f / RATE; if (pf1 > 1) pf1 -= 1; pf2 += f * 1.27f / RATE; if (pf2 > 1) pf2 -= 1;
      s += (std::tanh(2.f * std::sin(pf1 * 6.2832f)) * 0.05f + std::sin(pf2 * 6.2832f) * 0.045f + (pn1 - pn2) * 0.16f) * pn;
    }
    if (moeT < 0.45f) { // dinheiro: duas notas
      moeT += 1.f / RATE; const bool dois = moeT > 0.08f; const float f = moeF > 0 ? (dois ? 1319.f : 988.f) : (dois ? 494.f : 659.f);
      moePh += f / RATE; if (moePh > 1) moePh -= 1; const float u = dois ? moeT - 0.08f : moeT;
      s += std::sin(moePh * 6.2832f) * std::exp(-u * 9.f) * std::fmin(1.f, u * 400.f) * 0.13f;
    }
    // ---- cidade ao longe (dois passa-baixas em série no ruído) ----
    const float va = aAmb.load(std::memory_order_relaxed);
    amb1 += (noise() - amb1) * 0.02f; amb2 += (amb1 - amb2) * 0.05f;
    const float vm = aMata.load(std::memory_order_relaxed);
    s += amb2 * va * 3.2f * (1.f - 0.85f * vm);
    if (vm > 0.01f) { // mata: vento lento nas copas; cigarra (portadora tremida que vai e volta) e grilo ao fundo
      const float n = noise(); mt1 += (n - mt1) * 0.12f; mt2 += (mt1 - mt2) * 0.02f;
      s += (mt1 - mt2) * vm * 0.05f * (0.6f + 0.4f * std::sin(t * 0.55f));
      cig += (3900.f + 160.f * std::sin(t * 1.3f)) / RATE; if (cig > 1) cig -= 1;
      const float onda = std::fmax(0.f, std::sin(t * 0.21f)), treme = 0.5f + 0.5f * std::sin(t * 6.2832f * 46.f);
      s += std::sin(cig * 6.2832f) * treme * onda * onda * vm * 0.012f;
    }
    // ---- chuva: chiado de faixa média com um fundo grave ----
    if (const float vc = aChuva.load(std::memory_order_relaxed); vc > 0.01f) { const float n = noise(); ch1 += (n - ch1) * 0.42f; ch2 += (n - ch2) * 0.06f; s += (ch1 - ch2) * vc * 0.085f + ch2 * vc * 0.14f; }
    // ---- passos ----
    const float pe = aPe.load(std::memory_order_relaxed);
    if (pe > 0.5f) {
      passoFase += (pe > 5.f ? 3.2f : 1.9f) / RATE;
      if (passoFase >= 1.f) { passoFase -= 1.f; passoEnv = pe > 5.f ? 1.f : 0.7f; }
    }
    if (passoEnv > 0.001f) { passoLp += (noise() - passoLp) * 0.35f; s += passoLp * passoEnv * 0.35f; passoEnv *= 0.9985f; }
    // ---- passarinho (de dia): 2 a 4 piados que descem de tom ----
    if (aPassaro.load(std::memory_order_relaxed) > 0.5f) {
      if ((passaroT -= 1.f / RATE) <= 0) { passaroT = (2.f + (noise() * 0.5f + 0.5f) * 6.f) * (1.f - 0.6f * aMata.load(std::memory_order_relaxed)); pios = 2 + int((noise() * 0.5f + 0.5f) * 3.f); pioT = 0; pioF = 2600.f + noise() * 600.f; }
      if (pios > 0 && pioT >= 0) {
        pioT += 1.f / RATE;
        const float dur = 0.09f;
        if (pioT < dur) {
          const float f = pioF * (1.f + 0.35f * (1.f - pioT / dur));
          pioPh += f / RATE; if (pioPh > 1) pioPh -= 1;
          s += std::sin(pioPh * 6.2832f) * std::sin(3.14159f * pioT / dur) * 0.035f;
        } else if (pioT > dur + 0.06f) { --pios; pioT = 0; pioF *= 0.94f; }
      }
    }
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
void update(float vel, float acel, bool dirigindo, float sirene, bool buzina, bool moto) {
  if (!ok) return;
  // rotação "com câmbio": sobe e cai a cada marcha conforme a velocidade
  const float v = std::fabs(vel) * 3.6f, marcha = std::fmin(5.f, std::floor(v / 28.f));
  const float rpm = dirigindo ? 850.f + (v - marcha * 28.f) / 28.f * 4200.f + acel * 600.f : 0.f;
  const float agudo = moto ? 1.75f : 1.f; // motor pequeno de moto gira mais alto
  aRpm = rpm * agudo; aAcel = acel; aVolMotor = dirigindo ? 1.f : 0.f;
  aSirene = sirene >= 0 ? std::fmax(0.f, 1.f - sirene / 160.f) : 0.f;
  aBuzina = buzina ? 1.f : 0.f;
}
void batida(float k) { if (ok) aBatida = std::fmin(1.f, k); }
void raspao(float k) { aRaspao = std::fmin(1.f, k); }
void pneu(float k) { aPneu = std::fmin(1.f, k); }
void dinheiro(bool entrou) { if (ok) aMoeda = entrou ? 1.f : -1.f; }
void ambiente(float pe, bool noite) {
  if (!ok) return;
  aPe = pe; aAmb = noite ? 0.03f : 0.055f; aPassaro = noite || pe < 0 ? 0.f : 1.f;
}
void chuva(float forca) { aChuva = forca; }
void mata(float forca) { aMata = forca; }
void ligar(bool sim) { if (ok) SetMasterVolume(sim ? 1.f : 0.f); }
}
