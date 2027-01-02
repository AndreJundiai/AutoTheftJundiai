#include "ai/Traffic.hpp"
#include "ai/Peds.hpp"
#include "core/Log.hpp"
#include "ai/Percepcao.hpp"
#include "ai/Semaforos.hpp"
#include "map/Terrain.hpp"
#include "render/Multidao.hpp"
#include "raymath.h"
#include "render/MeshData.hpp"
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace {
// cores das ruas brasileiras: muito branco, prata e preto, e algumas cores vivas
constexpr Color CORES[Traffic::N_CORES] = {{196, 28, 32, 255}, {242, 242, 242, 255}, {40, 72, 120, 255}, {150, 152, 158, 255}, {20, 20, 22, 255}, {120, 30, 40, 255},
                                           {236, 236, 232, 255}, {178, 182, 188, 255}, {214, 176, 40, 255}, {46, 96, 62, 255}, {196, 178, 140, 255}};
float laneOffset(float w) { return std::max(1.6f, w * 0.25f); }
Mesh boxMesh(Vector3 h, Color c) { // caixinha do giroflex (cor fixa, "acesa": sem sombra)
  MeshData m;
  const Vector3 o{0, 0, 0};
  const float X = h.x, Y = h.y, Z = h.z;
  const Vector3 p[8] = {{-X, -Y, -Z}, {X, -Y, -Z}, {X, Y, -Z}, {-X, Y, -Z}, {-X, -Y, Z}, {X, -Y, Z}, {X, Y, Z}, {-X, Y, Z}};
  const int f[6][4] = {{4, 5, 6, 7}, {1, 0, 3, 2}, {5, 1, 2, 6}, {0, 4, 7, 3}, {7, 6, 2, 3}, {0, 1, 5, 4}};
  for (const auto &q : f) m.quadOut(p[q[0]], p[q[1]], p[q[2]], p[q[3]], c, o, false);
  return m.upload();
}
}

void Traffic::init(Physics &phys) {
  sirenR = boxMesh({0.16f, 0.07f, 0.12f}, Color{255, 40, 40, 255});
  sirenB = boxMesh({0.16f, 0.07f, 0.12f}, Color{40, 90, 255, 255});
  sirenOff = boxMesh({0.16f, 0.07f, 0.12f}, Color{60, 60, 64, 255});
  for (int t = 0; t < N_TIPOS_CARRO; ++t) { const CarSpec &q = carSpec(CarType(t)); caixas[t] = new JPH::BoxShape(JPH::Vec3(q.halfW * 0.97f, 0.55f, q.halfL)); }
  // um corpo cinemático por carro do pool, criado agora e "estacionado" longe (embaixo do mapa)
  for (int i = 0; i < N; ++i) {
    JPH::BodyCreationSettings s(caixas[0].GetPtr(), JPH::RVec3(0, -500.f - i * 6, 0), JPH::Quat::sIdentity(), JPH::EMotionType::Kinematic, Layer::MOVING);
    body[i] = phys.bodies().CreateAndAddBody(s, JPH::EActivation::DontActivate);
  }
}

Color Traffic::cor(int i) const { return cop[i] ? Color{235, 235, 238, 255} : type[i] == CarType::TAXI || type[i] == CarType::AMBULANCIA || type[i] == CarType::ONIBUS || (type[i] == CarType::CAMINHAO && mesh[i] % 3) ? Color{242, 242, 242, 255} : CORES[mesh[i]]; } // táxi de Jundiaí: branco

// frota: muito carro de passeio, bastante moto, alguns ônibus e caminhões (pesos em %)
CarType Traffic::sortearTipo() {
  static constexpr struct { CarType t; int peso; } FROTA[] = {{CarType::HATCH, 24}, {CarType::SEDAN, 15}, {CarType::SUV, 13}, {CarType::PICAPE, 9}, {CarType::TAXI, 5}, {CarType::ESPORTIVO, 3},
    {CarType::FURGAO, 6}, {CarType::MOTO, 14}, {CarType::ONIBUS, 5}, {CarType::CAMINHAO, 4}, {CarType::AMBULANCIA, 1}, {CarType::VIATURA, 1}, {CarType::BICICLETA, 3}, {CarType::TRATOR, 1}}; // trator: só nas regiões que pedem (data/)
  static const char *so = std::getenv("ATJ_FROTA"); if (so) return CarType(std::atoi(so) % N_TIPOS_CARRO); // capturas: um tipo só
  const auto peso = [&](const auto &f) { return float(f.peso) * (frotaAqui ? frotaAqui[std::size_t(f.t)] : f.t == CarType::TRATOR ? 0.f : 1.f); }; float soma = 0; for (const auto &f : FROTA) soma += peso(f);
  float k = frand() * 0.9999f * soma; for (const auto &f : FROTA) if ((k -= peso(f)) < 0) return f.t;
  return CarType::HATCH;
}

void Traffic::levar(Physics &phys, int i, float dt) {
  auto &bi = phys.bodies(); const float seg = std::max(dt, 1e-3f); const JPH::RVec3 vai(x[i], y[i], z[i]), era = bi.GetPosition(body[i]);
  const JPH::Quat q = JPH::Quat::sRotation(JPH::Vec3::sAxisY(), yaw[i]) * JPH::Quat::sRotation(JPH::Vec3::sAxisX(), pitch[i]), r = bi.GetRotation(body[i]);
  const JPH::Vec3 falta = JPH::Vec3(vai - era); const float d = falta.Length(), ang = 2.f * std::acos(std::min(1.f, std::fabs(q.Dot(r))));
  // ajeitada de faixa ou de esquina maior do que o carro andaria: para a física seria um golpe a centenas de km/h, e o carro do jogador encostado nele voava
  if (d > PULA) { // longe demais para alcançar: muda de lugar, com a velocidade de verdade; começa um passo atrás para terminar onde o carro é desenhado
    const JPH::Vec3 v = JPH::Vec3(std::sin(yaw[i]), 0, std::cos(yaw[i])) * speed[i];
    bi.SetPositionAndRotation(body[i], vai - v * seg, q, JPH::EActivation::Activate); bi.SetLinearAndAngularVelocity(body[i], v, JPH::Vec3::sZero()); return;
  }
  const float k = std::min(1.f, (std::fabs(speed[i]) + FOLGA_V) * seg / std::max(d, 1e-4f)), g = std::min(1.f, GIRO_MAX * seg / std::max(ang, 1e-4f));
  bi.MoveKinematic(body[i], era + falta * k, g < 1.f ? r.SLERP(q, g) : q, seg); // o corpo alcança o desenho em poucos quadros, sem passar da velocidade do carro mais a folga
}

void Traffic::vestir(Physics &phys, int i) { guiado[i] = false; ruaFim[i] = -1; phys.bodies().SetShape(body[i], caixas[int(cop[i] ? CarType::VIATURA : type[i])], false, JPH::EActivation::DontActivate);
  // o corpo nasce já no lugar: levado por MoveKinematic, ele vinha de 500 m embaixo do mapa em um passo (30.000 m/s) e arremessava quem tocasse
  phys.bodies().SetPositionAndRotation(body[i], JPH::RVec3(x[i], y[i], z[i]), JPH::Quat::sRotation(JPH::Vec3::sAxisY(), yaw[i]), JPH::EActivation::Activate);
  phys.bodies().SetLinearAndAngularVelocity(body[i], JPH::Vec3::sZero(), JPH::Vec3::sZero());
}

bool Traffic::vemCarro(float px, float pz, float seg) const {
  for (int i = 0; i < N; ++i) {
    if (!act[i] || speed[i] < 1.2f || fis[i] == AVARIADO) continue;
    const float vx = px - x[i], vz = pz - z[i], fx = std::sin(yaw[i]), fz = std::cos(yaw[i]), along = vx * fx + vz * fz;
    if (along > -1.f && along < speed[i] * seg + 3.f && std::fabs(vx * fz - vz * fx) < 2.4f) return true;
  }
  return false;
}

void Traffic::unload() {
  UnloadMesh(sirenR); UnloadMesh(sirenB); UnloadMesh(sirenOff);
}

float Traffic::nearestPolice(float px, float pz) const {
  float b = 1e9f;
  for (int i = 0; i < N; ++i) if (act[i] && cop[i]) b = std::min(b, std::hypot(x[i] - px, z[i] - pz));
  return b;
}

bool Traffic::escondido(const Physics &phys, const Terrain &ter, float ax, float az, float bx, float bz) const {
  const float ay = ter.height(ax, az) + 3.f, by = ter.height(bx, bz) + 1.6f; // da altura da câmera ao teto do carro
  const JPH::RRayCast raio(JPH::RVec3(ax, ay, az), JPH::Vec3(bx - ax, by - ay, bz - az)); JPH::RayCastResult h;
  return phys.sys.GetNarrowPhaseQuery().CastRay(raio, h, {}, JPH::SpecifiedObjectLayerFilter(Layer::STATIC));
}

bool Traffic::spawn(const Physics &phys, const Terrain &ter, int i, RoadGraph &g, float px, float pz, Vector3 camF, bool police, float rmin, float rmax, bool aVista) {
  if (g.empty()) return false;
  for (int tries = 0; tries < 12; ++tries) {
    const float a = frand() * 2 * PI, r = rmin + frand() * (rmax - rmin);
    const float sx = px + std::cos(a) * r, sz = pz + std::sin(a) * r;
    float tt;
    const int e = g.nearestEdge(sx, sz, tt, 40.f);
    if (e < 0 || g.edges[std::size_t(e)].len < 6 || (g.beco[std::size_t(e)] && tries < 9)) continue; // beco: só se não houver outra rua
    // ninguém em cima (outro carro a menos de 12 m)
    bool livre = true;
    const RoadGraph::Edge &E = g.edges[std::size_t(e)];
    const float ex = g.nodes[E.a].x + (g.nodes[E.b].x - g.nodes[E.a].x) * (tt / E.len), ez = g.nodes[E.a].z + (g.nodes[E.b].z - g.nodes[E.a].z) * (tt / E.len);
    for (int k = 0; k < N && livre; ++k) if (act[k] && std::hypot(x[k] - ex, z[k] - ez) < (E.w >= ajuste.viaExpressa ? ajuste.afastaRodovia : 12.f)) livre = false;
    if (!livre) continue;
    // fora da vista: atrás da câmera, bem longe ou com um prédio na frente (não "brota" diante do jogador)
    const float vx = ex - px, vz = ez - pz, vl = std::sqrt(vx * vx + vz * vz);
    if ((vl < rmin * 0.8f || (!aVista && (vx * camF.x + vz * camF.z) / vl > 0.25f && vl < 170.f && !escondido(phys, ter, px, pz, ex, ez)))) continue;
    freando[i] = false; seta[i] = 0; volante[i] = travado[i] = 0;
    aperto[i] = apertoAlvo[i] = 0; act[i] = true; apertou[i] = 0; cop[i] = police; alvo[i] = false; freio[i] = false; cena[i] = parado[i] = fuga[i] = guiado[i] = false; persegue[i] = -1; re[i] = 0; fila[i] = direto[i] = cruzando[i] = barrado[i] = vermelho[i] = false; esperaGente[i] = imovel[i] = passa[i] = insiste[i] = empurra[i] = 0; naFrente[i] = -1; vCede[i] = cede[i] = 0; edge[i] = e;
    { // quase sempre vindo para o lado do jogador: o movimento fica onde se vê, com os mesmos carros
      const float vem = (g.nodes[E.b].x - g.nodes[E.a].x) * (px - ex) + (g.nodes[E.b].z - g.nodes[E.a].z) * (pz - ez);
      const bool vai = aVista && vl < 70.f; // no enchimento, quem nasce perto já está indo embora: ninguém é atropelado ao começar
      dir[i] = (!vai && frand() < ajuste.vemPara) == (vem > 0) ? 1 : -1; if (E.unica) dir[i] = 1; t[i] = dir[i] > 0 ? tt : E.len - tt;
    }
    speed[i] = police ? 10 : 6; type[i] = police ? CarType::VIATURA : sortearTipo();
    if (E.w >= ajuste.viaExpressa && !police) { for (int k = 0; k < 6 && (pedalada(type[i]) || type[i] == CarType::TRATOR); ++k) type[i] = sortearTipo(); speed[i] = ajuste.pesadoRodovia * 0.9f; } // na estrada já nasce andando; bicicleta e trator, não
    if ((type[i] == CarType::ONIBUS || type[i] == CarType::CAMINHAO) && E.w < 7.f) type[i] = CarType::HATCH; // rua estreita não tem ônibus
    mesh[i] = int(frand() * N_CORES) % N_CORES; pathLen[i] = 0; pathPos[i] = 0; repath[i] = 0; hitCD[i] = 0; wheelRot[i] = 0; dtAcum[i] = 0;
    return true;
  }
  return false;
}

void Traffic::despawn(Physics &phys, int i) {
  act[i] = false; guiado[i] = false; enganchado[i] = 0; if (comJogador == i) comJogador = -1;
  if (fis[i] == SOLTO) phys.bodies().SetMotionType(body[i], JPH::EMotionType::Kinematic, JPH::EActivation::DontActivate);
  fis[i] = NA_FAIXA; manobra[i] = 0; recuo[i] = esperaVez[i] = 0; manDescansa[i] = 0; dano[i] = {}; cede[i] = vCede[i] = pista[i] = 0; fila[i] = direto[i] = cruzando[i] = false; tocou[i] = desvX[i] = desvZ[i] = desvY[i] = 0;
  phys.bodies().SetPositionAndRotation(body[i], JPH::RVec3(0, -500.f - i * 6, 0), JPH::Quat::sIdentity(), JPH::EActivation::DontActivate);
  phys.bodies().SetLinearAndAngularVelocity(body[i], JPH::Vec3::sZero(), JPH::Vec3::sZero()); // guardado e parado
}

int Traffic::nextEdge(const RoadGraph &g, int i, float px, float pz) const {
  const RoadGraph::Edge &E = g.edges[std::size_t(edge[i])];
  const std::uint32_t nd = dir[i] > 0 ? E.b : E.a, from = dir[i] > 0 ? E.a : E.b;
  const RoadGraph::Node &N0 = g.nodes[nd], &F = g.nodes[from];
  if (guiado[i]) { // corrida por aplicativo: segue o caminho do A*; no último nó, entra na rua do destino
    int k = pathLen[i] > 0 ? pathLen[i] - 1 : -1; while (k >= 0 && path[i][std::size_t(k)] != int(nd)) --k;
    if (k > 0) for (std::uint32_t q = N0.first; q < N0.first + N0.count; ++q) { const RoadGraph::Edge &O = g.edges[g.adj[q]]; if (int(O.a == nd ? O.b : O.a) == path[i][std::size_t(k - 1)] && int(g.adj[q]) != edge[i]) return int(g.adj[q]); }
    if (int(nd) == dest[i] && ruaFim[i] >= 0 && ruaFim[i] != edge[i]) for (std::uint32_t q = N0.first; q < N0.first + N0.count; ++q) if (int(g.adj[q]) == ruaFim[i]) return ruaFim[i];
  }
  const float hx = N0.x - F.x, hz = N0.z - F.z, hl = std::sqrt(hx * hx + hz * hz) + 1e-6f;
  // nos cruzamentos: prefere seguir reto, às vezes vira (sorteio estável pelo índice e pela aresta)
  int best = -1, soFechada = -1, contra = -1; float bestScore = -1e9f, fechada = -0.97f;
  const float jx = px - N0.x, jz = pz - N0.z, jl = std::sqrt(jx * jx + jz * jz), puxa = jl > ajuste.puxaDe ? ajuste.puxa / jl : 0.f; // longe do jogador, tende a vir para cá
  const std::uint32_t salt = std::uint32_t(i * 2654435761u) ^ std::uint32_t(edge[i] * 40503u);
  for (std::uint32_t k = N0.first; k < N0.first + N0.count; ++k) {
    const std::uint32_t ei = g.adj[k];
    if (int(ei) == edge[i]) continue;
    const RoadGraph::Edge &O = g.edges[ei];
    if (O.unica && O.a != nd) { contra = int(ei); continue; } // contramão
    const RoadGraph::Node &Q = g.nodes[O.a == nd ? O.b : O.a];
    const float ox = Q.x - N0.x, oz = Q.z - N0.z, ol = std::sqrt(ox * ox + oz * oz) + 1e-6f;
    const float straight = (hx * ox + hz * oz) / (hl * ol);
    const float score = straight + float((salt ^ ei * 2246822519u) % 1000) / 700.f + (ox * jx + oz * jz) / ol * puxa;
    if (straight > fechada) { fechada = straight; soFechada = int(ei); }
    if (straight > -0.7f && score - (g.beco[ei] && !g.beco[std::size_t(edge[i])] ? 3.f : 0.f) > bestScore) { bestScore = score - (g.beco[ei] && !g.beco[std::size_t(edge[i])] ? 3.f : 0.f); best = int(ei); } // rua sem saída: só entra quem já está nela
  }
  if (best < 0) best = soFechada; // cotovelo: a única continuação é uma curva bem fechada
  return best >= 0 ? best : contra; // só sobrou a contramão (borda do mapa carregado): o laço tira o carro de cena se ele estiver longe
}

/** Prédio ou muro do mapa que avança sobre a pista: quanto o carro precisa chegar para o meio da rua para não passar por dentro dele. */
void Traffic::medirAperto(const Physics &phys, const RoadGraph &g, const Terrain &ter, int i) {
  const RoadGraph::Edge &E = g.edges[std::size_t(edge[i])];
  const RoadGraph::Node &A = g.nodes[dir[i] > 0 ? E.a : E.b], &B = g.nodes[dir[i] > 0 ? E.b : E.a];
  const float dx = B.x - A.x, dz = B.z - A.z, L = std::sqrt(dx * dx + dz * dz) + 1e-6f, rx = -dz / L, rz = dx / L;
  const CarSpec &sp = carSpec(type[i]); const float faixa = laneOffset(E.w) + pista[i], lado = faixa + sp.halfW + ajuste.folgaMuro; float cabe = lado;
  for (const float f : {-sp.halfL, 0.f, sp.halfL, sp.halfL + 2.5f, sp.halfL + 5.f}) {
    const float u = std::clamp((t[i] + f) / E.len, 0.f, 1.f), ex = A.x + dx * u, ez = A.z + dz * u, h = ter.height(ex, ez) + 0.9f;
    const JPH::RRayCast raio(JPH::RVec3(ex, h, ez), JPH::Vec3(rx * lado, 0, rz * lado)); JPH::RayCastResult r;
    if (phys.sys.GetNarrowPhaseQuery().CastRay(raio, r, {}, JPH::SpecifiedObjectLayerFilter(Layer::STATIC))) cabe = std::min(cabe, r.mFraction * lado);
  }
  apertoAlvo[i] = std::clamp(lado - cabe, 0.f, std::max(0.f, faixa - 0.5f));
}

void Traffic::pose(int i, const RoadGraph &g, const Terrain &ter, float dt, bool snap) {
  const RoadGraph::Edge &E = g.edges[std::size_t(edge[i])];
  const RoadGraph::Node &A = g.nodes[dir[i] > 0 ? E.a : E.b], &B = g.nodes[dir[i] > 0 ? E.b : E.a];
  const float u = std::clamp(t[i] / E.len, 0.f, 1.f), dx = B.x - A.x, dz = B.z - A.z, L = std::sqrt(dx * dx + dz * dz) + 1e-6f;
  const float off = laneOffset(E.w) + pista[i] + cede[i] - aperto[i], rx = -dz / L, rz = dx / L; // direita do sentido (x = leste, z = sul): mão direita
  const float nx = A.x + dx * u + rx * off + desvX[i], nz = A.z + dz * u + rz * off + desvZ[i]; // desv: ainda voltando de uma batida
  // suaviza a troca de faixa nas esquinas (mesma rapidez com qualquer dt: o LOD de longe passa dt maior)
  const float quadros60 = dt * 60.f;
  const float k = snap ? 1.f : 1.f - std::pow(1.f - ajuste.suavePos, quadros60);
  const float andou = std::max(std::hypot((nx - x[i]) * k, (nz - z[i]) * k), speed[i] * dt); // m neste quadro
  x[i] += (nx - x[i]) * k; z[i] += (nz - z[i]) * k;
  const float want = std::atan2(dx, dz) + desvY[i] - std::atan2(vCede[i], std::max(3.f, speed[i])); // desviando, a frente aponta para o lado
  float d = want - yaw[i]; while (d > PI) d -= 2 * PI; while (d < -PI) d += 2 * PI;
  volante[i] = snap ? 0.f : volante[i] + (std::clamp(-d * 1.4f, -1.f, 1.f) - volante[i]) * std::min(1.f, dt * 7.f);
  const float vira = ajuste.giroPorMetro * andou + ajuste.giroParado * dt, visto = yaw[i] + atraso[i];
  yaw[i] = snap ? want : yaw[i] + d * (1.f - std::pow(1.f - ajuste.suaveRumo, quadros60));
  atraso[i] = snap ? 0.f : std::remainder(visto + std::clamp(std::remainder(yaw[i] - visto, 2 * PI), -vira, vira) - yaw[i], 2 * PI); // o motorista decide pelo rumo; a lataria só vira conforme anda
  const float fx = std::sin(yaw[i]), fz = std::cos(yaw[i]);
  const float hF = ter.height(x[i] + fx * 1.6f, z[i] + fz * 1.6f), hB = ter.height(x[i] - fx * 1.6f, z[i] - fz * 1.6f);
  y[i] = (hF + hB) * 0.5f + LIFT;
  pitch[i] = -std::atan2(hF - hB, 3.2f);
  if (snap || (quadroPiso + std::uint32_t(i)) % 6u == 0) { // um sexto do trânsito por quadro: asfalto desenhado na frente, atrás e dos lados
    const auto asfalto = [&](float f, float l) { const float qx = x[i] + fx * f + fz * l, qz = z[i] + fz * f - fx * l; return ter.height(qx, qz) + g.elevacaoRodas(ter, qx, qz); };
    const float aF = asfalto(1.4f, 0), aB = asfalto(-1.4f, 0), aE = asfalto(0, 0.7f), aD = asfalto(0, -0.7f);
    pisoAlvo[i] = (aF + aB + aE + aD) * 0.25f - (hF + hB) * 0.5f; inclAlvoF[i] = (aF - aB) / 2.8f - (hF - hB) / 3.2f; inclAlvoL[i] = (aE - aD) / 1.4f;
  }
  const float kp = snap ? 1.f : std::min(1.f, dt * 8.f);
  piso[i] += (pisoAlvo[i] - piso[i]) * kp; inclF[i] += (inclAlvoF[i] - inclF[i]) * kp; inclL[i] += (inclAlvoL[i] - inclL[i]) * kp;
}

void Traffic::update(Physics &phys, RoadGraph &g, const Terrain &ter, Wanted &w, EventBus<> &, float dt, float px, float pz, float cv, Vector3 camF, float simT) {
  if (g.empty()) return;
  relogio = simT; ++quadroPiso; bateuViatura = std::max(0.f, bateuViatura - dt); buzinando = std::max(0.f, buzinando - dt);
  // malha refeita (bloco entrou/saiu): reencaixa cada carro na aresta mais perto da posição atual
  if (graphVersion != g.version) {
    graphVersion = g.version;
    for (int i = 0; i < N; ++i) if (act[i]) {
      float tt; const int e = g.nearestEdge(x[i], z[i], tt, 60.f);
      if (e < 0) { despawn(phys, i); continue; }
      const RoadGraph::Edge &E = g.edges[std::size_t(e)];
      const float fx = std::sin(yaw[i]), fz = std::cos(yaw[i]), ex = g.nodes[E.b].x - g.nodes[E.a].x, ez = g.nodes[E.b].z - g.nodes[E.a].z;
      edge[i] = e; dir[i] = (ex * fx + ez * fz) >= 0 ? 1 : -1; t[i] = dir[i] > 0 ? tt : E.len - tt; pathLen[i] = 0; if (guiado[i]) { ruaFim[i] = -1; dest[i] = -1; repath[i] = 0; } // quem guia aponta o destino de novo
    }
  }
  // ---- nascer / sumir ----
  int nCop = 0; for (int i = 0; i < N; ++i) nCop += act[i] && cop[i];
  if (w.level > 0 || chamada) { if ((polRel -= dt) <= 0 || polE >= int(g.edges.size())) { polRel = 0.4f; polE = g.nearestEdge(polX, polZ, polT, 160.f); } } else polE = -1;
  const int wantCop = std::min(MAX_POLICE, viaturas); // sem procurado, uma faz a ronda
  if (std::hypot(px - antesX, pz - antesZ) > SALTO) enche = ENCHE;
  antesX = px; antesZ = pz;
  if ((enche -= dt) > 0) { if (active() - nCop >= limite) enche = 0; else spawnT = 0; }
  if ((spawnT -= dt) <= 0) {
    spawnT = 0.35f;
    const bool police = nCop < wantCop;
    if (police && active() == N) { // sem vaga para a viatura: sai o carro comum mais longe, atrás da câmera ou além da névoa
      int pior = -1; float maior = 70.f;
      for (int i = 0; i < N; ++i) {
        if (cop[i] || alvo[i] || cena[i] || fuga[i]) continue;
        const float vx = x[i] - px, vz = z[i] - pz, d = std::hypot(vx, vz);
        if (d > maior && ((vx * camF.x + vz * camF.z) < 0 || d > 170.f)) { maior = d; pior = i; }
      }
      if (pior >= 0) despawn(phys, pior);
    }
    if (police || active() - nCop < limite)
    for (int i = 0; i < N; ++i) if (!act[i]) { // no máximo 1 por vez
      if (spawn(phys, ter, i, g, px, pz, camF, police, police ? 90.f : enche > 0 ? 28.f : ajuste.nasceDe, police ? 160.f : ajuste.nasceAte, enche > 0)) { pose(i, g, ter, dt, true); if (vagaLivre(i, x[i], z[i], std::sin(yaw[i]), std::cos(yaw[i]))) vestir(phys, i); else despawn(phys, i); }
      break;
    }
  }
  for (int i = 0; i < N; ++i) {
    if (!act[i]) continue;
    const float d = std::hypot(x[i] - px, z[i] - pz);
    if (fis[i] == AVARIADO && !cena[i] && d > 70.f && tFis[i] < -8.f && (x[i] - px) * camF.x + (z[i] - pz) * camF.z < 0) { despawn(phys, i); continue; } // tombado: o guincho leva quando ninguém vê
    if (alvo[i] || cena[i]) continue; // o carro da missão / do acontecimento só sai quando quem criou manda
    if (d > ajuste.somem && !cop[i] && !fuga[i] && (x[i] - px) * camF.x + (z[i] - pz) * camF.z < 0) { despawn(phys, i); continue; } // já passou e ficou para trás: volta a nascer perto
    if ((quadro + std::uint32_t(i)) % 16u == 0 && !cop[i] && !fuga[i] && !guiado[i]) { // dois carros enganchados depois de uma batida ou aperto: ninguém vendo, um deles vai embora
      enganchado[i] = dentroDeAlguem(i) ? std::uint8_t(std::min(200, enganchado[i] + 1)) : std::uint8_t(0);
      if (enganchado[i] > 8 && d > ajuste.saiDeCena && (x[i] - px) * camF.x + (z[i] - pz) * camF.z < 0) { despawn(phys, i); continue; }
    }
    if (d > 280.f || (cop[i] && w.level == 0 && d > (chamada ? 260.f : 170.f))) despawn(phys, i);
  }
  // ---- andar ----
  ++quadro;
  const float dtQuadro = dt;
  for (int i = 0; i < N; ++i) {
    if (!act[i]) continue;
    const float d = std::hypot(x[i] - px, z[i] - pz);
    // LOD: civil longe só faz a IA completa a cada `passoLonge` quadros (escalonado pelo índice); nos outros, desliza
    dtAcum[i] += dtQuadro;
    if (tocou[i] > 0) { // o jogador bateu neste carro
      if (hitCD[i] <= 0 && tocou[i] > 6.f) { hitCD[i] = 1.5f; if (cop[i]) { w.add(1); w.flagrante = true; bateuViatura = 1.f; } else if (tocou[i] > 11.f) w.add(1); }
      tocou[i] = 0;
    }
    if (fis[i] != NA_FAIXA && updateSolto(phys, g, ter, i, dtQuadro)) { dtAcum[i] = 0; hitCD[i] -= dtQuadro; continue; }
    if (fis[i] != NA_FAIXA) manobra[i] = 0;
    if (fis[i] != NA_FAIXA && fis[i] != VOLTANDO) recuo[i] = 0;
    if (recuo[i] > 0) { recuar(phys, g, ter, i, dtQuadro, px, pz); dtAcum[i] = 0; continue; }
    if (manobra[i]) { manobrar(phys, g, ter, i, dtQuadro, px, pz); dtAcum[i] = 0; continue; }
    if (parado[i]) { dtAcum[i] = 0; continue; } // encenado parado: nem IA nem física (corpo já está no lugar)
    if (!cop[i] && !alvo[i] && !cena[i] && d > ajuste.longe && (quadro + std::uint32_t(i)) % std::uint32_t(std::max(1, ajuste.passoLonge)) != 0) {
      x[i] += std::sin(yaw[i]) * speed[i] * dtQuadro; z[i] += std::cos(yaw[i]) * speed[i] * dtQuadro;
      wheelRot[i] += speed[i] * dtQuadro / carSpec(type[i]).wheelR;
      continue;
    }
    const float dt = std::min(dtAcum[i], ajuste.dtMax); // dt deste carro (acumulado se ele estava longe)
    dtAcum[i] = 0;
    hitCD[i] -= dt;
    const RoadGraph::Edge &E = g.edges[std::size_t(edge[i])];
    const int pq = persegue[i] >= 0 && act[std::size_t(persegue[i])] ? persegue[i] : -1; // viatura atrás de um carro em fuga
    const bool policial = cop[i] && pq < 0 && (w.level > 0 || chamada); const float dp = policial ? std::hypot(x[i] - polX, z[i] - polZ) : 1e9f; // até onde ela acha que o jogador está
    const bool chase = (cop[i] && (w.level > 0 || chamada || pq >= 0)) || (alvo[i] && !guiado[i]) || fuga[i]; // viatura · alvo / fuga indo ao destino
    const CarSpec &sp = carSpec(type[i]);
    // sirene: quem está à frente dela (ou vindo na outra mão) encosta à direita, e a viatura passa pelo meio
    float lateral = 0;
    if (policial && dp > 22.f) lateral = -ajuste.meioDaRua;
    else if (!chase && !cena[i] && (w.level > 0 || chamada)) for (int k = 0; k < N && lateral == 0; ++k) if (act[k] && cop[k] && !parado[k]) {
      const float vx = x[i] - x[k], vz = z[i] - z[k]; if (std::fabs(vx) + std::fabs(vz) > ajuste.passagemDe * 1.42f) continue;
      const float sx = std::sin(yaw[k]), sz = std::cos(yaw[k]), along = vx * sx + vz * sz;
      if (along > -6.f && along < ajuste.passagemDe && std::fabs(vx * sz - vz * sx) < 9.f && std::fabs(std::sin(yaw[i]) * sx + std::cos(yaw[i]) * sz) > 0.6f) lateral = ajuste.passagem;
    }
    if (policial && cv < 0 && passa[i] > 0 && dp < (polVisto ? 28.f : 16.f) && !dentroDeAlguem(i)) passa[i] = 0; // já dá para descer aqui: espremendo-se, ela não parava nunca
    const bool forcando = travado[i] > ajuste.impaciencia, encosta = passa[i] > 0; if (encosta && (passa[i] -= dt) <= 0 && dentroDeAlguem(i)) { // só acaba quando já saiu do outro
      passa[i] = 0.3f; if (imovel[i] > ajuste.passaPor) { ++apertou[i]; passa[i] = ajuste.passaPor; imovel[i] = 0; } // raspar não bastou: é outra tentativa (sem contar, ficava aqui para sempre encostado numa viatura parada)
    }
    // preso num nó de carros: desvia de quem está parado; muito depois, passa devagar
    float ladoFixo = 0; bool esperaVir = false; const bool fixo = !direto[i] && contornar(i, E.w, E.len, forcando, ladoFixo, esperaVir); // carro quebrado, estacionado, corpo no chão…
    if (fixo && !esperaVir) lateral = ladoFixo;
    if (encosta) lateral = 0; // passa pela própria faixa, não de frente para os outros
    { const float passo = std::min((0.35f + 0.4f * speed[i]), 1.6f) * dt, q = std::clamp(lateral - cede[i], -passo, passo); cede[i] += q;
      // rodovia de mão única: os mais ligeiros e a viatura com pressa vão para a faixa da esquerda, aos poucos e com a vaga livre; na volta à rua comum, todos à direita
      const bool ligeiro = E.unica && E.w >= ajuste.viaExpressa && !duasRodas(type[i]) && type[i] != CarType::ONIBUS && type[i] != CarType::CAMINHAO && type[i] != CarType::TRATOR && (chase || (i * 7 + mesh[i]) % 10 >= 5);
      const float quer = ligeiro ? -2.f * laneOffset(E.w) : 0.f, falta2 = quer - pista[i]; float muda = 0;
      if (std::fabs(falta2) > 0.01f && (!ligeiro || std::fabs(falta2) < 2.f || vagaLivre(i, x[i] - std::cos(yaw[i]) * falta2, z[i] + std::sin(yaw[i]) * falta2, std::sin(yaw[i]), std::cos(yaw[i])))) { const float passoP = std::min(0.3f * speed[i], ligeiro ? 1.6f : 2.6f) * dt; muda = std::clamp(falta2, -passoP, passoP); pista[i] += muda; }
      vCede[i] += ((q + muda) / std::max(dt, 1e-3f) * std::min(1.f, speed[i]) - vCede[i]) * std::min(1.f, dt * 5.f); }
    const bool pesado = type[i] == CarType::ONIBUS || type[i] == CarType::CAMINHAO || type[i] == CarType::TRATOR;
    const float pressa = pedalada(type[i]) ? 0.48f : type[i] == CarType::TRATOR ? 0.55f : pesado ? 0.8f : type[i] == CarType::MOTO ? 1.12f : 0.86f + 0.032f * float((i * 7 + mesh[i]) % 10); // cada motorista tem o seu jeito
    float target = alvo[i] && !guiado[i] ? vAlvo[i] : fuga[i] ? 15.f : chase ? std::max(17.f, cruzeiro(E.w) * ajuste.policiaRodovia) : cruzeiro(E.w) * pressa * ajuste.cautela;
    const bool rapida = E.w >= ajuste.viaExpressa && !chase && !alvo[i] && !fuga[i]; if (rapida && pesado) target = std::min(target, ajuste.pesadoRodovia);
    // o que está à frente: outros carros, o jogador e pedestres na pista (medido entre os para-choques)
    const float fx = std::sin(yaw[i]), fz = std::cos(yaw[i]), alcance = 9.f + speed[i] * 1.3f + (speed[i] > 15.f ? (speed[i] - 15.f) * (speed[i] - 15.f) * 0.25f : 0.f), perto = (alcance + sp.halfL + 8.f) * 1.42f;
    float vao = 99; int quem = -1; // quem: -2 jogador, -3 pedestre, k carro
    auto test = [&](float ox, float oz, float meio, float lado, int id) {
      const float vx = ox - x[i], vz = oz - z[i]; if (std::fabs(vx) + std::fabs(vz) > perto) return; // descarte barato: a maioria está longe
      const float along = vx * fx + vz * fz, livre = along - sp.halfL - meio;
      if (along > 0 && livre < alcance && std::fabs(vx * fz - vz * fx) < sp.halfW + lado && livre < vao) { vao = livre; quem = id; }
    };
    const float ultimo = ajuste.ultimoCaso * (fis[i] == VOLTANDO ? 0.5f : 1.f);
    if (!encosta && !freio[i] && ((guiado[i] && imovel[i] > ajuste.ultimoGuiado) || travado[i] > ((alvo[i] && !guiado[i]) || fuga[i] ? ajuste.impaciencia : ultimo) || imovel[i] > (cop[i] && alerta && !parado[i] ? ajuste.ultimoPolicia : ultimo + 4.f)) && !(naFrente[i] >= 0 && imovel[i] < 1.7f * ajuste.ultimoCaso)) { // quem só está na fila espera: o primeiro dela é que abre caminho
      if (!alvo[i] && !fuga[i] && !cop[i] && d > ajuste.saiDeCena && (x[i] - px) * camF.x + (z[i] - pz) * camF.z < 0) { despawn(phys, i); continue; } // ninguém está vendo: sai, em vez de passar encostando
      ++apertou[i]; if (apertou[i] >= ajuste.apertaAntes) Log::info("RJ: trânsito preso: o veículo %d passa por dentro do que o prende", i);
      passa[i] = ajuste.passaPor; travado[i] = imovel[i] = 0; ++fantasmas; fantasmasVistos += d < 60.f && (x[i] - px) * camF.x + (z[i] - pz) * camF.z > 0.6f * d;
    }
    for (int k = 0; k < N; ++k)
        if (k != i && act[k] && (!encosta || naMinhaFrente(i, k)) && std::fabs(x[k] - x[i]) + std::fabs(z[k] - z[i]) < perto && std::sin(yaw[k]) * fx + std::cos(yaw[k]) * fz > -0.6f) test(x[k], z[k], carSpec(type[k]).halfL * 0.95f, carSpec(type[k]).halfW + 0.15f, k); // quem vem na outra mão não conta
    if (i != comJogador && (!chase || cv < 0 || (alvo[i] && educado[i]))) test(px, pz, cv >= 0 ? 2.1f : 0.4f, cv >= 0 ? 1.0f : 0.7f, -2); // a pé, até a viatura freia: ela cerca, não atropela
    if (d < 90.f && gente) for (std::size_t k = 0; k < std::size_t(Peds::N); ++k) if (gente->act[k] && gente->state[k] != Peds::NALOJA) { const bool deitado = gente->state[k] == Peds::CAIDO, vai = insiste[i] > 0 && !deitado; test(gente->x[k], gente->z[k], vai ? 0.3f : 0.9f, vai ? 0.1f : 0.45f, deitado ? -4 : -3); } // viatura e ambulância também freiam para gente
    if ((empurra[i] -= dt) <= 0 && travado[i] > ajuste.empurraDe && nObst > nPesados && !chase) { empurra[i] = 4.f; ++empurroes; }
    if (!encosta) for (int k = 0; k < obstaculos(i); ++k) { const Caixa2D &o = obst[k]; const float c = std::fabs(o.fx * fx + o.fz * fz); test(o.x, o.z, o.hl * c + o.hw * (1.f - c), o.hw * c + o.hl * (1.f - c) + 0.15f, -4); } // -4: não sai sozinho
    if (barrado[i] && quem == -1) quem = -4;
    porque[i] = quem;
    if (lateral > 0 && !fixo) target = std::min(target, 4.f); // devagar, enquanto ela passa
    if (fixo) target = std::min(target, ajuste.desvio);
    if (empurra[i] > 0) target = std::min(target, ajuste.vEmpurra);
    if (insiste[i] > 0) { insiste[i] -= dt; target = std::min(target, ajuste.vInsiste); }
    if (vao < ajuste.folga && !(insiste[i] > 0 && quem == -3 && vao > 0.05f)) target = fixo && !esperaVir && vao > 0.5f ? std::min(target, 0.9f) : 0.f; else if (vao < alcance) target = std::min(target, std::max(0.f, vao - ajuste.folga) * 1.1f + 0.4f);
    if (speed[i] > 15.f && vao < alcance) { const float dele = quem >= 0 ? speed[std::size_t(quem)] : 0.f; target = std::min(target, std::sqrt(dele * dele + 2.f * ajuste.freada * std::max(0.f, vao - ajuste.folga))); } // na estrada, freia de longe para quem está parado
    chegou[i] = false;
    if (policial && edge[i] == polE && (cv < 0 || !polVisto)) { // na rua do alvo: freia para parar ao lado dele
      const float len = g.edges[std::size_t(polE)].len, resta = (dir[i] > 0 ? polT : len - polT) - t[i];
      if (resta > 0) target = std::min(target, std::sqrt(2.f * ajuste.freada * std::max(0.f, resta - 6.f))); else if (resta > -30.f) target = 0;
      chegou[i] = resta < 9.f && resta > -34.f && speed[i] < 1.6f;
    }
    if (policial && !polVisto && dp < 16.f) { target = 0; chegou[i] = chegou[i] || speed[i] < 1.6f; } // chegou onde ele foi visto: para e os policiais descem (e o trânsito contorna a viatura)
    else if (policial && cv < 0 && polVisto && dp < 60.f) { // a pé: para antes, não atropela; parou perto, fica
      if ((dp < 28.f || imovel[i] > 5.f) && speed[i] < 1.6f) { target = 0; chegou[i] = true; } /* presa no trânsito a uma quadra: os policiais descem e vão a pé */ else target = std::min(target, std::sqrt(2.f * ajuste.freada * std::max(0.f, dp - 11.f)));
    }
    if (freio[i]) target = 0; // o jogador fechou o alvo
    for (int k = 0; k < MAX_ZONAS; ++k) // zona de lentidão (acontecimento real): trânsito pesado
      if (zr[k] > 0 && !cop[i] && !fuga[i] && (x[i] - zx[k]) * (x[i] - zx[k]) + (z[i] - zz[k]) * (z[i] - zz[k]) < zr[k] * zr[k]) target = std::min(target, zv[k]);
    const float falta = E.len - t[i];
    bool noSinal = false;
    if (!chase) {
      const std::uint32_t fim = dir[i] > 0 ? E.b : E.a, ini = dir[i] > 0 ? E.a : E.b;
      const float ex = (g.nodes[fim].x - g.nodes[ini].x) / E.len, ez = (g.nodes[fim].z - g.nodes[ini].z) / E.len;
      // próxima esquina: dá seta e reduz conforme a curva (continuação da mesma rua não reduz)
      if (falta < std::max(30.f, speed[i] * speed[i] / (2.f * ajuste.freada))) {
        seta[i] = 0;
        if (const int ne = nextEdge(g, i, px, pz); ne >= 0) {
          const RoadGraph::Edge &O = g.edges[std::size_t(ne)]; const RoadGraph::Node &Q = g.nodes[O.a == fim ? O.b : O.a];
          const float ox = (Q.x - g.nodes[fim].x) / O.len, oz = (Q.z - g.nodes[fim].z) / O.len, giro = ex * oz - ez * ox, reto = ex * ox + ez * oz; // giro > 0: direita
          if (std::fabs(giro) > 0.45f && g.nodes[fim].count > 2) seta[i] = giro > 0 ? 1 : -1;
          const float vCurva = reto > 0.92f ? 99.f : reto > 0.7f ? 8.f : pesado ? 3.8f : 5.2f;
          target = std::min(target, std::sqrt(std::min(vCurva * vCurva, rapida ? std::pow(std::max(cruzeiro(O.w) * 1.15f, 10.f), 2.f) : 1e9f) + // saindo da rodovia, chega à rua já na velocidade dela
                                              2.f * ajuste.freada * std::max(0.f, falta - 5.f)));
        } else { target = std::min(target, falta < sp.halfL + 8.f ? 2.f : 4.f); if (!chase && !cena[i] && !E.unica && falta < sp.halfL + 2.5f && d < 140.f) { comecarManobra(i); target = 0; } } // fim da rua: manobra para voltar
      } else seta[i] = 0;
      // esquina sem sinal: quem está mais perto passa primeiro; e ninguém entra nela se a saída está cheia
      cruzando[i] = false; int prox = -1;
      if (!encosta && imovel[i] < ajuste.cansaSaida && falta < ajuste.cruza && falta > sp.halfL + 0.8f && g.nodes[fim].count > 2 && (prox = nextEdge(g, i, px, pz)) >= 0 && saidaCheia(g, i, prox, fim)) { cruzando[i] = true; target = std::min(target, falta < sp.halfL + 3.f ? 0.f : std::sqrt(2.f * ajuste.freada * std::max(0.f, falta - sp.halfL - 2.6f))); }
      if (!encosta && imovel[i] < ajuste.cansaVez && falta < ajuste.cruza && !(rapida && speed[i] > 12.f) && g.nodes[fim].count > 2 && (!sinais || sinais->noNo(fim) < 0) && daAVez(g, i, falta)) { cruzando[i] = true; target = std::min(target, falta < sp.halfL + 4.2f && falta > sp.halfL + 1.5f ? 0.f : std::sqrt(2.f * ajuste.freada * std::max(0.f, falta - sp.halfL - 4.f))); }
      // semáforo: para na linha de retenção no vermelho, e no amarelo se der tempo de parar
      if (const int k = sinais ? sinais->noNo(fim) : -1; k >= 0) {
        const float linha = falta - sinais->recuo(k) - sp.halfL;
        const auto luz = sinais->luz(k, ex, ez);
        if (linha > -1.5f && linha < std::max(45.f, speed[i] * speed[i] / (1.4f * ajuste.freada)) && (luz == Semaforos::VERMELHO || (luz == Semaforos::AMARELO && linha > speed[i] * speed[i] / (2.f * ajuste.freada + 1.f)))) {
          target = std::min(target, linha < 0.4f ? 0.f : std::sqrt(2.f * ajuste.freada * 0.7f * linha)); noSinal = true;
        }
      }
    } else seta[i] = 0;
    // travado atrás de carro (não de sinal, pedestre ou fila que anda): perde a paciência; atrás do jogador, buzina
    esperaGente[i] = quem == -3 && speed[i] < 0.5f ? esperaGente[i] + dt : std::max(0.f, esperaGente[i] - 0.5f * dt);
    if (esperaGente[i] > ajuste.paciencia && gente) { gente->darPassagem(g, x[i] + fx * (sp.halfL + 1.5f), z[i] + fz * (sp.halfL + 1.5f), sp.halfW + 1.8f, fx, fz); esperaGente[i] = 0; insiste[i] = ajuste.insiste; } // um esperava o outro: quem está a pé sai da frente
    naFrente[i] = std::int8_t(quem >= 0 && !parado[std::size_t(quem)] && fis[std::size_t(quem)] != AVARIADO && naMinhaFrente(i, quem) ? quem : -1);
    vermelho[i] = noSinal || (quem >= 0 && naFila[i] < 14 && vermelho[std::size_t(quem)]);
    if (speed[i] > 1.f && passa[i] <= 0) apertou[i] = 0;
    imovel[i] = speed[i] > 1.f ? 0.f : vermelho[i] ? imovel[i] : imovel[i] + dt;
    const bool espera1 = noSinal || (quem == -3 && esperaGente[i] < ajuste.paciencia) || cruzando[i]; naFila[i] = espera1 ? 0 : !barrado[i] && quem >= 0 && fila[std::size_t(quem)] && speed[i] < 2.f ? std::int8_t(std::min(20, naFila[std::size_t(quem)] + 1)) : std::int8_t(20);
    fila[i] = naFila[i] < 14; // atrás de quem espera também é espera, não nó
    if (speed[i] < 0.3f && quem != -1 && !fila[i]) {
      travado[i] += dt;
      if (quem == -2 && travado[i] > 2.5f && std::fmod(travado[i], 4.f) < 0.5f && d < 30.f) buzinando = 0.3f;
    } else if (speed[i] > 1.5f) travado[i] = std::max(0.f, travado[i] - (forcando ? 3.f * dt : ajuste.impaciencia));
    if (re[i] > 0) { // presa: ré pela própria faixa, abrindo espaço, e tenta de novo
      re[i] -= dt; speed[i] = 0; const float a = vagaLivre(i, x[i] - fx * 1.2f, z[i] - fz * 1.2f, fx, fz) ? std::min(2.8f * dt, t[i]) : 0.f; if (a <= 0) re[i] = std::min(re[i], 1e-4f); // até encostar em quem está atrás
      const Caixa2D antes = caixa(i); const float y0 = y[i], yaw0 = yaw[i], atraso0 = atraso[i], pitch0 = pitch[i];
      t[i] -= a; wheelRot[i] -= a / carSpec(type[i]).wheelR; freando[i] = false; pose(i, g, ter, dt);
      if (encostou(i, antes)) { x[i] = antes.x; z[i] = antes.z; y[i] = y0; yaw[i] = yaw0; atraso[i] = atraso0; pitch[i] = pitch0; t[i] += a; re[i] = std::min(re[i], 1e-4f); }
      levar(phys, int(i), dt);
      if (re[i] <= 0) { repath[i] = 0; re[i] = -7.f; } // negativo: tempo para tentar passar antes de dar ré de novo
      continue;
    }
    re[i] = std::min(0.f, re[i] + dt);
    if (policial && re[i] == 0 && travado[i] > 2.4f && quem != -2 && dp > 14.f && t[i] > 2.f) { re[i] = 1.7f; ++res; travado[i] = ajuste.impaciencia + 0.6f; continue; }
    if (!chase && !cena[i] && !encosta && !parado[i] && esperaVez[i] == 0 && speed[i] < 0.2f && imovel[i] > ajuste.destranca + 0.8f * float((i * 5) % 4) && naFrente[i] < 0 && !vermelho[i] && quem != -3 && quem != -2) { // trancado na esquina com quem vem de outra rua: dá ré e deixa o outro sair
      const bool trancado = (barrado[i] && noQue[i] >= 0 && noQue[i] < 1000) || quem >= 0; if (trancado && vagaLivre(i, x[i] - fx * 1.2f, z[i] - fz * 1.2f, fx, fz)) { recuo[i] = ajuste.recua; ++recuos; seta[i] = 0; continue; }
    }
    if (!chase && re[i] == 0 && t[i] > 4.f && ((barrado[i] && travado[i] > 4.f) || (travado[i] > 12.f && travado[i] < 13.f) || (travado[i] > 21.f && travado[i] < 22.f)) && vagaLivre(i, x[i] - fx * 2.5f, z[i] - fz * 2.5f, fx, fz)) { re[i] = 1.4f; ++res; travado[i] += 1.f; continue; } // o motorista comum também dá ré para abrir espaço
    if (!chase && !encosta && travado[i] > ajuste.retorna && !E.unica && fis[i] == NA_FAIXA && falta > 6.f && t[i] > 6.f && (quem == -4 || (quem >= 0 && (parado[std::size_t(quem)] || fis[std::size_t(quem)] == AVARIADO)))) { // rua fechada: faz o retorno, se a outra mão está livre
      const float o2 = 2.f * laneOffset(E.w), qx = x[i] + fz * o2, qz = z[i] - fx * o2;
      if (relogio >= manDescansa[i] && vagaLivre(i, qx, qz, -fx, -fz) && vagaLivre(i, x[i] + fx * 2.f + fz * o2 * 0.5f, z[i] + fz * 2.f - fx * o2 * 0.5f, fz, -fx)) { // cabe também atravessado
        travado[i] = 0; cede[i] = vCede[i] = 0; comecarManobra(i); continue;
      }
    }
    if (esperaVez[i] > 0) { esperaVez[i] = std::max(0.f, esperaVez[i] - dt); target = 0; } else esperaVez[i] = std::min(0.f, esperaVez[i] + dt); // negativo: não tenta a ré de novo já
    if (encosta && quem != -3) target = std::min(std::max(target, 1.8f), 2.5f);
    if (encosta && juntoComOutro(i)) target = 0; // os dois se espremendo para o mesmo lado, na mesma velocidade, nunca se separavam: o de trás espera
    if (fis[i] == VOLTANDO) target = std::min(target, 4.f);
    freando[i] = target < speed[i] - 0.8f || (speed[i] < 0.3f && target < 0.3f);
    speed[i] += std::clamp(target - speed[i], (pesado ? -6.f : -9.f) * dt, (pesado ? 1.6f : type[i] == CarType::MOTO ? 4.5f : 3.f) * (chase ? 1.4f : 1.f) * dt);
    if (speed[i] < 0) speed[i] = 0;
    const Caixa2D antes = caixa(i); const float t0 = t[i], y0 = y[i], yaw0 = yaw[i], atraso0 = atraso[i], pitch0 = pitch[i]; const int e0 = edge[i];
    t[i] += speed[i] * dt;
    wheelRot[i] += speed[i] * dtQuadro / carSpec(type[i]).wheelR; // os quadros pulados já giraram a roda
    // viatura: caminho A* até o jogador (refeito a cada 1,5 s, com limite de iterações)
    if ((chase || (guiado[i] && dest[i] >= 0)) && (repath[i] -= dt) <= 0) {
      repath[i] = 1.5f;
      const int from = int(dir[i] > 0 ? E.b : E.a);
      const int to = (alvo[i] || fuga[i]) ? dest[i] : pq >= 0 ? g.nearestNode(x[std::size_t(pq)], z[std::size_t(pq)]) : polE < 0 ? g.nearestNode(polX, polZ) : int(g.edges[std::size_t(polE)].b); // sempre a mesma ponta da rua do alvo (trocar no meio fazia a viatura rodar o quarteirão); dali, ou passando por ela, entra na rua
      pathLen[i] = g.astar(from, to, path[i].data(), PATH, 5000, true);
      if (policial && polE >= 0 && pathLen[i] == 0) pathLen[i] = g.astar(from, g.nearestNode(polX, polZ), path[i].data(), PATH, 5000, true); // rua solta da malha: o cruzamento mais perto
      if (policial && pathLen[i] == 0 && d > 60.f) { despawn(phys, i); continue; } // nasceu num trecho sem ligação com o alvo: outra vem por outro lado
      pathPos[i] = pathLen[i] - 1; // caminho vem do fim para o começo
    }
    while (t[i] >= g.edges[std::size_t(edge[i])].len) {
      const RoadGraph::Edge &C = g.edges[std::size_t(edge[i])];
      t[i] -= C.len;
      const std::uint32_t nd = dir[i] > 0 ? C.b : C.a;
      int ne = -1;
      if (chase && pathLen[i] > 1 && pathPos[i] > 0) { // segue o caminho do A*: próxima aresta liga nd ao próximo nó
        while (pathPos[i] > 0 && path[i][std::size_t(pathPos[i])] != int(nd)) --pathPos[i];
        const int nxt = pathPos[i] > 0 ? path[i][std::size_t(pathPos[i] - 1)] : -1;
        const RoadGraph::Node &Nd = g.nodes[nd];
        for (std::uint32_t k = Nd.first; k < Nd.first + Nd.count && nxt >= 0; ++k) { const RoadGraph::Edge &O = g.edges[g.adj[k]]; if (int(O.a == nd ? O.b : O.a) == nxt) ne = int(g.adj[k]); }
      }
      if (ne < 0 && policial && polE >= 0 && edge[i] != polE && (g.edges[std::size_t(polE)].a == nd || g.edges[std::size_t(polE)].b == nd)) ne = polE;
      if (ne < 0) ne = nextEdge(g, i, px, pz);
      if (ne < 0) { dir[i] = -dir[i]; t[i] = 0; break; } // rua sem saída: volta
      const RoadGraph::Edge &O = g.edges[std::size_t(ne)];
      if (O.unica && O.a != nd && !C.unica && !chase && !alvo[i] && !guiado[i] && !cena[i] && d > ajuste.somePerto) { despawn(phys, i); break; } // única saída é a contramão: vai embora fora da vista
      edge[i] = ne; dir[i] = O.a == nd ? 1 : -1;
    }
    if (!act[i]) continue;
    // viatura bem perto e com o caminho livre: sai da faixa e vai até o jogador, virando como um carro (antes ela escorregava de lado e cortava por dentro das casas)
    { const float ax = px - x[i], az = pz - z[i], al = std::sqrt(ax * ax + az * az) + 1e-3f;
      bool vai = policial && !parado[i] && cv >= 0 && polVisto && fis[i] == NA_FAIXA && al < NPC_CONFIG.policia.reto && al > 5.f;
      if (vai && (direto[i] || (quadro + std::uint32_t(i)) % 8u == 0)) vai = Percepcao::livre(phys, {x[i], y[i] + 0.3f, z[i]}, {px, y[i] + 0.3f, pz}); else vai = vai && direto[i];
      if (vai) {
        t[i] = std::max(0.f, t[i] - speed[i] * dt); direto[i] = true;
        yaw[i] += std::clamp(std::remainder(std::atan2(ax, az) - yaw[i], 2 * PI), -1.6f * dt, 1.6f * dt) * std::min(1.f, speed[i] * 0.4f);
        const float vx = std::sin(yaw[i]), vz = std::cos(yaw[i]), a = std::min(speed[i] * dt, std::max(0.f, al - 4.5f));
        if (vagaLivre(i, x[i] + vx * (a + 0.4f), z[i] + vz * (a + 0.4f), vx, vz) && Percepcao::livre(phys, {x[i], y[i] + 0.3f, z[i]}, {x[i] + vx * (sp.halfL + 0.8f), y[i] + 0.3f, z[i] + vz * (sp.halfL + 0.8f)})) { x[i] += vx * a; z[i] += vz * a; } else speed[i] = 0;
        y[i] = ter.height(x[i], z[i]) + LIFT;
      } else if (direto[i]) { direto[i] = false; if (!voltarParaFaixa(g, ter, i, dt)) direto[i] = true; }
    }
    if (d < 130.f && (quadro + std::uint32_t(i)) % 6u == 0) medirAperto(phys, g, ter, i);
    aperto[i] += std::clamp(apertoAlvo[i] - aperto[i], -0.8f * dt, 1.6f * dt);
    if (!direto[i]) pose(i, g, ter, dt);
    if (pq >= 0 && std::hypot(x[std::size_t(pq)] - x[i], z[std::size_t(pq)] - z[i]) < 25.f) { // perto do fugitivo: vai direto nele
      const float vx = x[std::size_t(pq)] - x[i], vz = z[std::size_t(pq)] - z[i], vl = std::sqrt(vx * vx + vz * vz) + 1e-6f;
      x[i] += vx / vl * std::min(speed[i] * dt, std::max(0.f, vl - 5.f)); z[i] += vz / vl * std::min(speed[i] * dt, std::max(0.f, vl - 5.f));
      yaw[i] = std::atan2(vx, vz); y[i] = ter.height(x[i], z[i]) + LIFT;
    }
    // a carroceria nunca entra em outra: o passo que encostaria é desfeito
    barrado[i] = encostou(i, antes, encosta); // no último recurso passa por carro, nunca por gente
    noQue[i] = barrado[i] ? esbarrou : -1;
    if (barrado[i] && esbarrou >= 2000 && imovel[i] > 2.5f && (quadro + std::uint32_t(i)) % 90u == 0) { const auto k = std::size_t(esbarrou - 2000); gente->darPassagem(g, gente->x[k], gente->z[k], 0.3f, std::sin(yaw0), std::cos(yaw0)); } // a pessoa está ao lado, no caminho da curva: pede licença a ela também
    if (barrado[i]) { x[i] = antes.x; z[i] = antes.z; y[i] = y0; yaw[i] = yaw0; atraso[i] = atraso0; pitch[i] = pitch0; if (edge[i] == e0) t[i] = std::min(t0, t[i]); else t[i] = 0; speed[i] = 0; }
    // corpo cinemático acompanha (o Jolt calcula a velocidade: colisão de verdade com o carro do jogador)
    levar(phys, int(i), dt);
  }
}

bool Traffic::naMinhaFrente(int i, int k) const {
  const float fx = std::sin(yaw[i]), fz = std::cos(yaw[i]);
  if ((x[k] - x[i]) * fx + (z[k] - z[i]) * fz < carSpec(type[k]).halfL) return false; // ao lado ou atrás não conta: dois lado a lado se travavam para sempre
  return std::sin(yaw[k]) * fx + std::cos(yaw[k]) * fz > 0.7f && Caixa2D::folga(caixa(i), caixa(k)) > -0.5f; // encostado de leve ainda é "atrás dele": senão, no último recurso, atravessava o carro inteiro
}

bool Traffic::encostou(int i, const Caixa2D &antes, bool soGente) const {
  const Caixa2D eu = caixa(i);
  const auto entra = [&](const Caixa2D &o, float min) { if (std::fabs(o.x - eu.x) + std::fabs(o.z - eu.z) > 18.f) return false; const float f = Caixa2D::folga(eu, o); return f < min && f < Caixa2D::folga(antes, o) - 1e-4f; }; // afastar-se de quem já está encostado pode
  // de lado (cruzando a esquina ou vindo na outra mão) a ponta da lataria pode raspar de leve: exigir folga ali travava os dois para sempre
  const float deLado = imovel[i] > ajuste.cansaRaspar ? -ajuste.raspaMais : -ajuste.raspa;
  for (int k = 0; k < N; ++k) if (k != i && act[k] && !(soGente && apertou[i] >= ajuste.apertaAntes && !naMinhaFrente(i, k)) && entra(caixa(k), soGente && !naMinhaFrente(i, k) ? -ajuste.raspaMuito : !cop[i] && fis[k] == NA_FAIXA && !parado[k] && std::sin(yaw[k]) * eu.fx + std::cos(yaw[k]) * eu.fz < 0.8f ? deLado : 0.06f)) { esbarrou = k; return true; }
  if (!soGente) for (int k = 0; k < obstaculos(i); ++k) if (entra(obst[k], 0.06f)) { esbarrou = 1000 + k; return true; }
  if (gente && speed[i] < NPC_CONFIG.corpo.derruba) for (std::size_t k = 0; k < std::size_t(Peds::N); ++k) if (gente->act[k] && gente->state[k] != Peds::NALOJA && entra({gente->x[k], gente->z[k], 0, 1, 0.24f, 0.24f}, 0.02f)) { esbarrou = 2000 + int(k); return true; } // devagar, para na hora; correndo, é atropelamento (ai/Peds)
  return false;
}

bool Traffic::vagaLivre(int i, float px, float pz, float fx, float fz) const {
  const CarSpec &s = carSpec(cop[i] ? CarType::VIATURA : type[i]); const Caixa2D eu{px, pz, fx, fz, s.halfW, s.halfL};
  for (int k = 0; k < N; ++k) if (k != i && act[k] && std::fabs(x[k] - px) + std::fabs(z[k] - pz) < 16.f && Caixa2D::folga(eu, caixa(k)) < 0.25f && Caixa2D::folga(caixa(i), caixa(k)) > -0.2f) return false; // quem já está encostado não impede de sair
  for (int k = 0; k < obstaculos(i); ++k) if (std::fabs(obst[k].x - px) + std::fabs(obst[k].z - pz) < 16.f && Caixa2D::folga(eu, obst[k]) < 0.25f) return false;
  if (gente) for (std::size_t k = 0; k < std::size_t(Peds::N); ++k) if (gente->act[k] && gente->state[k] != Peds::NALOJA && std::fabs(gente->x[k] - px) + std::fabs(gente->z[k] - pz) < 9.f && Caixa2D::folga(eu, {gente->x[k], gente->z[k], 0, 1, 0.3f, 0.3f}) < 0) return false;
  return true;
}

bool Traffic::dentroDeAlguem(int i) const {
  const Caixa2D eu = caixa(i);
  for (int k = 0; k < N; ++k) if (k != i && act[k] && std::fabs(x[k] - x[i]) + std::fabs(z[k] - z[i]) < 18.f && Caixa2D::folga(eu, caixa(k)) < -0.05f) return true;
  return false;
}

bool Traffic::juntoComOutro(int i) const {
  const Caixa2D eu = caixa(i); const float fx = std::sin(yaw[i]), fz = std::cos(yaw[i]);
  for (int k = 0; k < N; ++k) {
    if (k == i || !act[k] || passa[k] <= 0 || std::fabs(x[k] - x[i]) + std::fabs(z[k] - z[i]) >= 18.f || std::sin(yaw[k]) * fx + std::cos(yaw[k]) * fz < 0.7f || Caixa2D::folga(eu, caixa(k)) >= -0.05f) continue;
    const float frente = (x[k] - x[i]) * fx + (z[k] - z[i]) * fz;
    if (frente > 0.1f || (frente > -0.1f && k < i)) return true; // lado a lado: sai primeiro o de número menor
  }
  return false;
}

bool Traffic::saidaCheia(const RoadGraph &g, int i, int proxima, std::uint32_t no) const {
  const float meu = carSpec(type[i]).halfL * 2.f + 1.6f; const RoadGraph::Edge &O = g.edges[std::size_t(proxima)]; if (O.len < meu + 2.f) return false;
  for (int k = 0; k < N; ++k) if (k != i && act[k] && edge[k] == proxima && speed[k] < 0.8f && (dir[k] > 0 ? O.a : O.b) == no && t[k] < meu + carSpec(type[k]).halfL) return true;
  return false;
}

int Traffic::rota(const RoadGraph &g, int i, Vector3 *q, int max) const {
  if (!act[i] || max < 2) return 0;
  int n = 0; q[n++] = {x[i], y[i] + 0.4f, z[i]};
  const RoadGraph::Edge &E = g.edges[std::size_t(edge[i])]; const RoadGraph::Node &F = g.nodes[dir[i] > 0 ? E.b : E.a]; q[n++] = {F.x, y[i] + 0.4f, F.z};
  if (pathLen[i] > 1) for (int k = pathPos[i]; k >= 0 && n < max; --k) if (path[i][std::size_t(k)] >= 0 && path[i][std::size_t(k)] < int(g.nodes.size())) { const RoadGraph::Node &P = g.nodes[std::size_t(path[i][std::size_t(k)])]; q[n++] = {P.x, y[i] + 0.4f, P.z}; }
  return n;
}

bool Traffic::daAVez(const RoadGraph &g, int i, float falta) const {
  const RoadGraph::Edge &E = g.edges[std::size_t(edge[i])]; const std::uint32_t fim = dir[i] > 0 ? E.b : E.a;
  const float fx = std::sin(yaw[i]), fz = std::cos(yaw[i]), nx = g.nodes[fim].x, nz = g.nodes[fim].z;
  for (int k = 0; k < N; ++k) {
    if (k == i || !act[k] || parado[k] || fis[k] == AVARIADO || speed[k] < 0.6f || std::fabs(x[k] - nx) + std::fabs(z[k] - nz) > ajuste.cruza * 1.5f) continue;
    if (std::fabs(std::sin(yaw[k]) * fx + std::cos(yaw[k]) * fz) > 0.75f) continue; // mesma rua: a distância entre os carros já resolve
    const RoadGraph::Edge &K = g.edges[std::size_t(edge[k])];
    if ((dir[k] > 0 ? K.b : K.a) == fim) { const float fk = K.len - t[k]; if (edge[k] != edge[i] && !cruzando[k] && (fk < falta - 0.6f || (fk < falta + 0.6f && k < i))) return true; }
    else if ((dir[k] > 0 ? K.a : K.b) == fim && t[k] < 6.f) return true; // ainda saindo da esquina
  }
  return false;
}

bool Traffic::contornar(int i, float largura, float comp, bool forcando, float &lado, bool &espera) const {
  const CarSpec &sp = carSpec(type[i]); const float fx = std::sin(yaw[i]), fz = std::cos(yaw[i]), alcance = 10.f + speed[i] * 1.4f; // direita = (-fz, fx)
  float esq = 1e9f, dirt = -1e9f, fim = 0;
  const auto ve = [&](const Caixa2D &o, float antes) {
    const float vx = o.x - x[i], vz = o.z - z[i]; if (std::fabs(vx) + std::fabs(vz) > (alcance + 12.f) * 1.42f) return;
    const float c = std::fabs(o.fx * fx + o.fz * fz), s = std::fabs(o.fx * fz - o.fz * fx), ml = o.hl * c + o.hw * s, mw = o.hw * c + o.hl * s, along = vx * fx + vz * fz, lat = vz * fx - vx * fz + cede[i];
    if (along < -sp.halfL - ml - antes || along > alcance + sp.halfL + ml || std::fabs(lat) > sp.halfW + mw + 0.2f) return;
    esq = std::min(esq, lat - mw); dirt = std::max(dirt, lat + mw); fim = std::max(fim, along + ml);
  };
  // quem está parado na mesma rua, no mesmo sentido e perto da esquina é fila: passar por fora leva à contramão, de frente com quem vem, e a rua fecha de vez
  const auto naFilaDaEsquina = [&](int k) { return edge[k] == edge[i] && dir[k] == dir[i] && fis[k] == NA_FAIXA && comp - t[k] < ajuste.filaEsquina; };
  for (int k = 0; k < obstaculos(i); ++k) ve(obst[k], 0.6f);
  for (int k = 0; k < N; ++k) if (k != i && act[k] && (parado[k] || fis[k] == AVARIADO || (fis[k] == SOLTO && speed[k] < 0.4f) || (forcando && speed[k] < 0.3f && !fila[k] && !naFilaDaEsquina(k)) || (cop[k] && chegou[k] && speed[k] < 0.3f) /* viatura parada na ocorrência: contorna, como um carro estacionado */)) ve(caixa(k), 0.6f);
  if (gente) for (std::size_t k = 0; k < std::size_t(Peds::N); ++k) if (gente->act[k] && (gente->state[k] == Peds::CAIDO || (gente->state[k] != Peds::NALOJA && esperaGente[i] > ajuste.paciencia))) ve({gente->x[k], gente->z[k], 0, 1, 0.75f, 0.75f}, 0.3f);
  if (dirt < esq) return false;
  const float off = laneOffset(largura) + pista[i], a = esq - sp.halfW - ajuste.folgaLado, b = dirt + sp.halfW + ajuste.folgaLado, meia = largura * 0.5f;
  const bool podeE = off + a > -(meia - sp.halfW) - 0.3f, podeD = off + b < meia - sp.halfW + 0.4f; // sem subir na calçada
  if (!podeE && !podeD) { espera = true; return true; } // rua fechada
  const bool vaiE = podeE && (!podeD || -a <= b); lado = vaiE ? a : b;
  if (vaiE && off + a - sp.halfW < 0.2f && cede[i] > a * 0.5f) // invade a outra mão: só com ela livre (quem já saiu termina)
    for (int k = 0; k < N && !espera; ++k) {
      if (k == i || !act[k] || parado[k] || fis[k] == AVARIADO || std::sin(yaw[k]) * fx + std::cos(yaw[k]) * fz > -0.5f) continue;
      const float vx = x[k] - x[i], vz = z[k] - z[i], along = vx * fx + vz * fz; espera = along > 0 && along < (speed[k] < 0.4f ? fim + sp.halfL * 2.f + 7.f : ajuste.vemVindo + 1.5f * speed[k]) && std::fabs(vz * fx - vx * fz) < 6.f;
    }
  return true;
}

Matrix Traffic::matriz(int i) const { // o asfalto é desenhado acima do chão da física
  if (fis[i] == SOLTO || fis[i] == AVARIADO) return MatrixMultiply(QuaternionToMatrix(rotF[i]), MatrixTranslate(x[i], y[i] + piso[i], z[i]));
  const Matrix giro = MatrixMultiply(MatrixRotateX(pitch[i]), MatrixRotateY(rumoVisto(i)));
  Matrix m = MatrixMultiply(duasRodas(type[i]) && !cop[i] ? MatrixMultiply(MatrixRotateZ(volante[i] * std::min(0.5f, speed[i] * 0.06f)), giro) : giro, MatrixTranslate(x[i], y[i] + piso[i], z[i])); // a moto deita na curva
  m.m9 += inclF[i]; if (!duasRodas(type[i])) m.m1 += inclL[i]; // acompanha a inclinação do asfalto desenhado (poucos graus)
  return m;
}

ModelosCarro::Pose Traffic::poseDesenho(int i) const {
  ModelosCarro::Pose p; const bool pisca = std::fmod(relogio + float(i) * 0.13f, 0.8f) < 0.45f;
  p.volante = volante[i]; p.freio = freando[i]; for (std::size_t k = 0; k < 4; ++k) p.dano[k] = dano[i][k];
  const bool alerta = fis[i] == AVARIADO; if (alerta) { p.setaE = p.setaD = pisca; return p; }
  p.setaE = pisca && (seta[i] < 0 || (parado[i] && !cop[i])); p.setaD = pisca && (seta[i] > 0 || (parado[i] && !cop[i])); // parado no acidente: pisca-alerta
  return p;
}

void Traffic::desenharCarro(int i, const Material &mat, int detalhe, bool rodas, bool giroflex, bool flash) const {
  const Matrix M = matriz(i);
  const CarType ty = type[i];
  ModelosCarro::desenharCorpo(ty, cor(i), mat, M, detalhe, poseDesenho(i));
  const CarSpec &s = carSpec(ty);
  if (rodas) {
    ModelosCarro::desenharRodas(ty, mat, M, wheelRot[i], -volante[i] * 0.5f, detalhe != ModelosCarro::PERTO);
  }
  if (pedalada(ty) && rodas) ModelosCarro::desenharPedivela(mat, M, std::fmod(wheelRot[i] * 0.48f, 2 * PI));
  if (giroflex && (cop[i] || ty == CarType::VIATURA || ty == CarType::AMBULANCIA)) { // giroflex: vermelho e azul alternando; apagado em ronda
    const bool ligado = (cop[i] && (alerta || parado[i] || persegue[i] >= 0)) || ty == CarType::AMBULANCIA; const float yb = s.roof + 0.08f;
    DrawMesh(ligado && flash ? sirenR : sirenOff, mat, MatrixMultiply(MatrixTranslate(-0.3f, yb, -0.2f), M));
    DrawMesh(ligado && !flash ? ty == CarType::AMBULANCIA ? sirenR : sirenB : sirenOff, mat, MatrixMultiply(MatrixTranslate(0.3f, yb, -0.2f), M));
  }
}

// cone da câmera (meia-abertura pela diagonal da tela) contra a esfera do carro
bool Traffic::visivel(int i, const Camera3D &cam, float &d2) const {
  float fx = cam.target.x - cam.position.x, fy = cam.target.y - cam.position.y, fz = cam.target.z - cam.position.z;
  const float fl = std::sqrt(fx * fx + fy * fy + fz * fz) + 1e-6f; fx /= fl; fy /= fl; fz /= fl;
  const float asp = float(GetScreenWidth()) / float(std::max(1, GetScreenHeight()));
  const float tanD = std::tan(cam.fovy * DEG2RAD * 0.5f) * std::sqrt(1.f + asp * asp), cosA = 1.f / std::sqrt(1.f + tanD * tanD), sinA = tanD * cosA;
  const float vx = x[i] - cam.position.x, vy = y[i] - cam.position.y, vz = z[i] - cam.position.z, along = vx * fx + vy * fy + vz * fz;
  d2 = vx * vx + vy * vy + vz * vz;
  return std::sqrt(std::max(0.f, d2 - along * along)) * cosA - along * sinA <= carSpec(type[i]).halfL + 1.1f;
}

void Traffic::draw(const Material &mat, float simT, const Camera3D &cam) const {
  const bool flash = int(simT * 6) % 2;
  const float rodas2 = ajuste.rodasAte * ajuste.rodasAte, det2 = ajuste.detalheAte * ajuste.detalheAte, meio2 = ajuste.meioAte * ajuste.meioAte;
  for (int i = 0; i < N; ++i) {
    float d2;
    if (!act[i] || !visivel(i, cam, d2)) continue;
    desenharCarro(i, mat, d2 <= det2 ? ModelosCarro::PERTO : d2 <= meio2 ? ModelosCarro::MEIO : ModelosCarro::LONGE, d2 < rodas2, true, flash);
    if (d2 >= rodas2) ModelosCarro::desenharRodasFundo(type[i], mat, matriz(i));
  }
}

void Traffic::drawVidros(const Material &mat, const Camera3D &cam) const {
  const float ate = std::max(ajuste.detalheAte, ajuste.meioAte), det2 = ate * ate;
  for (int i = 0; i < N; ++i) { float d2; if (act[i] && visivel(i, cam, d2) && d2 <= det2) ModelosCarro::desenharVidros(type[i], mat, matriz(i), poseDesenho(i)); }
}

void Traffic::drawMotoristas(Multidao &md, const Camera3D &cam) const {
  if (!md.pronto()) return;
  const float m2 = ajuste.motoqueiroAte * ajuste.motoqueiroAte, cAte = std::min(ajuste.motoristaAte, std::max(ajuste.detalheAte, ajuste.meioAte)), c2 = cAte * cAte; // enquanto o vidro for transparente
  md.comecar();
  for (int i = 0; i < N; ++i) {
    float d2; const bool moto = duasRodas(type[i]), avista = aberto(type[i]);
    if (!act[i] || (parado[i] && !cop[i]) || !visivel(i, cam, d2) || d2 > (avista ? m2 : c2)) continue; // no acidente, o motorista desceu
    const Vector3 b = ModelosCarro::banco(type[i]);
    const Matrix base = MatrixMultiply(MatrixTranslate(b.x, b.y, b.z), matriz(i));
    if (pedalada(type[i])) md.pedala = std::fmod(wheelRot[i] * 0.48f, 2 * PI);
    md.desenharNoBanco(md.tipo(motorista(i)), moto ? Multidao::PILOTAR : Multidao::DIRIGIR, moto ? std::fmod(relogio / 3.f + float(i) * 0.17f, 1.f) : std::clamp(0.5f + 0.5f * volante[i], 0.02f, 0.98f), base);
    if (const int c = carona(i); c >= 0) md.desenharNoBanco(md.tipo(c), Multidao::SENTAR, std::fmod(relogio / 4.f + float(i) * 0.31f, 1.f), MatrixMultiply(MatrixTranslate(-b.x, b.y, b.z), matriz(i)));
    if (i == comJogador && passageiro >= 0) md.desenharNoBanco(passageiro, Multidao::SENTAR, std::fmod(relogio / 4.f, 1.f), MatrixMultiply(MatrixTranslate(-b.x, b.y, b.z), matriz(i)));
  }
  md.fim();
}

void Traffic::drawSombra(const Material &mat, Vector3 centro, float raio, Vector3 olho) const {
  const float r2 = (raio + ajuste.raioCarro) * (raio + ajuste.raioCarro), rs2 = ajuste.rodasSombraAte * ajuste.rodasSombraAte;
  for (int i = 0; i < N; ++i) {
    if (!act[i]) continue;
    const float dx = x[i] - centro.x, dz = z[i] - centro.z;
    if (dx * dx + dz * dz > r2) continue; // fora da área do mapa de sombra
    const float ox = x[i] - olho.x, oz = z[i] - olho.z;
    desenharCarro(i, mat, true, ox * ox + oz * oz < rs2, false, false);
  }
}

int Traffic::spawnAlvo(Physics &phys, RoadGraph &g, const Terrain &ter, float px, float pz, int destNode, CarType tipo, int cor, float v, bool freiaParaOJogador) {
  const int i = vaga();
  if (i < 0) return -1;
  float tt; const int e = g.nearestEdge(px, pz, tt, 120.f);
  if (e < 0) return -1;
  if (act[i]) despawn(phys, i);
  const RoadGraph::Edge &E = g.edges[std::size_t(e)]; const RoadGraph::Node &A = g.nodes[E.a], &B = g.nodes[E.b];
  bool ida = true; // já nasce virado para o destino: sem meia-volta no primeiro cruzamento
  if (destNode >= 0) { const RoadGraph::Node &D = g.nodes[std::size_t(destNode)]; ida = E.unica || (B.x - A.x) * (D.x - px) + (B.z - A.z) * (D.z - pz) >= 0; }
  act[i] = true; cop[i] = false; alvo[i] = true; freio[i] = false; cena[i] = parado[i] = fuga[i] = guiado[i] = false; persegue[i] = -1; re[i] = 0; edge[i] = e; dir[i] = ida ? 1 : -1; t[i] = ida ? tt : E.len - tt; speed[i] = std::min(8.f, v);
  type[i] = tipo; mesh[i] = cor; vAlvo[i] = v; educado[i] = freiaParaOJogador; freando[i] = false; seta[i] = 0; volante[i] = travado[i] = imovel[i] = passa[i] = cede[i] = 0; pathLen[i] = 0; pathPos[i] = 0; repath[i] = 0; hitCD[i] = 0; dest[i] = destNode; dtAcum[i] = 0;
  pose(i, g, ter, 0.f, true);
  vestir(phys, i);
  return i;
}

bool Traffic::guiar(RoadGraph &g, int i, float px, float pz, Vector2 &para) {
  if (i < 0 || i >= N || !act[i] || g.empty()) return false;
  guiado[i] = true;
  if (std::hypot(px - guiaX[i], pz - guiaZ[i]) < 1.f && dest[i] >= 0 && pathLen[i] > 0) { para = guiaPara[i]; return true; } // mesmo lugar: o caminho já está certo
  guiaX[i] = px; guiaZ[i] = pz; const RoadGraph::Edge &meu = g.edges[std::size_t(edge[i])]; const int de = int(dir[i] > 0 ? meu.b : meu.a);
  for (int k = 0; k < 17; ++k) { // a rua mais perto; se ela é solta da malha (viela, estacionamento), a mais perto em volta que o carro alcance
    const float r = k == 0 ? 0.f : k < 9 ? 35.f : 80.f, a = 0.785f * float(k), ax = px + std::sin(a) * r, az = pz + std::cos(a) * r; float tt; const int e = g.nearestEdge(ax, az, tt, k ? 45.f : 120.f); if (e < 0) continue;
    const RoadGraph::Edge &E = g.edges[std::size_t(e)]; const RoadGraph::Node &A = g.nodes[E.a], &B = g.nodes[E.b]; const float u = tt / std::max(0.1f, E.len);
    const int no = int(std::hypot(A.x - x[i], A.z - z[i]) < std::hypot(B.x - x[i], B.z - z[i]) ? E.a : E.b);
    if (const int n = g.astar(de, no, path[i].data(), PATH, 5000, true); n > 0) { pathLen[i] = n; pathPos[i] = n - 1; repath[i] = 1.5f; dest[i] = no; ruaFim[i] = e; para = guiaPara[i] = {A.x + (B.x - A.x) * u, A.z + (B.z - A.z) * u}; return true; }
  }
  pathLen[i] = 0; ruaFim[i] = -1; para = guiaPara[i] = {px, pz}; return false;
}

void Traffic::soltar(int i) { if (i < 0 || i >= N) return; guiado[i] = alvo[i] = freio[i] = false; ruaFim[i] = -1; pathLen[i] = 0; if (comJogador == i) comJogador = -1; guiaX[i] = guiaZ[i] = 1e9f; }

int Traffic::vaga() const {
  for (int k = 0; k < N; ++k) if (!act[k]) return k;
  for (int k = 0; k < N; ++k) if (!cop[k] && !alvo[k] && !cena[k]) return k; // sem vaga: reaproveita um civil comum
  return -1;
}

int Traffic::spawnParado(Physics &phys, RoadGraph &g, const Terrain &ter, float px, float pz, bool police, float giro, float lado, float frente) {
  const int i = vaga();
  if (i < 0) return -1;
  float tt; const int e = g.nearestEdge(px, pz, tt, 80.f);
  if (e < 0) return -1;
  if (act[i]) despawn(phys, i);
  const RoadGraph::Edge &E = g.edges[std::size_t(e)];
  act[i] = true; cop[i] = police; alvo[i] = false; freio[i] = true; cena[i] = true; parado[i] = true; fuga[i] = false; persegue[i] = -1; re[i] = 0;
  edge[i] = e; dir[i] = 1; t[i] = std::clamp(tt + frente, 0.f, E.len); speed[i] = 0;
  type[i] = police ? CarType::VIATURA : CarType(int(frand() * 6.99f)); mesh[i] = int(frand() * (N_CORES - 0.01f)); pathLen[i] = 0; pathPos[i] = 0; repath[i] = 0; hitCD[i] = 0; dtAcum[i] = 0;
  pose(i, g, ter, 0.f, true);
  vestir(phys, i);
  const float fx = std::sin(yaw[i]), fz = std::cos(yaw[i]);
  x[i] -= fz * lado; z[i] += fx * lado; // para o lado (direita da rua)
  yaw[i] += giro;
  phys.bodies().SetPositionAndRotation(body[i], JPH::RVec3(x[i], y[i], z[i]), JPH::Quat::sRotation(JPH::Vec3::sAxisY(), yaw[i]), JPH::EActivation::DontActivate);
  return i;
}

int Traffic::spawnFuga(Physics &phys, RoadGraph &g, const Terrain &ter, float px, float pz, int destNode, CarType tipo) {
  const int i = vaga();
  if (i < 0) return -1;
  float tt; const int e = g.nearestEdge(px, pz, tt, 80.f);
  if (e < 0) return -1;
  if (act[i]) despawn(phys, i);
  act[i] = true; cop[i] = false; alvo[i] = false; freio[i] = false; cena[i] = true; parado[i] = false; fuga[i] = true; persegue[i] = -1;
  edge[i] = e; dir[i] = 1; t[i] = tt; speed[i] = 10;
  type[i] = tipo; freando[i] = false; seta[i] = 0; volante[i] = travado[i] = 0; mesh[i] = int(frand() * (N_CORES - 0.01f)); pathLen[i] = 0; pathPos[i] = 0; repath[i] = 0; hitCD[i] = 0; dest[i] = destNode; dtAcum[i] = 0;
  pose(i, g, ter, 0.f, true);
  vestir(phys, i);
  return i;
}

int Traffic::spawnPerseguidor(Physics &phys, RoadGraph &g, const Terrain &ter, float px, float pz, int alvoCarro) {
  const int i = vaga();
  if (i < 0 || alvoCarro < 0) return -1;
  float tt; const int e = g.nearestEdge(px, pz, tt, 80.f);
  if (e < 0) return -1;
  if (act[i]) despawn(phys, i);
  act[i] = true; cop[i] = true; alvo[i] = false; freio[i] = false; cena[i] = true; parado[i] = false; fuga[i] = false; persegue[i] = alvoCarro;
  edge[i] = e; dir[i] = 1; t[i] = std::max(0.f, tt - 12.f); speed[i] = 8;
  type[i] = CarType::VIATURA; freando[i] = false; seta[i] = 0; volante[i] = travado[i] = 0;
  pathLen[i] = 0; pathPos[i] = 0; repath[i] = 0; hitCD[i] = 0; dtAcum[i] = 0;
  pose(i, g, ter, 0.f, true);
  vestir(phys, i);
  return i;
}

int Traffic::civilPerto(float px, float pz, float raio) const {
  int best = -1; float bd = raio;
  for (int i = 0; i < N; ++i) {
    if (!act[i] || cop[i] || alvo[i] || !dirigivel(type[i])) continue;
    const float d = std::hypot(x[i] - px, z[i] - pz);
    if (d < bd) { bd = d; best = i; }
  }
  return best;
}
