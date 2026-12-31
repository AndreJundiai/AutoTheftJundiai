#include "audio/Som.hpp"
#include "raylib.h"
#include <cstdint>
#include <atomic>
#include <cmath>

namespace {
constexpr int RATE = 44100;
std::atomic<float> aTiro{0.f}, aApito{0.f}, aHelice{0.f}, aAviao{0.f}, aGiro{0.f}, aGolpe{0.f}, aBicho{0.f}, aTosse{0.f}, aChuva{0.f}, aTrovao{0.f}, aExpl{0.f}, aExplT{0.f}, aFogo{0.f}, aTransito{0.f}, aTransVel{0.f}, aMata{0}, aAgua{0};
std::atomic<float> aRpm{0}, aAcel{0}, aVolMotor{0}, aSirene{0}, aBuzina{0}, aBatida{0}, aRaspao{0}, aPneu{0}, aMoeda{0}, aPe{0}, aAmb{0}, aPassaro{0};
std::atomic<float> aDiesel{0}, aCatraca{0}, aSino{0};
AudioStream motor{}, efeitos{};
bool ok = false;
std::uint32_t ruido = 22222u;
inline float noise() { ruido = ruido * 1664525u + 1013904223u; return float(int(ruido >> 9) - (1 << 22)) / float(1 << 22); }

// MOTOR: fundamental pela rotação + 3 harmônicos com waveshaper (ronco) + ruído de admissão, filtro passa-baixa
void cbMotor(void *buf, unsigned int frames) {
  static float ph = 0, lp = 0, ph2 = 0; const float diesel = aDiesel.load();
  float *o = static_cast<float *>(buf);
  const float rpm = aRpm.load(), acel = aAcel.load(), vol = aVolMotor.load();
  const float f = 32.f + rpm * 0.028f; // 800 rpm ≈ 54 Hz … 6000 rpm ≈ 200 Hz
  for (unsigned i = 0; i < frames; ++i) {
    ph += f / RATE; if (ph > 1) ph -= 1;
    const float w = 2 * 3.14159265f * ph;
    float s = std::sin(w) + 0.55f * std::sin(2 * w + 0.3f) + 0.32f * std::sin(3 * w) + 0.18f * std::sin(5 * w);
    s = std::tanh(s * (1.2f + acel * 1.8f));
    s += noise() * (0.05f + acel * 0.12f);
    if (diesel > 0) { ph2 += f * 0.5f / RATE; if (ph2 > 1) ph2 -= 1; const float e = std::exp(-14.f * std::fmod(ph2 * 4.f, 1.f)) * (std::fmod(ph2 * 4.f, 4.f) < 1.f ? 1.f : 0.6f); s = s * (1.f - 0.35f * diesel) + diesel * e * (0.75f * noise() + 0.5f); } // quatro explosões por volta, a primeira mais forte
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
  static int pios = 0; static float gol = 0, golT = 9, gl = 0, bicT = 9, bicPh = 0; static int bic = 0;
  if (const float g = aGolpe.exchange(0.f); g > 0) { gol = g; golT = 0; }
  static float agu = 0, aguT = 9, ag1 = 0, ag2 = 0, ag3 = 0; if (const float g = aAgua.exchange(0.f); g > 0) { agu = g; aguT = 0; }
  static float tir = 0, tirT = 9, tl = 0, apT = 9, apPh = 0, hel = 0, hl = 0, hf = 0, av = 0, avG = 0, avA = 0, avB = 0, avL = 0;
  if (const float g = aTiro.exchange(0.f); g > 0) { tir = g; tirT = 0; }
  if (aApito.exchange(0.f) > 0) apT = 0;
  static float tro = 0, troT = 99, tr1 = 0, tr2 = 0, tr3 = 0, ts = 0, tsV = 0, ta1 = 0, ta2 = 0, tsF = 0;
  if (const float g = aTrovao.exchange(0.f); g > 0) { tro = g; troT = 0; }
  static float ex = 0, exT = 99, ex1 = 0, ex2 = 0, exPh = 0, fg = 0, fg1 = 0, fgE = 0;
  if (const float g = aExpl.exchange(0.f); g > 0) { ex = g; exT = -aExplT.load(); }
  const float fogoV = aFogo.load(std::memory_order_relaxed);
  static float tosT = 9, tos1 = 0, tos2 = 0; if (aTosse.exchange(0.f) > 0) tosT = 0;
  if (const float b = aBicho.exchange(0.f); b > 0) { bic = int(b); bicT = 0; }
  float *o = static_cast<float *>(buf);
  static float sinT = 9, sinP = 0, catF = 0, catE = 0; const float sino = aSino.load(), catr = aCatraca.load();
  const float sv = aSirene.load(), bz = aBuzina.load();
  const float nb = aBatida.exchange(0.f); if (nb > bat) bat = nb;
  if (const float m = aMoeda.exchange(0.f); m != 0) { moeT = 0; moeF = m; }
  for (unsigned i = 0; i < frames; ++i) {
    t += 1.f / RATE;
    float s = 0;
    if (sv > 0) { const float f = std::fmod(t, 0.5f) < 0.25f ? 960.f : 770.f; p1 += f / RATE; if (p1 > 1) p1 -= 1; s += (p1 < 0.5f ? 0.6f : -0.6f) * sv * 0.25f; }
    if (sino > 0 || sinT < 0.5f) { sinT += 1.f / RATE; if (sino > 0 && sinT > 0.42f) sinT = 0; const float u = std::fmod(sinT, 0.13f), k = sinT < 0.26f ? std::exp(-u * 16.f) : std::exp(-(sinT - 0.13f) * 16.f); sinP += 1.f / RATE; if (sinP > 1) sinP -= 1; s += (std::sin(sinP * 6.2832f * 2350.f) + 0.6f * std::sin(sinP * 6.2832f * 3900.f)) * k * 0.13f; } // campainha: trim-trim
    if (catr > 0) { catF += (6.f + catr * 9.f) / RATE; if (catF > 1) { catF -= 1; catE = 1; } s += noise() * catE * 0.05f; catE *= 0.985f; } // catraca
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
    if (tosT < 0.75f) { // tosse: duas ou três explosões curtas de ar, com um fundo de voz
      tosT += 1.f / RATE; const float u = std::fmod(tosT, 0.27f), n = noise(); tos1 += (n - tos1) * 0.35f; tos2 += (tos1 - tos2) * 0.06f;
      s += ((tos1 - tos2) * 0.9f + 0.25f * std::sin(6.2832f * (210.f - 260.f * u) * u)) * std::exp(-u * 17.f) * std::fmin(1.f, u * 160.f) * 0.20f;
    }
    if (aguT < 0.9f) { // água: chiado que abre e fecha, com bolhas embaixo
      aguT += 1.f / RATE; const float n = noise(), e = std::fmin(1.f, aguT * 45.f) * std::exp(-aguT * (6.5f - 2.5f * agu)); ag1 += (n - ag1) * (0.12f + 0.30f * e); ag2 += (ag1 - ag2) * 0.03f; ag3 += (n - ag3) * 0.004f;
      s += ((ag1 - ag2) * 0.55f + std::sin(6.2832f * (330.f + 1500.f * ag3) * aguT) * 0.10f * std::exp(-aguT * 12.f)) * e * agu;
    }
    if (golT < 0.25f) { // golpe: baque surdo com um estalo curto no começo
      golT += 1.f / RATE; gl += (noise() - gl) * 0.25f;
      s += (std::sin(6.2832f * (95.f - 160.f * golT) * golT) * std::exp(-golT * 22.f) * 0.7f + gl * std::exp(-golT * 70.f) * 1.1f) * gol;
    }
    if (exT < 4.f) { // explosão: estalo, soco grave que desce de tom e o ronco que se afasta (perto: mais agudo e seco)
      exT += 1.f / RATE;
      if (exT > 0) {
        const float n = noise(); ex1 += (n - ex1) * (0.05f + 0.5f * ex * std::exp(-exT * 10.f)); ex2 += (n - ex2) * 0.012f; exPh += (34.f + 70.f * std::exp(-exT * 9.f)) / RATE; if (exPh > 1) exPh -= 1;
        s += std::tanh(ex1 * std::exp(-exT * 6.f) * 3.2f + std::sin(6.2832f * exPh) * std::exp(-exT * 3.6f) * 1.5f + ex2 * 5.f * std::exp(-exT * 1.1f) * std::fmin(1.f, exT * 6.f)) * (0.25f + 0.75f * ex) * ex;
      }
    }
    if (fogoV > 0.01f || fg > 0.001f) { // fogo: sopro grave e estalos
      fg += (fogoV - fg) * 0.0005f; const float n = noise(); fg1 += (n - fg1) * 0.03f; if (noise() > 0.9993f) fgE = 0.5f + 0.5f * std::fabs(noise()); s += (fg1 * 0.9f + n * fgE * 0.35f) * fg * 0.5f; fgE *= 0.994f;
    }
    if (tirT < 0.5f) { // tiro: estalo seco e o eco abafado
      tirT += 1.f / RATE; const float n = noise(); tl += (n - tl) * (0.1f + 0.5f * tir);
      s += (tl * std::exp(-tirT * 26.f) * 1.5f + tl * std::exp(-tirT * 7.f) * 0.22f + std::sin(6.2832f * 70.f * tirT) * std::exp(-tirT * 30.f) * 0.5f) * tir * 0.8f;
    }
    if (apT < 0.45f) { apT += 1.f / RATE; apPh += (700.f + 900.f * std::sin(3.1416f * apT / 0.45f)) / RATE; if (apPh > 1) apPh -= 1; s += std::tanh(2.f * std::sin(apPh * 6.2832f)) * std::sin(3.1416f * apT / 0.45f) * 0.10f; }
    if (const float vh = aHelice.load(std::memory_order_relaxed); vh > 0.01f || hel > 0.001f) { // hélice: batida grave 13 vezes por segundo e turbina ao fundo
      hel += (vh - hel) * 0.0004f; hf += 13.f / RATE; if (hf > 1) hf -= 1; hl += (noise() - hl) * 0.07f;
      s += (hl * std::exp(-hf * 7.f) * 2.2f + hl * 0.35f) * hel * 0.55f;
    }
    if (const float va2 = aAviao.load(std::memory_order_relaxed); va2 > 0.01f || av > 0.001f) { // avião: ronco da hélice (dois tons quase iguais que batem) e vento
      av += (va2 - av) * 0.0003f; avG += (aGiro.load(std::memory_order_relaxed) - avG) * 0.0002f; const float fa = 62.f + 58.f * avG; avA += fa / RATE; if (avA > 1) avA -= 1; avB += fa * 1.013f / RATE; if (avB > 1) avB -= 1; avL += (noise() - avL) * 0.12f;
      s += (std::tanh(2.2f * (std::sin(avA * 6.2832f) + 0.6f * std::sin(avB * 12.566f))) * 0.13f + avL * (0.25f + 0.5f * avG)) * av;
    }
    if (bicT < 0.6f) { // latido: dois estouros roucos · miado: tom que sobe e desce · pombo: arrulho
      bicT += 1.f / RATE; const float u = bic == 1 ? std::fmod(bicT, 0.26f) : bicT; float f = 0, v = 0;
      if (bic == 1 && bicT < 0.5f) { f = 420.f - 700.f * u; v = std::exp(-u * 18.f) * std::fmin(1.f, u * 120.f) * 0.22f; }
      else if (bic == 2) { f = 560.f + 260.f * std::sin(3.1416f * u / 0.6f); v = std::sin(3.1416f * u / 0.6f) * 0.10f; }
      else if (bic == 3) { f = 330.f + 40.f * std::sin(u * 21.f); v = std::sin(3.1416f * u / 0.6f) * (0.6f + 0.4f * std::sin(u * 170.f)) * 0.09f; }
      bicPh += std::fmax(80.f, f) / RATE; if (bicPh > 1) bicPh -= 1; const float w = bicPh * 6.2832f;
      s += (std::tanh((bic == 1 ? 3.f : 1.2f) * (std::sin(w) + 0.4f * std::sin(2 * w) + (bic == 2 ? 0.3f * std::sin(3 * w) : 0.f))) + (bic == 1 ? noise() * 0.35f : 0.f)) * v;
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
    if (troT < 7.f) { // trovão: estalo (só de perto) e um ronco grave que rola em ondas
      troT += 1.f / RATE; const float n = noise(); tr1 += (n - tr1) * 0.30f; tr2 += (n - tr2) * 0.012f; tr3 += (tr2 - tr3) * 0.02f;
      const float rola = 0.55f + 0.45f * std::sin(troT * 5.1f + 1.7f * std::sin(troT * 2.3f)), sobe = std::fmin(1.f, troT * (2.f + 30.f * tro * tro));
      s += (tr1 * std::exp(-troT * 9.f) * tro * tro * 0.8f + (tr2 * 1.2f + tr3 * 3.2f) * rola * std::exp(-troT * 0.75f) * (0.5f + 0.9f * tro)) * sobe;
    }
    if (const float vt = aTransito.load(std::memory_order_relaxed); vt > 0.01f || ts > 0.001f) { // carro que passa: borracha no asfalto e o motor ao fundo, os dois sobem com a velocidade
      ts += (vt - ts) * 0.00025f; tsV += (aTransVel.load(std::memory_order_relaxed) - tsV) * 0.0004f; const float n = noise(), k = std::fmin(1.f, tsV / 16.f);
      ta1 += (n - ta1) * (0.08f + 0.22f * k); ta2 += (n - ta2) * 0.025f; tsF += (34.f + 3.2f * tsV) / RATE; if (tsF > 1) tsF -= 1;
      s += ((ta1 - ta2) * 0.13f * k + std::tanh(1.6f * std::sin(tsF * 6.2832f)) * 0.022f) * ts;
    }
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
  if (!ok) { TraceLog(LOG_WARNING, "RJ: sem placa de som — jogo mudo"); return; }
  SetAudioStreamBufferSizeDefault(1024);
  motor = LoadAudioStream(RATE, 32, 1); SetAudioStreamCallback(motor, cbMotor); PlayAudioStream(motor);
  efeitos = LoadAudioStream(RATE, 32, 1); SetAudioStreamCallback(efeitos, cbEfeitos); PlayAudioStream(efeitos);
}
void shutdown() { if (!ok) return; UnloadAudioStream(motor); UnloadAudioStream(efeitos); CloseAudioDevice(); ok = false; }
bool ativo() { return ok; }
void update(float vel, float acel, bool dirigindo, float sirene, bool buzina, const Timbre &t) {
  if (!ok) return;
  // rotação "com câmbio": sobe e cai a cada marcha conforme a velocidade
  const float v = std::fabs(vel) * 3.6f, marcha = std::fmin(5.f, std::floor(v / t.marcha));
  const float rpm = dirigindo ? 850.f + (v - marcha * t.marcha) / t.marcha * 4200.f + acel * 600.f : 0.f;
  aRpm = rpm * t.agudo; aAcel = acel; aVolMotor = dirigindo ? t.volume : 0.f; aDiesel = t.diesel; aCatraca = dirigindo && t.corrente && acel < 0.05f && v > 2.f ? v / 3.6f : 0.f; aSino = buzina && t.corrente ? 1.f : 0.f;
  aSirene = sirene >= 0 ? std::fmax(0.f, 1.f - sirene / 160.f) : 0.f;
  aBuzina = buzina && !t.corrente ? 1.f : 0.f;
}
void batida(float k) { if (ok) aBatida = std::fmin(1.f, k); }
void agua(float k) { if (ok) aAgua = std::fmin(1.f, k); }
void golpe(float k) { if (ok) aGolpe = std::fmin(1.f, k); }
void tiro(float p) { if (ok) aTiro = std::fmin(1.f, p); }
void apito() { if (ok) aApito = 1.f; }
void algema() { dinheiro(false); }
void helice(float k) { aHelice = k; }
void aviao(float k, float giro) { aAviao = k; aGiro = giro; }
void tosse() { if (ok) aTosse = 1.f; }
void bicho(int t) { if (ok) aBicho = float(t + 1); }
void raspao(float k) { aRaspao = std::fmin(1.f, k); }
void pneu(float k) { aPneu = std::fmin(1.f, k); }
void dinheiro(bool entrou) { if (ok) aMoeda = entrou ? 1.f : -1.f; }
void ambiente(float pe, bool noite) {
  if (!ok) return;
  aPe = pe; aAmb = noite ? 0.03f : 0.055f; aPassaro = noite || pe < 0 ? 0.f : 1.f;
}
void chuva(float forca) { aChuva = forca; }
void explosao(float perto, float atraso) { if (ok && perto > 0) { aExplT = atraso; aExpl = std::fmin(1.f, perto); } }
void fogo(float forca) { aFogo = std::fmin(1.f, forca); }
void trovao(float forca) { aTrovao = forca; }
void transito(float forca, float vel) { aTransito = forca; aTransVel = vel; }
void mata(float forca) { aMata = forca; }
namespace { bool quer = true; float abre = 1, esperou = 0, firme = 0; }
void ligar(bool sim) { quer = sim; if (ok) SetMasterVolume(sim ? abre * abre : 0.f); }
void entrando() { abre = esperou = firme = 0; ligar(quer); }
void quadro(float dt) {
  if (abre >= 1) return;
  esperou += dt; firme = dt < 0.07f ? firme + dt : 0.f; // engasgo do carregamento: recomeça a contar
  if (firme > 0.6f || esperou > 5.f) { abre = std::fmin(1.f, abre + std::fmin(dt, 0.05f) / 1.5f); if (ok) SetMasterVolume(quer ? abre * abre : 0.f); }
}
}
