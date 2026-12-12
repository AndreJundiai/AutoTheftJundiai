#include "ai/Peds.hpp"
#include "render/Multidao.hpp"
#include "map/Terrain.hpp"
#include "raymath.h"
#include "render/MeshData.hpp"
#include "render/Gente.hpp"
#include <algorithm>
#include <cmath>

namespace {
constexpr Color CAMISAS[6] = {{214, 64, 52, 255}, {46, 120, 200, 255}, {240, 240, 236, 255}, {60, 150, 90, 255}, {230, 180, 50, 255}, {40, 40, 46, 255}};
constexpr Color CALCAS[4] = {{44, 60, 102, 255}, {30, 30, 34, 255}, {120, 100, 80, 255}, {70, 80, 70, 255}};
constexpr Color PELE{186, 132, 98, 255}, CABELO{36, 26, 20, 255}, SAPATO{28, 28, 28, 255};

void box(MeshData &m, Vector3 c, Vector3 h, Color col) {
  const Vector3 p[8] = {{c.x - h.x, c.y - h.y, c.z - h.z}, {c.x + h.x, c.y - h.y, c.z - h.z}, {c.x + h.x, c.y + h.y, c.z - h.z}, {c.x - h.x, c.y + h.y, c.z - h.z},
                        {c.x - h.x, c.y - h.y, c.z + h.z}, {c.x + h.x, c.y - h.y, c.z + h.z}, {c.x + h.x, c.y + h.y, c.z + h.z}, {c.x - h.x, c.y + h.y, c.z + h.z}};
  const int f[6][4] = {{4, 5, 6, 7}, {1, 0, 3, 2}, {5, 1, 2, 6}, {0, 4, 7, 3}, {7, 6, 2, 3}, {0, 1, 5, 4}};
  for (const auto &q : f) m.quadOut(p[q[0]], p[q[1]], p[q[2]], p[q[3]], col, c);
}
// boneco de 1,75 m: quadril a 0,88 m. Pernas e braços com o pivô na origem (giram no quadril/ombro).
Mesh torsoMesh(Color shirt) { MeshData m; box(m, {0, 1.17f, 0}, {0.21f, 0.29f, 0.12f}, shirt); box(m, {0, 1.56f, 0}, {0.11f, 0.13f, 0.12f}, PELE); box(m, {0, 1.68f, -0.01f}, {0.12f, 0.05f, 0.13f}, CABELO); return m.upload(); }
Mesh legMesh(Color calca) { MeshData m; box(m, {0, -0.40f, 0}, {0.085f, 0.42f, 0.09f}, calca); box(m, {0, -0.84f, 0.04f}, {0.09f, 0.04f, 0.14f}, SAPATO); return m.upload(); }
Mesh armMesh(Color shirt) { MeshData m; box(m, {0, -0.14f, 0}, {0.06f, 0.15f, 0.06f}, shirt); box(m, {0, -0.42f, 0}, {0.05f, 0.14f, 0.05f}, PELE); return m.upload(); }
}

void Peds::init() {
  for (int i = 0; i < 6; ++i) { torso[i] = torsoMesh(CAMISAS[i]); arms[i] = armMesh(CAMISAS[i]); }
  for (int i = 0; i < 4; ++i) legs[i] = legMesh(CALCAS[i]);
}
void Peds::unload() { for (Mesh &m : torso) UnloadMesh(m); for (Mesh &m : arms) UnloadMesh(m); for (Mesh &m : legs) UnloadMesh(m); }

bool Peds::spawn(int i, RoadGraph &g, float px, float pz, Vector3 camF) {
  for (int tries = 0; tries < 10; ++tries) {
    const float a = frand() * 2 * PI, r = 30.f + frand() * 80.f;
    const float sx = px + std::cos(a) * r, sz = pz + std::sin(a) * r;
    const float vx = sx - px, vz = sz - pz;
    if ((vx * camF.x + vz * camF.z) / r > 0.3f && r < 70.f) continue; // não aparece na frente, perto
    float tt;
    const int e = g.nearestEdge(sx, sz, tt, 40.f);
    if (e < 0 || g.edges[std::size_t(e)].len < 4 || g.edges[std::size_t(e)].w < 5.5f) continue; // calçada de rua de verdade
    act[i] = true; state[i] = ANDANDO; edge[i] = e; dir[i] = frand() < 0.5f ? 1 : -1; side[i] = frand() < 0.5f ? 1 : -1;
    t[i] = dir[i] > 0 ? tt : g.edges[std::size_t(e)].len - tt; speed[i] = 1.1f + frand() * 0.5f; phase[i] = frand() * 6;
    shirt[i] = int(frand() * 6) % 6; pants[i] = int(frand() * 4) % 4; timer[i] = 0;
    x[i] = sx; z[i] = sz; yaw[i] = 0;
    return true;
  }
  return false;
}

void Peds::update(RoadGraph &g, const Terrain &ter, Wanted &w, EventBus<> &bus, float dt, float px, float pz, float cx, float cz, float cv, Vector3 camF) {
  if (g.empty()) return;
  if (graphVersion != g.version) { // malha refeita: reencaixa ou some
    graphVersion = g.version;
    for (int i = 0; i < N; ++i) if (act[i]) {
      float tt; const int e = g.nearestEdge(x[i], z[i], tt, 30.f);
      if (e < 0) { act[i] = false; continue; }
      edge[i] = e; dir[i] = 1; t[i] = tt;
    }
  }
  if ((spawnT -= dt) <= 0 && active() < limite) { spawnT = 0.25f; for (int i = 0; i < N; ++i) if (!act[i]) { spawn(i, g, px, pz, camF); break; } }
  const bool driving = cv >= 0;
  for (int i = 0; i < N; ++i) {
    if (!act[i]) continue;
    const float d = std::hypot(x[i] - px, z[i] - pz);
    if (d > 140.f) { act[i] = false; continue; }
    if (state[i] == CAIDO) { if ((timer[i] -= dt) <= 0 && d > 40.f) act[i] = false; continue; }
    // atropelado: carro do jogador rápido encostando
    if (driving && std::fabs(cv) > 4.f && std::hypot(x[i] - cx, z[i] - cz) < 1.6f) {
      state[i] = CAIDO; timer[i] = 8; w.add(1); bus.push({Ev::Atropelou, std::fabs(cv)});
      continue;
    }
    // medo: carro rápido a menos de 14 m → corre para longe dele
    if (driving && std::fabs(cv) > 7.f && std::hypot(x[i] - cx, z[i] - cz) < 14.f) { state[i] = FUGINDO; timer[i] = 4; }
    if (state[i] == FUGINDO && (timer[i] -= dt) <= 0) state[i] = ANDANDO;
    const float v = state[i] == FUGINDO ? 4.6f : speed[i];
    const RoadGraph::Edge &E0 = g.edges[std::size_t(edge[i])];
    if (state[i] == FUGINDO) { // sentido que afasta do carro
      const RoadGraph::Node &A = g.nodes[E0.a], &B = g.nodes[E0.b];
      const float da = std::hypot(A.x - cx, A.z - cz), db = std::hypot(B.x - cx, B.z - cz);
      const int want = db > da ? 1 : -1;
      if (want != dir[i]) { dir[i] = want; t[i] = E0.len - t[i]; }
    }
    t[i] += v * dt;
    phase[i] += dt * v * 4.2f;
    while (t[i] >= g.edges[std::size_t(edge[i])].len) {
      const RoadGraph::Edge &C = g.edges[std::size_t(edge[i])];
      t[i] -= C.len;
      const std::uint32_t nd = dir[i] > 0 ? C.b : C.a;
      const RoadGraph::Node &Nd = g.nodes[nd];
      int ne = -1; std::uint32_t pick = std::uint32_t(phase[i] * 1000) + std::uint32_t(i);
      for (std::uint32_t k = 0; k < Nd.count && ne < 0; ++k) { const std::uint32_t ei = g.adj[Nd.first + (pick + k) % Nd.count]; if (int(ei) != edge[i] && g.edges[ei].w >= 5.5f) ne = int(ei); }
      if (ne < 0) { dir[i] = -dir[i]; t[i] = 0; break; }
      edge[i] = ne; dir[i] = g.edges[std::size_t(ne)].a == nd ? 1 : -1;
    }
    const RoadGraph::Edge &E = g.edges[std::size_t(edge[i])];
    const RoadGraph::Node &A = g.nodes[dir[i] > 0 ? E.a : E.b], &B = g.nodes[dir[i] > 0 ? E.b : E.a];
    const float dx = B.x - A.x, dz = B.z - A.z, L = std::sqrt(dx * dx + dz * dz) + 1e-6f, u = std::clamp(t[i] / E.len, 0.f, 1.f);
    const float off = (E.w * 0.5f + 1.4f) * float(side[i]) * float(dir[i]); // mesma calçada nos dois sentidos
    const float nx = A.x + dx * u + dz / L * off, nz = A.z + dz * u - dx / L * off;
    x[i] += (nx - x[i]) * 0.3f; z[i] += (nz - z[i]) * 0.3f;
    yaw[i] = std::atan2(dx, dz);
    y[i] = ter.height(x[i], z[i]);
  }
}

void Peds::draw(const Material &mat) const {
  if (multidao && multidao->pronto()) { // pessoas variadas, todas com esqueleto na GPU
    multidao->comecar();
    constexpr float INV_2PI = 0.15915494f; // phase anda 2π por passada completa (ver o balanço dos bonecos abaixo)
    for (int i = 0; i < N; ++i) {
      if (!act[i]) continue;
      const int t = multidao->tipo(shirt[i] * 4 + pants[i] + i * 7);
      if (state[i] == CAIDO) { multidao->desenhar(t, Multidao::PARADO, 0.f, x[i], y[i], z[i], yaw[i], true); continue; }
      multidao->desenhar(t, state[i] == FUGINDO ? Multidao::CORRER : Multidao::ANDAR, phase[i] * INV_2PI, x[i], y[i], z[i], yaw[i]);
    }
    multidao->fim();
    return;
  }
  // os mais perto da câmera (de pé) vão para o Nathan: escolha dos k mais perto sem alocar (inserção ordenada)
  int perto[Gente::MAX]; float dPerto[Gente::MAX]; int np = 0;
  if (gente && fog && gente->pronto()) {
    const int lim = gente->vagasLivres() > 2 ? gente->vagasLivres() - 1 : gente->vagasLivres(); // 1 vaga fica para quem tem nome
    for (int i = 0; i < N && lim > 0; ++i) {
      if (!act[i] || state[i] == CAIDO || !gente->cabe(x[i], z[i], alcance)) continue;
      const float d = gente->dist2(x[i], z[i]);
      if (np == lim && d >= dPerto[np - 1]) continue;
      int k = np < lim ? np++ : np - 1;
      while (k > 0 && dPerto[k - 1] > d) { dPerto[k] = dPerto[k - 1]; perto[k] = perto[k - 1]; --k; }
      dPerto[k] = d; perto[k] = i;
    }
    for (int k = 0; k < np; ++k) {
      const int i = perto[k];
      gente->desenhar(*fog, x[i], y[i], z[i], yaw[i], phase[i] * Gente::QUADROS_POR_FASE, shirt[i] * 4 + pants[i] + i * 9);
    }
    gente->fim(*fog);
  }
  for (int i = 0; i < N; ++i) {
    if (!act[i]) continue;
    bool real = false;
    for (int k = 0; k < np && !real; ++k) real = perto[k] == i;
    if (real) continue;
    // caído: deitado de costas
    const Matrix base = state[i] == CAIDO ? MatrixMultiply(MatrixMultiply(MatrixRotateX(-PI * 0.5f), MatrixRotateY(yaw[i])), MatrixTranslate(x[i], y[i] + 0.15f, z[i]))
                                          : MatrixMultiply(MatrixRotateY(yaw[i]), MatrixTranslate(x[i], y[i], z[i]));
    const float sw = state[i] == CAIDO ? 0.f : std::sin(phase[i]) * (state[i] == FUGINDO ? 0.9f : 0.55f);
    DrawMesh(torso[shirt[i]], mat, base);
    for (int s = -1; s <= 1; s += 2) {
      DrawMesh(legs[pants[i]], mat, MatrixMultiply(MatrixMultiply(MatrixRotateX(sw * float(s)), MatrixTranslate(0.1f * float(s), 0.88f, 0)), base));
      DrawMesh(arms[shirt[i]], mat, MatrixMultiply(MatrixMultiply(MatrixRotateX(-sw * float(s) * 0.8f), MatrixTranslate(0.28f * float(s), 1.44f, 0)), base));
    }
  }
}

void Peds::drawStatic(const Material &mat, float px, float py, float pz, float pyaw, int v, float aceno, bool real, int genero) const {
  if (multidao && multidao->pronto()) { // parado respirando, ou acenando (passageiro chamando o táxi)
    multidao->comecar();
    const int t = multidao->tipo(v, genero);
    if (aceno > 0) multidao->desenhar(t, Multidao::ACENAR, aceno / 1.6f, px, py, pz, pyaw);
    else multidao->desenhar(t, Multidao::PARADO, float(GetTime()) / 3.2f + float(v & 7) * 0.13f, px, py, pz, pyaw);
    multidao->fim();
    return;
  }
  // parado e sem acenar: Nathan de pé (quadro neutro), se houver vaga e estiver perto
  if (real && aceno <= 0 && gente && fog && gente->pronto() && gente->cabe(px, pz, alcance)) {
    gente->desenhar(*fog, px, py, pz, pyaw, 2.f, v);
    gente->fim(*fog);
    return;
  }
  const Matrix base = MatrixMultiply(MatrixRotateY(pyaw), MatrixTranslate(px, py, pz));
  const int sh = ((v % 6) + 6) % 6, pa = ((v / 6) % 4 + 4) % 4;
  DrawMesh(torso[sh], mat, base);
  for (int s = -1; s <= 1; s += 2) {
    DrawMesh(legs[pa], mat, MatrixMultiply(MatrixTranslate(0.1f * float(s), 0.88f, 0), base));
    // braço direito levantado acenando (passageiro chamando o táxi)
    const float a = s > 0 && aceno > 0 ? -2.6f + std::sin(aceno * 8.f) * 0.3f : 0.f;
    DrawMesh(arms[sh], mat, MatrixMultiply(MatrixMultiply(MatrixRotateZ(s > 0 ? -a * 0.0f : 0.f), MatrixRotateX(a)), MatrixMultiply(MatrixTranslate(0.28f * float(s), 1.44f, 0), base)));
  }
}
