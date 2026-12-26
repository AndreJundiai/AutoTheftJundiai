#include "ai/Peds.hpp"
#include "render/Acessorios.hpp"
#include "render/Multidao.hpp"
#include "map/Terrain.hpp"
#include "raymath.h"
#include "render/MeshData.hpp"
#include "render/Gente.hpp"
#include "ai/NavCalcadas.hpp"
#include "ai/Semaforos.hpp"
#include "ai/Corpos.hpp"
#include "world/Interiores.hpp"
#include "DetourCrowd.h"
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

namespace {
constexpr float CALCADA_MEIO = 1.55f; // meio da calçada, medido da borda do leito (ver NavCalcadas)
constexpr float CHEGOU = 2.5f;        // perto assim do destino = chegou na esquina
constexpr float TEMPO_TOMBO = 3.2f; // s no chão de quem vai se levantar
dtCrowdAgentParams paramsPedestre(float v, bool simples = false) {
  dtCrowdAgentParams p{};
  p.radius = 0.32f; p.height = 1.8f; p.maxAcceleration = 6.f; p.maxSpeed = v;
  p.collisionQueryRange = p.radius * 10.f; p.pathOptimizationRange = p.radius * 30.f;
  p.separationWeight = 1.2f;
  p.updateFlags = DT_CROWD_ANTICIPATE_TURNS | DT_CROWD_OPTIMIZE_VIS | DT_CROWD_OPTIMIZE_TOPO | DT_CROWD_OBSTACLE_AVOIDANCE | DT_CROWD_SEPARATION;
  if (simples) p.updateFlags = DT_CROWD_OPTIMIZE_VIS | DT_CROWD_SEPARATION; // longe: só segue o caminho
  p.obstacleAvoidanceType = 0; p.queryFilterType = 0;
  return p;
}
}

void Peds::init() {
  ag.fill(-1); corpo.fill(-1);
  for (int i = 0; i < 6; ++i) { torso[i] = torsoMesh(CAMISAS[i]); arms[i] = armMesh(CAMISAS[i]); }
  for (int i = 0; i < 4; ++i) legs[i] = legMesh(CALCAS[i]);
}
void Peds::unload() { for (Mesh &m : torso) UnloadMesh(m); for (Mesh &m : arms) UnloadMesh(m); for (Mesh &m : legs) UnloadMesh(m); }

bool Peds::spawn(int i, RoadGraph &g, const Terrain &ter, float px, float pz, Vector3 camF, bool aVista) {
  for (int tries = 0; tries < 10; ++tries) {
    const float a = frand() * 2 * PI, de = aVista ? 9.f : ajuste.nasceDe, r = de + frand() * (ajuste.nasceAte - de);
    const float sx = px + std::cos(a) * r, sz = pz + std::sin(a) * r;
    float tt;
    const int e = g.nearestEdge(sx, sz, tt, 40.f);
    if (e < 0 || g.edges[std::size_t(e)].len < 4 || g.edges[std::size_t(e)].w < 5.5f) continue; // calçada de rua de verdade
    { const RoadGraph::Edge &E = g.edges[std::size_t(e)]; const RoadGraph::Node &A = g.nodes[E.a], &B = g.nodes[E.b]; const float u = tt / E.len, qx = A.x + (B.x - A.x) * u, qz = A.z + (B.z - A.z) * u, vx = qx - px, vz = qz - pz, vl = std::sqrt(vx * vx + vz * vz) + 1e-3f;
      if (vl < (aVista ? 7.f : 18.f) || (!aVista && (vx * camF.x + vz * camF.z) / vl > 0.3f && vl < 100.f && !(fisica && transito && transito->escondido(*fisica, ter, px, pz, qx, qz)))) continue; } // não aparece na frente da câmera
    guiado[i] = false; varFixa[i] = -1; act[i] = true; state[i] = ANDANDO; edge[i] = e; dir[i] = frand() < 0.5f ? 1 : -1; side[i] = frand() < 0.5f ? 1 : -1;
    t[i] = dir[i] > 0 ? tt : g.edges[std::size_t(e)].len - tt; corredor[i] = frand() < 0.10f; speed[i] = corredor[i] ? 2.5f + frand() * 0.5f : NPC_CONFIG.andaMin + frand() * NPC_CONFIG.andaVar; phase[i] = frand() * 6;
    shirt[i] = int(frand() * 6) % 6; pants[i] = int(frand() * 4) % 4; timer[i] = 0; nascer(i); levanta[i] = false; simples[i] = novaFuga[i] = false; acum[i] = frand() * 0.5f; medo[i] = semSair[i] = 0; refX[i] = 1e9f; pulo[i] = tropeco[i] = esquivaCD[i] = 0; fora[i] = false; socorrido[i] = naMaca[i] = false;
    x[i] = sx; z[i] = sz; yaw[i] = 0; ag[i] = -1; piso[i] = pisoAlvo[i] = 0.26f; tipo[i] = -1;
    if (acessorios) acessorios->esquecer(i);
    if (tipos) { // gari, carteiro, estudante…: conforme a hora e quem já está na rua
      std::array<int, TiposRua::MAX> na{}; for (std::size_t k = 0; k < std::size_t(N); ++k) if (act[k] && tipo[k] >= 0) ++na[std::size_t(tipo[k])];
      if (tipo[i] = tipos->sortear(hora, na, frand()); tipo[i] >= 0) {
        const TipoRua &q = (*tipos)[tipo[i]];
        varFixa[i] = Multidao::FIXO + q.modelos[std::size_t(int(frand() * 64.f) % q.nModelos)]; corredor[i] = q.corre; speed[i] = q.vMin + frand() * (q.vMax - q.vMin);
      }
    }
    if (nav && nav->pronta()) { // nasce na calçada, já como agente do Detour
      const RoadGraph::Edge &E = g.edges[std::size_t(e)];
      const RoadGraph::Node &A = g.nodes[E.a], &B = g.nodes[E.b];
      const float dx = B.x - A.x, dz = B.z - A.z, L = std::sqrt(dx * dx + dz * dz) + 1e-6f, off = (E.w * 0.5f + CALCADA_MEIO) * float(side[i]);
      x[i] = A.x + dx * (tt / L) + dz / L * off; z[i] = A.z + dz * (tt / L) - dx / L * off;
      if (!entrarNaMalha(i, g)) { act[i] = false; continue; }
    }
    return true;
  }
  return false;
}

void Peds::update(RoadGraph &g, const Terrain &ter, Wanted &w, EventBus<> &bus, float dt, float px, float pz, float cx, float cz, float cv, Vector3 camF) {
  if (g.empty()) return;
  rumoDoCarro(cx, cz); vista = camF; jx = px; jz = pz;
  for (int i = 0; i < N; ++i) {
    pulo[i] -= dt; tropeco[i] -= dt; esquivaCD[i] -= dt;
    if (!act[i] && corpo[i] >= 0) { corpos->soltar(corpo[i]); corpo[i] = -1; } // quem sumiu devolve o corpo da física
  }
  if (graphVersion != g.version) { // malha refeita: reencaixa ou some
    graphVersion = g.version;
    for (int i = 0; i < N; ++i) if (act[i]) {
      float tt; const int e = g.nearestEdge(x[i], z[i], tt, 30.f);
      if (e < 0) { act[i] = false; continue; }
      edge[i] = e; dir[i] = 1; t[i] = tt;
      if (ag[i] >= 0) mirar(i, g);
    }
  }
  if (std::hypot(px - antesX, pz - antesZ) > Traffic::SALTO) enche = Traffic::ENCHE;
  antesX = px; antesZ = pz;
  if ((enche -= dt) > 0) { if (active() >= limite) enche = 0; else spawnT = 0; }
  if ((spawnT -= dt) <= 0 && active() < limite) { spawnT = 0.25f; for (int i = 0; i < N; ++i) if (!act[i]) { spawn(i, g, ter, px, pz, camF, enche > 0); break; } }
  if (nav && nav->pronta()) { updateNav(g, ter, w, bus, dt, px, pz, cx, cz, cv, camF); return; }
  const bool driving = cv >= 0;
  for (int i = 0; i < N; ++i) {
    if (!act[i]) continue;
    const float d = std::hypot(x[i] - px, z[i] - pz);
    if (d > 140.f && !socorrido[i]) { act[i] = false; continue; }
    if (state[i] == CAIDO) { updateCaido(i, g, ter, dt, d); continue; }
    // atropelado: carro do jogador rápido encostando
    if (driving && contato(i, cx, cz, cv, ter, w, bus)) continue;
    // medo: carro rápido a menos de 14 m → corre para longe dele
    if (driving && std::fabs(cv) > NPC_CONFIG.medoVel && std::hypot(x[i] - cx, z[i] - cz) < 14.f) { state[i] = FUGINDO; timer[i] = 4; }
    if (state[i] == FUGINDO && (timer[i] -= dt) <= 0) state[i] = ANDANDO;
    if (state[i] == BRIGANDO) state[i] = FUGINDO; // sem calçada navegável não persegue
    if (state[i] == PARADO) { yaw[i] = rumo[i]; phase[i] += dt; if ((timer[i] -= dt) <= 0) state[i] = ANDANDO; continue; }
    const float v = state[i] == FUGINDO ? 4.6f : speed[i];
    const RoadGraph::Edge &E0 = g.edges[std::size_t(edge[i])];
    if (state[i] == FUGINDO) { // sentido que afasta do carro
      const RoadGraph::Node &A = g.nodes[E0.a], &B = g.nodes[E0.b];
      const float da = std::hypot(A.x - cx, A.z - cz), db = std::hypot(B.x - cx, B.z - cz);
      const int want = db > da ? 1 : -1;
      if (want != dir[i]) { dir[i] = want; t[i] = E0.len - t[i]; }
    }
    t[i] += v * dt;
    passo(i, dt, v);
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
    y[i] = ter.height(x[i], z[i]) + 0.24f;
  }
}

// ---------------------------------------------------------------------------------------------------------------
// Pedestres na multidão do Detour (calçadas navegáveis). Nada aloca: o dtCrowd reserva tudo no init.
// ---------------------------------------------------------------------------------------------------------------
void Peds::ritmo(int i, float v) { if (ag[i] < 0 || !nav || !nav->crowd) return; const dtCrowdAgentParams prm = paramsPedestre(v, simples[i]); nav->crowd->updateAgentParameters(ag[i], &prm); }

bool Peds::preso(int i, float dt) {
  if (std::hypot(x[i] - refX[i], z[i] - refZ[i]) > 1.5f) { refX[i] = x[i]; refZ[i] = z[i]; semSair[i] = 0; return false; }
  const float antes = semSair[i], P = NPC_CONFIG.preso; semSair[i] += dt;
  return int(semSair[i] / P) != int(antes / P);
}

void Peds::sairDaMalha(int i) {
  if (ag[i] >= 0 && nav && nav->crowd) nav->crowd->removeAgent(ag[i]);
  ag[i] = -1;
}

bool Peds::entrarNaMalha(int i, const RoadGraph &g) {
  dtPolyRef ref; float p[3];
  if (!nav->ponto(x[i], z[i], 4.f, ref, p)) return false;
  const dtCrowdAgentParams prm = paramsPedestre(state[i] == FUGINDO ? NPC_CONFIG.foge : speed[i]);
  ag[i] = nav->crowd->addAgent(p, &prm);
  if (ag[i] < 0) return false;
  x[i] = p[0]; z[i] = p[2];
  mirar(i, g);
  return true;
}

void Peds::mirar(int i, const RoadGraph &g) {
  if (guiado[i]) {
    alvoX[i] = guiaX[i]; alvoZ[i] = guiaZ[i];
    dtPolyRef r; float q[3];
    if (nav->ponto(alvoX[i], alvoZ[i], 6.f, r, q)) { nav->crowd->requestMoveTarget(ag[i], r, q); alvoX[i] = q[0]; alvoZ[i] = q[2]; }
    return;
  }
  const RoadGraph::Edge &E = g.edges[std::size_t(edge[i])];
  const RoadGraph::Node &A = g.nodes[dir[i] > 0 ? E.a : E.b], &B = g.nodes[dir[i] > 0 ? E.b : E.a];
  const float dx = B.x - A.x, dz = B.z - A.z, L = std::sqrt(dx * dx + dz * dz) + 1e-6f;
  const float off = (E.w * 0.5f + CALCADA_MEIO) * float(side[i]) * float(dir[i]); // mesma calçada nos dois sentidos
  alvoX[i] = B.x + dz / L * off; alvoZ[i] = B.z - dx / L * off;
  dtPolyRef ref; float p[3];
  if (nav->ponto(alvoX[i], alvoZ[i], 5.f, ref, p)) { nav->crowd->requestMoveTarget(ag[i], ref, p); alvoX[i] = p[0]; alvoZ[i] = p[2]; }
}

void Peds::proximaAresta(int i, const RoadGraph &g) {
  if (guiado[i]) { chegouGuia[i] = true; return; } // quem guia dá o próximo ponto
  const RoadGraph::Edge &C = g.edges[std::size_t(edge[i])];
  const std::uint32_t nd = dir[i] > 0 ? C.b : C.a;
  const RoadGraph::Node &Nd = g.nodes[nd];
  int ne = -1; const std::uint32_t pick = std::uint32_t(phase[i] * 1000) + std::uint32_t(i);
  float longe = -1.f;
  for (std::uint32_t k = 0; k < Nd.count && (ne < 0 || longe >= 0); ++k) {
    const std::uint32_t ei = g.adj[Nd.first + (pick + k) % Nd.count]; if (int(ei) == edge[i] || g.edges[ei].w < 5.5f) continue;
    if (state[i] != FUGINDO) { ne = int(ei); break; }
    const RoadGraph::Node &F = g.nodes[g.edges[ei].a == nd ? g.edges[ei].b : g.edges[ei].a]; // fugindo: a rua que mais afasta do perigo
    if (const float d = std::hypot(F.x - fogeX[i], F.z - fogeZ[i]); d > longe) { longe = d; ne = int(ei); }
  }
  if (ne < 0) dir[i] = -dir[i]; // rua sem saída: volta
  else { edge[i] = ne; dir[i] = g.edges[std::size_t(ne)].a == nd ? 1 : -1; }
  if (state[i] != FUGINDO && frand() < 0.22f) side[i] = -side[i]; // às vezes atravessa a rua (o Detour leva até a faixa da esquina)
  mirar(i, g);
}

int Peds::nascerGuiado(RoadGraph &g, float px, float pz, int var, float vel) {
  if (!nav || !nav->pronta()) return -1;
  float tt; const int e = g.nearestEdge(px, pz, tt, 40.f);
  int i = -1; for (int k = 0; k < N && i < 0; ++k) if (!act[k]) i = k;
  if (e < 0 || i < 0) return -1;
  act[i] = true; state[i] = ANDANDO; edge[i] = e; dir[i] = side[i] = 1; t[i] = tt; corredor[i] = false; speed[i] = vel; phase[i] = frand() * 6; timer[i] = 0; nascer(i); levanta[i] = false;
  pulo[i] = tropeco[i] = esquivaCD[i] = 0; fora[i] = socorrido[i] = naMaca[i] = simples[i] = novaFuga[i] = false; semSair[i] = medo[i] = acum[i] = 0;
  x[i] = guiaX[i] = px; z[i] = guiaZ[i] = pz; yaw[i] = 0; ag[i] = -1; piso[i] = pisoAlvo[i] = 0.26f;
  guiado[i] = true; chegouGuia[i] = false; varFixa[i] = var; tipo[i] = -1;
  if (!entrarNaMalha(i, g)) { act[i] = guiado[i] = false; varFixa[i] = -1; return -1; }
  return i;
}

void Peds::guiar(int i, const RoadGraph &g, float px, float pz) {
  guiaX[i] = px; guiaZ[i] = pz; chegouGuia[i] = false;
  if (ag[i] >= 0 && state[i] == ANDANDO) mirar(i, g);
}

bool Peds::esperaParaAtravessar(int i, const RoadGraph &g, float vx, float vz) const {
  const float v = std::sqrt(vx * vx + vz * vz);
  if (v < 0.3f || !(pisoAlvo[i] > 0.25f)) return false; // parado, ou já está no meio da rua: termina de atravessar
  const float ux = vx / v, uz = vz / v, qx = x[i] + ux * 1.3f, qz = z[i] + uz * 1.3f;
  if (!RoadGraph::leito(g.elevacao(qx, qz))) return false; // o próximo passo ainda é calçada
  if (sinais) if (const int k = sinais->perto(x[i], z[i], 16.f); k >= 0) return sinais->luz(k, -uz, ux) != Semaforos::VERMELHO; // os carros que cruzam o caminho
  return transito && (transito->vemCarro(x[i] + ux * 3.f, z[i] + uz * 3.f, 2.6f) || transito->vemCarro(x[i] + ux * 6.f, z[i] + uz * 6.f, 2.6f));
}

void Peds::updateNav(RoadGraph &g, const Terrain &ter, Wanted &w, EventBus<> &bus, float dt, float px, float pz, float cx, float cz, float cv, Vector3 camF) {
  dtCrowd &cr = *nav->crowd;
  if (navVer != nav->versao()) { // malha nova: os agentes antigos sumiram junto com a multidão velha
    navVer = nav->versao(); agJogador = -1;
    for (int i = 0; i < N; ++i) { ag[i] = -1; if (act[i] && state[i] != CAIDO && !(state[i] == NALOJA && visita[i] != INDO) && !fora[i] && !entrarNaMalha(i, g)) act[i] = false; }
  }
  const bool driving = cv >= 0; const NpcConfig &C = NPC_CONFIG;
  // jogador a pé na calçada = obstáculo que os outros contornam (fora da calçada ou dirigindo, sai da multidão)
  {
    dtPolyRef ref = 0; float p[3];
    const bool naCalcada = !driving && nav->ponto(px, pz, 0.8f, ref, p) && std::fabs(p[0] - px) + std::fabs(p[2] - pz) < 1.2f;
    if (naCalcada) {
      if (agJogador < 0) {
        dtCrowdAgentParams prm = paramsPedestre(0.f);
        prm.radius = 0.45f; prm.updateFlags = 0;
        agJogador = cr.addAgent(p, &prm);
      } else if (dtCrowdAgent *a = cr.getEditableAgent(agJogador)) {
        a->corridor.reset(ref, p);
        a->npos[0] = p[0]; a->npos[1] = p[1]; a->npos[2] = p[2];
        a->vel[0] = a->vel[1] = a->vel[2] = 0; a->dvel[0] = a->dvel[1] = a->dvel[2] = 0;
      }
    } else if (agJogador >= 0) { cr.removeAgent(agJogador); agJogador = -1; }
  }
  // decisões (antes de andar): atropelo, medo, chegada na esquina
  for (int i = 0; i < N; ++i) {
    if (!act[i]) continue;
    const float d = std::hypot(x[i] - px, z[i] - pz);
    if (d > 140.f && !socorrido[i]) { sairDaMalha(i); act[i] = false; continue; }
    if (d > ajuste.somem && !guiado[i] && !socorrido[i] && state[i] == ANDANDO && (x[i] - px) * camF.x + (z[i] - pz) * camF.z < 0) { sairDaMalha(i); act[i] = false; continue; } // ficou para trás: volta a nascer perto
    if (state[i] == CAIDO) { updateCaido(i, g, ter, dt, d); continue; }
    if (state[i] == NALOJA && visita[i] != INDO) { updateVisita(i, g, ter, dt); continue; } // passando pela porta ou lá dentro
    if (ag[i] < 0 && !fora[i] && !entrarNaMalha(i, g)) { act[i] = false; continue; }
    const float dc = std::hypot(x[i] - cx, z[i] - cz);
    if (driving && contato(i, cx, cz, cv, ter, w, bus)) { sairDaMalha(i); continue; } // foi ao chão: sai da multidão
    if (driving && dc < 24.f) esquivar(i, g, cx, cz, cv);
    if (fora[i]) { updateFora(i, g, ter, dt); continue; } // no ar ou no asfalto, saindo da frente do carro
    if (driving && dc < C.medoRaio && std::fabs(cv) > C.medoVel && state[i] != FUGINDO) { // medo só do carro que vem PARA a pessoa, e depois de um instante
      const float rx = x[i] - cx, rz = z[i] - cz, frente = rx * dirX + rz * dirZ, lado = std::fabs(rx * dirZ - rz * dirX);
      medo[i] = frente > -1.f && frente < std::fabs(cv) * C.medoTempo && lado < C.medoLado + carroW ? medo[i] + dt : 0.f;
      if (medo[i] > C.reacaoDe + 0.3f * float((i * 7) % 10) * 0.1f && !(state[i] == NALOJA)) { medo[i] = 0; assustar(i, cx, cz, 3.f); }
    }
    // decisão por distância: perto, todo quadro; no meio, a cada 0,5 s; longe, mais devagar (cada um na sua vez)
    const float cada = d < C.perto || novaFuga[i] || state[i] == BRIGANDO ? 0.f : d < C.medio ? C.decideMedio : C.decideLonge;
    if ((acum[i] += dt) < cada) continue;
    const float ddt = acum[i]; acum[i] = 0; ++decisoes;
    if (const bool s = d > C.simplesDe; s != simples[i]) { simples[i] = s; ritmo(i, state[i] == FUGINDO ? C.foge : state[i] == INDO_A ? 3.4f : speed[i]); }
    if (state[i] == FUGINDO) {
      if (novaFuga[i]) { // foge pela calçada, para o lado que afasta do perigo
        novaFuga[i] = false; semSair[i] = 0; float tt;
        if (const int e = guiado[i] ? -1 : g.nearestEdge(x[i], z[i], tt, 30.f); e >= 0) {
          const RoadGraph::Edge &E = g.edges[std::size_t(e)]; const RoadGraph::Node &A = g.nodes[E.a], &B = g.nodes[E.b]; 
          const int q = (B.x - A.x) * (x[i] - fogeX[i]) + (B.z - A.z) * (z[i] - fogeZ[i]) >= 0 ? 1 : -1;
          const float ex = B.x - A.x, ez = B.z - A.z, l = (x[i] - A.x) * ez - (z[i] - A.z) * ex; // de que lado da rua está
          edge[i] = e; dir[i] = q; side[i] = l > 0 ? 1 : -1; mirar(i, g);
        }
      }
      if ((timer[i] -= ddt) > 0) {
        if (guiado[i]) { // morador da história tem destino próprio: só se afasta
          const float df = std::hypot(x[i] - fogeX[i], z[i] - fogeZ[i]) + 1e-3f, vel[3] = {(x[i] - fogeX[i]) / df * C.foge, 0, (z[i] - fogeZ[i]) / df * C.foge};
          cr.requestMoveVelocity(ag[i], vel); continue;
        }
        const dtCrowdAgent *a = cr.getAgent(ag[i]);
        if (preso(i, ddt)) { ++reRotas; dir[i] = -dir[i]; mirar(i, g); }
        else if (std::hypot(x[i] - alvoX[i], z[i] - alvoZ[i]) < CHEGOU || (a && a->targetState == DT_CROWDAGENT_TARGET_FAILED)) proximaAresta(i, g);
        continue;
      }
      state[i] = ANDANDO; ritmo(i, speed[i]); semSair[i] = 0; // passou o susto: segue no mesmo rumo, sem voltar para o perigo
      if (guiado[i]) mirar(i, g);
      continue;
    }
    if (state[i] == BRIGANDO) { updateBriga(i, ddt, d, driving); continue; }
    if (state[i] == PARADO) { // conversando, acenando, olhando a confusão: fica no lugar até o tempo acabar
      if ((timer[i] -= ddt) <= 0) {
        if ((gesto[i] == Multidao::ESPERA || gesto[i] == Multidao::OLHAR) && esperaParaAtravessar(i, g, std::sin(rumo[i]), std::cos(rumo[i]))) timer[i] = 0.5f; // continua fechado
        else { state[i] = ANDANDO; mirar(i, g); }
      }
      continue;
    }
    if (state[i] == INDO_A) {
      if (std::hypot(x[i] - alvoX[i], z[i] - alvoZ[i]) < 0.7f || (timer[i] -= ddt) <= 0) {
        ritmo(i, speed[i]);
        state[i] = PARADO; phase[i] = 0; gesto[i] = destClipe[i]; timer[i] = destSeg[i]; rumo[i] = std::atan2(fogeX[i] - x[i], fogeZ[i] - z[i]); cr.resetMoveTarget(ag[i]);
      }
      continue;
    }
    if (state[i] == NALOJA) { // a caminho da porta
      if (std::hypot(x[i] - entrada[i].p[0].x, z[i] - entrada[i].p[0].y) < 1.1f) { sairDaMalha(i); visita[i] = ENTRANDO; passoCam[i] = 0; }
      else if ((timer[i] -= ddt) <= 0) { state[i] = ANDANDO; mirar(i, g); } // não achou caminho: desiste
      continue;
    }
    if (preso(i, ddt)) { // 2 s sem sair do lugar: primeiro refaz a rota, depois dá meia-volta e por fim troca de calçada; ilhado e longe do jogador, sai de cena
      const int vez = int(semSair[i] / C.preso); ++reRotas;
      if (semSair[i] > C.desiste && d > 30.f && !guiado[i]) { sairDaMalha(i); act[i] = false; semSair[i] = 0; continue; }
      if (vez % 3 == 2) dir[i] = -dir[i]; else if (vez % 3 == 0) side[i] = -side[i];
      mirar(i, g);
    }
    const dtCrowdAgent *a = cr.getAgent(ag[i]);
    if (std::hypot(x[i] - alvoX[i], z[i] - alvoZ[i]) < CHEGOU || (a && a->targetState == DT_CROWDAGENT_TARGET_FAILED)) proximaAresta(i, g);
  }
  cr.update(dt, nullptr);
  ++quadro;
  // resultado: posição, rumo e passada
  for (int i = 0; i < N; ++i) {
    if (!act[i] || ag[i] < 0) continue;
    const dtCrowdAgent *a = cr.getAgent(ag[i]);
    x[i] = a->npos[0]; z[i] = a->npos[2];
    if (state[i] == PARADO || (state[i] == BRIGANDO && lento[i])) { // vira para quem está falando e toca o gesto no tempo certo
      float dy = rumo[i] - yaw[i];
      while (dy > PI) dy -= 2 * PI;
      while (dy < -PI) dy += 2 * PI;
      yaw[i] += dy * std::min(1.f, dt * 6.f);
      phase[i] += dt;
      if (!simples[i] || (quadro + std::uint32_t(i)) % 4u == 0) y[i] = ter.height(x[i], z[i]) + piso[i];
      continue;
    }
    const float v = std::sqrt(a->vel[0] * a->vel[0] + a->vel[2] * a->vel[2]);
    if (v > 0.15f) { // vira suave para onde anda
      float dy = std::atan2(a->vel[0], a->vel[2]) - yaw[i];
      while (dy > PI) dy -= 2 * PI;
      while (dy < -PI) dy += 2 * PI;
      yaw[i] += dy * std::min(1.f, dt * 8.f);
    }
    passo(i, dt, v);
    if ((quadro + std::uint32_t(i)) % 8u == 0) { // meio-fio: confere de vez em quando
      pisoAlvo[i] = g.elevacao(x[i], z[i]);
      if (state[i] == ANDANDO && esperaParaAtravessar(i, g, a->vel[0], a->vel[2])) parar(i, i % 4 == 0 ? Multidao::OLHAR : Multidao::ESPERA, 0.8f + float(i % 5) * 0.12f, std::atan2(a->vel[0], a->vel[2]), true);
    }
    piso[i] += (pisoAlvo[i] - piso[i]) * std::min(1.f, dt * 10.f);
    if (!simples[i] || (quadro + std::uint32_t(i)) % 4u == 0) y[i] = ter.height(x[i], z[i]) + piso[i]; // longe, o relevo a cada 4 quadros
  }
}

bool Peds::visitar(int i, const RoadGraph &g, const InteriorInfo &in, float seg) {
  if (i < 0 || i >= N || !act[i] || guiado[i] || state[i] != ANDANDO || corredor[i] || ocupado(i) || ag[i] < 0 || !nav || !nav->pronta()) return false;
  int livre = -1; // lugar do balcão que ninguém ocupa
  for (int b = 0; b < in.nBalcao && livre < 0; ++b) {
    bool tem = false;
    for (std::size_t k = 0; k < std::size_t(N); ++k) tem |= act[k] && state[k] == NALOJA && lojaSem[k] == in.semente && lugarBalcao[k] == b;
    if (!tem) livre = b;
  }
  if (in.nRota > 0 && livre < 0) return false; // cheio
  for (int k = 1; k < 5; ++k) { // atravessar a rua no meio da quadra, não
    const float u = float(k) * 0.2f;
    if (RoadGraph::leito(g.elevacao(x[i] + (in.foraX - x[i]) * u, z[i] + (in.foraZ - z[i]) * u))) return false;
  }
  dtPolyRef ref; float p[3];
  if (!nav->ponto(in.foraX, in.foraZ, 3.f, ref, p)) return false;
  Entrada &e = entrada[i]; e = {};
  e.p[e.n++] = {p[0], p[2]}; e.p[e.n++] = {in.foraX, in.foraZ};
  if (in.patamar > 0) e.p[e.n++] = {in.portaX - in.nx * 0.8f, in.portaZ - in.nz * 0.8f};
  const float ate = in.nRota > 0 ? 0.35f : 1.6f; // com caminho por dentro, o vão basta
  e.p[e.n++] = {in.portaX + in.nx * ate, in.portaZ + in.nz * ate};
  e.px = in.portaX; e.pz = in.portaZ; e.nx = in.nx; e.nz = in.nz; e.patamar = in.patamar;
  const float rx = in.foraX - in.portaX, rz = in.foraZ - in.portaZ; // alcance: a que distância da porta a rampa encosta no chão
  e.alcance = in.patamar > 0 ? std::max(in.patamar + 0.5f, std::fabs(rx * in.nz - rz * in.nx) - 0.6f) : std::max(0.5f, -(rx * in.nx + rz * in.nz) - 0.3f);
  lojaY[i] = in.chaoY; lojaT[i] = seg; lojaSem[i] = in.semente; lugarBalcao[i] = livre; balcaoYaw[i] = in.balcaoYaw; nCam[i] = 0;
  for (int k = 0; k < in.nRota; ++k) cam[i][std::size_t(k)] = in.rota[k];
  if (in.nRota > 0) { cam[i][std::size_t(in.nRota)] = in.balcao[livre]; nCam[i] = in.nRota + 1; }
  state[i] = NALOJA; visita[i] = INDO; timer[i] = 18.f;
  nav->crowd->requestMoveTarget(ag[i], ref, p);
  return true;
}

void Peds::updateVisita(int i, const RoadGraph &g, const Terrain &ter, float dt) {
  if (visita[i] == DENTRO) {
    if (nCam[i] == 0) { if ((lojaT[i] -= dt) <= 0) { visita[i] = SAINDO; passoCam[i] = 0; } return; } // sem caminho: some lá dentro
    // passoCam: 0..n-1 indo ao ponto k do caminho; n = no balcão; n+1..2n = voltando
    const int n = nCam[i], q = passoCam[i];
    if (q == n) {
      yaw[i] += std::remainder(balcaoYaw[i] - yaw[i], 2 * PI) * std::min(1.f, dt * 6.f); phase[i] += dt;
      if ((lojaT[i] -= dt) <= 0) ++passoCam[i];
      return;
    }
    const int k = q < n ? q : 2 * n - 1 - q; // volta pelos mesmos pontos (o primeiro da volta é o próprio balcão)
    if (k < 0) { visita[i] = SAINDO; passoCam[i] = 0; return; }
    const Vector2 a = cam[i][std::size_t(k)];
    const float vx = a.x - x[i], vz = a.y - z[i], d = std::sqrt(vx * vx + vz * vz), v = std::min(speed[i], 1.15f), m = std::min(1.f, v * dt / (d + 1e-3f));
    x[i] += vx * m; z[i] += vz * m; y[i] = lojaY[i];
    if (d > 0.05f) yaw[i] += std::remainder(std::atan2(vx, vz) - yaw[i], 2 * PI) * std::min(1.f, dt * 8.f);
    passo(i, dt, v);
    if (d < 0.1f && ++passoCam[i] == n) { phase[i] = 0; gesto[i] = i % 3 == 0 ? Multidao::APONTAR : i % 3 == 1 ? Multidao::CONVERSAR : Multidao::ESPERA; }
    return;
  }
  // da calçada ao vão pelos pontos da entrada, sempre de frente para a porta; na saída, os mesmos pontos ao contrário
  const Entrada &e = entrada[i]; const bool entra = visita[i] == ENTRANDO;
  const Vector2 a = e.p[entra ? passoCam[i] : e.n - 1 - passoCam[i]];
  const float vx = a.x - x[i], vz = a.y - z[i], d = std::sqrt(vx * vx + vz * vz), v = std::min(speed[i], 1.3f), k = std::min(1.f, v * dt / (d + 1e-3f));
  x[i] += vx * k; z[i] += vz * k;
  if (d > 0.05f) yaw[i] += std::remainder(std::atan2(vx, vz) - yaw[i], 2 * PI) * std::min(1.f, dt * 8.f);
  passo(i, dt, v);
  // altura: a rampa sobe do chão (a `alcance` m da porta) até o piso, e o patamar é plano; ao lado da rampa, o chão
  const float rx = x[i] - e.px, rz = z[i] - e.pz, lado = std::fabs(rx * e.nz - rz * e.nx), frente = -(rx * e.nx + rz * e.nz);
  const bool naRampa = e.patamar > 0 ? frente < 1.8f : lado < 1.3f;
  const float s = naRampa ? std::clamp((e.alcance - (e.patamar > 0 ? lado : frente)) / (e.alcance - e.patamar), 0.f, 1.f) : 0.f, rua = ter.height(x[i], z[i]) + pisoAlvo[i];
  y[i] += (rua + (lojaY[i] - rua) * s - y[i]) * std::min(1.f, dt * 12.f);
  if (d > 0.12f) return;
  if (passoCam[i] + 1 < e.n) { ++passoCam[i]; return; }
  if (entra) { visita[i] = DENTRO; passoCam[i] = 0; return; }
  state[i] = ANDANDO; // de volta à calçada: segue a rua dali
  float tt; const int ar = g.nearestEdge(x[i], z[i], tt, 30.f);
  if (ar < 0) { act[i] = false; return; }
  edge[i] = ar; dir[i] = frand() < 0.5f ? 1 : -1;
  if (!entrarNaMalha(i, g)) act[i] = false;
}

void Peds::parar(int i, int clipe, float seg, float r, bool quemGuia) {
  if (i < 0 || i >= N || !act[i] || (guiado[i] && !quemGuia) || (state[i] != ANDANDO && state[i] != PARADO)) return;
  if (ocupado(i) && clipe != Multidao::REAGIR && clipe != Multidao::OLHAR && clipe != Multidao::ESPERA) clipe = Multidao::PARADO; // com as mãos cheias não gesticula
  if (state[i] != PARADO || gesto[i] != clipe) phase[i] = 0;
  if (!guiado[i] && !naCalcada(i)) seg = std::min(seg, 1.2f); // no meio da travessia, só um instante
  state[i] = PARADO; gesto[i] = clipe; timer[i] = seg; rumo[i] = r;
  if (ag[i] >= 0 && nav && nav->crowd) nav->crowd->resetMoveTarget(ag[i]);
}

void Peds::assustar(int i, float deX, float deZ, float seg) {
  if (i < 0 || i >= N || !act[i] || state[i] == CAIDO || (state[i] == NALOJA && visita[i] != INDO)) return;
  state[i] = FUGINDO; timer[i] = seg; fogeX[i] = deX; fogeZ[i] = deZ; novaFuga[i] = true;
  if (ag[i] >= 0 && nav && nav->crowd) { ritmo(i, NPC_CONFIG.foge); }
}

void Peds::cair(int i, bool vaiLevantar, float deX, float deZ) {
  pulo[i] = tropeco[i] = 0; fora[i] = frio[i] = false;
  state[i] = CAIDO; levanta[i] = vaiLevantar; timer[i] = vaiLevantar ? TEMPO_TOMBO : ajuste.corpoFica; phase[i] = 0;
  fogeX[i] = deX; fogeZ[i] = deZ;
}

/** O corpo parou: a física solta e fica a pose em que ele está (ou o clipe de deitado, se ainda vai levantar). */
void Peds::assentar(int i) { corpos->soltar(corpo[i]); corpo[i] = -1; frio[i] = !levanta[i]; phase[i] = Multidao::duracao(Multidao::DEITAR); }

void Peds::lancarCorpo(int i, const Terrain &ter, Vector3 vel) {
  Quaternion q[19]; const bool tem = multidao && multidao->poseNaTela(Multidao::ID_PEDESTRE + i, yaw[i], q);
  const Vector3 de{x[i], std::max(y[i], ter.height(x[i], z[i])) + 0.96f, z[i]};
  corpo[i] = corpos ? corpos->lancar(de, vel, tem ? q : nullptr, yaw[i]) : -1;
  if (corpos && corpo[i] < 0) { // todos os corpos em uso: quem caiu há mais tempo assenta onde está e cede o seu
    int velho = -1; for (int k = 0; k < N; ++k) if (k != i && corpo[k] >= 0 && (velho < 0 || phase[k] > phase[velho])) velho = k;
    if (velho >= 0) { float v; corpos->ler(corpo[velho], v); assentar(velho); if (v > 1.f) frio[velho] = false; /* ainda no ar: desce até o chão com o clipe */ corpo[i] = corpos->lancar(de, vel, tem ? q : nullptr, yaw[i]); }
  }
  frio[i] = false; if (corpo[i] >= 0) corpos->pose(corpo[i], osso[i].data(), quadril[i]);
}

void Peds::esbarrar(int i) {
  if (const auto k = std::size_t(i); act[k] && state[k] != CAIDO && state[k] != NALOJA && tropeco[k] <= 0) { tropeco[k] = Multidao::duracao(Multidao::REAGIR); phase[k] = 0; ++tropecos; }
}

void Peds::atropelarAPe(int i, const Terrain &ter, float px, float pz, float vx, float vz) {
  if (i < 0 || !act[i] || state[i] == CAIDO || state[i] == NALOJA) return;
  cair(i, true, px, pz); batX[i] = x[i]; batZ[i] = z[i]; distVoo[i] = 0; ++quedas;
  lancarCorpo(i, ter, {vx * 0.45f, 0.6f, vz * 0.45f}); sairDaMalha(i);
}

bool Peds::contato(int i, float cx, float cz, float cv, const Terrain &ter, Wanted &w, EventBus<> &bus) {
  const float v = std::fabs(cv), rx = x[i] - cx, rz = z[i] - cz, frente = rx * dirX + rz * dirZ, lado = rx * dirZ - rz * dirX;
  if (v < ajuste.tropeca || std::fabs(frente) > carroL + 0.3f || std::fabs(lado) > carroW + 0.3f) return false;
  const float s = lado >= 0 ? 1.f : -1.f;
  // raspão: a lateral do carro só esfrega na pessoa; a força contra ela é quase nada, por mais rápido que ele passe
  const bool raspao = std::fabs(lado) > carroW - 0.05f && std::fabs(frente) < carroL - 0.25f;
  if (raspao || v < ajuste.derruba || emPaz(x[i], z[i])) { // encostão: tropeça e sai do caminho
    if (tropeco[i] > 0) return false;
    tropeco[i] = Multidao::duracao(Multidao::REAGIR); phase[i] = 0; ++tropecos;
    assustar(i, x[i] - dirZ * s * 3.f, z[i] + dirX * s * 3.f, 1.6f); // para o lado mais perto, não para a frente do carro
    bus.push({Ev::Tropecou, v, float(i)});
    return false;
  }
  const bool forte = v >= ajuste.arremessa; const float q = std::max(0.f, v - ajuste.danoCarroDe);
  ferir(i, ajuste.danoCarro * q * q); // forte: espera a ambulância, vivo ou morto
  cair(i, !forte, cx, cz); (forte ? arremessos : quedas)++;
  batX[i] = x[i]; batZ[i] = z[i]; distVoo[i] = 0;
  if (corpos) { // a física leva o corpo: pouco na queda, longe no arremesso
    const float k = forte ? 0.85f : 0.45f, sobe = forte ? std::min(5.f, 1.6f + v * 0.16f) : 0.8f, lat = forte ? 1.4f : 0.6f, vk = std::min(v, 24.f) * k;
    lancarCorpo(i, ter, {dirX * vk + dirZ * s * lat, sobe, dirZ * vk - dirX * s * lat});
    if (corpo[i] < 0) yaw[i] = std::atan2(-dirX, -dirZ); // sem corpo livre: o clipe cai de costas
  }
  w.add(morto[i] ? 2 : 1); bus.push({Ev::Atropelou, v, float(i)});
  return true;
}

void Peds::esquivar(int i, const RoadGraph &g, float cx, float cz, float cv) {
  const float v = std::fabs(cv);
  if (v < 3.f || esquivaCD[i] > 0 || pulo[i] > 0 || state[i] == NALOJA) return;
  const float rx = x[i] - cx, rz = z[i] - cz, frente = rx * dirX + rz * dirZ - carroL, lado = rx * dirZ - rz * dirX;
  if (frente < 0 || frente > v * ajuste.aviso || std::fabs(lado) > carroW + 0.7f) return; // não vem em cima desta pessoa
  esquivaCD[i] = 2.5f; // uma chance por carro
  const float espaco = carroW + 0.75f; // até onde precisa chegar, a partir da linha do carro
  const auto livre = [&](float s) { // o caminho do pulo é calçada ou asfalto (não parede)?
    const float ate = espaco - lado * s;
    for (int k = 1; k <= 3; ++k) {
      const float d = ate * float(k) / 3.f, qx = x[i] + dirZ * s * d, qz = z[i] - dirX * s * d; dtPolyRef ref; float p[3];
      if (!RoadGraph::leito(g.elevacao(qx, qz)) && !nav->ponto(qx, qz, 0.3f, ref, p)) return false;
    }
    return true;
  };
  float s = lado >= 0 ? 1.f : -1.f;
  if (!livre(s)) { s = -s; if (std::fabs(lado) > 0.8f || !livre(s)) return; } // encurralado: não tem para onde pular
  const bool distraido = state[i] == PARADO && gesto[i] != Multidao::ESPERA && gesto[i] != Multidao::OLHAR;
  if (frand() > (distraido ? ajuste.chanceDistraido : ajuste.chancePular)) return;
  lado_[i] = s; pulo[i] = ajuste.tPulo; ++pulos; vPulo_[i] = std::max(2.f, (espaco - lado * s) / ajuste.tPulo);
  dirPX[i] = dirZ * s; dirPZ[i] = -dirX * s; yaw[i] = std::atan2(dirPX[i], dirPZ[i]);
  state[i] = FUGINDO; timer[i] = 3.f; fogeX[i] = cx; fogeZ[i] = cz;
  sairDaMalha(i); fora[i] = true;
}

void Peds::updateFora(int i, const RoadGraph &g, const Terrain &ter, float dt) {
  if (pulo[i] > 0) { x[i] += dirPX[i] * vPulo_[i] * dt; z[i] += dirPZ[i] * vPulo_[i] * dt; timer[i] = 1.f; phase[i] = 0; }
  else if ((timer[i] -= dt) <= 0) { // volta para a calçada
    dtPolyRef ref; float p[3];
    if (!nav->ponto(x[i], z[i], 9.f, ref, p)) { act[i] = fora[i] = false; return; }
    const float dx = p[0] - x[i], dz = p[2] - z[i], d = std::sqrt(dx * dx + dz * dz), v = 2.6f, k = std::min(1.f, v * dt / (d + 1e-3f));
    x[i] += dx * k; z[i] += dz * k;
    if (d > 0.05f) yaw[i] += std::remainder(std::atan2(dx, dz) - yaw[i], 2 * PI) * std::min(1.f, dt * 8.f);
    passo(i, dt, v);
    if (d < 0.12f) { fora[i] = false; state[i] = ANDANDO; return; } // o laço o põe de volta na malha
  }
  if ((quadro + std::uint32_t(i)) % 4u == 0) pisoAlvo[i] = g.elevacao(x[i], z[i]);
  piso[i] += (pisoAlvo[i] - piso[i]) * std::min(1.f, dt * 12.f); y[i] = ter.height(x[i], z[i]) + piso[i];
}

bool Peds::irAte(int i, float px, float pz, int clipe, float seg) {
  if (i < 0 || i >= N || !act[i] || (state[i] != ANDANDO && state[i] != PARADO) || ag[i] < 0 || !nav || !nav->pronta()) return false;
  const float dx = x[i] - px, dz = z[i] - pz, L = std::sqrt(dx * dx + dz * dz) + 1e-3f;
  dtPolyRef ref; float p[3];
  if (!nav->ponto(px + dx / L * 1.1f, pz + dz / L * 1.1f, 9.f, ref, p)) return false;
  state[i] = INDO_A; timer[i] = 14.f; fogeX[i] = px; fogeZ[i] = pz; alvoX[i] = p[0]; alvoZ[i] = p[2]; destClipe[i] = clipe; destSeg[i] = seg;
  ritmo(i, 3.4f);
  nav->crowd->requestMoveTarget(ag[i], ref, p);
  return true;
}

void Peds::updateCaido(int i, const RoadGraph &g, const Terrain &ter, float dt, float dist) {
  phase[i] += dt; timer[i] -= dt;
  if (corpo[i] >= 0) { // a física ainda leva o corpo
    float v; const Vector3 p = corpos->ler(corpo[i], v);
    corpos->pose(corpo[i], osso[i].data(), quadril[i]);
    if ((quadro + std::uint32_t(i)) % 4u == 0) pisoAlvo[i] = g.elevacao(p.x, p.z);
    piso[i] += (pisoAlvo[i] - piso[i]) * std::min(1.f, dt * 8.f); quadril[i].y += piso[i];
    if (multidao) multidao->deitado(multidao->tipo(variante(i)), osso[i].data(), quadril[i], x[i], z[i], yaw[i]); else { x[i] = p.x; z[i] = p.z; }
    y[i] = std::max(p.y, ter.height(p.x, p.z)) + piso[i];
    distVoo[i] = std::hypot(p.x - batX[i], p.z - batZ[i]);
    if ((v < 0.35f && phase[i] > 0.6f) || phase[i] > 6.f) assentar(i);
    else if (levanta[i]) timer[i] = std::max(timer[i], 1.4f); // só levanta depois de parar
  } else if (!naMaca[i] && !frio[i]) { // assenta no piso desenhado (calçada ou asfalto, acima do relevo da física)
    if ((quadro + std::uint32_t(i)) % 8u == 0) pisoAlvo[i] = g.elevacao(x[i], z[i]);
    piso[i] = pisoAlvo[i]; y[i] += (ter.height(x[i], z[i]) + piso[i] - y[i]) * std::min(1.f, dt * 10.f);
  }
  if (!levanta[i]) { // morto ou grave: fica ali; sem ambulância, só some longe e fora da vista
    if (timer[i] <= 0 && dist > 40.f && !socorrido[i] && (dist > 110.f || (x[i] - jx) * vista.x + (z[i] - jz) * vista.z < 0)) act[i] = false;
    return;
  }
  if (timer[i] > -Multidao::duracao(Multidao::LEVANTAR)) return;
  levanta[i] = false; state[i] = ANDANDO; phase[i] = 0; // de pé outra vez: volta para a calçada e corre de quem derrubou
  if (nav && nav->pronta() && ag[i] < 0 && !entrarNaMalha(i, g)) { act[i] = false; return; }
  if (vida[i] <= ajuste.desmaiaAbaixo) vida[i] = 40.f; // acordou do desmaio, fraco
  if (briga[i]) { briga[i] = false; brigar(i); } else assustar(i, fogeX[i], fogeZ[i], 5.f);
}

int Peds::naMira(float px, float pz, float rumoJ, float alcance, float cone) const {
  int b = -1;
  for (int i = 0; i < N; ++i) {
    if (!act[i] || state[i] == CAIDO || state[i] == NALOJA) continue;
    const float dx = x[i] - px, dz = z[i] - pz, d = std::hypot(dx, dz);
    if (d < alcance && dx * std::sin(rumoJ) + dz * std::cos(rumoJ) > cone * d) { alcance = d; b = i; }
  }
  return b;
}

int Peds::golpear(float px, float pz, float rumoJ, int golpe, const Terrain &ter, Wanted &w, EventBus<> &bus) {
  const int b = naMira(px, pz, rumoJ, golpe == 3 ? 1.65f : 1.4f, 0.5f); // o chute alcança mais; 60 graus para cada lado
  if (b < 0 || emPaz(px, pz) || emPaz(x[b], z[b])) return -1;
  const auto q = std::size_t(golpe); const float paraMim = std::atan2(px - x[b], pz - z[b]), sx = std::sin(rumoJ), sz = std::cos(rumoJ);
  const bool primeira = vida[b] >= 100.f, morreu = ferir(b, ajuste.dano[q]);
  const bool apagou = !morreu && golpe != 4 && vida[b] <= ajuste.desmaiaAbaixo && (guiado[b] || frand() < ajuste.chanceDesmaio);
  const bool encara = !guiado[b] && jeito(b) == REVIDA && vida[b] > ajuste.desisteCom;
  bus.push({Ev::Golpe, float(golpe), float(b)});
  if (morreu || apagou || frand() < ajuste.derrubaCom[q]) {
    yaw[b] = paraMim; cair(b, !morreu, px, pz); briga[b] = encara && !apagou;
    if (apagou) { timer[b] = ajuste.tDesmaio; ++desmaios; }
    const float f = golpe == 3 ? 3.2f : golpe == 4 ? 2.6f : 1.6f; batX[b] = x[b]; batZ[b] = z[b]; distVoo[b] = 0;
    lancarCorpo(b, ter, {sx * f, 0.5f, sz * f}); sairDaMalha(b);
    if (morreu || apagou) bus.push({Ev::Derrubou, morreu ? 1.f : 0.f, float(b)});
    w.add(morreu ? 2 : 1);
    return b;
  }
  if (primeira && golpe != 4) w.add(1);
  if (encara) { brigar(b); return b; }
  tropeco[b] = Multidao::duracao(Multidao::REAGIR); if (state[b] != FUGINDO) phase[b] = 0;
  if (!guiado[b] && jeito(b) == IMPLORA && state[b] == ANDANDO) parar(b, Multidao::REAGIR, 2.2f, paraMim); // encolhe-se e pede para parar
  else assustar(b, px, pz, 6.f);
  return b;
}

void Peds::brigar(int i) {
  if (state[i] == CAIDO || state[i] == NALOJA || ag[i] < 0) { assustar(i, jx, jz, 5.f); return; }
  if (state[i] != BRIGANDO) phase[i] = 0;
  state[i] = BRIGANDO; timer[i] = ajuste.tBriga; lento[i] = false;
  ritmo(i, 4.2f);
}

void Peds::updateBriga(int i, float dt, float d, bool dirigindo) {
  if ((timer[i] -= dt) <= 0 || vida[i] < ajuste.desisteCom || d > 24.f || dirigindo) { lento[i] = false; assustar(i, jx, jz, 5.f); return; }
  rumo[i] = std::atan2(jx - x[i], jz - z[i]);
  const bool encostado = d < (lento[i] ? 1.45f : 1.1f);
  if (encostado != lento[i]) { lento[i] = encostado; phase[i] = 0; if (encostado) nav->crowd->resetMoveTarget(ag[i]); }
  if (encostado && !emPaz(jx, jz)) { // um soco que acerta por volta do clipe (1,2 s), com tempo de o jogador sair ou revidar
    constexpr float BATE = 0.66f * 1.2f; const float f = std::fmod(phase[i], 1.2f);
    if (f < BATE && f + dt >= BATE && tropeco[i] <= 0) noJogador += ajuste.socoNoJogador;
  } else if ((quadro + std::uint32_t(i)) % 10u == 0) {
    dtPolyRef ref; float p[3]; if (nav->ponto(jx, jz, 5.f, ref, p)) nav->crowd->requestMoveTarget(ag[i], ref, p);
  }
}

int Peds::perto(float px, float pz, float raio) const {
  int b = -1;
  for (int i = 0; i < N; ++i) {
    if (!act[i] || state[i] == CAIDO || state[i] == FUGINDO || state[i] == NALOJA) continue;
    const float d = std::hypot(x[i] - px, z[i] - pz);
    if (d < raio) { raio = d; b = i; }
  }
  return b;
}

int Peds::clipeAndando(int i) const { return state[i] == INDO_A || state[i] == BRIGANDO ? Multidao::CORRER : state[i] == FUGINDO ? (i % 5 < 2 ? Multidao::FUGIR : Multidao::CORRER) : corredor[i] ? Multidao::CORRER : Multidao::ANDAR; }

void Peds::passo(int i, float dt, float v) {
  lento[i] = state[i] == ANDANDO && v < (lento[i] ? 0.35f : 0.18f);
  const float metros = multidao && multidao->pronto() ? multidao->passada(multidao->tipo(variante(i)), Multidao::Clipe(clipeAndando(i))) : 1.5f;
  phase[i] += lento[i] ? dt * 2 * PI / 4.f : dt * v * 2 * PI / metros;
}

void Peds::desenharUm(int i, int t, int id) const {
  constexpr float INV_2PI = 0.15915494f; // phase anda 2π por passada completa
  if (state[i] == CAIDO && levanta[i] && timer[i] < 0) { multidao->desenhar(t, Multidao::LEVANTAR, -timer[i] / Multidao::duracao(Multidao::LEVANTAR), x[i], y[i], z[i], yaw[i], id); return; }
  if (state[i] == CAIDO && !naMaca[i] && (corpo[i] >= 0 || frio[i])) { multidao->desenharSolto(t, osso[i].data(), quadril[i], x[i], y[i], z[i], yaw[i], id); return; }
  if (state[i] == CAIDO) { multidao->desenhar(t, Multidao::DEITAR, phase[i] / Multidao::duracao(Multidao::DEITAR), x[i], y[i], z[i], yaw[i], id); return; }
  if (pulo[i] > 0) { multidao->desenhar(t, Multidao::PULAR, 1.f - pulo[i] / ajuste.tPulo, x[i], y[i] + std::sin(std::max(0.f, pulo[i] / ajuste.tPulo) * PI) * 0.35f, z[i], yaw[i], id); return; }
  if (fora[i] && timer[i] > 0) { multidao->desenhar(t, Multidao::REAGIR, 1.f - timer[i], x[i], y[i], z[i], yaw[i], id); return; }
  if (tropeco[i] > 0) { multidao->desenhar(t, Multidao::REAGIR, 1.f - tropeco[i] / Multidao::duracao(Multidao::REAGIR), x[i], y[i], z[i], yaw[i], id); return; }
  if (state[i] == BRIGANDO && lento[i]) { multidao->desenhar(t, Multidao::LUTAR, phase[i] / Multidao::duracao(Multidao::LUTAR), x[i], y[i], z[i], yaw[i], id); return; }
  if (state[i] == PARADO || noBalcao(i)) {
    const auto c = Multidao::Clipe(gesto[i]);
    const bool vira = std::fabs(std::remainder(rumo[i] - yaw[i], 2 * PI)) > 0.5f; // dá uns passinhos para virar
    multidao->desenhar(t, vira ? Multidao::VIRAR : c, phase[i] / Multidao::duracao(vira ? Multidao::VIRAR : c), x[i], y[i], z[i], yaw[i], id);
    return;
  }
  if (lento[i]) { multidao->desenhar(t, i % 3 ? Multidao::PARADO : Multidao::OLHAR, phase[i] * INV_2PI, x[i], y[i], z[i], yaw[i], id); return; }
  multidao->desenhar(t, Multidao::Clipe(clipeAndando(i)), phase[i] * INV_2PI, x[i], y[i], z[i], yaw[i], id);
}

void Peds::draw(const Material &mat) const {
  if (multidao && multidao->pronto()) { // pessoas variadas, todas com esqueleto na GPU
    multidao->comecar();
    for (int i = 0; i < N; ++i) {
      if (!act[i] || oculto(i)) continue;
      const int t = multidao->tipo(variante(i)), id = Multidao::ID_PEDESTRE + i;
      const TipoRua *q = acessorios ? tipoDe(i) : nullptr;
      if (q && q->objeto) { multidao->pega = Acessorios::pega(q->objeto); multidao->trabalhando = state[i] == PARADO; }
      desenharUm(i, t, id);
      if (q && q->objeto) { const bool chao = state[i] == CAIDO; acessorios->vestir(*multidao, q->objeto, i, x[i], y[i], z[i], yaw[i], !chao && state[i] != FUGINDO && pulo[i] <= 0 && !fora[i], chao); }
    }
    multidao->fim();
    if (acessorios) acessorios->desenhar();
    return;
  }
  // os mais perto da câmera (de pé) vão para o Nathan: escolha dos k mais perto sem alocar (inserção ordenada)
  int perto[Gente::MAX]; float dPerto[Gente::MAX]; int np = 0;
  if (gente && fog && gente->pronto()) {
    const int lim = gente->vagasLivres() > 2 ? gente->vagasLivres() - 1 : gente->vagasLivres(); // 1 vaga fica para quem tem nome
    for (int i = 0; i < N && lim > 0; ++i) {
      if (!act[i] || state[i] == CAIDO || oculto(i) || !gente->cabe(x[i], z[i], alcance)) continue;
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
