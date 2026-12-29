#include "world/Rocha.hpp"
#include "FastNoiseLite.h"
#include "raymath.h"
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <algorithm>
#include <map>

namespace {
std::uint32_t dez(float f) { return std::uint32_t(std::int32_t(std::lround(std::clamp(f, -1.f, 1.f) * 511.f))) & 1023u; }
std::uint32_t normal10(Vector3 n) { return dez(n.x) | dez(n.y) << 10 | dez(n.z) << 20; }
float suave(float k) { k = std::clamp(k, 0.f, 1.f); return k * k * (3 - 2 * k); }
struct Sorte { std::uint32_t s; float operator()() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return float(s >> 8) * (1.f / 16777216.f); } };
/** Distância até uma caixa deitada: meia largura a (u) e b (w), do chão y0 para cima, sem teto. Negativo = dentro. */
float vao(float u, float w, float y, float a, float b, float y0) {
  const float dx = std::fabs(u) - a, dz = std::fabs(w) - b, dy = y0 - y;
  const float fora = std::sqrt(std::max(dx, 0.f) * std::max(dx, 0.f) + std::max(dz, 0.f) * std::max(dz, 0.f) + std::max(dy, 0.f) * std::max(dy, 0.f));
  return fora + std::min(0.f, std::max({dx, dz, dy}));
}
constexpr std::uint16_t MEIO_PEDREIRA = 0x5000; // 32 (Mat::PEDREIRA) em meio-float
}

void Rocha::pedra(int qual, std::uint32_t semente, std::vector<Vector3> &v, std::vector<std::uint16_t> &idx) {
  v.clear(); idx.clear(); const float t = (1.f + std::sqrt(5.f)) * 0.5f;
  for (const Vector3 &p : {Vector3{-1, t, 0}, {1, t, 0}, {-1, -t, 0}, {1, -t, 0}, {0, -1, t}, {0, 1, t}, {0, -1, -t}, {0, 1, -t}, {t, 0, -1}, {t, 0, 1}, {-t, 0, -1}, {-t, 0, 1}}) v.push_back(Vector3Normalize(p));
  static constexpr std::uint16_t F[60] = {0, 11, 5, 0, 5, 1, 0, 1, 7, 0, 7, 10, 0, 10, 11, 1, 5, 9, 5, 11, 4, 11, 10, 2, 10, 7, 6, 7, 1, 8, 3, 9, 4, 3, 4, 2, 3, 2, 6, 3, 6, 8, 3, 8, 9, 4, 9, 5, 2, 4, 11, 6, 2, 10, 8, 6, 7, 9, 8, 1};
  std::map<std::pair<int, int>, std::uint16_t> meio;
  const auto entre = [&](std::uint16_t a, std::uint16_t b) {
    const std::pair<int, int> ch{std::min(a, b), std::max(a, b)}; if (const auto it = meio.find(ch); it != meio.end()) return it->second;
    v.push_back(Vector3Normalize(Vector3Add(v[a], v[b]))); return meio[ch] = std::uint16_t(v.size() - 1);
  };
  for (int f = 0; f < 60; f += 3) {
    const std::uint16_t a = F[f], b = F[f + 1], c = F[f + 2], ab = entre(a, b), bc = entre(b, c), ca = entre(c, a);
    for (const std::uint16_t i : {a, ab, ca, b, bc, ab, c, ca, bc, ab, bc, ca}) idx.push_back(i);
  }
  FastNoiseLite r{int(semente) + qual * 71}; r.SetNoiseType(FastNoiseLite::NoiseType_Cellular); r.SetFrequency(0.9f); // facetas de pedra partida
  for (Vector3 &p : v) { const float k = 0.34f + 0.13f * r.GetNoise(p.x, p.y, p.z); p = {p.x * k * (1.1f + 0.15f * float(qual)), p.y * k * 0.78f, p.z * k}; }
}

void Rocha::gerar(const Cava &c, std::uint32_t s, const std::function<float(float, float)> &natural) {
  cava = c; semente = s; d.assign(std::size_t(NX) * NY * NZ, 0); nat.assign(std::size_t(NX) * NZ, 0.f); visto.assign(d.size(), 0); pilha.reserve(d.size());
  Sorte sorte{s * 2654435769u | 1u}; for (int i = 0; i < 4; ++i) sorte();
  // o desenho muda com a semente: tamanho do pátio, altura das bancadas, morro do fundo e de que lado desce a rampa
  const float pa = 20.f + 3.f * sorte(), pb = 19.f + 3.f * sorte(), b1 = 5.6f + 0.8f * sorte(), larg = 4.5f + 1.5f * sorte(), morro = 5.f + 3.f * sorte(), lado = sorte() < 0.5f ? -1.f : 1.f, w0 = lado * (pb - 4.5f);
  FastNoiseLite torto{int(s)}, fino{int(s) + 9}; torto.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2); torto.SetFrequency(0.055f); fino.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2); fino.SetFrequency(0.21f);
  for (int k = 0; k < NZ; ++k) for (int i = 0; i < NX; ++i) { const Vector3 p = no(i, 0, k); nat[std::size_t(k) * NX + std::size_t(i)] = natural(p.x, p.z); }
  constexpr float U0 = -12.f, U1 = Cava::MEIO - 8.f; // a rampa vai do piso (U0) até a entrada (U1)
  const float hEnt = natural(cava.x + cava.ex * U1 - cava.ez * w0, cava.z + cava.ez * U1 + cava.ex * w0);
  for (int j = 0; j < NY; ++j) for (int k = 0; k < NZ; ++k) for (int i = 0; i < NX; ++i) {
    const Vector3 p = no(i, j, k); const float dx = p.x - cava.x, dz = p.z - cava.z, u = dx * cava.ex + dz * cava.ez, w = -dx * cava.ez + dz * cava.ex;
    const float borda = cava.dentro(p.x, p.z), g = torto.GetNoise(p.x, p.y * 0.6f, p.z) * 1.7f + fino.GetNoise(p.x, p.y, p.z) * 0.45f;
    const float du = (u + 27.f) / 13.f, dw = w / 24.f, alto = nat[std::size_t(k) * NX + std::size_t(i)] + suave((borda - 5.f) / 10.f) * (morro * std::exp(-(du * du + dw * dw)) + 0.5f * g) - 1.f + 1.15f * suave(borda / 3.f);
    // pátio e duas bancadas, um pouco mais perto da entrada: o fundo fica com rocha de sobra para os túneis
    const float uc = u - 4.f, f = 0.22f * g; // o ruído entorta as paredes; os pisos ficam quase planos (gente e carro andam)
    float ar = vao(uc, w, p.y, pa - g, pb - g, cava.piso + f);
    ar = std::min(ar, vao(uc, w, p.y, pa + larg * 0.6f - g, pb + larg * 0.6f - g, cava.piso + b1 + f)); ar = std::min(ar, vao(uc, w, p.y, pa + larg * 1.2f - g, pb + larg * 1.2f - g, cava.piso + 2.f * b1 + f));
    float solido = std::min(alto - p.y, ar);
    const float yr = cava.piso + (hEnt - cava.piso) * std::clamp((u - U0) / (U1 - U0), 0.f, 1.f), dr = std::fabs(w - w0);
    if (u > U0 && u < U1 + 1.f) solido = std::max(solido, std::min({7.f - dr, yr + (dr > 5.2f ? 0.8f : 0.f) - p.y, alto + 1.f - p.y})); // com uma leira de terra na beirada, para o carro não cair
    if (u > U0) solido = std::min(solido, std::max(dr - 5.2f, yr - p.y));
    if (j == 0) solido = std::max(solido, 1.f);
    d[em(i, j, k)] = std::int8_t(std::clamp(solido * ESCALA, -127.f, 127.f));
  }
  soltas.clear(); FastNoiseLite onde{int(s) + 31}; onde.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2); onde.SetFrequency(0.04f);
  for (int n = 0; n < 600 && soltas.size() < 70; ++n) { // pedras em montes: onde o ruído é alto
    const float x = cava.x + (sorte() - 0.5f) * (Cava::LADO - 14.f), z = cava.z + (sorte() - 0.5f) * (Cava::LADO - 14.f), t = 0.7f + 2.2f * sorte() * sorte(), giro = sorte() * 6.28f; const auto q = std::uint8_t(sorte() * 2.99f);
    const float dx = x - cava.x, dz = z - cava.z, u = dx * cava.ex + dz * cava.ez, w = -dx * cava.ez + dz * cava.ex;
    if ((u > U0 - 2.f && std::fabs(w - w0) < 7.f) || onde.GetNoise(x, z) < 0.1f) continue; // a rampa fica livre
    soltas.push_back({x, z, t, giro, q});
  }
  for (int q = 0; q < 3; ++q) pedra(q, s, pv[q], pi[q]);
}

std::uint32_t Rocha::bits(int i0, int j0, int k0, int i1, int j1, int k1) {
  std::uint32_t b = 0; // um ponto da grade é visto pelos quadradinhos dos dois lados, e a normal olha mais um
  for (int y = std::max(0, j0 - 2) / PY; y <= std::min(CY - 1, j1 + 1) / PY; ++y) for (int z = std::max(0, k0 - 2) / PZ; z <= std::min(CZ - 1, k1 + 1) / PZ; ++z) for (int x = std::max(0, i0 - 2) / PX; x <= std::min(CX - 1, i1 + 1) / PX; ++x) b |= 1u << ((y * NPZ + z) * NPX + x);
  return b;
}

std::uint32_t Rocha::cavar(Vector3 p, float r) {
  if (d.empty()) return 0;
  const Vector3 o = no(0, 0, 0); const float m = r + 4.f; // o byte guarda até 4 m de distância
  const int i0 = std::max(0, int((p.x - m - o.x) / V)), i1 = std::min(CX, int((p.x + m - o.x) / V) + 1), j0 = std::max(0, int((p.y - m - o.y) / V)), j1 = std::min(CY, int((p.y + m - o.y) / V) + 1), k0 = std::max(0, int((p.z - m - o.z) / V)), k1 = std::min(CZ, int((p.z + m - o.z) / V) + 1);
  int a0 = CX, a1 = -1, b0 = CY, b1 = -1, c0 = CZ, c1 = -1; bool tirou = false;
  for (int j = j0; j <= j1; ++j) for (int k = k0; k <= k1; ++k) for (int i = i0; i <= i1; ++i) {
    if (fixo(i, j, k)) continue;
    const float q = Vector3Distance(no(i, j, k), p) - r; std::int8_t &e = d[em(i, j, k)]; const auto n = std::int8_t(std::clamp(q * ESCALA, -127.f, 127.f));
    if (n >= e) continue;
    tirou |= e > 0; e = n; a0 = std::min(a0, i); a1 = std::max(a1, i); b0 = std::min(b0, j); b1 = std::max(b1, j); c0 = std::min(c0, k); c1 = std::max(c1, k);
  }
  return tirou ? bits(a0, b0, c0, a1, b1, c1) : 0;
}

std::uint32_t Rocha::desabar(Vector3 &meio, int &quantos) {
  std::fill(visto.begin(), visto.end(), std::uint8_t(0)); pilha.clear(); quantos = 0; meio = {0, 0, 0};
  for (std::uint32_t a = 0; a < std::uint32_t(NX * NZ); ++a) if (d[a] > 0) { visto[a] = 1; pilha.push_back(a); }
  const int passo[3] = {1, NX, NX * NZ};
  while (!pilha.empty()) {
    const auto a = pilha.back(); pilha.pop_back(); const int i = int(a) % NX, k = int(a) / NX % NZ, j = int(a) / (NX * NZ);
    const auto vai = [&](bool cabe, int e) { if (!cabe) return; const auto b = std::uint32_t(int(a) + e); if (d[b] > 0 && !visto[b]) { visto[b] = 1; pilha.push_back(b); } };
    vai(i > 0, -passo[0]); vai(i < CX, passo[0]); vai(k > 0, -passo[1]); vai(k < CZ, passo[1]); vai(j > 0, -passo[2]); vai(j < CY, passo[2]);
  }
  int a0 = CX, a1 = -1, b0 = CY, b1 = -1, c0 = CZ, c1 = -1;
  for (int j = 0; j < NY; ++j) for (int k = 0; k < NZ; ++k) for (int i = 0; i < NX; ++i) if (std::int8_t &e = d[em(i, j, k)]; e > 0 && !visto[em(i, j, k)]) {
    e = -24; ++quantos; meio = Vector3Add(meio, no(i, j, k)); a0 = std::min(a0, i); a1 = std::max(a1, i); b0 = std::min(b0, j); b1 = std::max(b1, j); c0 = std::min(c0, k); c1 = std::max(c1, k);
  }
  if (!quantos) return 0;
  meio = Vector3Scale(meio, 1.f / float(quantos)); return bits(a0, b0, c0, a1, b1, c1);
}

float Rocha::densidade(Vector3 p) const {
  if (d.empty()) return -4.f;
  const Vector3 o = no(0, 0, 0); const float x = (p.x - o.x) / V, y = (p.y - o.y) / V, z = (p.z - o.z) / V;
  if (x < 0 || z < 0 || x >= CX || z >= CZ || y >= CY) return -4.f;
  if (y < 0) return 4.f;
  const int i = int(x), j = int(y), k = int(z); const float a = x - float(i), b = y - float(j), c = z - float(k);
  const auto D = [&](int q, int w, int e) { return float(d[em(i + q, j + w, k + e)]); };
  const auto L = [&](int w, int e) { return D(0, w, e) * (1 - a) + D(1, w, e) * a; };
  return ((L(0, 0) * (1 - b) + L(1, 0) * b) * (1 - c) + (L(0, 1) * (1 - b) + L(1, 1) * b) * c) / ESCALA;
}

/** Quanto do céu este ponto vê (1 = aberto): túnel e pé de parede ficam escuros. */
float Rocha::ceu(Vector3 p, Vector3 n) const {
  static constexpr Vector3 R[6] = {{0, 1, 0}, {0.6f, 0.8f, 0}, {-0.6f, 0.8f, 0}, {0, 0.8f, 0.6f}, {0, 0.8f, -0.6f}, {0.42f, 0.78f, 0.46f}};
  const Vector3 o = Vector3Add(p, Vector3Scale(n, 0.7f)); float v = 0;
  for (const Vector3 &r : R) { bool livre = true; for (float t = 0.8f; t < 22.f && livre; t += 1.3f) livre = densidade(Vector3Add(o, Vector3Scale(r, t))) <= 0; v += livre; }
  return v / 6.f;
}

void Rocha::cor(Vector3 p, Vector3 n, float luz, std::uint8_t *c) const {
  static thread_local FastNoiseLite veio(7); static thread_local int de = 0;
  if (de != int(semente)) { de = int(semente); veio.SetSeed(de + 55); veio.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2); veio.SetFrequency(0.05f); }
  const float camada = veio.GetNoise(p.x * 0.35f, p.y * 5.f, p.z * 0.35f), mancha = veio.GetNoise(p.x, p.z);
  Vector3 q = Vector3Lerp({128, 121, 112}, {158, 132, 104}, std::clamp(0.5f + 0.7f * camada, 0.f, 1.f));          // granito cinza com veios de barro
  q = Vector3Lerp(q, Vector3Lerp({122, 112, 100}, {146, 134, 118}, 0.5f + 0.5f * mancha), suave((n.y - 0.55f) / 0.3f)); // o que é plano junta terra
  const Vector3 o = no(0, 0, 0); const int i = std::clamp(int((p.x - o.x) / V + 0.5f), 0, CX), k = std::clamp(int((p.z - o.z) / V + 0.5f), 0, CZ);
  const float mato = suave((n.y - 0.6f) / 0.25f) * suave((p.y - nat[std::size_t(k) * NX + std::size_t(i)] + 1.4f) / 0.9f) * std::clamp(0.75f + 0.6f * mancha, 0.f, 1.f); // chão que nunca foi cavado: capim ralo
  q = Vector3Lerp(q, {116, 119, 70}, mato); luz = 0.16f + 0.84f * luz;
  c[0] = std::uint8_t(q.x * luz); c[1] = std::uint8_t(q.y * luz); c[2] = std::uint8_t(q.z * luz); c[3] = 255;
}

void Rocha::malhar(int pedaco, Malha &sai) const {
  sai.pedaco = pedaco; sai.v.clear(); sai.i.clear(); sai.forma = nullptr;
  if (pedaco == SOLTAS) { espalhar(sai); return; }
  const int x0 = pedaco % NPX * PX, z0 = pedaco / NPX % NPZ * PZ, y0 = pedaco / (NPX * NPZ) * PY;
  constexpr int LX = PX + 1, LY = PY + 1, LZ = PZ + 1; static thread_local std::array<std::uint16_t, std::size_t(LX * LY * LZ)> qual; qual.fill(0xFFFF); // quadradinhos de −1 até o fim do pedaço
  static constexpr int A[12][2] = {{0, 1}, {2, 3}, {4, 5}, {6, 7}, {0, 2}, {1, 3}, {4, 6}, {5, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7}}; // arestas do cubo: bit 0 = x, 1 = y, 2 = z
  for (int j = -1; j < PY; ++j) for (int k = -1; k < PZ; ++k) for (int i = -1; i < PX; ++i) {
    const int X = x0 + i, Y = y0 + j, Z = z0 + k; if (X < 0 || Y < 0 || Z < 0 || sai.v.size() >= MAX_V) continue;
    float e[8]; int dentro = 0; for (int q = 0; q < 8; ++q) { e[q] = float(d[em(X + (q & 1), Y + (q >> 1 & 1), Z + (q >> 2))]); dentro += e[q] > 0; }
    if (dentro == 0 || dentro == 8) continue;
    float a = 0, b = 0, c = 0; int m = 0;
    for (const auto &s : A) if ((e[s[0]] > 0) != (e[s[1]] > 0)) { const float t = e[s[0]] / (e[s[0]] - e[s[1]]); const int p = s[0], q = s[1]; a += float(p & 1) + float((q & 1) - (p & 1)) * t; b += float(p >> 1 & 1) + float((q >> 1 & 1) - (p >> 1 & 1)) * t; c += float(p >> 2) + float((q >> 2) - (p >> 2)) * t; ++m; }
    a /= float(m); b /= float(m); c /= float(m); const Vector3 o = no(X, Y, Z), p{o.x + a * V, o.y + b * V, o.z + c * V};
    const float gx = ((e[0] - e[1]) * (1 - b) + (e[2] - e[3]) * b) * (1 - c) + ((e[4] - e[5]) * (1 - b) + (e[6] - e[7]) * b) * c, gy = ((e[0] - e[2]) * (1 - a) + (e[1] - e[3]) * a) * (1 - c) + ((e[4] - e[6]) * (1 - a) + (e[5] - e[7]) * a) * c, gz = ((e[0] - e[4]) * (1 - a) + (e[1] - e[5]) * a) * (1 - b) + ((e[2] - e[6]) * (1 - a) + (e[3] - e[7]) * a) * b;
    const Vector3 n = Vector3Normalize({gx, gy, gz});
    Vert v{p.x, p.y, p.z, normal10(n), {}, {0, 0}, {MEIO_PEDREIRA, 0}}; cor(p, n, ceu(p, n), v.cor);
    qual[std::size_t(((j + 1) * LZ + k + 1) * LX + i + 1)] = std::uint16_t(sai.v.size()); sai.v.push_back(v);
  }
  const auto Q = [&](int i, int j, int k) { return qual[std::size_t(((j + 1) * LZ + k + 1) * LX + i + 1)]; };
  const auto face = [&](std::uint16_t a, std::uint16_t b, std::uint16_t c, std::uint16_t e, bool vira) {
    if (a == 0xFFFF || b == 0xFFFF || c == 0xFFFF || e == 0xFFFF || sai.i.size() + 6 > MAX_I) return;
    if (vira) std::swap(b, e);
    for (const std::uint16_t x : {a, b, c, a, c, e}) sai.i.push_back(x);
  };
  for (int j = 0; j < PY; ++j) for (int k = 0; k < PZ; ++k) for (int i = 0; i < PX; ++i) {
    const int X = x0 + i, Y = y0 + j, Z = z0 + k; const bool s = d[em(X, Y, Z)] > 0;
    if (s != (d[em(X + 1, Y, Z)] > 0)) face(Q(i, j - 1, k - 1), Q(i, j, k - 1), Q(i, j, k), Q(i, j - 1, k), !s);
    if (s != (d[em(X, Y + 1, Z)] > 0)) face(Q(i - 1, j, k - 1), Q(i - 1, j, k), Q(i, j, k), Q(i, j, k - 1), !s);
    if (s != (d[em(X, Y, Z + 1)] > 0)) face(Q(i - 1, j - 1, k), Q(i, j - 1, k), Q(i, j, k), Q(i - 1, j, k), !s);
  }
  fechar(sai, true);
}

void Rocha::espalhar(Malha &sai) const {
  for (const Solta &s : soltas) {
    const float c = std::cos(s.giro), q = std::sin(s.giro); float y = -1e9f; // apoiada na superfície de cima; se cavarem embaixo, ela desce junto
    for (float a = float(NY - 1) * V; a > 0; a -= 0.5f) { const Vector3 p{s.x, cava.piso - Cava::FUNDO + a, s.z}; if (const float d0 = densidade(p); d0 > 0) { y = p.y + d0 / 1.4f; break; } }
    if (y < cava.piso - Cava::FUNDO + 0.6f || std::fabs(densidade({s.x + 0.8f, y + 1.1f, s.z})) + std::fabs(densidade({s.x - 0.8f, y + 1.1f, s.z})) < 0.25f || densidade({s.x, y + 1.6f, s.z}) > 0) continue;
    if (sai.v.size() + pv[s.qual].size() > MAX_V * 2 || sai.i.size() + pi[s.qual].size() > MAX_I * 2) break;
    const auto base = std::uint16_t(sai.v.size());
    for (const Vector3 &a : pv[s.qual]) {
      const Vector3 p{s.x + (a.x * c + a.z * q) * s.t * 1.6f, y + 0.12f * s.t + a.y * s.t * 1.6f, s.z + (a.z * c - a.x * q) * s.t * 1.6f}, n = Vector3Normalize({a.x * c + a.z * q, a.y * 1.5f, a.z * c - a.x * q});
      Vert v{p.x, p.y, p.z, normal10(n), {}, {0, 0}, {MEIO_PEDREIRA, 0}}; cor(p, {n.x, 0, n.z}, 0.8f + 0.2f * std::max(0.f, n.y), v.cor); sai.v.push_back(v);
    }
    for (const std::uint16_t i : pi[s.qual]) sai.i.push_back(std::uint16_t(base + i));
  }
  fechar(sai, false);
}

void Rocha::fechar(Malha &m, bool colide) const {
  BoundingBox b{{1e9f, 1e9f, 1e9f}, {-1e9f, -1e9f, -1e9f}};
  for (const Vert &v : m.v) { b.min = Vector3Min(b.min, {v.x, v.y, v.z}); b.max = Vector3Max(b.max, {v.x, v.y, v.z}); }
  m.caixa = b; if (!colide || m.i.empty()) return;
  JPH::VertexList vl; JPH::IndexedTriangleList tl; vl.reserve(m.v.size()); tl.reserve(m.i.size() / 3);
  for (const Vert &v : m.v) vl.push_back({v.x, v.y, v.z});
  for (std::size_t i = 0; i + 2 < m.i.size(); i += 3) tl.push_back({m.i[i], m.i[i + 1], m.i[i + 2], 0});
  if (auto r = JPH::MeshShapeSettings(std::move(vl), std::move(tl)).Create(); r.IsValid()) m.forma = r.Get();
}

void Rocha::topos(float *sai) const {
  for (int k = 0; k < NZ; ++k) for (int i = 0; i < NX; ++i) {
    float y = cava.piso - Cava::FUNDO;
    for (int j = CY - 1; j >= 0; --j) if (const float a = d[em(i, j, k)], b = d[em(i, j + 1, k)]; a > 0 && b <= 0) { y += (float(j) + a / (a - b)) * V; break; }
    sai[k * NX + i] = y;
  }
}
