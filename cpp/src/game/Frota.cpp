#include "game/Frota.hpp"
#include "ai/Traffic.hpp"
#include <algorithm>
#include <cmath>

namespace {
constexpr float RUMO_S = 0.5f;      // s entre duas conferências de para onde ir
constexpr float DO_DESTINO = 120.f; // m: nó mais longe que isto do destino é a borda do mapa carregado
constexpr float CHEGOU = 25.f;      // m
constexpr float ENCOSTA = 7.5f;     // m: quem persegue o jogador para colado nele
}

int Frota::carro(int k, const Traffic &t) const {
  const int i = idx[std::size_t(k)];
  return i >= 0 && t.act[std::size_t(i)] && t.alvo[std::size_t(i)] ? i : -1;
}

Color Frota::cor(int k) const {
  const PapelCarro p = papel[std::size_t(k)];
  return p == PapelCarro::COMBOIO ? Color{90, 180, 255, 255} : p == PapelCarro::AGRESSOR ? Color{255, 50, 40, 255} : Color{255, 90, 60, 255};
}

void Frota::preencher(MissionCtx &c, const Traffic &t) const {
  for (int k = 0; k < N; ++k) {
    const auto q = std::size_t(k); const int i = carro(k, t);
    c.carroOk[q] = i >= 0;
    if (i < 0) continue;
    c.carroX[q] = t.x[std::size_t(i)]; c.carroZ[q] = t.z[std::size_t(i)];
    c.carroChegou[q] = segue[q] == MissionCmd::FIXO && noDestino[q] && std::hypot(c.carroX[q] - dX[q], c.carroZ[q] - dZ[q]) < CHEGOU + DO_DESTINO && std::hypot(c.carroX[q] - noX[q], c.carroZ[q] - noZ[q]) < CHEGOU;
  }
}

/** Nó da malha para onde o carro k vai agora. Quem persegue mira a esquina À FRENTE da vítima, e não a de trás. */
int Frota::noAlvo(int k, const Traffic &t, const RoadGraph &g, float px, float pz, float fx, float fz) const {
  const auto q = std::size_t(k);
  if (segue[q] >= 0) {
    const int v = carro(segue[q], t); if (v < 0) return -1;
    const int e = t.edge[std::size_t(v)]; if (e < 0 || e >= int(g.edges.size())) return -1;
    return int(t.dir[std::size_t(v)] > 0 ? g.edges[std::size_t(e)].b : g.edges[std::size_t(e)].a);
  }
  if (segue[q] == MissionCmd::JOGADOR) {
    float tt; const int e = g.nearestEdge(px, pz, tt, 160.f); if (e < 0) return -1;
    const RoadGraph::Edge &E = g.edges[std::size_t(e)]; const RoadGraph::Node &A = g.nodes[E.a], &B = g.nodes[E.b];
    return int((B.x - A.x) * fx + (B.z - A.z) * fz >= 0 ? E.b : E.a);
  }
  return g.nearestNode(dX[q], dZ[q]);
}

/** Quem persegue tem de nascer numa rua LIGADA à da vítima: a mais perto em linha reta pode ser outra, sem saída para cá.
 *  Gira o ponto pedido em volta da vítima e fica com o de caminho mais curto. false = nenhum serve agora. */
bool Frota::pontoLigado(RoadGraph &g, int no, float vx, float vz, float &x, float &z) {
  constexpr float GIROS[] = {0.f, 0.5f, -0.5f, 1.f, -1.f, 1.6f, -1.6f, 3.14f};
  if (no < 0) return false;
  const float ox = x - vx, oz = z - vz, raio = std::hypot(ox, oz); float melhor = 2.6f * raio + 60.f; bool achou = false;
  for (const float a : GIROS) {
    const float cx = vx + ox * std::cos(a) - oz * std::sin(a), cz = vz + ox * std::sin(a) + oz * std::cos(a);
    float tt; const int e = g.nearestEdge(cx, cz, tt, 60.f); if (e < 0) continue;
    const RoadGraph::Edge E = g.edges[std::size_t(e)]; const RoadGraph::Node &A = g.nodes[E.a], &B = g.nodes[E.b];
    const float px = A.x + (B.x - A.x) * tt / E.len, pz = A.z + (B.z - A.z) * tt / E.len; if (std::hypot(px - vx, pz - vz) < raio * 0.6f) continue;
    const int n = g.astar(int(E.a), no, caminho.data(), int(caminho.size()), 3000, true); if (n <= 0) continue;
    float m = a == 0.f ? 0.f : 15.f; // empate: onde foi pedido
    for (int i = 1; i < n; ++i) { const RoadGraph::Node &P = g.nodes[std::size_t(caminho[std::size_t(i)])], &Q = g.nodes[std::size_t(caminho[std::size_t(i - 1)])]; m += std::hypot(P.x - Q.x, P.z - Q.z); }
    if (m < melhor) { melhor = m; achou = true; x = px; z = pz; }
  }
  return achou;
}

void Frota::aplicar(const MissionCmd &cmd, Physics &phys, Traffic &t, RoadGraph &g, const Terrain &ter, float dt, float px, float pz, float fx, float fz) {
  const bool malhaNova = versao != g.version; versao = g.version;
  for (int k = 0; k < N; ++k) {
    const auto q = std::size_t(k); int i = carro(k, t);
    if (i < 0) idx[q] = -1;
    if (i >= 0 && (cmd.removerTodos || cmd.tirar[q])) { t.removeAlvo(phys, i); idx[q] = i = -1; }
    const MissionCmd::Novo &n = cmd.novo[q];
    if (n.papel != PapelCarro::NENHUM && !g.empty()) {
      if (i >= 0) { t.removeAlvo(phys, i); idx[q] = i = -1; }
      papel[q] = n.papel; segue[q] = n.segue; dX[q] = n.paraX; dZ[q] = n.paraZ; relogio[q] = 0;

      float nx = n.x, nz = n.z; bool serve = true;
      if (n.papel == PapelCarro::AGRESSOR) { const int v = n.segue >= 0 ? carro(n.segue, t) : -1; serve = pontoLigado(g, noAlvo(k, t, g, px, pz, fx, fz), v >= 0 ? t.x[std::size_t(v)] : px, v >= 0 ? t.z[std::size_t(v)] : pz, nx, nz); }
      if (serve) idx[q] = i = t.spawnAlvo(phys, g, ter, nx, nz, noAlvo(k, t, g, px, pz, fx, fz), CarType(n.tipo), n.cor, n.v, n.papel == PapelCarro::COMBOIO);
    } else if (cmd.muda[q]) { dX[q] = cmd.paraX[q]; dZ[q] = cmd.paraZ[q]; relogio[q] = 0; }
    if (i < 0) continue;
    const auto c = std::size_t(i);
    t.freio[c] = cmd.freio[q] || (segue[q] == MissionCmd::JOGADOR && std::hypot(t.x[c] - px, t.z[c] - pz) < ENCOSTA); // alcançou: fica ao lado enquanto o jogador não sair
    if (cmd.vel[q] > 0) t.vAlvo[c] = cmd.vel[q];
    if (malhaNova || (relogio[q] -= dt) <= 0) {
      relogio[q] = RUMO_S;
      const int novo = noAlvo(k, t, g, px, pz, fx, fz);
      if (novo >= 0) {
        noX[q] = g.nodes[std::size_t(novo)].x; noZ[q] = g.nodes[std::size_t(novo)].z;
        noDestino[q] = std::hypot(noX[q] - dX[q], noZ[q] - dZ[q]) < DO_DESTINO;
        if (novo != t.dest[c] || malhaNova) { t.dest[c] = novo; t.repath[c] = 0; }
      }
    }
  }
}
