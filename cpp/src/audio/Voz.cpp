#include "audio/Voz.hpp"
#include <cstdio>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>

namespace {
constexpr int SAIDA = 44100;
constexpr int PASSOS[89] = {7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
constexpr int AJUSTE[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
constexpr int LUGARES = 2; Voz *atual[LUGARES]{}; // a rua e o filme do cinema (a função do raylib não leva contexto: uma por saída)
template <int K> void cbVoz(void *buf, unsigned n) { float *o = static_cast<float *>(buf); std::memset(o, 0, n * 2 * sizeof(float)); if (atual[K]) atual[K]->misturar(o, n); }
constexpr AudioCallback CB[LUGARES] = {cbVoz<0>, cbVoz<1>};
}

bool Voz::carregar(const std::string &caminho) {
  std::vector<std::uint8_t> v; if (std::ifstream f(caminho, std::ios::binary); f) v.assign(std::istreambuf_iterator<char>(f), {});
  if (v.empty()) TraceLog(LOG_WARNING, "RJ: vozes: nao achei %s (so legendas)", caminho.c_str());
  return !v.empty() && carregar(std::move(v));
}

bool Voz::carregar(std::vector<std::uint8_t> bytes) {
  descarregar(); arq = std::move(bytes); ind.clear(); std::uint32_t cab[3]{};
  if (arq.size() < 16 || std::memcmp(arq.data(), "ATJV", 4) != 0) { arq.clear(); TraceLog(LOG_WARNING, "RJ: vozes: arquivo estranho (so legendas)"); return false; }
  std::memcpy(cab, arq.data() + 4, 12);
  const std::size_t n = cab[2], ini = 16 + n * 12;
  if (cab[0] != 1 || cab[1] < 8000 || cab[1] > 48000 || n > 100000 || arq.size() < ini) { arq.clear(); return false; }
  taxa = int(cab[1]); ind.resize(n); std::memcpy(ind.data(), arq.data() + 16, n * 12);
  for (const Item &i : ind) if (ini + i.ini + (std::size_t(i.n) + 1) / 2 > arq.size()) { ind.clear(); arq.clear(); TraceLog(LOG_WARNING, "RJ: vozes: arquivo cortado"); return false; }
  base = arq.data() + ini;
  for (int k = 0; k < LUGARES && lugar < 0 && IsAudioDeviceReady(); ++k) if (!atual[k]) lugar = k;
  if (lugar >= 0) {
    atual[lugar] = this; ligado = true;
    SetAudioStreamBufferSizeDefault(1024);
    st = LoadAudioStream(SAIDA, 32, 2); SetAudioStreamCallback(st, CB[lugar]); PlayAudioStream(st);
  }
  TraceLog(LOG_INFO, "RJ: vozes: %d gravacoes, %.1f MB", int(n), double(arq.size()) / 1e6);
  return true;
}

void Voz::descarregar() { if (ligado) { UnloadAudioStream(st); ligado = false; atual[lugar] = nullptr; lugar = -1; } for (Canal &c : ch) c.estado = 0; ind.clear(); arq.clear(); }

Voz::Jeito Voz::jeito(int v, bool mulher) {
  const std::uint32_t h = std::uint32_t(v < 0 ? -v : v) * 2654435761u;
  const float u = float((h >> 12) & 255u) / 255.f; // 0 = grave e devagar (mais velho), 1 = agudo e ligeiro (mais novo)
  if (mulher) return {'f', 0.87f + 0.25f * u};
  return h >> 30 & 1u ? Jeito{'m', 0.88f + 0.22f * u} : Jeito{'s', 0.90f + 0.24f * u};
}

const Voz::Item *Voz::achar(const char *texto, char voz) const {
  std::uint32_t h = (2166136261u ^ (unsigned char)voz) * 16777619u;
  for (const char *p = texto; *p; ++p) h = (h ^ (unsigned char)*p) * 16777619u;
  const auto it = std::lower_bound(ind.begin(), ind.end(), h, [](const Item &i, std::uint32_t c) { return i.chave < c; });
  return it != ind.end() && it->chave == h ? &*it : nullptr;
}

float Voz::duracao(const char *texto, Jeito j) const {
  const Item *i = achar(texto, j.voz);
  if (!i && j.voz != 'f') i = achar(texto, j.voz == 'm' ? 's' : 'm');
  return i ? float(i->n) / float(taxa) / j.afinacao : 0.f;
}

bool Voz::dizer(int dono, const char *texto, Jeito j, Vector3 onde, float ganho) {
  const Item *i = achar(texto, j.voz);
  if (!i && j.voz != 'f') i = achar(texto, j.voz == 'm' ? 's' : 'm'); // cada frase tem uma das duas vozes masculinas
  const float dx = onde.x - ouv.x, dy = onde.y - ouv.y, dz = onde.z - ouv.z;
  if (!i || dx * dx + dy * dy + dz * dz > ALCANCE * ALCANCE) { ++mudas; return false; }
  for (const Canal &c : ch) if (c.estado.load(std::memory_order_acquire) && c.dono == dono) return false; // uma fala por vez
  for (Canal &c : ch) {
    if (c.estado.load(std::memory_order_acquire)) continue;
    c.dados = base + i->ini; c.n = i->n; c.k = 0; c.pos = 0; c.passo = float(taxa) / float(SAIDA) * j.afinacao; c.prev = c.idx = 0; c.a = c.b = 0;
    std::snprintf(c.txt, sizeof c.txt, "%s", texto); c.dono = dono; c.p = onde; c.ganho = ganho; volumes(c); c.ve = c.e.load(); c.vd = c.d.load(); c.ate = GetTime() + double(i->n) / double(taxa) / double(j.afinacao);
    c.estado.store(1, std::memory_order_release); ++tocadas;
    return true;
  }
  ++mudas;
  return false;
}

bool Voz::falando(int dono) const { for (const Canal &c : ch) if (c.estado.load(std::memory_order_acquire) && c.dono == dono) return true; return false; }
void Voz::mover(int dono, Vector3 onde) { for (Canal &c : ch) if (c.estado.load(std::memory_order_acquire) && c.dono == dono) c.p = onde; }
void Voz::calar(int dono) { for (Canal &c : ch) if (c.estado.load(std::memory_order_acquire) && c.dono == dono) c.ganho = 0; }

void Voz::volumes(Canal &c) const {
  const float dx = c.p.x - ouv.x, dy = c.p.y - ouv.y, dz = c.p.z - ouv.z, d = std::sqrt(dx * dx + dy * dy + dz * dz);
  const float borda = std::clamp((ALCANCE - d) / 6.f, 0.f, 1.f), v = c.ganho * borda / (1.f + (d / 6.f) * (d / 6.f));
  const float lado = d > 0.5f ? (dx * -fr.z + dz * fr.x) / d : 0.f; // +1 = à direita de quem ouve
  c.e.store(v * std::sqrt(0.5f * (1.f - 0.75f * lado)) * 1.6f, std::memory_order_relaxed);
  c.d.store(v * std::sqrt(0.5f * (1.f + 0.75f * lado)) * 1.6f, std::memory_order_relaxed);
}

void Voz::update(Vector3 ouvido, Vector3 frente) {
  ouv = ouvido;
  const float l = std::sqrt(frente.x * frente.x + frente.z * frente.z); if (l > 1e-4f) fr = {frente.x / l, 0, frente.z / l};
  for (Canal &c : ch) if (c.estado.load(std::memory_order_acquire)) volumes(c);
  const double t = GetTime(); if (const unsigned b = blocos.load(std::memory_order_relaxed); b != blocosVi) { blocosVi = b; tBloco = t; }
  if (!ligado || t - tBloco > 1.0) for (Canal &c : ch) if (t > c.ate && c.estado.load(std::memory_order_acquire)) c.estado.store(0, std::memory_order_release); // sem som, a fala acaba pelo relógio: senão a legenda nunca saía da tela
}

void Voz::misturar(float *o, unsigned n) {
  blocos.fetch_add(1, std::memory_order_relaxed);
  for (Canal &c : ch) {
    if (!c.estado.load(std::memory_order_acquire)) continue;
    const float te = c.e.load(std::memory_order_relaxed), td = c.d.load(std::memory_order_relaxed);
    for (unsigned q = 0; q < n; ++q) {
      c.pos += c.passo;
      while (c.pos >= 1.f) {
        c.pos -= 1.f;
        if (c.k >= c.n) { c.estado.store(0, std::memory_order_release); break; }
        const int nib = (c.dados[c.k >> 1] >> ((c.k & 1u) ? 4 : 0)) & 15; ++c.k;
        const int p = PASSOS[c.idx]; int dif = p >> 3;
        if (nib & 4) dif += p;
        if (nib & 2) dif += p >> 1;
        if (nib & 1) dif += p >> 2;
        c.prev = std::clamp(c.prev + (nib & 8 ? -dif : dif), -32768, 32767); c.idx = std::clamp(c.idx + AJUSTE[nib & 7], 0, 88);
        c.a = c.b; c.b = float(c.prev) / 32768.f;
      }
      if (c.k >= c.n) { c.estado.store(0, std::memory_order_release); break; }
      c.ve += (te - c.ve) * 0.002f; c.vd += (td - c.vd) * 0.002f; // sem estalo quando a distância muda
      const float s = c.a + (c.b - c.a) * c.pos;
      o[q * 2] += s * c.ve; o[q * 2 + 1] += s * c.vd;
    }
  }
}
