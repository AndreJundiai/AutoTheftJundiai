#include "world/Pets.hpp"
#include "ai/RoadGraph.hpp"
#include "ai/Traffic.hpp"
#include "map/Terrain.hpp"
#include "raymath.h"
#include "render/Acessorios.hpp"
#include "render/Formas.hpp"
#include <algorithm>
#include <cmath>

namespace {
constexpr float VCORRE[3] = {5.5f, 6.f, 6.5f}, VPASSO[3] = {1.1f, 0.8f, 0.35f}; // m/s por tipo
constexpr float LONGE = 85.f, FOLGA = 0.45f; // m: some · distância mínima da lataria
constexpr int PRECO = 2;                      // R$ da ração ou do milho
}

void Pets::criar(const Shader &mundo) {
  mat = LoadMaterialDefault(); mat.shader = mundo; ok = true;
  constexpr Color PELO[3] = {{196, 128, 66, 255}, {58, 54, 54, 255}, {214, 206, 194, 255}}, FOCINHO[3] = {{232, 206, 176, 255}, {92, 86, 84, 255}, {240, 234, 226, 255}};
  for (int v = 0; v < 3; ++v) { // gato: laranja, preto e cinza-claro
    MeshData c, r, p[2]; const Color a = PELO[v], b = FOCINHO[v];
    Formas::bola(c, {0, 0.20f, 0}, 0.065f, 0.075f, 0.17f, a, 1.1f); Formas::bola(c, {0, 0.285f, 0.19f}, 0.055f, 0.05f, 0.052f, a); Formas::bola(c, {0, 0.268f, 0.235f}, 0.026f, 0.02f, 0.02f, b);
    for (const float e : {-1.f, 1.f}) { Formas::bola(c, {0.032f * e, 0.335f, 0.18f}, 0.014f, 0.03f, 0.009f, a); Formas::bola(c, {0.022f * e, 0.295f, 0.236f}, 0.008f, 0.009f, 0.005f, {30, 60, 34, 255}); }
    for (int k = 0; k < 6; ++k) Formas::bola(r, {0, 0.035f * float(k), -0.032f * float(k) + 0.004f * float(k * k)}, 0.017f, 0.03f, 0.022f, v == 0 && k % 2 ? b : a);
    for (int s = 0; s < 2; ++s) for (int e = 0; e < 2; ++e) Formas::bola(p[s], {s == e ? 0.038f : -0.038f, 0.075f, e ? 0.11f : -0.11f}, 0.018f, 0.082f, 0.021f, e && v != 1 ? b : a);
    gato[v] = {c.upload(), r.upload(), {p[0].upload(), p[1].upload()}};
  }
  { // pombo: corpo cinza, pescoço esverdeado, asas à parte
    MeshData c, r, p[2]; const Color cinza{128, 134, 146, 255}, escuro{84, 90, 104, 255};
    Formas::bola(c, {0, 0.11f, 0}, 0.052f, 0.055f, 0.10f, cinza); Formas::bola(c, {0, 0.17f, 0.075f}, 0.03f, 0.045f, 0.03f, {74, 112, 100, 255}); Formas::bola(c, {0, 0.215f, 0.09f}, 0.024f, 0.024f, 0.027f, escuro);
    Formas::bola(c, {0, 0.21f, 0.122f}, 0.006f, 0.006f, 0.016f, {60, 50, 46, 255}); Formas::bola(r, {0, 0.10f, -0.125f}, 0.03f, 0.01f, 0.055f, escuro);
    for (const float e : {-1.f, 1.f}) Formas::bola(r, {0.018f * e, 0.03f, 0.f}, 0.005f, 0.035f, 0.005f, {190, 84, 70, 255});
    for (int s = 0; s < 2; ++s) Formas::bola(p[s], {(s ? 1.f : -1.f) * 0.11f, 0, -0.01f}, 0.12f, 0.009f, 0.055f, cinza); // asa: pivô no ombro
    ave = {c.upload(), r.upload(), {p[0].upload(), p[1].upload()}};
  }
}

void Pets::revoada(Vector3 c, float t) {
  for (int i = AVE0; i < N; ++i) { const auto k = std::size_t(i); const float a = float(i - AVE0); act[k] = true; x[k] = c.x - 4.2f + a * 1.2f; y[k] = c.y + std::sin(a * 2.f) * 1.2f; z[k] = c.z; alt[k] = 7; vel[k] = 6; rumo[k] = a * 0.45f; fase[k] = t * 26.f + a; }
}

void Pets::descarregar() {
  if (!ok) return;
  const auto solta = [](Forma &f) { UnloadMesh(f.corpo); UnloadMesh(f.rabo); UnloadMesh(f.pernas[0]); UnloadMesh(f.pernas[1]); };
  for (Forma &f : gato) solta(f);
  solta(ave); ok = false; MemFree(mat.maps); mat = {}; // o shader é o do mundo: quem descarrega é ele
}

static constexpr float RAPIDA = 11.5f; // m de largura: via expressa e rodovia

bool Pets::calcada(float cx, float cz, float passo, const RoadGraph &g, float &ox, float &oz) const {
  float t; const int e = g.nearestEdge(cx, cz, t, 45.f); if (e < 0) return false;
  const RoadGraph::Edge &E = g.edges[std::size_t(e)]; if (E.len < 8.f || E.w < 5.f || E.w >= RAPIDA) return false; // beira de rodovia não é lugar de bicho
  const RoadGraph::Node &A = g.nodes[E.a], &B = g.nodes[E.b]; const float dx = (B.x - A.x) / E.len, dz = (B.z - A.z) / E.len;
  const float lado = (cx - A.x) * dz - (cz - A.z) * dx >= 0 ? 1.f : -1.f, off = (E.w * 0.5f + 1.7f) * lado, s = std::clamp(t + passo, 3.f, E.len - 3.f);
  ox = A.x + dx * s + dz * off; oz = A.z + dz * s - dx * off;
  return !RoadGraph::leito(g.elevacao(ox, oz)); // na boca de uma esquina a "calçada" pode ser a outra rua
}

bool Pets::nascer(int i, float px, float pz, Vector3 camF, const RoadGraph &g) {
  const auto k = std::size_t(i); float ox, oz;
  if (i > AVE0 && act[AVE0] && alt[AVE0] <= 0) { ox = x[AVE0] + (frand() - 0.5f) * 1.6f; oz = z[AVE0] + (frand() - 0.5f) * 1.6f; if (RoadGraph::leito(g.elevacao(ox, oz))) return false; } // o bando fica junto
  else {
    const float a = frand() * 2 * PI, r = 16.f + frand() * 34.f;
    if (!calcada(px + std::sin(a) * r, pz + std::cos(a) * r, 0, g, ox, oz)) return false;
  }
  const float dx = ox - px, dz = oz - pz, d = std::hypot(dx, dz);
  if (d < 9.f || d > LONGE - 10.f || (d < 45.f && (dx * camF.x + dz * camF.z) / d > 0.35f)) return false; // não aparece na frente da câmera
  act[k] = true; x[k] = alvoX[k] = ox; z[k] = alvoZ[k] = oz; rumo[k] = frand() * 2 * PI; vel[k] = alt[k] = foge[k] = feliz[k] = segue[k] = 0; relogio[k] = frand() * 4; fase[k] = frand() * 6; querComida[k] = anda[k] = false;
  return true;
}

void Pets::fugir(int i, float dex, float dez, const RoadGraph *g) {
  const auto k = std::size_t(i); const float dx = x[k] - dex, dz = z[k] - dez, d = std::hypot(dx, dz) + 1e-3f;
  foge[k] = 3.f + frand() * 2.f; segue[k] = 0; anda[k] = true;
  const float r = tipo(i) == AVE ? 20.f : 13.f; float ox = x[k] + dx / d * r, oz = z[k] + dz / d * r;
  if (g) if (float cx, cz; calcada(ox, oz, 0, *g, cx, cz) && std::hypot(cx - dex, cz - dez) > d) { ox = cx; oz = cz; }
  alvoX[k] = ox; alvoZ[k] = oz;
}

void Pets::susto(float sx, float sz, float raio) {
  for (int i = 0; i < N; ++i) if (const auto k = std::size_t(i); act[k] && std::hypot(x[k] - sx, z[k] - sz) < raio) fugir(i, sx, sz, nullptr);
}

/** Sai da frente do carro `c`. A velocidade do pulo é a que chega ao lado a tempo; dentro da lataria nunca fica. */
bool Pets::desviar(int i, float dt, const CarroPerto &c) {
  const auto k = std::size_t(i); const float dx = x[k] - c.x, dz = z[k] - c.z; if (std::fabs(dx) + std::fabs(dz) > 40.f) return false;
  const float s = std::sin(c.yaw), co = std::cos(c.yaw), sinal = c.vel < 0 ? -1.f : 1.f, v = std::fabs(c.vel), f = (dx * s + dz * co) * sinal, l = dx * co - dz * s;
  const float largura = c.meiaL + FOLGA, frente = c.meioC + 0.3f;
  if (std::fabs(l) >= largura || f < -frente || f > frente + 0.6f + v * 1.1f) return false;
  const float lado = l >= 0 ? 1.f : -1.f, falta = largura - std::fabs(l) + 0.05f, tempo = std::max(0.f, f - frente) / std::max(v, 0.5f);
  const float passo = f <= frente ? falta : std::min(falta, std::max(5.f, falta / std::max(tempo, 0.05f)) * dt);
  x[k] += co * lado * passo; z[k] -= s * lado * passo;
  rumo[k] = std::atan2(co * lado, -s * lado); vel[k] = std::max(vel[k], 4.f);
  if (foge[k] <= 0) { ++desvios; foge[k] = 1.6f; anda[k] = true; segue[k] = 0; }
  alvoX[k] = x[k] + co * lado * 4.f; alvoZ[k] = z[k] - s * lado * 4.f;
  return true;
}

void Pets::update(float dt, float px, float pz, float velJog, bool aPe, Vector3 camF, const RoadGraph &g, const Terrain &ter, const Traffic &tr, const CarroPerto &carro) {
  if (!ok || g.empty()) return;
  if ((espera -= dt) <= 0) { espera = 0.35f; for (int i = 0; i < limite; ++i) if (!act[std::size_t(i)]) { nascer(i, px, pz, camF, g); break; } }
  for (int i = 0; i < N; ++i) {
    const auto k = std::size_t(i); if (!act[k]) continue;
    const Tipo tp = tipo(i); const float dx = x[k] - px, dz = z[k] - pz, d = std::hypot(dx, dz);
    if (d > LONGE || i >= limite) { act[k] = false; continue; }
    feliz[k] -= dt; foge[k] -= dt; segue[k] -= dt;
    // correria assusta; devagar dá para chegar perto
    const float medo = !aPe ? 0.f : tp == AVE ? (velJog > 2.6f ? 6.f : 1.3f) : tp == GATO ? (velJog > 3.2f ? 4.5f : 0.f) : velJog > 5.5f ? 2.5f : 0.f;
    if (d < medo && foge[k] <= 0 && segue[k] <= 0) fugir(i, px, pz, &g);
    if (segue[k] > 0) { anda[k] = d > 2.2f; alvoX[k] = px; alvoZ[k] = pz; }
    else if (foge[k] <= 0 && (relogio[k] -= dt) <= 0) { // anda um pouco pela calçada, senta, cheira
      anda[k] = !anda[k]; relogio[k] = anda[k] ? 14.f : 2.f + frand() * (tp == GATO ? 9.f : 5.f);
      if (anda[k]) {
        if (tp == AVE) { alvoX[k] = x[k] + (frand() - 0.5f) * 1.4f; alvoZ[k] = z[k] + (frand() - 0.5f) * 1.4f; if (RoadGraph::leito(g.elevacao(alvoX[k], alvoZ[k]))) anda[k] = false; relogio[k] = 1.5f + frand() * 2.f; }
        else if (!calcada(x[k], z[k], (frand() < 0.5f ? -1.f : 1.f) * (3.f + frand() * 10.f), g, alvoX[k], alvoZ[k])) anda[k] = false;
      }
    }
    const float ax = alvoX[k] - x[k], az = alvoZ[k] - z[k], da = std::hypot(ax, az);
    if (da < 0.3f && segue[k] <= 0) { if (anda[k]) relogio[k] = 1.f + frand() * 5.f; anda[k] = false; }
    const float quer = !anda[k] || da < 0.2f ? 0.f : foge[k] > 0 ? VCORRE[tp] : segue[k] > 0 ? std::clamp((da - 1.6f) * 1.6f, 0.f, VCORRE[tp]) : VPASSO[tp];
    vel[k] += (quer - vel[k]) * std::min(1.f, dt * 7.f);
    if (vel[k] > 0.05f && da > 0.05f) {
      const float a = std::min(da, vel[k] * dt); x[k] += ax / da * a; z[k] += az / da * a;
      rumo[k] += std::remainder(std::atan2(ax, az) - rumo[k], 2 * PI) * std::min(1.f, dt * 9.f);
    }
    fase[k] += dt * (tp == AVE && alt[k] > 0 ? 26.f : 2.f + vel[k] * (tp == GATO ? 12.f : 10.1f));
    if (tp == AVE) { // levanta voo, afasta-se pelo alto e desce no fim
      const float sobe = foge[k] > 0.9f ? std::min(7.f, 2.f + da * 0.4f) : 0.f; alt[k] += std::clamp(sobe - alt[k], -3.2f * dt, 5.f * dt); if (alt[k] < 0.02f) alt[k] = 0;
      if (alt[k] > 0 && !anda[k]) anda[k] = da > 0.3f;
    }
    if (carro.existe) desviar(i, dt, carro);
    for (int c = 0; c < Traffic::N; ++c) {
      const auto q = std::size_t(c); if (!tr.act[q] || std::fabs(tr.x[q] - x[k]) > 24.f || std::fabs(tr.z[q] - z[k]) > 24.f) continue;
      const CarSpec &s = carSpec(tr.type[q]); desviar(i, dt, {tr.x[q], tr.z[q], tr.yaw[q], tr.speed[q], s.halfL, s.halfW, true});
    }
    // espremido entre dois carros, o desvio de um pode cair dentro do outro: procura em volta o ponto livre mais perto
    const auto encosta = [&](float qx, float qz) {
      const auto em = [&](float cx, float cz, float cy, float mc, float ml) { const float ux = qx - cx, uz = qz - cz, s = std::sin(cy), co = std::cos(cy); return std::fabs(ux * s + uz * co) < mc + 0.12f && std::fabs(ux * co - uz * s) < ml + 0.12f; };
      if (carro.existe && em(carro.x, carro.z, carro.yaw, carro.meioC, carro.meiaL)) return true;
      for (std::size_t q = 0; q < std::size_t(Traffic::N); ++q) if (tr.act[q] && std::fabs(tr.x[q] - qx) < 12.f && std::fabs(tr.z[q] - qz) < 12.f) { const CarSpec &s = carSpec(tr.type[q]); if (em(tr.x[q], tr.z[q], tr.yaw[q], s.halfL, s.halfW)) return true; }
      return false; };
    if (encosta(x[k], z[k])) {
      bool achou = false; for (int a = 1; a <= 20 && !achou; ++a) for (int b = 0; b < 12 && !achou; ++b) {
        const float r = float(a) * 0.35f, w = rumo[k] + float(b) * PI / 6.f, qx = x[k] + std::sin(w) * r, qz = z[k] + std::cos(w) * r;
        if (!encosta(qx, qz)) { x[k] = alvoX[k] = qx; z[k] = alvoZ[k] = qz; achou = true; }
      }
    }
    y[k] = ter.height(x[k], z[k]) + g.elevacaoRodas(ter, x[k], z[k]) + alt[k];
  }
}

int Pets::perto(float px, float pz) const {
  int b = -1; float bd = 1e9f;
  for (int i = 0; i < N; ++i) { const auto k = std::size_t(i); if (!act[k] || alt[k] > 0.1f || foge[k] > 0) continue; const float d = std::hypot(x[k] - px, z[k] - pz); if (d < (tipo(i) == AVE ? 2.6f : 1.8f) && d < bd) { bd = d; b = i; } }
  return b;
}
const char *Pets::dica(int i) const {
  const Tipo t = tipo(i);
  if (t == AVE) return "[E] Dar milho aos pombos (R$ 2)";
  return querComida[std::size_t(i)] ? "[E] Dar ração (R$ 2)" : t == GATO ? "[E] Fazer carinho no gato" : "[E] Fazer carinho no cachorro";
}
int Pets::interagir(int i, float dinheiro) {
  const auto k = std::size_t(i); const bool come = (tipo(i) == AVE || querComida[k]) && dinheiro >= PRECO;
  feliz[k] = 4.f; anda[k] = false; relogio[k] = 4.f; vel[k] = 0;
  if (tipo(i) == AVE && !come) return 0;
  querComida[k] = !come && tipo(i) != AVE; if (!come) { ++carinhos; return 0; }
  ++comidas; if (tipo(i) != AVE) segue[k] = 45.f;
  return PRECO;
}
const char *Pets::voz(int i) const { return tipo(i) == GATO ? (segue[std::size_t(i)] > 0 ? "Miau!" : "Rrrron... rrrron...") : tipo(i) == CACHORRO ? (segue[std::size_t(i)] > 0 ? "Au! Au! (gostou de você)" : "Au!") : "Pru, pru!"; }

void Pets::desenhar(const Camera3D &cam, Acessorios *ac, float focal) const {
  if (!ok) return;
  const Vector3 fr = Vector3Subtract(cam.target, cam.position);
  for (int i = 0; i < N; ++i) {
    const auto k = std::size_t(i); if (!act[k]) continue;
    const Vector3 v{x[k] - cam.position.x, y[k] - cam.position.y, z[k] - cam.position.z}; const float d2 = Vector3LengthSqr(v); const Tipo tp = tipo(i);
    if (const float ate = tp == CACHORRO ? 60.f : tp == AVE ? std::min(42.f, 0.46f * focal / 6.f) : 42.f; d2 > ate * ate /* pombo com menos de 6 pixels de asa a asa é só um risco piscando */ || (d2 > 9.f && Vector3DotProduct(v, fr) < 0)) continue;
    if (tp == CACHORRO) { if (ac && ac->pronto()) ac->corpoCachorro({x[k], y[k], z[k]}, rumo[k], fase[k], vel[k], d2, i, feliz[k] > 0); continue; }
    const float anda1 = std::min(1.f, vel[k]);
    if (tp == GATO) {
      const bool senta = vel[k] < 0.1f; const Forma &f = gato[i - GATO0]; // sentado: tronco inclinado para cima
      const Matrix m = MatrixMultiply(MatrixMultiply(senta ? MatrixMultiply(MatrixTranslate(0, -0.02f, 0.05f), MatrixRotateX(-0.42f)) : MatrixIdentity(), MatrixRotateY(rumo[k])), MatrixTranslate(x[k], y[k] + (senta ? 0.f : std::fabs(std::sin(fase[k])) * 0.03f * anda1), z[k]));
      const Matrix pe = MatrixMultiply(MatrixRotateY(rumo[k]), MatrixTranslate(x[k], y[k], z[k])); const float a = std::sin(fase[k]) * 0.5f * anda1;
      DrawMesh(f.corpo, mat, m);
      DrawMesh(f.rabo, mat, MatrixMultiply(MatrixMultiply(MatrixRotateZ(std::sin(fase[k] * 0.6f) * (feliz[k] > 0 ? 0.35f : 0.2f)), MatrixTranslate(0, 0.21f, -0.155f)), m));
      for (int s = 0; s < 2; ++s) DrawMesh(f.pernas[s], mat, MatrixMultiply(MatrixRotateX((s ? a : -a) * 0.5f), pe));
      continue;
    }
    const bool voa = alt[k] > 0.05f; const float bica = !voa && vel[k] < 0.1f ? std::max(0.f, std::sin(fase[k] * 1.7f + float(i))) * (feliz[k] > 0 ? 0.9f : 0.5f) : 0.f;
    const Matrix m = MatrixMultiply(MatrixMultiply(MatrixRotateX(bica), MatrixRotateY(rumo[k])), MatrixTranslate(x[k], y[k], z[k]));
    DrawMesh(ave.corpo, mat, m); DrawMesh(ave.rabo, mat, m);
    for (int s = 0; s < 2; ++s) { // pousado: asa dobrada ao lado do corpo
      const float e = s ? 1.f : -1.f, b = std::sin(fase[k]) * 0.9f; const Matrix asa = voa ? MatrixMultiply(MatrixScale(1.f, std::max(1.f, 1.3f * std::sqrt(d2) / (0.018f * focal)), 1.f), MatrixRotateZ(b * e)) : MatrixMultiply(MatrixScale(0.42f, 1.f, 1.5f), MatrixRotateZ(-1.25f * e));
      DrawMesh(ave.pernas[s], mat, MatrixMultiply(MatrixMultiply(asa, MatrixTranslate(0.03f * e, 0.14f, 0)), m));
    }
  }
}
