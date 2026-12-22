#include "ai/Semaforos.hpp"
#include "raymath.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr float LARGA = 7.5f;      // m: rua que merece sinal
constexpr float ENTRE = 55.f;      // m: distância mínima entre dois cruzamentos com sinal
}

Semaforos::Luz Semaforos::luzGrupo(int k, int g) const {
  const float t = std::fmod(relogio + s[std::size_t(k)].fase, CICLO), ini = g ? VERDE_A + AMARELO_S + LIMPA : 0.f, verde = g ? VERDE_B : VERDE_A, u = t - ini;
  return u < 0 || u >= verde + AMARELO_S ? VERMELHO : u < verde ? VERDE : AMARELO;
}

int Semaforos::perto(float px, float pz, float raio) const {
  int b = -1; float bd = raio * raio;
  for (int k = 0; k < n; ++k) { const float dx = s[std::size_t(k)].x - px, dz = s[std::size_t(k)].z - pz, d = dx * dx + dz * dz; if (d < bd) { bd = d; b = k; } }
  return b;
}

void Semaforos::refazer(const RoadGraph &g, float (*altura)(void *, float, float), void *ud) {
  n = np = 0;
  doNo.assign(g.nodes.size(), std::int16_t(-1));
  for (std::uint32_t i = 0; i < g.nodes.size() && n < MAX; ++i) {
    const RoadGraph::Node &N = g.nodes[i];
    if (N.count < 3 || perto(N.x, N.z, ENTRE) >= 0) continue;
    // rua principal = a mais larga que chega; precisa de outra larga cruzando de verdade
    float w1 = 0, dx1 = 0, dz1 = 0, w2 = 0, meia = 0;
    for (int passo = 0; passo < 2; ++passo)
      for (std::uint32_t k = N.first; k < N.first + N.count; ++k) {
        const RoadGraph::Edge &E = g.edges[g.adj[k]]; const RoadGraph::Node &O = g.nodes[E.a == i ? E.b : E.a];
        const float dx = O.x - N.x, dz = O.z - N.z, L = std::sqrt(dx * dx + dz * dz) + 1e-6f;
        if (!passo) { if (E.w > w1) { w1 = E.w; dx1 = dx / L; dz1 = dz / L; } meia = std::max(meia, E.w * 0.5f); }
        else if (std::fabs(dx1 * dx / L + dz1 * dz / L) < 0.6f) w2 = std::max(w2, E.w);
      }
    if (w1 < LARGA || w2 < LARGA) continue;
    const std::uint32_t h = std::uint32_t(int(N.x * 2)) * 73856093u ^ std::uint32_t(int(N.z * 2)) * 19349663u;
    s[std::size_t(n)] = {N.x, N.z, dx1, dz1, meia + 3.6f, float(h % 1000u) * 0.001f * CICLO};
    doNo[i] = std::int16_t(n);
    // um poste por chegada, na calçada da direita de quem chega
    for (std::uint32_t k = N.first; k < N.first + N.count && np < MAX_POSTES; ++k) {
      const RoadGraph::Edge &E = g.edges[g.adj[k]]; const RoadGraph::Node &O = g.nodes[E.a == i ? E.b : E.a];
      if (E.w < 5.5f) continue;
      const float dx = N.x - O.x, dz = N.z - O.z, L = std::sqrt(dx * dx + dz * dz) + 1e-6f, ux = dx / L, uz = dz / L, r = meia + 2.6f, l = E.w * 0.5f + 0.7f;
      const float qx = N.x - ux * r - uz * l, qz = N.z - uz * r + ux * l;
      postes[std::size_t(np++)] = {qx, altura ? altura(ud, qx, qz) + 0.2f : 0.f, qz, std::atan2(-ux, -uz), std::int16_t(n), std::uint8_t(grupo(n, ux, uz))};
    }
    ++n;
  }
  TraceLog(LOG_INFO, "ATJ: semaforos: %d cruzamentos, %d postes", n, np);
}

bool Semaforos::carregar(const char *arquivo) {
  Model m = LoadModel(arquivo);
  const bool ok = m.meshCount == 5; // poste, verde, amarela, vermelha, poste de longe (ordem de mobiliario.py)
  if (ok) { poste = m.meshes[0]; for (int k = 0; k < 3; ++k) lente[k] = m.meshes[k + 1]; posteLonge = m.meshes[4]; for (int k = 0; k < 5; ++k) m.meshes[k] = Mesh{}; }
  else TraceLog(LOG_ERROR, "ATJ: semaforo: %s nao abriu", arquivo);
  UnloadModel(m);
  return ok;
}

void Semaforos::descarregar() {
  if (poste.vboId) UnloadMesh(poste);
  if (posteLonge.vboId) UnloadMesh(posteLonge);
  for (Mesh &l : lente) { if (l.vboId) UnloadMesh(l); l = Mesh{}; }
  poste = posteLonge = Mesh{};
}

void Semaforos::desenhar(const Material &mat, const Camera3D &cam, float alcance) const {
  if (!poste.vboId) return;
  Vector3 f = Vector3Subtract(cam.target, cam.position); f.y = 0; f = Vector3Normalize(f);
  for (int i = 0; i < np; ++i) {
    const Poste &p = postes[std::size_t(i)];
    const float dx = p.x - cam.position.x, dz = p.z - cam.position.z;
    if (dx * dx + dz * dz > alcance * alcance || dx * f.x + dz * f.z < -6.f) continue;
    const float d2 = dx * dx + dz * dz, frente = dx * f.x + dz * f.z;
    if (d2 > 14.f * 14.f && frente * std::fabs(frente) < d2 * 0.18f) continue; // fora do cone da câmera (65° para cada lado)
    const Matrix M = MatrixMultiply(MatrixRotateY(p.yaw), MatrixTranslate(p.x, p.y, p.z));
    DrawMesh(d2 < 28.f * 28.f ? poste : posteLonge, mat, M);
    DrawMesh(lente[luzGrupo(p.k, p.g)], mat, M); // só a lente acesa (as apagadas já estão no poste)
  }
}
