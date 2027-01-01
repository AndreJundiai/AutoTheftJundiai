#include "ai/Peds.hpp"
#include "render/Acessorios.hpp"
#include "render/Multidao.hpp"
#include "map/Terrain.hpp"
#include "raymath.h"
#include "render/MeshData.hpp"
#include "render/Gente.hpp"
#include "ai/NavCalcadas.hpp"
#include "ai/Percepcao.hpp"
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
  p.radius = 0.32f; p.height = 1.8f; p.maxAcceleration = v > 0 ? 6.f : 14.f; // parar é mais curto que arrancar
  p.maxSpeed = v;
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
    ag[i] = -1; ladoCarro[i] = tLado[i] = tParede[i] = desvio[i] = tBloq[i] = tPasso[i] = cercada[i] = 0; calX[i] = NAN; calma[i] = 99;
    x[i] = sx; z[i] = sz; { const RoadGraph::Edge &E = g.edges[std::size_t(e)]; yaw[i] = std::atan2(g.nodes[E.b].x - g.nodes[E.a].x, g.nodes[E.b].z - g.nodes[E.a].z) + (dir[i] > 0 ? 0.f : PI); } piso[i] = pisoAlvo[i] = 0.26f; tipo[i] = -1;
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
      if (!entrarNaMalha(i, g)) { largar(i); continue; }
    }
    y[i] = ter.height(x[i], z[i]) + piso[i]; // já no chão no primeiro quadro
    bool cabe = aVista || !naTela(x[i], y[i], z[i]); // o lugar final (a calçada fica a alguns metros do meio da rua) também precisa estar fora da câmera
    for (int k = 0; k < N && cabe; ++k) cabe = k == i || !act[k] || std::hypot(x[k] - x[i], z[k] - z[i]) > NPC_CONFIG.espacoNascer;
    if (cabe && transito) for (std::size_t k = 0; k < std::size_t(Traffic::N) && cabe; ++k) cabe = !transito->act[k] || std::hypot(transito->x[k] - x[i], transito->z[k] - z[i]) > 3.2f;
    for (int k = 0; k < nObst && cabe; ++k) cabe = std::hypot(obst[k].x - x[i], obst[k].z - z[i]) > 3.2f;
    if (!cabe) { largar(i); continue; }
    return true;
  }
  return false;
}

void Peds::update(RoadGraph &g, const Terrain &ter, Wanted &w, EventBus<> &bus, float dt, float px, float pz, float cx, float cz, float cv, Vector3 camF) {
  if (g.empty()) return;
  rumoDoCarro(cx, cz); vista = camF; jx = px; jz = pz;
  for (int i = 0; i < N; ++i) {
    pulo[i] -= dt; tropeco[i] -= dt; esquivaCD[i] -= dt; balancar(i, dt);
    if (!act[i] && corpo[i] >= 0) { corpos->soltar(corpo[i]); corpo[i] = -1; } // quem sumiu devolve o corpo da física
  }
  if (graphVersion != g.version) { // malha refeita: reencaixa ou some
    graphVersion = g.version;
    for (int i = 0; i < N; ++i) if (act[i] && obra[i] >= 0) edge[i] = 0; else if (act[i]) {
      float tt; const int e = g.nearestEdge(x[i], z[i], tt, 30.f);
      if (e < 0) { if (podeSumir(i)) largar(i); else edge[i] = 0; continue; } // à vista, espera a rua carregar ou o jogador virar
      edge[i] = e; dir[i] = dir[i] > 0 ? 1 : -1; t[i] = tt;
      if (ag[i] >= 0) mirar(i, g);
    }
  }
  if (std::hypot(px - antesX, pz - antesZ) > Traffic::SALTO) enche = Traffic::ENCHE;
  antesX = px; antesZ = pz;
  if ((enche -= dt) > 0) { if (active() >= limite) enche = 0; else spawnT = 0; }
  if ((spawnT -= dt) <= 0 && active() < limite) { spawnT = 0.25f; for (int i = 0; i < N; ++i) if (!act[i]) { spawn(i, g, ter, px, pz, camF, enche > 0); break; } }
  if (peoes && (obraT -= dt) <= 0) { obraT = 0.4f; nascerObra(ter); }
  if (nav && nav->pronta()) { updateNav(g, ter, w, bus, dt, px, pz, cx, cz, cv, camF); return; }
  const bool driving = cv >= 0;
  for (int i = 0; i < N; ++i) {
    if (!act[i]) continue;
    const float d = std::hypot(x[i] - px, z[i] - pz);
    if (d > 140.f && !socorrido[i]) { largar(i); continue; }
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
void Peds::ritmo(int i, float v) { vMax[i] = v; if (ag[i] < 0 || !nav || !nav->crowd) return; const dtCrowdAgentParams prm = paramsPedestre(v, simples[i]); nav->crowd->updateAgentParameters(ag[i], &prm); }

bool Peds::preso(int i, float dt) {
  if (std::hypot(x[i] - refX[i], z[i] - refZ[i]) > 1.5f) { refX[i] = x[i]; refZ[i] = z[i]; semSair[i] = 0; return false; }
  const float antes = semSair[i], P = NPC_CONFIG.preso; semSair[i] += dt;
  // 2 s, 4 s, 8 s, 16 s…: cada rumo tentado ganha o dobro do tempo. A cada 2 s, trocava de ideia antes de dar a volta num carro parado
  for (float q = P; q <= semSair[i]; q *= 2.f) if (antes < q) return true;
  return false;
}

void Peds::sairDaMalha(int i) {
  if (ag[i] >= 0 && nav && nav->crowd && navVer == nav->versao()) nav->crowd->removeAgent(ag[i]); // de malha velha: já foi embora com ela
  ag[i] = -1;
}

/** Calçadas refeitas: os agentes antigos sumiram junto com a multidão velha; todos entram na nova. */
void Peds::novaMalha(const RoadGraph &g) {
  navVer = nav->versao(); agJogador = -1;
  for (int &a : ag) a = -1;
  for (int i = 0; i < N; ++i) if (act[i] && state[i] != CAIDO && !(state[i] == NALOJA && visita[i] != INDO) && !fora[i] && obra[i] < 0 && !entrarNaMalha(i, g)) semCalcada(i);
}

bool Peds::entrarNaMalha(int i, const RoadGraph &g) {
  // quem nascia entre a troca da malha e o quadro seguinte deixava um agente sem dono: um obstáculo invisível na calçada
  if (navVer != nav->versao()) { novaMalha(g); if (ag[i] >= 0) return true; }
  dtPolyRef ref; float p[3];
  if (!nav->ponto(x[i], z[i], 4.f, ref, p)) return false;
  vMax[i] = state[i] == FUGINDO ? NPC_CONFIG.foge : speed[i]; const dtCrowdAgentParams prm = paramsPedestre(vMax[i]);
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
  // A ponta da rua pode não ter calçada (muro, prédio, obra do mapa): aí vale o último trecho dela que tem, depois o sentido contrário e, por fim,
  // qualquer calçada em volta. Antes, sem calçada na ponta, nenhum destino era pedido e a pessoa ficava parada no antigo para sempre.
  const RoadGraph::Edge &E = g.edges[std::size_t(edge[i])];
  dtPolyRef ref; float p[3];
  const auto vai = [&](float ax, float az, float raio) {
    if (!nav->ponto(ax, az, raio, ref, p) || std::hypot(p[0] - x[i], p[2] - z[i]) < CHEGOU + 0.5f) return false;
    nav->crowd->requestMoveTarget(ag[i], ref, p); alvoX[i] = p[0]; alvoZ[i] = p[2]; return true;
  };
  for (int volta = 0; volta < 2; ++volta) {
    const RoadGraph::Node &A = g.nodes[dir[i] > 0 ? E.a : E.b], &B = g.nodes[dir[i] > 0 ? E.b : E.a];
    const float dx = B.x - A.x, dz = B.z - A.z, L = std::sqrt(dx * dx + dz * dz) + 1e-6f;
    const float off = (E.w * 0.5f + CALCADA_MEIO) * float(side[i]) * float(dir[i]); // mesma calçada nos dois sentidos
    const float eu = ((x[i] - A.x) * dx + (z[i] - A.z) * dz) / (L * L); // só para a frente
    for (float u = 1.f; u > 0.15f && (u == 1.f || u > eu); u -= 0.2f) if (vai(A.x + dx * u + dz / L * off, A.z + dz * u - dx / L * off, 5.f)) return;
    dir[i] = -dir[i];
  }
  const float a0 = frand() * 2 * PI;
  for (int k = 0; k < 12; ++k) if (vai(x[i] + std::cos(a0 + float(k) * 2.4f) * (10.f + float(k)), z[i] + std::sin(a0 + float(k) * 2.4f) * (10.f + float(k)), 4.f)) return;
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

int Peds::nascerGuiado(RoadGraph &g, float px, float pz, float chao, int var, float vel) {
  if (!nav || !nav->pronta()) return -1;
  float tt; const int e = g.nearestEdge(px, pz, tt, 40.f);
  int i = -1; for (int k = 0; k < N && i < 0; ++k) if (!act[k]) i = k;
  if (e < 0 || i < 0) return -1;
  act[i] = true; state[i] = ANDANDO; edge[i] = e; dir[i] = side[i] = 1; t[i] = tt; corredor[i] = false; speed[i] = vel; phase[i] = frand() * 6; timer[i] = 0; nascer(i); levanta[i] = false;
  pulo[i] = tropeco[i] = esquivaCD[i] = 0; fora[i] = socorrido[i] = naMaca[i] = simples[i] = novaFuga[i] = false; semSair[i] = medo[i] = acum[i] = 0;
  x[i] = guiaX[i] = px; z[i] = guiaZ[i] = pz; yaw[i] = 0; ag[i] = -1; piso[i] = pisoAlvo[i] = 0.26f; y[i] = chao + piso[i]; // sem isto, um quadro na altura de quem usou a vaga antes: debaixo do chão ou no ar
  guiado[i] = true; chegouGuia[i] = false; varFixa[i] = var; tipo[i] = -1;
  if (!entrarNaMalha(i, g)) { largar(i); guiado[i] = false; varFixa[i] = -1; return -1; }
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
  if (navVer != nav->versao()) novaMalha(g);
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
    if (d > 140.f && !socorrido[i]) { largar(i); continue; }
    if (d > ajuste.somem && !guiado[i] && obra[i] < 0 && !socorrido[i] && state[i] == ANDANDO && (x[i] - px) * camF.x + (z[i] - pz) * camF.z < 0 && podeSumir(i)) { largar(i); continue; } // ficou para trás: volta a nascer perto
    if (state[i] == CAIDO) { updateCaido(i, g, ter, dt, d); continue; }
    if (state[i] == NALOJA && visita[i] != INDO) { updateVisita(i, g, ter, dt); continue; } // passando pela porta ou lá dentro
    if (obra[i] >= 0) { if (!(driving && contato(i, cx, cz, cv, ter, w, bus))) updateObra(i, dt, driving, cx, cz, cv); continue; } // trabalhador da pedreira
    if (ag[i] < 0 && !fora[i] && !entrarNaMalha(i, g)) { semCalcada(i); if (!act[i]) continue; }
    const float dc = std::hypot(x[i] - cx, z[i] - cz);
    if (driving && contato(i, cx, cz, cv, ter, w, bus)) { sairDaMalha(i); continue; } // foi ao chão: sai da multidão
    if (!fora[i] && pulo[i] <= 0 && contatoTransito(i, ter, w, bus)) { sairDaMalha(i); continue; }
    if (driving && dc < 24.f) esquivar(i, g, cx, cz, cv);
    if (transito && !fora[i] && d < C.medio && (transitoVez + i) % 4 == 0) { // carro solto pela batida, viatura e ambulância em alta: também se pula da frente
      const float dx0 = dirX, dz0 = dirZ, cl = carroL, cw = carroW;
      for (std::size_t k = 0; k < std::size_t(Traffic::N) && !fora[i]; ++k) if (transito->act[k] && transito->speed[k] > 6.f && (transito->fis[k] == Traffic::SOLTO || transito->fuga[k] || (transito->cop[k] && transito->alerta)) && std::fabs(transito->x[k] - x[i]) + std::fabs(transito->z[k] - z[i]) < 26.f) {
        const CarSpec &s = carSpec(transito->type[k]); dirX = std::sin(transito->yaw[k]); dirZ = std::cos(transito->yaw[k]); carroL = s.halfL; carroW = s.halfW; esquivar(i, g, transito->x[k], transito->z[k], transito->speed[k]);
      }
      dirX = dx0; dirZ = dz0; carroL = cl; carroW = cw;
    }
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
      const int vez = 1 + int(std::log2(semSair[i] / C.preso) + 0.01f); ++reRotas;
      if (semSair[i] > C.desiste && !guiado[i] && podeSumir(i)) { largar(i); semSair[i] = 0; continue; }
      if (vez % 2 == 0) dir[i] = -dir[i]; else if (vez > 1) side[i] = -side[i]; // passa pelos quatro rumos possíveis
      ladoCarro[i] = -ladoCarro[i]; // contornava um carro pelo lado sem saída: tenta o outro
      mirar(i, g);
    }
    const dtCrowdAgent *a = cr.getAgent(ag[i]);
    if (std::hypot(x[i] - alvoX[i], z[i] - alvoZ[i]) < CHEGOU || (a && a->targetState == DT_CROWDAGENT_TARGET_FAILED)) proximaAresta(i, g);
  }
  for (int i = 0; i < N; ++i) if (act[i] && ag[i] >= 0) { // quem para, para mesmo: sem isto a separação da multidão o empurrava parado
    const float v = state[i] == PARADO || (state[i] == BRIGANDO && lento[i]) ? 0.f : state[i] == FUGINDO ? C.foge : state[i] == INDO_A ? 3.4f : state[i] == BRIGANDO ? 4.2f : speed[i];
    if (v != vMax[i]) ritmo(i, v);
  }
  cr.update(dt, nullptr);
  ++quadro; ++transitoVez;
  // resultado: posição, rumo e passada
  for (int i = 0; i < N; ++i) {
    if (!act[i] || ag[i] < 0) continue;
    const dtCrowdAgent *a = cr.getAgent(ag[i]);
    const float ax = x[i], az = z[i]; x[i] = a->npos[0]; z[i] = a->npos[2];
    if (vMax[i] == 0 && a->vel[0] == 0 && a->vel[2] == 0 && (x[i] != ax || z[i] != az)) { // parado não é empurrado por quem passa (escorregava sem mexer os pés); só cede se estão mesmo um dentro do outro
      const float cede = a->nneis && a->neis[0].dist < 0.16f ? 0.5f : 0.f;
      nav->levar(ag[i], ax + (x[i] - ax) * cede, az + (z[i] - az) * cede); x[i] = a->npos[0]; z[i] = a->npos[2];
    }
    contornar(i, dt, ax, az, g);
    if (ag[i] < 0) continue; // saiu da malha
    const float andX = (x[i] - ax) / std::max(dt, 1e-3f), andZ = (z[i] - az) / std::max(dt, 1e-3f); // por onde ele andou de verdade (o desvio muda o rumo pedido pela multidão)
    if (state[i] == PARADO || (state[i] == BRIGANDO && lento[i])) { // vira para quem está falando e toca o gesto no tempo certo
      float dy = rumo[i] - yaw[i];
      while (dy > PI) dy -= 2 * PI;
      while (dy < -PI) dy += 2 * PI;
      yaw[i] += dy * std::min(1.f, dt * 6.f);
      phase[i] += dt;
      if ((quadro + std::uint32_t(i)) % 16u == 0) pisoAlvo[i] = g.elevacaoRodas(ter, x[i], z[i]); // parou no meio de um passo: o pé termina de assentar
      piso[i] += (pisoAlvo[i] - piso[i]) * std::min(1.f, dt * 10.f);
      if (!simples[i] || (quadro + std::uint32_t(i)) % 4u == 0) y[i] = ter.height(x[i], z[i]) + piso[i];
      continue;
    }
    const float v = std::min(8.f, std::sqrt(andX * andX + andZ * andZ));
    if (v > 0.3f) { // vira suave para onde anda
      float dy = std::atan2(andX, andZ) - yaw[i];
      while (dy > PI) dy -= 2 * PI;
      while (dy < -PI) dy += 2 * PI;
      yaw[i] += dy * std::min(1.f, dt * std::clamp((v - 0.25f) * 4.f, 0.2f, 1.f) * (tLado[i] > 0.7f ? 13.f : std::fabs(dy) > 1.4f ? 24.f : state[i] == FUGINDO ? 14.f : 8.f)); // meia-volta: rápida, para não andar de costas
    }
    passo(i, dt, v);
    if (pisoAlvo[i] != 0.f && pisoAlvo[i] != 0.26f && (quadro + std::uint32_t(i)) % 2u == 0) pisoAlvo[i] = g.elevacaoRodas(ter, x[i], z[i]); // no asfalto, a altura da placa desenhada muda a cada passo
    if ((quadro + std::uint32_t(i)) % 8u == 0) { // meio-fio: confere de vez em quando
      pisoAlvo[i] = g.elevacaoRodas(ter, x[i], z[i]);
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
  if (ar < 0) { semCalcada(i); return; }
  edge[i] = ar; dir[i] = frand() < 0.5f ? 1 : -1;
  if (!entrarNaMalha(i, g)) semCalcada(i);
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
  if (state[i] != FUGINDO && calma[i] < NPC_CONFIG.sustoSeguido) seg = std::max(seg, NPC_CONFIG.sustoSeguido);
  calma[i] = 0; timer[i] = state[i] == FUGINDO ? std::max(seg, timer[i]) : seg; state[i] = FUGINDO; fogeX[i] = deX; fogeZ[i] = deZ; novaFuga[i] = true;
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
  const Vector3 de{x[i], std::max(y[i], chao(i, ter, x[i], z[i])) + 0.96f, z[i]};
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

void Peds::encostar(int i, float px, float pz, float vx, float vz) {
  const auto k = std::size_t(i); if (i < 0 || !act[k] || state[k] == CAIDO || state[k] == NALOJA) return;
  const float dx = x[k] - px, dz = z[k] - pz, d = std::hypot(dx, dz) + 1e-3f, f = std::clamp((vx * dx + vz * dz) / d, 0.4f, 5.f); // só a parte da velocidade que vai contra a pessoa
  vBalX[k] = dx / d * f * 0.55f; vBalZ[k] = dz / d * f * 0.55f;
  const float dir = std::sin(yaw[k]) * dz - std::cos(yaw[k]) * dx; vBalG[k] = (dir > 0 ? -1.f : 1.f) * f * 0.7f; // o ombro do lado do toque vai para trás
}

void Peds::balancar(int i, float dt) { // mola amortecida: sai do lugar e volta em meio segundo
  const auto k = std::size_t(i); const float h = std::min(dt, 0.033f);
  const auto mola = [h](float &p, float &v) { v += (-60.f * p - 11.f * v) * h; p += v * h; };
  mola(balX[k], vBalX[k]); mola(balZ[k], vBalZ[k]); mola(balG[k], vBalG[k]);
}

int Peds::expulsar(const RoadGraph &g, const Terrain &ter, float px, float pz, float vx, float vz, float yw, int var, AoSair como, Vector3 ladrao) {
  int i = -1; float melhor = 25.f;
  for (int k = 0; k < N && i < 0; ++k) if (!act[k]) i = k;
  if (i < 0) for (int k = 0; k < N; ++k) if (!guiado[k] && obra[k] < 0 && !socorrido[k] && state[k] == ANDANDO && podeSumir(k)) if (const float d = std::hypot(x[k] - px, z[k] - pz); d > melhor) { melhor = d; i = k; }
  if (i < 0) return -1;
  if (act[i]) largar(i);
  float tt; const int e = g.nearestEdge(px, pz, tt, 60.f); if (e < 0) return -1;
  act[i] = true; state[i] = ANDANDO; edge[i] = e; dir[i] = side[i] = 1; t[i] = tt; corredor[i] = guiado[i] = simples[i] = novaFuga[i] = socorrido[i] = naMaca[i] = lento[i] = briga[i] = false; tipo[i] = -1; varFixa[i] = var;
  speed[i] = NPC_CONFIG.andaMin + frand() * NPC_CONFIG.andaVar; phase[i] = timer[i] = pulo[i] = tropeco[i] = esquivaCD[i] = acum[i] = medo[i] = semSair[i] = 0; refX[i] = 1e9f; calma[i] = 0; ag[i] = -1; nascer(i);
  x[i] = px; z[i] = pz; yaw[i] = yw; piso[i] = pisoAlvo[i] = g.elevacaoRodas(ter, px, pz); y[i] = ter.height(px, pz) + piso[i];
  if (acessorios) acessorios->esquecer(i);
  ++expulsos; ultExpulso = i; const Jeito j = jeito(i);
  if (como == CORRE || (como == CONFORME && (j == FOGE || j == PEDE_AJUDA))) { esbarrar(i); assustar(i, ladrao.x, ladrao.z, 9.f); return i; } // sai tropeçando e corre
  cair(i, true, px - vx, pz - vz); briga[i] = j == REVIDA; batX[i] = px; batZ[i] = pz; distVoo[i] = 0;
  lancarCorpo(i, ter, {vx, 0.3f, vz});
  return i;
}

void Peds::atropelarAPe(int i, const Terrain &ter, float px, float pz, float vx, float vz) {
  if (i < 0 || !act[i] || state[i] == CAIDO || state[i] == NALOJA) return;
  cair(i, true, px, pz); batX[i] = x[i]; batZ[i] = z[i]; distVoo[i] = 0; ++quedas;
  lancarCorpo(i, ter, {vx * 0.45f, 0.6f, vz * 0.45f}); sairDaMalha(i);
}

bool Peds::contato(int i, float cx, float cz, float cv, const Terrain &ter, Wanted &w, EventBus<> &bus) {
  const float v = std::fabs(cv), rx = x[i] - cx, rz = z[i] - cz, frente = rx * dirX + rz * dirZ, lado = rx * dirZ - rz * dirX;
  if (v < ajuste.tropeca || std::fabs(frente) > carroL + 0.3f || std::fabs(lado) > carroW + 0.3f) return false;
  return bater(i, v, frente, lado, cx, cz, carroL, carroW, true, ter, w, bus);
}

bool Peds::contatoTransito(int i, const Terrain &ter, Wanted &w, EventBus<> &bus) {
  if (!transito || state[i] == NALOJA) return false;
  const int k = transito->atinge(x[i], z[i], 0.2f, ajuste.tropeca); if (k < 0) return false;
  const auto q = std::size_t(k); const CarSpec &s = carSpec(transito->type[q]); const float dx0 = dirX, dz0 = dirZ;
  { // a lataria empurra: ninguém fica por dentro do carro que passa
    const float fx = std::sin(transito->yaw[q]), fz = std::cos(transito->yaw[q]), rx = x[i] - transito->x[q], rz = z[i] - transito->z[q], lado = rx * fz - rz * fx, entra = s.halfW + 0.22f - std::fabs(lado), sg = lado >= 0 ? 1.f : -1.f, m = std::min(entra, 0.12f);
    if (entra > 0) { const float nx = x[i] + fz * sg * m, nz = z[i] - fx * sg * m; if (ag[i] >= 0 && nav && nav->crowd) { nav->levar(ag[i], nx, nz); const dtCrowdAgent *a = nav->crowd->getAgent(ag[i]); x[i] = a->npos[0]; z[i] = a->npos[2]; } else { x[i] = nx; z[i] = nz; } }
    if (tropeco[i] > 0 && (transito->speed[q] < ajuste.derruba || entra < ajuste.raspao + 0.2f)) return false; // já está tropeçando de lado; se o carro veio mesmo por cima, cai
  }
  dirX = std::sin(transito->yaw[q]); dirZ = std::cos(transito->yaw[q]);
  const float rx = x[i] - transito->x[q], rz = z[i] - transito->z[q];
  const bool caiu = bater(i, transito->speed[q], rx * dirX + rz * dirZ, rx * dirZ - rz * dirX, transito->x[q], transito->z[q], s.halfL, s.halfW, false, ter, w, bus);
  dirX = dx0; dirZ = dz0; return caiu;
}

int Peds::abalar(const Physics &phys, const Terrain &ter, Vector3 c, float raio, float forca, float dano, bool jogador, Wanted &w, EventBus<> &bus) {
  int n = 0; bool crime = false, matou = false;
  for (int i = 0; i < N; ++i) {
    if (!act[i] || state[i] == NALOJA || state[i] == CAIDO) continue;
    const float dx = x[i] - c.x, dz = z[i] - c.z, d = std::hypot(dx, dz); if (d > raio * 2.5f || std::fabs(y[i] - c.y) > 5.f) continue;
    const float k = 1.f - d / raio; if (k < 0.12f || guiado[i] || emPaz(x[i], z[i]) || !Percepcao::livre(phys, {c.x, c.y + 0.4f, c.z}, {x[i], y[i] + 1.1f, z[i]})) { assustar(i, c.x, c.z, 7.f); continue; }
    ferir(i, dano * k * k); const bool leve = k < 0.45f; cair(i, leve, c.x, c.z); batX[i] = x[i]; batZ[i] = z[i]; distVoo[i] = 0; ++n; crime = true; matou |= morto[i];
    const float v = forca * (0.3f + 0.7f * k), q = v / std::max(d, 0.4f); lancarCorpo(i, ter, {dx * q, std::min(5.f, 1.4f + v * 0.35f), dz * q}); sairDaMalha(i);
    bus.push({Ev::AtropeloRua, v, float(i)}); // mesma cena de socorro: alguém ajuda e a ambulância vem
  }
  if (jogador && crime) w.add(matou ? 2 : 1);
  return n;
}

bool Peds::bater(int i, float v, float frente, float lado, float cx, float cz, float meioL, float meioW, bool jogador, const Terrain &ter, Wanted &w, EventBus<> &bus) {
  const float s = lado >= 0 ? 1.f : -1.f;
  // raspão: a lateral do carro só esfrega na pessoa; a força contra ela é quase nada, por mais rápido que ele passe
  const bool raspao = std::fabs(lado) > meioW - (std::fabs(frente) < meioL - 0.25f ? 0.05f : ajuste.raspao);
  if (raspao || v < ajuste.derruba || emPaz(x[i], z[i])) { // encostão: tropeça e sai do caminho
    if (tropeco[i] > 0) return false;
    tropeco[i] = Multidao::duracao(Multidao::REAGIR); phase[i] = 0; ++tropecos;
    assustar(i, x[i] - dirZ * s * 3.f, z[i] + dirX * s * 3.f, 1.6f); // para o lado mais perto, não para a frente do carro
    bus.push({Ev::Tropecou, v, float(i)});
    return false;
  }
  const bool forte = v >= ajuste.arremessa; const float q = std::max(0.f, v - ajuste.danoCarroDe);
  ferir(i, ajuste.danoCarro * q * q); // forte: espera a ambulância, vivo ou morto
  cair(i, !forte, cx, cz); if (jogador) (forte ? arremessos : quedas)++; else ++atropelosRua;
  batX[i] = x[i]; batZ[i] = z[i]; distVoo[i] = 0;
  if (corpos) { // a física leva o corpo: pouco na queda, longe no arremesso
    const float k = forte ? 0.85f : 0.45f, sobe = forte ? std::min(5.f, 1.6f + v * 0.16f) : 0.8f, lat = forte ? 1.4f : 0.6f, vk = std::min(v, 24.f) * k;
    lancarCorpo(i, ter, {dirX * vk + dirZ * s * lat, sobe, dirZ * vk - dirX * s * lat});
    if (corpo[i] < 0) yaw[i] = std::atan2(-dirX, -dirZ); // sem corpo livre: o clipe cai de costas
  }
  if (jogador) w.add(morto[i] ? 2 : 1); // o crime é do jogador só se era ele quem dirigia
  bus.push({jogador ? Ev::Atropelou : Ev::AtropeloRua, v, float(i)});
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

/** Fora da malha, a caminho de (px, pz): não atravessa carro devagar ou parado, dá a volta nele rente à lataria. */
void Peds::rodearCarros(int i, float px, float pz, float v, float dt) {
  if (!transito || tBloq[i] > 5.f) return; // presa entre carros há tempo demais: passa, para não ficar ali para sempre
  tLado[i] -= dt; bool encosta = false;
  for (std::size_t k = 0; k < std::size_t(Traffic::N); ++k) {
    if (!transito->act[k] || transito->speed[k] >= NPC_CONFIG.corpo.derruba || std::fabs(transito->x[k] - x[i]) + std::fabs(transito->z[k] - z[i]) > 12.f) continue;
    const Caixa2D c = transito->caixa(int(k)); const float L = c.hl + 0.3f, W = c.hw + 0.3f, vx = x[i] - c.x, vz = z[i] - c.z, a = vx * c.fx + vz * c.fz, b = vz * c.fx - vx * c.fz; // a: para a frente do carro; b: para a direita
    const float fa = L - std::fabs(a), fb = W - std::fabs(b); if (fa <= 0 || fb <= 0) continue;
    encosta = true; const float ta = (px - c.x) * c.fx + (pz - c.z) * c.fz, tb = (pz - c.z) * c.fx - (px - c.x) * c.fz, sai = 2.f * v * dt; float da = 0, db = 0;
    if (fb <= fa) { // na lateral: afasta e, se o destino está do outro lado, segue até a ponta mais perto
      db = std::copysign(std::min(sai, fb), b);
      if (tb * b < 0) { if (tLado[i] <= 0) ladoCarro[i] = std::copysign(1.f, std::fabs(ta) > c.hl ? ta : a); tLado[i] = 1.f; da = ladoCarro[i] * v * dt; }
    } else { // na frente ou atrás: afasta e passa pelo lado
      da = std::copysign(std::min(sai, fa), a);
      if (ta * a < 0) { if (tLado[i] <= 0) ladoCarro[i] = std::copysign(1.f, std::fabs(tb) > c.hw ? tb : b); tLado[i] = 1.f; db = ladoCarro[i] * v * dt; }
    }
    const float mx = c.fx * da - c.fz * db, mz = c.fz * da + c.fx * db, m = std::sqrt(mx * mx + mz * mz) + 1e-4f, h = y[i] + 0.9f;
    if (fisica && !Percepcao::livre(*fisica, {x[i], h, z[i]}, {x[i] + mx / m * 0.35f, h, z[i] + mz / m * 0.35f})) { ladoCarro[i] = -ladoCarro[i]; continue; } // parede deste lado: tenta o outro
    x[i] += mx; z[i] += mz;
  }
  tBloq[i] = encosta ? tBloq[i] + dt : std::max(0.f, tBloq[i] - dt * 0.5f);
}

void Peds::updateFora(int i, const RoadGraph &g, const Terrain &ter, float dt) {
  if (pulo[i] > 0 && fisica && !Percepcao::livre(*fisica, {x[i], y[i] + 0.9f, z[i]}, {x[i] + dirPX[i] * (vPulo_[i] * dt + 0.35f), y[i] + 0.9f, z[i] + dirPZ[i] * (vPulo_[i] * dt + 0.35f)})) vPulo_[i] = 0; // o pulo para na parede
  if (pulo[i] > 0) { x[i] += dirPX[i] * vPulo_[i] * dt; z[i] += dirPZ[i] * vPulo_[i] * dt; timer[i] = 1.f; phase[i] = 0; }
  else if ((timer[i] = std::min(timer[i], 1.f) - dt) <= 0) { // volta para a calçada (no máximo 1 s parado fora dela, mesmo assustado)
    dtPolyRef ref; float p[3];
    if (!nav->ponto(x[i], z[i], 9.f, ref, p) && !nav->ponto(x[i], z[i], 30.f, ref, p)) { // nenhuma calçada perto: espera parado até poder sair de cena
      if (podeSumir(i)) largar(i); else { lento[i] = true; phase[i] += dt; y[i] = ter.height(x[i], z[i]) + g.elevacaoRodas(ter, x[i], z[i]); state[i] = ANDANDO; }
      return;
    }
    if (fisica) { // parede entre ela e a calçada mais perto (atravessava): vai para o ponto livre mais perto em volta
      const float h = y[i] + 0.9f; const auto livre = [&](const float *q) { return Percepcao::livre(*fisica, {x[i], h, z[i]}, {q[0], h, q[2]}); };
      if (std::hypot(p[0] - x[i], p[2] - z[i]) > 0.12f && !livre(p)) {
        float melhor = 1e9f;
        for (int k = 0; k < 24; ++k) {
          const float a = float(k % 8) * PI * 0.25f, r = 4.f * float(1 + k / 8); float q[3]; dtPolyRef r2;
          if (!nav->ponto(x[i] + std::cos(a) * r, z[i] + std::sin(a) * r, 3.f, r2, q)) continue;
          if (const float dq = std::hypot(q[0] - x[i], q[2] - z[i]); dq < melhor && livre(q)) { melhor = dq; p[0] = q[0]; p[1] = q[1]; p[2] = q[2]; }
        }
        if (melhor > 1e8f && podeSumir(i)) { largar(i); return; } // cercada e fora de vista
      }
    }
    if (!std::isnan(calX[i])) { p[0] = calX[i]; p[2] = calZ[i]; } // a faixa também é da malha: sem isto ela "chegava" no meio da rua
    const float dx = p[0] - x[i], dz = p[2] - z[i], d = std::sqrt(dx * dx + dz * dz), v = 2.6f, k = std::min(1.f, v * dt / (d + 1e-3f));
    x[i] += dx * k; z[i] += dz * k; rodearCarros(i, p[0], p[2], v, dt);
    if (d > 0.05f) yaw[i] += std::remainder(std::atan2(dx, dz) - yaw[i], 2 * PI) * std::min(1.f, dt * 8.f);
    passo(i, dt, v);
    if (d < 0.12f) { fora[i] = false; tBloq[i] = 0; calX[i] = NAN; if (state[i] != FUGINDO || timer[i] <= 0) state[i] = ANDANDO; return; } // o laço o põe de volta na malha
  }
  if ((quadro + std::uint32_t(i)) % 4u == 0) pisoAlvo[i] = g.elevacaoRodas(ter, x[i], z[i]);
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
    if ((quadro + std::uint32_t(i)) % 4u == 0) pisoAlvo[i] = g.elevacaoRodas(ter, p.x, p.z);
    piso[i] += (pisoAlvo[i] - piso[i]) * std::min(1.f, dt * 8.f); quadril[i].y += piso[i];
    if (multidao) multidao->deitado(multidao->tipo(variante(i)), osso[i].data(), quadril[i], x[i], z[i], yaw[i]); else { x[i] = p.x; z[i] = p.z; }
    y[i] = std::max(p.y, obra[i] >= 0 ? -1e9f : ter.height(p.x, p.z)) + piso[i];
    distVoo[i] = std::hypot(p.x - batX[i], p.z - batZ[i]);
    if ((v < 0.35f && phase[i] > 0.6f) || phase[i] > 6.f) assentar(i);
    else if (levanta[i]) timer[i] = std::max(timer[i], 1.4f); // só levanta depois de parar
  } else if (!naMaca[i] && !frio[i]) { // assenta no piso desenhado (calçada ou asfalto, acima do relevo da física)
    if ((quadro + std::uint32_t(i)) % 8u == 0) pisoAlvo[i] = g.elevacaoRodas(ter, x[i], z[i]);
    piso[i] = pisoAlvo[i]; y[i] += (chao(i, ter, x[i], z[i]) + piso[i] - y[i]) * std::min(1.f, dt * 10.f);
  }
  if (!levanta[i]) { // morto ou grave: fica ali; sem ambulância, só some longe e fora da vista
    if (timer[i] <= 0 && dist > 40.f && !socorrido[i] && (dist > 110.f || !naTela(x[i], y[i], z[i]))) largar(i);
    return;
  }
  if (timer[i] > -Multidao::duracao(Multidao::LEVANTAR)) return;
  levanta[i] = false; state[i] = ANDANDO; phase[i] = 0; // de pé outra vez: volta para a calçada e corre de quem derrubou
  if (obra[i] < 0 && nav && nav->pronta() && ag[i] < 0 && !entrarNaMalha(i, g)) { semCalcada(i); briga[i] = false; return; }
  if (vida[i] <= ajuste.desmaiaAbaixo) vida[i] = 40.f; // acordou do desmaio, fraco
  if (briga[i]) { briga[i] = false; brigar(i); } else assustar(i, fogeX[i], fogeZ[i], 5.f);
}

// ---------------------------------------------------------------------------------------------------------------
// Trabalhadores da pedreira: o caminho é de ai/Peoes; vida, queda, medo e desenho são os de todo mundo.
// ---------------------------------------------------------------------------------------------------------------
float Peds::chao(int i, const Terrain &ter, float px, float pz) const { return obra[i] >= 0 && peoes && peoes->cobre(px, pz) ? peoes->altura(px, pz) : ter.height(px, pz); }

void Peds::nascerObra(const Terrain &) {
  const NpcConfig::Obra &O = NPC_CONFIG.obra; if (!peoes->pronto() || !tipos) return;
  int t = -1; for (int k = 0; k < tipos->n() && t < 0; ++k) if ((*tipos)[k].id == "pedreiro") t = k;
  if (t < 0 || !(*tipos)[t].naHora(hora) || !(*tipos)[t].nModelos) return;
  std::array<bool, Peoes::MAX> usado{}; int vagas = std::min(O.quantos, Peoes::MAX), livre = -1, i = -1;
  for (int k = 0; k < N; ++k) if (!act[k]) i = i < 0 ? k : i; else if (obra[k] >= 0) { usado[std::size_t(obra[k])] = true; --vagas; }
  for (int k = 0; k < Peoes::MAX && livre < 0; ++k) if (!usado[std::size_t(k)]) livre = k;
  float px, pz; if (vagas <= 0 || i < 0 || livre < 0 || !peoes->lugar(px, pz)) return;
  const float py = peoes->altura(px, pz), d = std::hypot(px - jx, pz - jz); if (d > 120.f || d < 14.f || (d < O.nasceVisivel && naTela(px, py, pz))) return;
  for (int k = 0; k < N; ++k) if (act[k] && std::hypot(x[k] - px, z[k] - pz) < 5.f) return;
  const TipoRua &q = (*tipos)[t];
  act[i] = true; state[i] = ANDANDO; edge[i] = 0; dir[i] = side[i] = 1; this->t[i] = 0; corredor[i] = guiado[i] = levanta[i] = briga[i] = lento[i] = simples[i] = novaFuga[i] = fora[i] = socorrido[i] = naMaca[i] = frio[i] = false; nascer(i);
  speed[i] = q.vMin + frand() * (q.vMax - q.vMin); phase[i] = frand() * 6; timer[i] = pulo[i] = tropeco[i] = esquivaCD[i] = acum[i] = medo[i] = semSair[i] = 0; refX[i] = 1e9f; calma[i] = 99; ag[i] = -1; piso[i] = pisoAlvo[i] = 0;
  x[i] = px; z[i] = pz; y[i] = py; yaw[i] = frand() * 2 * PI; tipo[i] = t; varFixa[i] = Multidao::FIXO + q.modelos[0]; obra[i] = std::int8_t(livre); peoes->largar(livre);
  if (acessorios) acessorios->esquecer(i);
}

void Peds::perigo(Vector3 c, float raio) { for (int i = 0; i < N; ++i) if (act[i] && obra[i] >= 0 && state[i] != FUGINDO && std::hypot(x[i] - c.x, z[i] - c.z) < raio) assustar(i, c.x, c.z, 5.f); }

void Peds::updateObra(int i, float dt, bool dirigindo, float cx, float cz, float cv) {
  const NpcConfig &C = NPC_CONFIG; const int s = obra[i]; const TipoRua *q = tipoDe(i);
  if (!peoes || !peoes->pronto() || (q && !q->naHora(hora))) { if (!peoes || podeSumir(i)) { largar(i); return; } if (!peoes->pronto()) return; }
  if (dirigindo && std::fabs(cv) > 3.f && state[i] != FUGINDO && std::hypot(x[i] - cx, z[i] - cz) < C.obra.medoCarro) assustar(i, cx, cz, 3.f);
  if (novaFuga[i]) { novaFuga[i] = false; peoes->largar(s); }
  if (state[i] == FUGINDO && (timer[i] -= dt) <= 0) state[i] = ANDANDO;
  if (state[i] != FUGINDO && state[i] != PARADO) state[i] = ANDANDO; // não vai a lojas nem persegue ninguém
  const float ax = x[i], az = z[i]; const bool foge = state[i] == FUGINDO;
  if (tropeco[i] <= 0) {
    if (state[i] == PARADO) { yaw[i] += std::remainder(rumo[i] - yaw[i], 2 * PI) * std::min(1.f, dt * 6.f); phase[i] += dt; if ((timer[i] -= dt) <= 0) { state[i] = ANDANDO; phase[i] = 0; } }
    else if (!peoes->andando(s)) { if (!foge || std::hypot(x[i] - fogeX[i], z[i] - fogeZ[i]) < C.obra.longe) peoes->destino(s, x[i], z[i], foge, fogeX[i], fogeZ[i]); passo(i, dt, 0); }
    else {
      const bool chegou = peoes->andar(s, x[i], z[i], dt, foge ? C.foge : speed[i]); const float vx = x[i] - ax, vz = z[i] - az, v = std::sqrt(vx * vx + vz * vz) / std::max(dt, 1e-3f);
      if (v > 0.2f) yaw[i] += std::remainder(std::atan2(vx, vz) - yaw[i], 2 * PI) * std::min(1.f, dt * (foge ? 14.f : 8.f));
      passo(i, dt, v);
      if (chegou && !foge) { // chegou ao serviço: olha a rocha, mede, aponta
        constexpr int G[4] = {Multidao::AGACHAR, Multidao::OLHAR, Multidao::APONTAR, Multidao::ESPERA};
        state[i] = PARADO; gesto[i] = G[int(frand() * 4) & 3]; timer[i] = q ? q->paraMin + frand() * (q->paraMax - q->paraMin) : 5.f; rumo[i] = yaw[i]; phase[i] = 0;
      }
    }
  }
  const float alvo = peoes->altura(x[i], z[i]); y[i] += std::clamp(alvo - y[i], -7.f * dt, 5.f * dt); // o chão que some debaixo dele: desce rápido, sem teletransporte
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
  const bool primeira = vida[b] >= 100.f, morreu = ferir(b, ajuste.dano[q] * forcaJogador);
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

bool Peds::naTela(float px, float py, float pz) const {
  const float dx = px - olho.x, dz = pz - olho.z, d = std::sqrt(dx * dx + dz * dz);
  if (d > 100.f || dx * vista.x + dz * vista.z < 0.2f * d) return false;
  return !fisica || Percepcao::livre(*fisica, olho, {px, py + 1.3f, pz}) || Percepcao::livre(*fisica, olho, {px, py + 1.75f, pz});
}

bool Peds::podeSumir(int i) const {
  const float d = std::hypot(x[i] - olho.x, z[i] - olho.z);
  return d > NPC_CONFIG.someSempre || (d > NPC_CONFIG.somePerto && !naTela(x[i], y[i], z[i]));
}

void Peds::semCalcada(int i) {
  if (!guiado[i] && podeSumir(i)) { largar(i); return; }
  sairDaMalha(i); fora[i] = true; pulo[i] = 0; timer[i] = 0; state[i] = ANDANDO; // updateFora o leva de volta
}

void Peds::contornar(int i, float dt, float ax, float az, const RoadGraph &g) {
  const NpcConfig &C = NPC_CONFIG; const bool passagem = tPasso[i] > 0 && state[i] == ANDANDO, anda = !passagem && state[i] != PARADO && !(state[i] == BRIGANDO && lento[i]);
  tLado[i] -= dt; tParede[i] -= dt; if (state[i] != FUGINDO) calma[i] += dt;
  cercada[i] = std::max(0.f, cercada[i] - 0.1f * dt);
  if (passagem) { // dando passagem
    tPasso[i] -= dt; const float m = C.vPassagem * dt;
    if (nav->levar(ag[i], ax + passoX[i] * m, az + passoZ[i] * m) < m * 0.3f) { passoX[i] = -passoX[i]; passoZ[i] = -passoZ[i]; tPasso[i] -= 0.1f; } // fim da passagem deste lado: vai para o outro
    const dtCrowdAgent *q = nav->crowd->getAgent(ag[i]); x[i] = q->npos[0]; z[i] = q->npos[2];
  }
  // carro parado: sai de dentro da caixa dele e segue pelo lado que chega antes ao destino
  const auto caixa = [&](const Caixa2D &c) {
    const float vx = x[i] - c.x, vz = z[i] - c.z; if (std::fabs(vx) + std::fabs(vz) > 12.f) return;
    const float L = c.hl + 0.2f + C.folgaCarro, W = c.hw + 0.2f + C.folgaCarro, a = vx * c.fx + vz * c.fz, b = vz * c.fx - vx * c.fz; // b: direita do carro
    if (std::fabs(a) > L || std::fabs(b) > W) return;
    if (!anda && (std::fabs(a) > c.hl + 0.15f || std::fabs(b) > c.hw + 0.15f)) return; // parado ao lado do carro: fica onde está
    const float fa = L - std::fabs(a), fb = W - std::fabs(b), ta = (alvoX[i] - c.x) * c.fx + (alvoZ[i] - c.z) * c.fz, tb = (alvoZ[i] - c.z) * c.fx - (alvoX[i] - c.x) * c.fz;
    float da = 0, db = 0; const float sai = 2.6f * dt, anda_ = anda ? C.contorna * dt : 0.f;
    if (fb <= fa) { // na lateral: afasta e contorna pela ponta
      db = std::copysign(std::min(sai, fb), b);
      if (anda && ta * a < 0.f + L * L && tb * b < 0) { if (tLado[i] <= 0) ladoCarro[i] = std::fabs(ta) > c.hl ? std::copysign(1.f, ta) : std::copysign(1.f, a); tLado[i] = 1.f; da = ladoCarro[i] * anda_; }
    } else { // na frente ou atrás: afasta e passa pelo lado
      da = std::copysign(std::min(sai, fa), a);
      if (anda && ta * a < 0) { if (tLado[i] <= 0) ladoCarro[i] = std::fabs(tb) > c.hw ? std::copysign(1.f, tb) : std::copysign(1.f, b); tLado[i] = 1.f; db = ladoCarro[i] * anda_; }
    }
    nav->levar(ag[i], x[i] + c.fx * da - c.fz * db, z[i] + c.fz * da + c.fx * db);
    const dtCrowdAgent *q = nav->crowd->getAgent(ag[i]); x[i] = q->npos[0]; z[i] = q->npos[2];
  };
  const auto dentro = [&](const Caixa2D &c, float px, float pz) { return Caixa2D::folga(c, {px, pz, 0, 1, 0.2f, 0.2f}); };
  bool barra = false; const auto entrou = [&](const Caixa2D &c) { if (std::fabs(x[i] - c.x) + std::fabs(z[i] - c.z) > 9.f) return; const float f = dentro(c, x[i], z[i]); barra |= f < 0.05f && f < dentro(c, ax, az) - 1e-4f; };
  const int nO = guiado[i] && semSair[i] > 3.f ? nPesados : nObst; // quem tem destino certo e não acha outro caminho passa por cima do que é pequeno
  for (int k = 0; k < nO; ++k) caixa(obst[k]);
  if (transito) for (std::size_t k = 0; k < std::size_t(Traffic::N); ++k) if (transito->act[k] && transito->speed[k] < 1.6f) { const CarSpec &s = carSpec(transito->type[k]); caixa({transito->x[k], transito->z[k], std::sin(transito->yaw[k]), std::cos(transito->yaw[k]), s.halfW, s.halfL}); }
  for (int k = 0; k < nPesados; ++k) entrou(obst[k]);
  const bool carro_ = barra; for (int k = nPesados; k < nO; ++k) entrou(obst[k]);
  const bool leve = barra && !carro_;
  if (transito) for (int k = 0; k < Traffic::N; ++k) if (transito->act[std::size_t(k)]) entrou(transito->caixa(k));
  if (transito && !guiado[i]) for (int k = 0; k < Traffic::N; ++k) if (transito->act[std::size_t(k)] && std::fabs(transito->x[std::size_t(k)] - x[i]) + std::fabs(transito->z[std::size_t(k)] - z[i]) < 6.f && dentro(transito->caixa(k), x[i], z[i]) < -0.25f) { // um carro batido escorregou para cima dela: sai andando reto para a calçada
    sairDaMalha(i); fora[i] = true; pulo[i] = 0; if (state[i] == PARADO) state[i] = ANDANDO; return;
  }
  if (barra) { // o carro fecha a passagem e não há por onde contornar: espera parado, sem entrar nele
    nav->levar(ag[i], ax, az); const dtCrowdAgent *q = nav->crowd->getAgent(ag[i]); x[i] = q->npos[0]; z[i] = q->npos[2];
    if (leve && !passagem && !guiado[i] && (state[i] == ANDANDO || state[i] == FUGINDO)) { dir[i] = -dir[i]; tLado[i] = 0; mirar(i, g); return; } // objeto caído fecha a calçada estreita: volta por onde veio, em vez de esperar
    if (!guiado[i] && (cercada[i] += passagem ? 2.f * dt : state[i] == ANDANDO ? 2.f : 0.f) > C.cansaCercada && transito && irParaCalcada(i, g)) { // cercada pelos carros e eles parados por causa dela: sai andando reto entre eles até a calçada
      return;
    }
    if (passagem) { passoX[i] = -passoX[i]; passoZ[i] = -passoZ[i]; tPasso[i] -= 0.1f; return; } // há outro carro deste lado
    if (state[i] == ANDANDO && !guiado[i]) { parar(i, Multidao::ESPERA, 2.f, std::atan2(alvoX[i] - x[i], alvoZ[i] - z[i]), true); timer[i] = 2.f + float(i % 5) * 0.3f; semSair[i] += 1.3f; } // na segunda ou terceira vez, a rota é refeita
    return;
  }
  if (!fisica || !anda) return;
  // parede, poste ou muro que a malha não conhece: não atravessa; escorrega para o lado livre e, sem saída, dá meia-volta
  const float mx = x[i] - ax, mz = z[i] - az, m = std::sqrt(mx * mx + mz * mz); if (m < 1e-4f || m > 1.f) return;
  if (tParede[i] <= 0 && (quadro + std::uint32_t(i)) % 3u) return;
  const float ux = mx / m, uz = mz / m, h = y[i] + 0.9f;
  const auto passa = [&](float cx, float sx) { // joelho, peito e ombro: parede fecha duas alturas; uma só é placa ou galho
    const float dx = ux * cx - uz * sx, dz = uz * cx + ux * sx, px = ax + dx * C.paredeDe, pz = az + dz * C.paredeDe;
    const auto livre = [&](float q) { return int(Percepcao::livre(*fisica, {ax, q, az}, {px, q, pz})); };
    return livre(h) + livre(h - 0.4f) + livre(h + 0.3f) >= 2;
  };
  if (passa(1, 0)) { tBloq[i] = std::max(0.f, tBloq[i] - dt); return; }
  if ((tBloq[i] += dt) > 1.5f && !guiado[i]) { tBloq[i] = 0; tParede[i] = 0; desvio[i] = 0; nav->levar(ag[i], ax, az); const dtCrowdAgent *q = nav->crowd->getAgent(ag[i]); x[i] = q->npos[0]; z[i] = q->npos[2]; dir[i] = -dir[i]; mirar(i, g); return; } // não achou passagem: meia-volta, em vez de ficar rodando ali
  tParede[i] = 0.5f; const float s = desvio[i] != 0 ? desvio[i] : i & 1 ? 1.f : -1.f; float vira = 0;
  for (const float g : {0.7f, -0.7f, 1.3f, -1.3f, 1.9f, -1.9f}) if (passa(std::cos(g * s), std::sin(g * s))) { vira = g * s; break; }
  nav->levar(ag[i], ax, az);
  float andou = 0; if (vira != 0) { desvio[i] = std::copysign(1.f, vira); const float dx = ux * std::cos(vira) - uz * std::sin(vira), dz = uz * std::cos(vira) + ux * std::sin(vira); andou = nav->levar(ag[i], ax + dx * C.contorna * dt, az + dz * C.contorna * dt); }
  { const dtCrowdAgent *q = nav->crowd->getAgent(ag[i]); if (!Percepcao::livre(*fisica, {ax, h, az}, {q->npos[0] * 1.5f - ax * 0.5f, h, q->npos[2] * 1.5f - az * 0.5f})) { nav->levar(ag[i], ax, az); andou = 0; } } // a malha desviou o passo para dentro da parede
  if (andou < C.contorna * dt * 0.3f) { semSair[i] += dt * 2.f; desvio[i] = -s; } // encurralado: a rota é refeita mais cedo
  const dtCrowdAgent *q = nav->crowd->getAgent(ag[i]); x[i] = q->npos[0]; z[i] = q->npos[2];
}

/** Quem os carros cercaram anda reto até a calçada da rua, se não houver parede no caminho. */
bool Peds::irParaCalcada(int i, const RoadGraph &g) {
  float rua, cx, cz; cercada[i] = 0;
  if (!g.naCalcada(x[i], z[i], 25.f, cx, cz, rua)) return false;
  const auto limpo = [&](float h, float ax, float az, float bx, float bz) { return Percepcao::livre(*fisica, {ax, y[i] + h, az}, {bx, y[i] + h, bz}); };
  const float dx = cx - x[i], dz = cz - z[i], L = std::sqrt(dx * dx + dz * dz) + 1e-3f, lx = -dz / L * 0.3f, lz = dx / L * 0.3f;
  if (fisica) for (const float h : {0.5f, 0.9f, 1.3f}) for (const float s : {-1.f, 0.f, 1.f}) if (!limpo(h, x[i] + lx * s, z[i] + lz * s, cx + lx * s, cz + lz * s)) return false; // largura dos ombros, três alturas
  sairDaMalha(i); fora[i] = true; pulo[i] = 0; timer[i] = 0; state[i] = ANDANDO; calX[i] = cx; calZ[i] = cz; return true;
}

void Peds::darPassagem(const RoadGraph &g, float px, float pz, float raio, float fx, float fz) {
  for (int i = 0; i < N; ++i) {
    if (!act[i] || fora[i] || (state[i] != ANDANDO && (guiado[i] || state[i] != PARADO)) || std::hypot(x[i] - px, z[i] - pz) > raio) continue;
    if (!guiado[i] && (cercada[i] += 3.f) > NPC_CONFIG.cansaCercada && irParaCalcada(i, g)) continue; // já pediram passagem e ela não achou para onde ir: anda reto até a calçada
    const float b = (z[i] - pz) * fx - (x[i] - px) * fz, s = b >= 0 ? 1.f : -1.f; tPasso[i] = NPC_CONFIG.tPassagem; passoX[i] = -fz * s; passoZ[i] = fx * s; // passo de lado, para fora da frente do carro
    tLado[i] = 0; if (guiado[i]) { ladoCarro[i] = -ladoCarro[i]; continue; } // morador da história: só o passo de lado, o rumo é dele
    state[i] = ANDANDO; timer[i] = 0; dir[i] = -dir[i]; ritmo(i, speed[i]); mirar(i, g);
  }
}

int Peds::rota(int i, Vector3 *q, int max) const {
  if (!act[i] || max < 2) return 0;
  int n = 0; q[n++] = {x[i], y[i] + 0.1f, z[i]};
  if (ag[i] >= 0 && nav && nav->crowd) { const dtCrowdAgent *a = nav->crowd->getAgent(ag[i]); for (int k = 0; k < a->ncorners && n < max - 1; ++k) q[n++] = {a->cornerVerts[k * 3], y[i] + 0.1f, a->cornerVerts[k * 3 + 2]}; }
  if (state[i] != PARADO && state[i] != CAIDO) q[n++] = {alvoX[i], y[i] + 0.1f, alvoZ[i]};
  return n;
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
  const float px = x[i] + balX[i], pz = z[i] + balZ[i], yw = yaw[i] + balG[i]; // com o balanço do encostão
  constexpr float INV_2PI = 0.15915494f; // phase anda 2π por passada completa
  if (state[i] == CAIDO && levanta[i] && timer[i] < 0) { multidao->desenhar(t, Multidao::LEVANTAR, -timer[i] / Multidao::duracao(Multidao::LEVANTAR), px, y[i], pz, yw, id); return; }
  if (state[i] == CAIDO && !naMaca[i] && (corpo[i] >= 0 || frio[i])) { multidao->desenharSolto(t, osso[i].data(), quadril[i], px, y[i], pz, yw, id); return; }
  if (state[i] == CAIDO) { multidao->desenhar(t, Multidao::DEITAR, phase[i] / Multidao::duracao(Multidao::DEITAR), px, y[i], pz, yw, id); return; }
  if (pulo[i] > 0) { multidao->desenhar(t, Multidao::PULAR, 1.f - pulo[i] / ajuste.tPulo, px, y[i] + std::sin(std::max(0.f, pulo[i] / ajuste.tPulo) * PI) * 0.35f, pz, yw, id); return; }
  if (fora[i] && timer[i] > 0) { multidao->desenhar(t, Multidao::REAGIR, 1.f - timer[i], px, y[i], pz, yw, id); return; }
  if (tropeco[i] > 0) { multidao->desenhar(t, Multidao::REAGIR, 1.f - tropeco[i] / Multidao::duracao(Multidao::REAGIR), px, y[i], pz, yw, id); return; }
  if (state[i] == BRIGANDO && lento[i]) { multidao->desenhar(t, Multidao::LUTAR, phase[i] / Multidao::duracao(Multidao::LUTAR), px, y[i], pz, yw, id); return; }
  if (state[i] == PARADO || noBalcao(i)) {
    const auto c = Multidao::Clipe(gesto[i]);
    const bool vira = std::fabs(std::remainder(rumo[i] - yaw[i], 2 * PI)) > 0.5f; // dá uns passinhos para virar
    multidao->desenhar(t, vira ? Multidao::VIRAR : c, phase[i] / Multidao::duracao(vira ? Multidao::VIRAR : c), px, y[i], pz, yw, id);
    return;
  }
  if (lento[i]) { multidao->desenhar(t, i % 3 ? Multidao::PARADO : Multidao::OLHAR, phase[i] * INV_2PI, px, y[i], pz, yw, id); return; }
  multidao->desenhar(t, Multidao::Clipe(clipeAndando(i)), phase[i] * INV_2PI, px, y[i], pz, yw, id);
}

void Peds::draw(const Material &mat) const {
  if (multidao && multidao->pronto()) { // pessoas variadas, todas com esqueleto na GPU
    multidao->comecar();
    for (int i = 0; i < N; ++i) {
      if (!act[i] || oculto(i)) continue;
      const int t = multidao->tipo(variante(i)), id = Multidao::ID_PEDESTRE + i;
      const TipoRua *q = acessorios ? tipoDe(i) : nullptr;
      if (varFixa[i] < 0) multidao->jeito = 1u + unsigned(variante(i)) * 31u; // quem tem uniforme ou saiu de um carro fica com a roupa do modelo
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
