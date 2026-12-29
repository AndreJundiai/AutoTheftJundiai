#include "game/Brincadeiras.hpp"
#include "audio/Som.hpp"
#include "raymath.h"
#include "render/MeshData.hpp"
#include "rlgl.h"
#include "world/Obra.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

using namespace PlantaShopping::Jogos;
namespace {
constexpr float R_BOLA = 0.108f, R_PINO = 0.057f, ALTO_PINO = 0.38f, R_BASQUETE = 0.115f, G = 9.8f, ANDAR = PlantaShopping::SOBE, TABUA = 0.03f, ALTO_LANCE = 1.62f, RUMO = 0.075f /* rad de cada lado */;
float vaivem(float t, float periodo) { const float f = std::fmod(t / periodo, 1.f); return f < 0.5f ? f * 4.f - 1.f : 3.f - f * 4.f; } // −1 → 1 → −1
}

// ---------------------------------------------------------------- malhas
void Brincadeiras::criar(const Shader &mundo) {
  mat = LoadMaterialDefault(); mat.shader = mundo; std::vector<float> cv; std::vector<std::uint32_t> ci; const Moldura f{0, 0, 1, 0, 0, 1};
  const auto faz = [&](auto &&g) { MeshData q; q.param = -1; q.mat = Mat::INTERIOR; Obra o{q, cv, ci, f, 0}; g(o); q.indexar(); return q.upload(); };
  pino = faz([](Obra &o) { Obra::Anel a[7]; for (int i = 0; i < 7; ++i) a[i] = {PINO_R[i], PINO_Y[i], i == 4 ? Color{206, 44, 40, 255} : Color{246, 244, 238, 255}}; o.torno(0, 0, a, 7, 9); });
  bolaB = faz([](Obra &o) { o.esfera(0, 0, 0, R_BOLA, Color{92, 40, 132, 255}, 14); for (const float k : {-0.022f, 0.022f}) o.caixa(k, 0, 0.011f, 0.011f, R_BOLA - 0.014f, R_BOLA + 0.001f, Color{24, 18, 34, 255}); o.caixa(0, 0.04f, 0.012f, 0.012f, R_BOLA - 0.02f, R_BOLA - 0.004f, Color{24, 18, 34, 255}); });
  bolaC = faz([](Obra &o) { o.esfera(0, 0, 0, R_BASQUETE, Color{214, 108, 42, 255}, 14); for (int k = 0; k < 20; ++k) { const float a = 0.314159f * float(k), r = R_BASQUETE; o.caixa(r * std::cos(a), r * std::sin(a), 0.008f, 0.008f, -0.004f, 0.004f, Color{40, 28, 24, 255}); o.caixa(r * std::cos(a), 0, 0.006f, 0.004f, r * std::sin(a) - 0.008f, r * std::sin(a) + 0.008f, Color{40, 28, 24, 255}); } });
  aro = faz([](Obra &o) { // aro, rede e tabela; origem no meio do aro
    for (int k = 0; k < 20; ++k) { const float a = 0.314159f * float(k); o.caixa(ARO * std::cos(a), ARO * std::sin(a), 0.036f, 0.036f, -0.012f, 0.012f, Color{226, 74, 36, 255}); if (k % 2 == 0) for (int r = 0; r < 3; ++r) { const float w = ARO - 0.035f * float(r); o.caixa(w * std::cos(a), w * std::sin(a), 0.007f, 0.007f, -0.12f * float(r + 1), -0.12f * float(r) - 0.01f, Color{240, 240, 236, 255}); } }
    o.caixa(0, 0.30f, 0.45f, 0.02f, -0.12f, 0.46f, Color{244, 246, 248, 255}); o.caixa(0, ARO + 0.03f, 0.05f, 0.05f, -0.02f, 0.02f, Color{226, 74, 36, 255}); for (const float s : {-1.f, 1.f}) o.caixa(s * 0.15f, 0.275f, 0.012f, 0.006f, 0.06f, 0.30f, Color{206, 44, 40, 255}); for (const float y : {0.06f, 0.29f}) o.caixa(0, 0.275f, 0.16f, 0.006f, y, y + 0.02f, Color{206, 44, 40, 255}); });
  garra = faz([](Obra &o) { const Obra::Anel a[5] = {{0.03f, 0, Color{190, 194, 202, 255}}, {0.07f, 0.03f, Color{230, 60, 90, 255}}, {0.07f, 0.09f, Color{230, 60, 90, 255}}, {0.03f, 0.13f, Color{190, 194, 202, 255}}, {0.012f, 0.16f, Color{190, 194, 202, 255}}}; o.torno(0, 0, a, 5, 10); });
  dedo = faz([](Obra &o) { constexpr Color M{204, 208, 214, 255}; for (int k = 0; k < 5; ++k) { const float s = float(k) / 4.f, x = 0.05f + 0.075f * std::sin(s * 2.4f); o.caixa(x, 0, 0.013f, 0.013f, -0.16f * s - 0.03f, -0.16f * s + 0.012f, M); } });
  cabo = faz([](Obra &o) { o.caixa(0, 0, 0.006f, 0.006f, 0, 1, Color{90, 94, 102, 255}); });
  setaM = faz([](Obra &o) { o.m.mat = Mat::LUZ_INTERIOR; for (int k = 0; k < 6; ++k) o.caixa(0.35f + 0.24f * float(k), 0, 0.08f, 0.025f - 0.002f * float(k), 0, 0.006f, Color{255, 214, 60, 255}); for (int k = 0; k < 4; ++k) o.caixa(1.78f + 0.03f * float(k), 0, 0.016f, 0.075f - 0.02f * float(k), 0, 0.006f, Color{255, 214, 60, 255}); });
  // pelúcias: origem no meio, frente para −v
  bicho[0] = faz([](Obra &o) { constexpr Color C{150, 98, 58, 255}, E{74, 46, 30, 255}; o.esfera(0, 0.01f, -0.02f, 0.105f, C, 10); o.esfera(0, -0.05f, 0.085f, 0.075f, C, 10); o.esfera(0, -0.115f, 0.07f, 0.042f, Color{122, 78, 46, 255}, 8); for (const float s : {-1.f, 1.f}) { o.esfera(s * 0.05f, -0.03f, 0.155f, 0.02f, E, 6); o.esfera(s * 0.04f, -0.112f, 0.115f, 0.012f, E, 6); o.esfera(s * 0.07f, -0.06f, -0.09f, 0.035f, E, 6); } });
  bicho[1] = faz([](Obra &o) { constexpr float P[8][3] = {{0, 0, -0.09f}, {-0.045f, 0, -0.02f}, {0.045f, 0, -0.02f}, {0, -0.045f, 0.0f}, {-0.075f, 0, 0.055f}, {0.0f, 0.03f, 0.06f}, {0.075f, 0, 0.055f}, {0, -0.06f, 0.07f}}; for (const auto &p : P) o.esfera(p[0], p[1], p[2], 0.052f, Color{126, 48, 132, 255}, 8); o.esfera(0, 0, 0.125f, 0.022f, Color{84, 60, 36, 255}, 6); o.caixa(0.05f, 0, 0.045f, 0.03f, 0.115f, 0.125f, Color{82, 146, 66, 255}); for (const float s : {-1.f, 1.f}) o.esfera(s * 0.025f, -0.105f, 0.085f, 0.01f, Color{250, 250, 250, 255}, 6); });
  bicho[2] = faz([](Obra &o) { constexpr Color C{88, 116, 134, 255}; for (int k = 0; k < 5; ++k) o.esfera(-0.10f + 0.05f * float(k), 0, 0, 0.075f - 0.012f * std::fabs(float(k) - 1.2f), C, 9); o.caixa(0.15f, 0, 0.035f, 0.01f, -0.06f, 0.06f, Color{64, 88, 104, 255}); o.caixa(0, 0, 0.035f, 0.01f, 0.06f, 0.11f, Color{64, 88, 104, 255}); for (const float s : {-1.f, 1.f}) { o.esfera(-0.12f, s * 0.045f, 0.03f, 0.013f, Color{24, 26, 30, 255}, 6); o.caixa(-0.17f, s * 0.03f, 0.035f, 0.004f, -0.02f, -0.012f, Color{50, 66, 78, 255}); } });
  encher(); arrumar(true);
}
void Brincadeiras::descarregar() { for (Mesh *m : {&pino, &bolaB, &bolaC, &aro, &garra, &dedo, &cabo, &setaM, &bicho[0], &bicho[1], &bicho[2]}) { if (m->vertexCount) UnloadMesh(*m); *m = Mesh{}; } }

// ---------------------------------------------------------------- começo e fim
void Brincadeiras::diz(const char *q, float s) { std::snprintf(recado, sizeof recado, "%s", q); tRecado = s; }
void Brincadeiras::diz(const std::vector<std::string> &l, float s) { if (!l.empty()) diz(l[std::size_t(vezes++) % l.size()].c_str(), s); }
void Brincadeiras::por(Vivo &v) const {
  const float u = jogo == BOLICHE ? LINHA - 0.62f : jogo == BASQUETE ? CESTA_U : GARRA_U, w = jogo == BOLICHE ? PISTA_V[1] + 0.25f : jogo == BASQUETE ? LANCE_V - 0.1f : GARRA_V - GARRA_L - 0.75f; const Vector3 p = onde.f.p(u, w, onde.y + ANDAR + 0.05f);
  v.player.teleport(JPH::RVec3(p.x, p.y, p.z)); v.player.speed = 0; v.player.heading = jogo == BOLICHE ? onde.f.yaw(1, 0) : onde.f.yaw(0, 1); v.camYaw = v.player.heading + PI;
}
bool Brincadeiras::comecar(int qual, const Lugar &l, const DadosShopping &d, Vivo &v) {
  dados = &d; if (!l.ok) return false;
  if (qual == BOLICHE) { int r, b; vez(lance.data(), nLances, r, b); const bool continua = nLances > 0 && r < RODADAS; if (!continua) { if (partidas <= 0) { v.avisar("Primeiro pague a partida no balcão do Canaleta.", 4.f); return false; } --partidas; nLances = 0; lance.fill(0); arrumar(true); } else if (b == 0) arrumar(true); }
  else { if (fichas <= 0) { v.avisar("Sem ficha não tem brincadeira. O balcão vende.", 4.f); return false; } --fichas; }
  jogo = qual; onde = l; novoRecorde = false; apertou = false; sobra = saindo = tRecado = lado = 0; camA = 0; recado[0] = 0; ir(MIRA); bola = {}; v.salvar = true; por(v);
  if (qual == BASQUETE) { resta = d.brincadeiras.basqueteSegundos; cestas = placar = 0; aroX = 0; voando.fill(false); diz("Aperte E quando a barra estiver no verde", 3.f); }
  if (qual == GARRA) { resta = d.brincadeiras.garraSegundos; cx = -GARRA_L + CALHA_G; cz = -GARRA_L + CALHA_G; cy = GARRA_ALTO; abre = 1; pega = -1; ganhou = false; encher(); diz("Leve a garra e aperte E para descer", 3.f); }
  return true;
}
void Brincadeiras::parar(Vivo &v) { if (jogo == NENHUM) return; jogo = NENHUM; fase = MIRA; v.player.clipeForcado = -1; }

void Brincadeiras::update(float dt, const FrameInput &in, Vivo &v) {
  if (jogo == NENHUM) return; t += dt; tRecado = std::max(0.f, tRecado - dt); saindo = in.fwd < -0.5f && fase == MIRA && jogo == BOLICHE ? saindo + dt : 0.f;
  if (fase == FIM) { if (apertou && t > 0.6f) parar(v); apertou = false; return; }
  if (saindo > 0.9f) { parar(v); v.avisar("A partida fica guardada enquanto você estiver no shopping.", 3.5f); return; }
  if (jogo == BOLICHE) boliche(dt, in, v); else if (jogo == BASQUETE) basquete(dt, in, v); else maquina(dt, in, v); apertou = false;
}

// ---------------------------------------------------------------- boliche
void Brincadeiras::vez(const int *l, int n, int &rodada, int &bolaN, int rodadas) {
  int i = 0; for (rodada = 0; rodada < rodadas; ++rodada) {
    if (rodada == rodadas - 1) { const int k = n - i; bolaN = std::max(0, k); const bool extra = k >= 1 && (l[i] == PINOS || (k >= 2 && l[i] + l[i + 1] == PINOS)); if (k >= (extra ? 3 : 2)) ++rodada, bolaN = 0; return; }
    if (i >= n) { bolaN = 0; return; } if (l[i] == PINOS) { ++i; continue; } if (i + 1 >= n) { bolaN = 1; return; } i += 2;
  }
}
int Brincadeiras::pontos(const int *l, int n, int rodadas) {
  const auto em_ = [&](int i) { return i < n ? l[i] : 0; }; int s = 0, i = 0;
  for (int r = 0; r < rodadas && i < n; ++r) { if (r == rodadas - 1) { for (; i < n; ++i) s += l[i]; } else if (l[i] == PINOS) { s += PINOS + em_(i + 1) + em_(i + 2); ++i; } else { const int d = em_(i) + em_(i + 1); s += d + (d == PINOS ? em_(i + 2) : 0); i += 2; } }
  return s;
}
void Brincadeiras::arrumar(bool todos) {
  for (int i = 0, r = 0; r < 4; ++r) for (int c = 0; c <= r; ++c, ++i) { const auto k = std::size_t(i); if (todos) fora[k] = false; else fora[k] = fora[k] || caiu[k]; if (!fora[k]) { pa[k] = PINO1 + FILA_PINO * float(r); pb[k] = ENTRE_PINOS * (float(c) - float(r) * 0.5f); pva[k] = pvb[k] = tomba[k] = 0; caiu[k] = false; } }
}
int Brincadeiras::emPe() const { int n = 0; for (int i = 0; i < PINOS; ++i) n += !fora[std::size_t(i)] && !caiu[std::size_t(i)]; return n; }
void Brincadeiras::rolar(float b0, float rumo, float vel) { bola = {}; bola.b = b0; bola.va = vel * std::cos(rumo); bola.vb = vel * std::sin(rumo); bola.foi = true; }
/** Um passo da bola e dos pinos. Pino que cai varre o que está ao alcance dele: é daí que sai o strike. */
void Brincadeiras::passoBoliche(float dt, float efeito) {
  Bola &q = bola; if (q.foi && q.a < PISTA + 0.4f) {
    q.a += q.va * dt; q.b += q.vb * dt; q.gira += q.va * dt / R_BOLA; if (!q.calha) { q.vb += efeito * 0.55f * dt; if (std::fabs(q.b) > MEIA_PISTA) { q.calha = true; q.b = std::copysign(MEIA_PISTA + CALHA * 0.5f, q.b); q.vb = 0; Som::golpe(0.4f); } } q.va *= 1.f - 0.05f * dt; }
  for (int i = 0; i < PINOS; ++i) { const auto k = std::size_t(i); if (fora[k]) continue;
    if (q.foi && !q.calha && q.a < PISTA && tomba[k] < 1.2f) { const float dx = pa[k] - q.a, dy = pb[k] - q.b, d = std::hypot(dx, dy), r = R_BOLA + R_PINO; if (d < r && d > 1e-4f) { const float nx = dx / d, ny = dy / d, vn = (pva[k] - q.va) * nx + (pvb[k] - q.vb) * ny; pa[k] = q.a + nx * r; pb[k] = q.b + ny * r; if (vn < 0) { constexpr float IB = 1.f / 6.f, IP = 1.f / 1.5f; const float j = -1.55f * vn / (IB + IP); pva[k] += j * IP * nx; pvb[k] += j * IP * ny; q.va -= j * IB * nx; q.vb -= j * IB * ny; Som::golpe(std::min(1.f, -vn * 0.16f)); } } }
    const float v = std::hypot(pva[k], pvb[k]); if (!caiu[k] && v > 0.25f) { caiu[k] = true; rumoT[k] = std::atan2(pvb[k], pva[k]); }
    if (caiu[k] && tomba[k] < 1.5f) tomba[k] = std::min(1.5f, tomba[k] + dt * (2.5f + 2.2f * v + 5.f * tomba[k]));
    if (v > 0) { pa[k] += pva[k] * dt; pb[k] += pvb[k] * dt; const float f = std::max(0.f, v - (tomba[k] > 1.f ? 3.2f : 1.2f) * dt) / v; pva[k] *= f; pvb[k] *= f; if (std::fabs(pb[k]) > MEIA_PISTA + CALHA - 0.04f) { pb[k] = std::copysign(MEIA_PISTA + CALHA - 0.04f, pb[k]); pvb[k] *= -0.35f; } if (pa[k] > PISTA - 0.45f) { pa[k] = PISTA - 0.45f; pva[k] *= -0.2f; } }
  }
  for (int i = 0; i < PINOS; ++i) { const auto k = std::size_t(i); if (fora[k] || !caiu[k] || std::hypot(pva[k], pvb[k]) + (tomba[k] < 1.45f ? 1.f : 0.f) < 0.15f) continue; const float al = ALTO_PINO * std::sin(tomba[k]), ex = std::cos(rumoT[k]) * al, ey = std::sin(rumoT[k]) * al;
    for (int j = 0; j < PINOS; ++j) { const auto m = std::size_t(j); if (j == i || fora[m] || caiu[m]) continue; const float rx = pa[m] - pa[k], ry = pb[m] - pb[k], s = al > 1e-3f ? std::clamp((rx * ex + ry * ey) / (al * al), 0.f, 1.f) : 0.f, dx = rx - ex * s, dy = ry - ey * s, d = std::hypot(dx, dy);
      if (d < 2.f * R_PINO && d > 1e-4f) { const float nx = dx / d, ny = dy / d, giro = s * al * (tomba[k] < 1.45f ? 3.f : 0.f), vn = pva[k] * nx + pvb[k] * ny + giro * std::fabs(nx * std::cos(rumoT[k]) + ny * std::sin(rumoT[k])); if (vn > 0.2f) { pva[m] += nx * vn * 0.8f; pvb[m] += ny * vn * 0.8f; pva[k] -= nx * vn * 0.45f; pvb[k] -= ny * vn * 0.45f; Som::golpe(std::min(0.6f, vn * 0.15f)); } } } }
}
bool Brincadeiras::bolaParou() const { if (!bola.foi) return true; if (bola.a < PISTA && bola.va > 0.3f) return false; for (int i = 0; i < PINOS; ++i) if (const auto k = std::size_t(i); !fora[k] && ((caiu[k] && tomba[k] < 1.45f) || std::hypot(pva[k], pvb[k]) > 0.12f)) return false; return true; }

void Brincadeiras::boliche(float dt, const FrameInput &in, Vivo &v) {
  int r, b; const auto &B = dados->brincadeiras; Player &p = v.player;
  switch (fase) {
  case MIRA: lado = std::clamp(lado + in.side * dt * 0.45f, -0.38f, 0.38f); if (apertou) ir(DIRECAO); break;
  case DIRECAO: seta = vaivem(t + 0.6f, 2.4f); if (apertou) ir(FORCA); break;
  case FORCA: barra = 0.5f + 0.5f * vaivem(t, 1.5f); if (apertou) { derrubou = emPe(); rolar(lado, seta * RUMO, 4.6f + 4.4f * barra); Som::golpe(0.5f); ir(ROLA); } break;
  case ROLA: { p.clipeForcado = t < 0.9f ? int(Multidao::EMPURRAR) : -1; p.faseForcada = std::min(0.99f, t / 0.9f); for (sobra += dt; sobra >= PASSO; sobra -= PASSO) passoBoliche(PASSO, in.side);
    if ((bolaParou() && t > 1.2f) || t > 7.f) { const int n = derrubou - emPe(); const bool cheia = derrubou == PINOS; if (nLances < LANCES) lance[std::size_t(nLances++)] = n; if (n == derrubou) { diz(cheia ? B.strike : B.spare, 2.8f); Som::apito(); } else if (n == 0 && bola.calha) diz(B.canaleta, 2.8f); else { char c[48]; std::snprintf(c, sizeof c, n == 1 ? "%d pino" : "%d pinos", n); diz(c); } p.clipeForcado = n == derrubou ? int(Multidao::COMEMORAR) : -1; ir(MOSTRA); } break; }
  case MOSTRA: if (p.clipeForcado >= 0) { p.faseForcada = std::fmod(t / Multidao::duracao(Multidao::COMEMORAR), 1.f); }
    if (t > 2.4f) { p.clipeForcado = -1; bola = {}; vez(lance.data(), nLances, r, b); if (r >= RODADAS) { const int s = total(); novoRecorde = s > recordeBoliche; recordeBoliche = std::max(recordeBoliche, s); if (s >= B.boliche) { ++presentes; diz("Brinde do Canaleta: um presente para dar a alguém!", 60.f); } else diz("O Canaleta aplaude de pé. Ele não tem cadeira.", 60.f); v.salvar = true; ir(FIM); } else { arrumar(b == 0 || emPe() == 0); ir(MIRA); } } break;
  default: break;
  }
  camA += ((fase == ROLA || fase == MOSTRA ? std::min(bola.foi ? bola.a : 0.f, 3.6f) : 0.f) - camA) * std::min(1.f, dt * 3.5f);
}

// ---------------------------------------------------------------- basquete
void Brincadeiras::arremessar(float lad, float forca) {
  for (int i = 0; i < BOLAS; ++i) if (const auto k = std::size_t(i); !voando[k]) { const float a = lad * 0.16f, c = forca * 0.6428f /* cos 50° */; bp[k] = {lad * 0.05f, ALTO_LANCE - CESTA_Y, LANCE_V + 0.25f - CESTA_V}; bv[k] = {c * std::sin(a), forca * 0.7660f, c * std::cos(a)}; bt[k] = 0; voando[k] = true; contou[k] = false; return; }
}
void Brincadeiras::passoBasquete(float dt) {
  for (int i = 0; i < BOLAS; ++i) { const auto k = std::size_t(i); if (!voando[k]) continue; Vector3 &p = bp[k], &w = bv[k]; const float antes = p.y; w.y -= G * dt; p.x += w.x * dt; p.y += w.y * dt; p.z += w.z * dt; bt[k] += dt;
    const auto bate = [&](float nx, float ny, float nz, float e) { const float vn = w.x * nx + w.y * ny + w.z * nz; if (vn < 0) { w.x -= (1 + e) * vn * nx; w.y -= (1 + e) * vn * ny; w.z -= (1 + e) * vn * nz; if (vn < -0.8f) Som::golpe(std::min(0.5f, -vn * 0.08f)); } };
    { const float dx = p.x - aroX, h = std::hypot(dx, p.z); if (h > 1e-4f) { const float ax = dx - dx / h * ARO, az = p.z - p.z / h * ARO, d = std::sqrt(ax * ax + p.y * p.y + az * az), r = R_BASQUETE + 0.012f; if (d < r && d > 1e-4f) { const float nx = ax / d, ny = p.y / d, nz = az / d; p.x += nx * (r - d); p.y += ny * (r - d); p.z += nz * (r - d); bate(nx, ny, nz, 0.5f); } } // aro
      if (std::fabs(dx) < 0.45f + R_BASQUETE && p.y > -0.12f - R_BASQUETE && p.y < 0.46f + R_BASQUETE && p.z > 0.28f - R_BASQUETE && p.z < 0.42f) { p.z = 0.28f - R_BASQUETE; bate(0, 0, -1, 0.6f); } // tabela
      if (!contou[k] && antes >= 0 && p.y < 0 && w.y < 0 && std::hypot(p.x - aroX, p.z) < ARO - 0.03f) { contou[k] = true; ++cestas; placar += resta < 10.f ? 3 : 2; diz(dados ? dados->brincadeiras.cesta : std::vector<std::string>{}, 0.9f); Som::dinheiro(true); w.x *= 0.3f; w.z *= 0.3f; } }
    if (std::fabs(p.x) > CAGE - R_BASQUETE) { p.x = std::copysign(CAGE - R_BASQUETE, p.x); w.x *= -0.5f; } if (p.z > 0.5f - R_BASQUETE) { p.z = 0.5f - R_BASQUETE; bate(0, 0, -1, 0.4f); } if (p.y > 0.80f - R_BASQUETE) { p.y = 0.80f - R_BASQUETE; bate(0, -1, 0, 0.3f); }
    if (const float ch = 0.5f + R_BASQUETE - CESTA_Y; p.y < ch && p.z > LANCE_V + 0.55f - CESTA_V) { p.y = ch; bate(0, 1, 0, 0.55f); w.z -= 1.5f * dt * 10.f; } if (bt[k] > 2.6f || p.z < LANCE_V + 0.1f - CESTA_V || p.y < -CESTA_Y) voando[k] = false; }
}
void Brincadeiras::basquete(float dt, const FrameInput &in, Vivo &v) {
  const auto &B = dados->brincadeiras; const float meio = B.basqueteSegundos * 0.5f; resta = std::max(0.f, resta - dt); lado += (in.side - lado) * std::min(1.f, dt * 7.f); barra = 0.5f + 0.5f * vaivem(t, 1.25f); if (resta < meio) aroX = 0.42f * std::sin((meio - resta) * 1.25f);
  if (apertou && resta > 0) { arremessar(-lado, FORCA_BOA + (barra - 0.62f) * 2.4f); Som::golpe(0.25f); }
  for (sobra += dt; sobra >= PASSO; sobra -= PASSO) passoBasquete(PASSO); bool ar = false; for (const bool q : voando) ar = ar || q;
  if (resta <= 0 && !ar) { novoRecorde = placar > recordeBasquete; recordeBasquete = std::max(recordeBasquete, placar); if (placar >= B.basquete) { ++presentes; diz("Brinde: um presente para dar a alguém!", 60.f); } else { char c[72]; std::snprintf(c, sizeof c, "Com %d pontos sai brinde. A ficha seguinte promete.", B.basquete); diz(c, 60.f); } v.salvar = true; ir(FIM); }
}

// ---------------------------------------------------------------- máquina de pelúcia
void Brincadeiras::encher() {
  for (int i = 0; i < PELUCIAS; ++i) { const auto k = std::size_t(i); if (gha[k]) continue; for (int tenta = 0; tenta < 60; ++tenta) { const float l = GARRA_L - 0.13f; gx[k] = (acaso() * 2.f - 1.f) * l; gz[k] = (acaso() * 2.f - 1.f) * l; if (gx[k] < -GARRA_L + CALHA_G * 2.f + 0.13f && gz[k] < -GARRA_L + CALHA_G * 2.f + 0.13f) continue; bool livre = true; for (int j = 0; j < PELUCIAS && livre; ++j) if (const auto m = std::size_t(j); j != i && gha[m]) livre = std::hypot(gx[k] - gx[m], gz[k] - gz[m]) > 0.24f; if (livre) { gha[k] = true; gr[k] = acaso() * 6.28f; gt[k] = i % 3; break; } } }
}
int Brincadeiras::alcance() const { int b = -1; float bd = PEGA; for (int i = 0; i < PELUCIAS; ++i) if (const auto k = std::size_t(i); gha[k]) if (const float d = std::hypot(gx[k] - cx, gz[k] - cz); d < bd) { bd = d; b = i; } return b; }
void Brincadeiras::maquina(float dt, const FrameInput &in, Vivo &v) {
  const float saida = -GARRA_L + CALHA_G, baixo = GARRA_PISO + 0.24f; const auto &B = dados->brincadeiras;
  const auto leva = [&](float x, float z, float vel) { const float dx = x - cx, dz = z - cz, d = std::hypot(dx, dz), p = vel * dt; if (d <= p) { cx = x; cz = z; return true; } cx += dx / d * p; cz += dz / d * p; return false; };
  switch (fase) {
  case MIRA: { resta = std::max(0.f, resta - dt); const float l = GARRA_L - 0.12f; cx = std::clamp(cx - in.side * dt * 0.5f, -l, l); cz = std::clamp(cz + in.fwd * dt * 0.5f, -l, l); if ((apertou && t > 0.3f) || resta <= 0) { ir(DESCE); Som::golpe(0.2f); } break; }
  case DESCE: cy = std::max(baixo, cy - dt * 0.75f); if (cy <= baixo) { abre = std::max(0.f, abre - dt * 2.2f); if (abre <= 0) { pega = alcance(); escapa = 9.f; if (pega >= 0) { const auto k = std::size_t(pega); const float d = std::hypot(gx[k] - cx, gz[k] - cz) / PEGA, firme = 1.f - (1.f - B.garraFirme) * d * d; if (acaso() > firme) escapa = 0.5f + acaso() * 1.4f; } ir(SOBE); } } break;
  case SOBE: case LEVA: if (fase == SOBE) { cy = std::min(GARRA_ALTO, cy + dt * 0.6f); if (cy >= GARRA_ALTO) fase = LEVA; } else if (leva(saida, saida, 0.55f)) { ir(SOLTA); break; }
    if (pega >= 0) { const auto k = std::size_t(pega); gx[k] = cx; gz[k] = cz; if (t > escapa) { const bool naSaida = cx < -GARRA_L + CALHA_G * 2.f && cz < -GARRA_L + CALHA_G * 2.f; if (!naSaida) { const float l = GARRA_L - 0.12f; gx[k] = std::clamp(cx, -l, l); gz[k] = std::clamp(cz, -l, l); pega = -1; diz("Escapou! Estava quase… todo mundo viu.", 3.f); Som::golpe(0.3f); } } } break;
  case SOLTA: abre = std::min(1.f, abre + dt * 3.f); if (t > 1.1f) { if (pega >= 0) { const auto k = std::size_t(pega); gha[k] = false; ganhou = true; ++pelucias; ++presentes; char c[96]; std::snprintf(c, sizeof c, "%s! Dá um belo presente.", B.pelucias[std::size_t(gt[k]) % B.pelucias.size()].c_str()); diz(c, 60.f); Som::dinheiro(true); pega = -1; } else diz("Nada na garra. A garra é honesta, o destino não.", 60.f); v.salvar = true; ir(FIM); } break;
  default: break;
  }
}

// ---------------------------------------------------------------- desenho
Matrix Brincadeiras::em(const Lugar &l, float u, float v, float y, float du, float dv) { const Moldura &f = l.f; const Vector3 p = f.p(u, v, l.y + ANDAR + y); Matrix m = MatrixIdentity(); m.m0 = f.ex * du + f.ix * dv; m.m2 = f.ez * du + f.iz * dv; m.m8 = f.ix * du - f.ex * dv; m.m10 = f.iz * du - f.ez * dv; m.m12 = p.x; m.m13 = p.y; m.m14 = p.z; return m; }
/** Tomba a peça `ang` rad para o lado (dx, dz) do mundo, sem tirá-la do lugar. */
static Matrix tombada(Matrix m, float dx, float dz, float ang) { const float x = m.m12, y = m.m13, z = m.m14; m.m12 = m.m13 = m.m14 = 0; m = MatrixMultiply(m, MatrixRotate({dz, 0, -dx}, ang)); m.m12 = x; m.m13 = y; m.m14 = z; return m; }
void Brincadeiras::desenhar(const Lugar &l, bool ehBoliche) const {
  if (!l.ok) return; const Moldura &f = l.f;
  if (ehBoliche) { const float v = PISTA_V[1];
    for (int i = 0; i < PINOS; ++i) { const auto k = std::size_t(i); if (fora[k]) continue; Matrix m = em(l, LINHA + pa[k], v + pb[k], TABUA + 0.05f * std::sin(tomba[k])); if (tomba[k] > 0) { const float c = std::cos(rumoT[k]), s = std::sin(rumoT[k]); m = tombada(m, f.ex * c + f.ix * s, f.ez * c + f.iz * s, tomba[k]); } DrawMesh(pino, mat, m); }
    if (jogo != BOLICHE) return; const bool na = bola.foi && bola.a < PISTA - 0.1f;
    if (na || fase <= FORCA) DrawMesh(bolaB, mat, tombada(em(l, LINHA + (na ? bola.a : -0.12f), v + (na ? bola.b : lado), (bola.calha ? 0.008f : TABUA) + R_BOLA), f.ex, f.ez, std::fmod(bola.gira, 2.f * PI)));
    if (fase <= FORCA) { const float a = fase == MIRA ? 0.f : seta * RUMO * 2.2f; DrawMesh(setaM, mat, em(l, LINHA, v + lado, TABUA + 0.004f, std::cos(a), std::sin(a))); } // a seta exagera o ângulo para se ver
    return; }
  DrawMesh(aro, mat, em(l, CESTA_U + (jogo == BASQUETE ? aroX : 0.f), CESTA_V, CESTA_Y));
  if (jogo == BASQUETE) { for (int i = 0; i < BOLAS; ++i) if (const auto k = std::size_t(i); voando[k]) DrawMesh(bolaC, mat, tombada(em(l, CESTA_U + bp[k].x, CESTA_V + bp[k].z, CESTA_Y + bp[k].y), -f.ix, -f.iz, bt[k] * 6.f)); if (fase == MIRA && resta > 0) DrawMesh(bolaC, mat, em(l, CESTA_U - lado * 0.08f, LANCE_V + 0.42f, 1.33f)); }
  for (int i = 0; i < PELUCIAS; ++i) if (const auto k = std::size_t(i); gha[k]) DrawMesh(bicho[std::size_t(gt[k])], mat, em(l, GARRA_U + gx[k], GARRA_V + gz[k], i == pega ? cy - 0.15f - (fase == SOLTA ? 1.1f * t * t : 0.f) : GARRA_PISO + 0.12f, std::cos(gr[k]), std::sin(gr[k])));
  const bool g = jogo == GARRA; const float y = g ? cy : GARRA_ALTO, u = GARRA_U + (g ? cx : -GARRA_L + CALHA_G), v = GARRA_V + (g ? cz : -GARRA_L + CALHA_G); DrawMesh(garra, mat, em(l, u, v, y)); { Matrix m = em(l, u, v, y + 0.15f); m.m5 = std::max(0.02f, 2.07f - y); DrawMesh(cabo, mat, m); }
  for (int i = 0; i < 3; ++i) { const float a = 2.0943951f * float(i) + 0.5f; const Matrix m = em(l, u, v, y + 0.02f, std::cos(a), std::sin(a)); DrawMesh(dedo, mat, tombada(m, -m.m0, -m.m2, (g ? abre : 1.f) * 0.55f)); }
}
void Brincadeiras::camera(Camera3D &cam) const {
  const float b = onde.y + ANDAR; cam.up = {0, 1, 0};
  if (jogo == BOLICHE) { cam.position = onde.f.p(LINHA - 1.65f + camA, PISTA_V[1] - 0.8f + 0.1f * camA, b + 1.8f - 0.12f * camA); cam.target = onde.f.p(LINHA + 4.2f + camA * 0.55f, PISTA_V[1], b + 0.25f); cam.fovy = 52; }
  else if (jogo == BASQUETE) { cam.position = onde.f.p(CESTA_U, LANCE_V - 0.35f, b + 1.72f); cam.target = onde.f.p(CESTA_U, CESTA_V, b + 1.98f); cam.fovy = 46; }
  else { cam.position = onde.f.p(GARRA_U + 0.12f, GARRA_V - GARRA_L - 0.95f, b + 1.8f); cam.target = onde.f.p(GARRA_U, GARRA_V, b + 1.47f); cam.fovy = 62; }
}
void Brincadeiras::hud(const Hud::Fontes &f, float W, float H, bool toque) const {
  if (jogo == NENHUM) return; char c[120]; const Color fundo{8, 10, 18, 190}, ouro{255, 204, 84, 255}; const auto dir = [&](const char *q, float y, float tm, Color k) { Hud::texto(f.bold, q, W - 24.f - Hud::largura(f.bold, q, tm), y, tm, k); };
  if (jogo == BOLICHE) { // placar: uma casa por rodada
    int r, b; vez(lance.data(), nLances, r, b); const float w = std::min(62.f, (W - 60.f) / float(RODADAS + 1)), x0 = (W - w * float(RODADAS + 1)) * 0.5f, y = 12; DrawRectangleRounded({x0 - 8, y - 4, w * float(RODADAS + 1) + 16, 58}, 0.16f, 6, fundo);
    for (int q = 0, i = 0; q < RODADAS; ++q) { const float x = x0 + w * float(q); const bool ult = q == RODADAS - 1; char s[8]; int n = 0; const int N = nLances; const int cabe = ult ? 3 : (i < N && lance[std::size_t(i)] == PINOS ? 1 : 2); int antes = 0; for (int k = 0; k < cabe && i < N; ++k, ++i) { const int l = lance[std::size_t(i)]; if (n) s[n++] = ' '; s[n++] = l == PINOS && antes == 0 ? 'X' : antes + l == PINOS && k ? '/' : l == 0 ? '-' : char('0' + l); antes = l == PINOS || antes + l == PINOS ? 0 : antes + l; } s[n] = 0;
      if (q == r && fase != FIM) DrawRectangleRounded({x + 2, y, w - 4, 50}, 0.16f, 6, Color{255, 204, 84, 60}); std::snprintf(c, sizeof c, "%d", q + 1); Hud::textoCentro(f.reg, c, x + w * 0.5f, y + 2, 13, Color{180, 186, 198, 255}); Hud::textoCentro(f.bold, s, x + w * 0.5f, y + 20, 21, WHITE); }
    std::snprintf(c, sizeof c, "%d", pontos(lance.data(), nLances)); Hud::textoCentro(f.reg, "TOTAL", x0 + w * (float(RODADAS) + 0.5f), y + 2, 13, ouro); Hud::textoCentro(f.bold, c, x0 + w * (float(RODADAS) + 0.5f), y + 20, 23, ouro); }
  else { DrawRectangleRounded({W - 190, 10, 178, 66}, 0.16f, 6, fundo); if (jogo == BASQUETE) { std::snprintf(c, sizeof c, "%d pontos", placar); dir(c, 14, 24, ouro); } else dir("Garra honesta", 14, 20, ouro); std::snprintf(c, sizeof c, "%.0f s", double(std::ceil(resta))); dir(c, 44, 22, resta < 10.f ? Color{255, 120, 96, 255} : WHITE); }
  if ((jogo == BOLICHE && fase == FORCA) || (jogo == BASQUETE && fase == MIRA)) { const float w = std::min(320.f, W * 0.5f), x = (W - w) * 0.5f, y = H - 92.f, a = jogo == BOLICHE ? 0.55f : 0.545f, b = jogo == BOLICHE ? 0.88f : 0.695f; DrawRectangleRounded({x - 6, y - 6, w + 12, 30}, 0.4f, 6, fundo); DrawRectangleRec({x, y, w, 18}, Color{70, 78, 96, 255}); DrawRectangleRec({x + w * a, y, w * (b - a), 18}, Color{70, 176, 96, 255}); DrawRectangleRec({x + w * barra - 3, y - 4, 6, 26}, ouro); }
  if (tRecado > 0 && recado[0]) Hud::textoCentro(f.bold, recado, W * 0.5f, H * 0.30f, std::min(30.f, W * (toque ? 1.15f : 1.7f) / float(std::max<std::size_t>(20, std::strlen(recado)))), ouro);
  if (fase == FIM) { std::snprintf(c, sizeof c, jogo == GARRA ? (ganhou ? "Você ganhou!" : "Quase!") : "%d pontos%s", jogo == BOLICHE ? pontos(lance.data(), nLances) : placar, novoRecorde ? " · recorde!" : ""); Hud::textoCentro(f.bold, c, W * 0.5f, H * 0.40f, 40, WHITE); }
  const char *q = fase == FIM ? "E: fechar" : jogo == BOLICHE ? fase == MIRA ? "lados: lugar da bola   E: mirar   para trás: sair" : fase == DIRECAO ? "E: escolher a direção" : fase == FORCA ? "E: jogar (verde é força boa)" : fase == ROLA ? "lados: dá efeito na bola" : "" : jogo == BASQUETE ? "lados: mira   E: arremessar" : fase == MIRA ? "direcional: levar a garra   E: descer" : "";
  if (*q) { const float l = Hud::largura(f.reg, q, 17); DrawRectangleRounded({(W - l) * 0.5f - 12, H - 52, l + 24, 30}, 0.4f, 6, fundo); Hud::textoCentro(f.reg, q, W * 0.5f, H - 47, 17, WHITE); }
}

// ---------------------------------------------------------------- salvo
std::string Brincadeiras::salvo() const { if (!(fichas || partidas || recordeBoliche || recordeBasquete || pelucias)) return {}; char b[80]; std::snprintf(b, sizeof b, "%d,%d,%d,%d,%d", fichas, partidas, recordeBoliche, recordeBasquete, pelucias); return b; }
void Brincadeiras::abrir(const std::string &q) { int a, b, c, d, e; if (std::sscanf(q.c_str(), "%d,%d,%d,%d,%d", &a, &b, &c, &d, &e) != 5) return; fichas = std::clamp(a, 0, 99); partidas = std::clamp(b, 0, 99); recordeBoliche = std::clamp(c, 0, 300); recordeBasquete = std::clamp(d, 0, 999); pelucias = std::clamp(e, 0, 999); }
