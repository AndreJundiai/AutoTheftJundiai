#include "ai/Traffic.hpp"
#include "map/Terrain.hpp"
#include "raymath.h"
#include "render/MeshData.hpp"
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <algorithm>
#include <cmath>

namespace {
// cores das ruas brasileiras: muito branco, prata e preto, e algumas cores vivas
constexpr Color CORES[Traffic::N_CORES] = {{196, 28, 32, 255}, {242, 242, 242, 255}, {40, 72, 120, 255}, {150, 152, 158, 255}, {20, 20, 22, 255}, {120, 30, 40, 255},
                                           {236, 236, 232, 255}, {178, 182, 188, 255}, {214, 176, 40, 255}, {46, 96, 62, 255}, {196, 178, 140, 255}};
constexpr float LIFT = 0.55f; // altura do centro do carro acima do chão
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
  for (int ty = 0; ty < N_TIPOS_CARRO; ++ty) {
    for (int c = 0; c < N_CORES; ++c) bodies[ty][c] = makeCarBodyMesh(CarType(ty), CORES[c]);
    wheels[ty] = makeWheelMesh(carSpec(CarType(ty)).wheelR, 0.22f);
  }
  policeMesh = makeCarBodyMesh(CarType::SEDAN, Color{235, 235, 238, 255});
  sirenR = boxMesh({0.16f, 0.07f, 0.12f}, Color{255, 40, 40, 255});
  sirenB = boxMesh({0.16f, 0.07f, 0.12f}, Color{40, 90, 255, 255});
  sirenOff = boxMesh({0.16f, 0.07f, 0.12f}, Color{60, 60, 64, 255});
  // um corpo cinemático por carro do pool, criado agora e "estacionado" longe (embaixo do mapa)
  for (int i = 0; i < N; ++i) {
    JPH::BodyCreationSettings s(new JPH::BoxShape(JPH::Vec3(0.9f, 0.55f, 2.2f)), JPH::RVec3(0, -500.f - i * 6, 0), JPH::Quat::sIdentity(), JPH::EMotionType::Kinematic, Layer::MOVING);
    body[i] = phys.bodies().CreateAndAddBody(s, JPH::EActivation::DontActivate);
  }
}

void Traffic::unload() {
  for (auto &row : bodies) for (Mesh &m : row) UnloadMesh(m);
  for (Mesh &m : wheels) UnloadMesh(m);
  UnloadMesh(policeMesh); UnloadMesh(sirenR); UnloadMesh(sirenB); UnloadMesh(sirenOff);
}

float Traffic::nearestPolice(float px, float pz) const {
  float b = 1e9f;
  for (int i = 0; i < N; ++i) if (act[i] && cop[i]) b = std::min(b, std::hypot(x[i] - px, z[i] - pz));
  return b;
}

bool Traffic::spawn(int i, RoadGraph &g, float px, float pz, Vector3 camF, bool police, float rmin, float rmax) {
  if (g.empty()) return false;
  for (int tries = 0; tries < 12; ++tries) {
    const float a = frand() * 2 * PI, r = rmin + frand() * (rmax - rmin);
    const float sx = px + std::cos(a) * r, sz = pz + std::sin(a) * r;
    // fora da vista: atrás da câmera ou bem longe (não "brota" na frente do jogador)
    const float vx = sx - px, vz = sz - pz, vl = std::sqrt(vx * vx + vz * vz);
    if (!police && (vx * camF.x + vz * camF.z) / vl > 0.25f && r < 170) continue;
    float tt;
    const int e = g.nearestEdge(sx, sz, tt, 40.f);
    if (e < 0 || g.edges[std::size_t(e)].len < 6) continue;
    // ninguém em cima (outro carro a menos de 12 m)
    bool livre = true;
    const RoadGraph::Edge &E = g.edges[std::size_t(e)];
    const float ex = g.nodes[E.a].x + (g.nodes[E.b].x - g.nodes[E.a].x) * (tt / E.len), ez = g.nodes[E.a].z + (g.nodes[E.b].z - g.nodes[E.a].z) * (tt / E.len);
    for (int k = 0; k < N && livre; ++k) if (act[k] && std::hypot(x[k] - ex, z[k] - ez) < 12) livre = false;
    if (!livre) continue;
    act[i] = true; cop[i] = police; alvo[i] = false; freio[i] = false; cena[i] = parado[i] = fuga[i] = false; persegue[i] = -1; edge[i] = e; dir[i] = frand() < 0.5f ? 1 : -1; t[i] = dir[i] > 0 ? tt : E.len - tt;
    speed[i] = police ? 10 : 6; type[i] = police ? CarType::SEDAN : CarType(int(frand() * N_TIPOS_CARRO) % N_TIPOS_CARRO);
    mesh[i] = int(frand() * N_CORES) % N_CORES; pathLen[i] = 0; pathPos[i] = 0; repath[i] = 0; hitCD[i] = 0; wheelRot[i] = 0; dtAcum[i] = 0;
    return true;
  }
  return false;
}

void Traffic::despawn(Physics &phys, int i) {
  act[i] = false;
  phys.bodies().SetPositionAndRotation(body[i], JPH::RVec3(0, -500.f - i * 6, 0), JPH::Quat::sIdentity(), JPH::EActivation::DontActivate);
}

int Traffic::nextEdge(const RoadGraph &g, int i) const {
  const RoadGraph::Edge &E = g.edges[std::size_t(edge[i])];
  const std::uint32_t nd = dir[i] > 0 ? E.b : E.a, from = dir[i] > 0 ? E.a : E.b;
  const RoadGraph::Node &N0 = g.nodes[nd], &F = g.nodes[from];
  const float hx = N0.x - F.x, hz = N0.z - F.z, hl = std::sqrt(hx * hx + hz * hz) + 1e-6f;
  // nos cruzamentos: prefere seguir reto, às vezes vira (sorteio estável pelo índice e pela aresta)
  int best = -1; float bestScore = -1e9f;
  const std::uint32_t salt = std::uint32_t(i * 2654435761u) ^ std::uint32_t(edge[i] * 40503u);
  for (std::uint32_t k = N0.first; k < N0.first + N0.count; ++k) {
    const std::uint32_t ei = g.adj[k];
    if (int(ei) == edge[i]) continue;
    const RoadGraph::Edge &O = g.edges[ei];
    const RoadGraph::Node &Q = g.nodes[O.a == nd ? O.b : O.a];
    const float ox = Q.x - N0.x, oz = Q.z - N0.z, ol = std::sqrt(ox * ox + oz * oz) + 1e-6f;
    const float straight = (hx * ox + hz * oz) / (hl * ol);
    const float score = straight + float((salt ^ ei * 2246822519u) % 1000) / 700.f;
    if (straight > -0.7f && score > bestScore) { bestScore = score; best = int(ei); }
  }
  return best;
}

void Traffic::pose(int i, const RoadGraph &g, const Terrain &ter, float dt, bool snap) {
  const RoadGraph::Edge &E = g.edges[std::size_t(edge[i])];
  const RoadGraph::Node &A = g.nodes[dir[i] > 0 ? E.a : E.b], &B = g.nodes[dir[i] > 0 ? E.b : E.a];
  const float u = std::clamp(t[i] / E.len, 0.f, 1.f), dx = B.x - A.x, dz = B.z - A.z, L = std::sqrt(dx * dx + dz * dz) + 1e-6f;
  const float off = laneOffset(E.w), rx = dz / L, rz = -dx / L; // direita do sentido (mão direita)
  const float nx = A.x + dx * u + rx * off, nz = A.z + dz * u + rz * off;
  // suaviza a troca de faixa nas esquinas (mesma rapidez com qualquer dt: o LOD de longe passa dt maior)
  const float quadros60 = dt * 60.f;
  const float k = snap ? 1.f : 1.f - std::pow(1.f - ajuste.suavePos, quadros60);
  x[i] += (nx - x[i]) * k; z[i] += (nz - z[i]) * k;
  const float want = std::atan2(dx, dz);
  float d = want - yaw[i]; while (d > PI) d -= 2 * PI; while (d < -PI) d += 2 * PI;
  yaw[i] = snap ? want : yaw[i] + d * (1.f - std::pow(1.f - ajuste.suaveRumo, quadros60));
  const float fx = std::sin(yaw[i]), fz = std::cos(yaw[i]);
  const float hF = ter.height(x[i] + fx * 1.6f, z[i] + fz * 1.6f), hB = ter.height(x[i] - fx * 1.6f, z[i] - fz * 1.6f);
  y[i] = (hF + hB) * 0.5f + LIFT;
  pitch[i] = -std::atan2(hF - hB, 3.2f);
}

void Traffic::update(Physics &phys, RoadGraph &g, const Terrain &ter, Wanted &w, EventBus<> &bus, float dt, float px, float pz, float cv, Vector3 camF, float simT) {
  if (g.empty()) return;
  // malha refeita (bloco entrou/saiu): reencaixa cada carro na aresta mais perto da posição atual
  if (graphVersion != g.version) {
    graphVersion = g.version;
    for (int i = 0; i < N; ++i) if (act[i]) {
      float tt; const int e = g.nearestEdge(x[i], z[i], tt, 30.f);
      if (e < 0) { despawn(phys, i); continue; }
      const RoadGraph::Edge &E = g.edges[std::size_t(e)];
      const float fx = std::sin(yaw[i]), fz = std::cos(yaw[i]), ex = g.nodes[E.b].x - g.nodes[E.a].x, ez = g.nodes[E.b].z - g.nodes[E.a].z;
      edge[i] = e; dir[i] = (ex * fx + ez * fz) >= 0 ? 1 : -1; t[i] = dir[i] > 0 ? tt : E.len - tt; pathLen[i] = 0;
    }
  }
  // ---- nascer / sumir ----
  int nCop = 0; for (int i = 0; i < N; ++i) nCop += act[i] && cop[i];
  const int wantCop = w.level > 0 ? std::min(MAX_POLICE, w.level + 1) : 0;
  if ((spawnT -= dt) <= 0) {
    spawnT = 0.35f;
    const bool police = nCop < wantCop;
    if (police || active() - nCop < limite)
    for (int i = 0; i < N; ++i) if (!act[i]) { // no máximo 1 por vez
      if (spawn(i, g, px, pz, camF, police, police ? 90.f : 90.f, police ? 160.f : 230.f)) pose(i, g, ter, dt, true);
      break;
    }
  }
  for (int i = 0; i < N; ++i) {
    if (!act[i]) continue;
    const float d = std::hypot(x[i] - px, z[i] - pz);
    if (alvo[i] || cena[i]) continue; // o carro da missão / do acontecimento só sai quando quem criou manda
    if (d > 280.f || (cop[i] && w.level == 0 && d > 120.f)) despawn(phys, i);
  }
  // ---- andar ----
  ++quadro;
  const float dtQuadro = dt;
  for (int i = 0; i < N; ++i) {
    if (!act[i]) continue;
    const float d = std::hypot(x[i] - px, z[i] - pz);
    // LOD: civil longe só faz a IA completa a cada `passoLonge` quadros (escalonado pelo índice); nos outros, desliza
    dtAcum[i] += dtQuadro;
    if (parado[i]) { dtAcum[i] = 0; continue; } // encenado parado: nem IA nem física (corpo já está no lugar)
    if (!cop[i] && !alvo[i] && !cena[i] && d > ajuste.longe && (quadro + std::uint32_t(i)) % std::uint32_t(std::max(1, ajuste.passoLonge)) != 0) {
      x[i] += std::sin(yaw[i]) * speed[i] * dtQuadro; z[i] += std::cos(yaw[i]) * speed[i] * dtQuadro;
      wheelRot[i] += speed[i] * dtQuadro / 0.33f;
      continue;
    }
    const float dt = std::min(dtAcum[i], ajuste.dtMax); // dt deste carro (acumulado se ele estava longe)
    dtAcum[i] = 0;
    hitCD[i] -= dt;
    const RoadGraph::Edge &E = g.edges[std::size_t(edge[i])];
    const int pq = persegue[i] >= 0 && act[std::size_t(persegue[i])] ? persegue[i] : -1; // viatura atrás de um carro em fuga
    const bool chase = (cop[i] && (w.level > 0 || pq >= 0)) || alvo[i] || fuga[i]; // viatura · alvo / fuga indo ao destino
    float target = alvo[i] ? 14.f : fuga[i] ? 15.f : chase ? 17.f : E.w >= 10 ? 13.f : E.w >= 8 ? 11.f : 8.5f;
    // obstáculo à frente: outros carros, o jogador (a pé ou de carro)
    const float fx = std::sin(yaw[i]), fz = std::cos(yaw[i]);
    float ahead = 99;
    auto test = [&](float ox, float oz) {
      const float vx = ox - x[i], vz = oz - z[i], along = vx * fx + vz * fz;
      if (along > 0 && along < 14 && std::fabs(vx * fz - vz * fx) < 2.0f) ahead = std::min(ahead, along);
    };
    for (int k = 0; k < N; ++k) if (k != i && act[k]) test(x[k], z[k]);
    if (!chase) test(px, pz);
    if (ahead < 5.f) target = 0; else if (ahead < 14.f) target = std::min(target, (ahead - 5.f) * 1.4f);
    if (freio[i]) target = 0; // o jogador fechou o alvo
    for (int k = 0; k < MAX_ZONAS; ++k) // zona de lentidão (acontecimento real): trânsito pesado
      if (zr[k] > 0 && !cop[i] && !fuga[i] && (x[i] - zx[k]) * (x[i] - zx[k]) + (z[i] - zz[k]) * (z[i] - zz[k]) < zr[k] * zr[k]) target = std::min(target, zv[k]);
    // curva fechada no fim da aresta: reduz
    if (!chase && E.len - t[i] < 12.f) target = std::min(target, 7.f);
    speed[i] += std::clamp(target - speed[i], -9.f * dt, 4.f * dt);
    t[i] += speed[i] * dt;
    wheelRot[i] += speed[i] * dtQuadro / 0.33f; // os quadros pulados já giraram a roda
    // viatura: caminho A* até o jogador (refeito a cada 1,5 s, com limite de iterações)
    if (chase && (repath[i] -= dt) <= 0) {
      repath[i] = 1.5f;
      const int from = int(dir[i] > 0 ? E.b : E.a);
      const int to = (alvo[i] || fuga[i]) ? dest[i] : pq >= 0 ? g.nearestNode(x[std::size_t(pq)], z[std::size_t(pq)]) : g.nearestNode(px, pz);
      pathLen[i] = g.astar(from, to, path[i].data(), PATH, 5000); pathPos[i] = pathLen[i] - 1; // caminho vem do fim para o começo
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
      if (ne < 0) ne = nextEdge(g, i);
      if (ne < 0) { dir[i] = -dir[i]; t[i] = 0; break; } // rua sem saída: volta
      const RoadGraph::Edge &O = g.edges[std::size_t(ne)];
      edge[i] = ne; dir[i] = O.a == nd ? 1 : -1;
    }
    pose(i, g, ter, dt);
    // viatura bem perto: sai da rua e vai direto no jogador
    if (pq >= 0 && std::hypot(x[std::size_t(pq)] - x[i], z[std::size_t(pq)] - z[i]) < 25.f) { // perto do fugitivo: vai direto nele
      const float vx = x[std::size_t(pq)] - x[i], vz = z[std::size_t(pq)] - z[i], vl = std::sqrt(vx * vx + vz * vz) + 1e-6f;
      x[i] += vx / vl * std::min(speed[i] * dt, std::max(0.f, vl - 5.f)); z[i] += vz / vl * std::min(speed[i] * dt, std::max(0.f, vl - 5.f));
      yaw[i] = std::atan2(vx, vz); y[i] = ter.height(x[i], z[i]) + LIFT;
    } else if (chase && !alvo[i] && !fuga[i] && pq < 0 && d < 25.f) {
      const float vx = px - x[i], vz = pz - z[i], vl = std::sqrt(vx * vx + vz * vz) + 1e-6f;
      x[i] += vx / vl * std::min(speed[i] * dt, std::max(0.f, vl - 4.5f)); z[i] += vz / vl * std::min(speed[i] * dt, std::max(0.f, vl - 4.5f));
      yaw[i] = std::atan2(vx, vz); y[i] = ter.height(x[i], z[i]) + LIFT;
    }
    // batida do carro do jogador neste carro (o Jolt empurra; aqui vira evento para o procurado e o HUD)
    if (cv >= 0 && hitCD[i] <= 0 && d < 3.4f && std::fabs(cv) > 6.f && !alvo[i]) {
      hitCD[i] = 1.5f;
      bus.push({Ev::Batida, std::fabs(cv), cop[i] ? 1.f : 0.f});
      if (cop[i]) w.add(1); else if (std::fabs(cv) > 11.f) w.add(1);
    }
    // corpo cinemático acompanha (o Jolt calcula a velocidade: colisão de verdade com o carro do jogador)
    phys.bodies().MoveKinematic(body[i], JPH::RVec3(x[i], y[i], z[i]), JPH::Quat::sRotation(JPH::Vec3::sAxisY(), yaw[i]) * JPH::Quat::sRotation(JPH::Vec3::sAxisX(), pitch[i]), std::max(dt, 1e-3f));
  }
  (void)simT;
}

void Traffic::desenharCarro(int i, const Material &mat, bool rodas, bool giroflex, bool flash) const {
  const Matrix M = MatrixMultiply(MatrixMultiply(MatrixRotateX(pitch[i]), MatrixRotateY(yaw[i])), MatrixTranslate(x[i], y[i], z[i]));
  const int ty = int(type[i]);
  DrawMesh(cop[i] ? policeMesh : bodies[ty][mesh[i]], mat, M);
  const CarSpec &s = carSpec(type[i]);
  if (rodas) {
    const Matrix giro = MatrixMultiply(MatrixRotateZ(PI * 0.5f), MatrixRotateX(wheelRot[i])); // igual nas 4 rodas
    for (int k = 0; k < 4; ++k) {
      const float wx = (k & 1 ? -1.f : 1.f) * s.wheelX, wz = (k < 2 ? 1.f : -1.f) * s.wheelZ;
      DrawMesh(wheels[ty], mat, MatrixMultiply(MatrixMultiply(giro, MatrixTranslate(wx, s.bottom + 0.08f, wz)), M));
    }
  }
  if (giroflex && cop[i]) { // giroflex: vermelho e azul alternando
    const float yb = s.roof + 0.08f;
    DrawMesh(flash ? sirenR : sirenOff, mat, MatrixMultiply(MatrixTranslate(-0.3f, yb, -0.2f), M));
    DrawMesh(flash ? sirenOff : sirenB, mat, MatrixMultiply(MatrixTranslate(0.3f, yb, -0.2f), M));
  }
}

void Traffic::draw(const Material &mat, float simT, const Camera3D &cam) const {
  const bool flash = int(simT * 6) % 2;
  // cone da câmera (meia-abertura pela diagonal da tela) contra a esfera de cada carro
  float fx = cam.target.x - cam.position.x, fy = cam.target.y - cam.position.y, fz = cam.target.z - cam.position.z;
  const float fl = std::sqrt(fx * fx + fy * fy + fz * fz) + 1e-6f; fx /= fl; fy /= fl; fz /= fl;
  const float asp = float(GetScreenWidth()) / float(std::max(1, GetScreenHeight()));
  const float tv = std::tan(cam.fovy * DEG2RAD * 0.5f), tanD = tv * std::sqrt(1.f + asp * asp);
  const float cosA = 1.f / std::sqrt(1.f + tanD * tanD), sinA = tanD * cosA;
  const float R = ajuste.raioCarro, rodas2 = ajuste.rodasAte * ajuste.rodasAte;
  for (int i = 0; i < N; ++i) {
    if (!act[i]) continue;
    const float vx = x[i] - cam.position.x, vy = y[i] - cam.position.y, vz = z[i] - cam.position.z;
    const float L2 = vx * vx + vy * vy + vz * vz, along = vx * fx + vy * fy + vz * fz;
    const float perp = std::sqrt(std::max(0.f, L2 - along * along));
    if (perp * cosA - along * sinA > R) continue; // esfera toda fora do cone de visão: não desenha
    desenharCarro(i, mat, L2 < rodas2, true, flash);
  }
}

void Traffic::drawSombra(const Material &mat, Vector3 centro, float raio, Vector3 olho) const {
  const float r2 = (raio + ajuste.raioCarro) * (raio + ajuste.raioCarro), rs2 = ajuste.rodasSombraAte * ajuste.rodasSombraAte;
  for (int i = 0; i < N; ++i) {
    if (!act[i]) continue;
    const float dx = x[i] - centro.x, dz = z[i] - centro.z;
    if (dx * dx + dz * dz > r2) continue; // fora da área do mapa de sombra
    const float ox = x[i] - olho.x, oz = z[i] - olho.z;
    desenharCarro(i, mat, ox * ox + oz * oz < rs2, false, false);
  }
}

int Traffic::spawnAlvo(Physics &phys, RoadGraph &g, const Terrain &ter, float px, float pz, int destNode) {
  (void)phys;
  int i = -1;
  for (int k = 0; k < N && i < 0; ++k) if (!act[k]) i = k;
  if (i < 0) { i = 0; for (int k = 0; k < N; ++k) if (!cop[k]) { i = k; break; } } // sem vaga: reaproveita um civil
  float tt; const int e = g.nearestEdge(px, pz, tt, 120.f);
  if (e < 0) return -1;
  act[i] = true; cop[i] = false; alvo[i] = true; freio[i] = false; cena[i] = parado[i] = fuga[i] = false; persegue[i] = -1; edge[i] = e; dir[i] = 1; t[i] = tt; speed[i] = 8;
  type[i] = CarType::ESPORTIVO; mesh[i] = 0; pathLen[i] = 0; pathPos[i] = 0; repath[i] = 0; hitCD[i] = 0; dest[i] = destNode; dtAcum[i] = 0;
  pose(i, g, ter, 0.f, true);
  return i;
}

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
  act[i] = true; cop[i] = police; alvo[i] = false; freio[i] = true; cena[i] = true; parado[i] = true; fuga[i] = false; persegue[i] = -1;
  edge[i] = e; dir[i] = 1; t[i] = std::clamp(tt + frente, 0.f, E.len); speed[i] = 0;
  type[i] = CarType(int(frand() * (N_TIPOS_CARRO - 0.01f))); mesh[i] = int(frand() * (N_CORES - 0.01f)); pathLen[i] = 0; pathPos[i] = 0; repath[i] = 0; hitCD[i] = 0; dtAcum[i] = 0;
  pose(i, g, ter, 0.f, true);
  const float fx = std::sin(yaw[i]), fz = std::cos(yaw[i]);
  x[i] += fz * lado; z[i] -= fx * lado; // para o lado (direita da rua)
  yaw[i] += giro;
  phys.bodies().SetPositionAndRotation(body[i], JPH::RVec3(x[i], y[i], z[i]), JPH::Quat::sRotation(JPH::Vec3::sAxisY(), yaw[i]), JPH::EActivation::DontActivate);
  return i;
}

int Traffic::spawnFuga(Physics &phys, RoadGraph &g, const Terrain &ter, float px, float pz, int destNode) {
  const int i = vaga();
  if (i < 0) return -1;
  float tt; const int e = g.nearestEdge(px, pz, tt, 80.f);
  if (e < 0) return -1;
  if (act[i]) despawn(phys, i);
  act[i] = true; cop[i] = false; alvo[i] = false; freio[i] = false; cena[i] = true; parado[i] = false; fuga[i] = true; persegue[i] = -1;
  edge[i] = e; dir[i] = 1; t[i] = tt; speed[i] = 10;
  type[i] = CarType::ESPORTIVO; mesh[i] = int(frand() * (N_CORES - 0.01f)); pathLen[i] = 0; pathPos[i] = 0; repath[i] = 0; hitCD[i] = 0; dest[i] = destNode; dtAcum[i] = 0;
  pose(i, g, ter, 0.f, true);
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
  pathLen[i] = 0; pathPos[i] = 0; repath[i] = 0; hitCD[i] = 0; dtAcum[i] = 0;
  pose(i, g, ter, 0.f, true);
  return i;
}

int Traffic::civilPerto(float px, float pz, float raio) const {
  int best = -1; float bd = raio;
  for (int i = 0; i < N; ++i) {
    if (!act[i] || cop[i] || alvo[i]) continue;
    const float d = std::hypot(x[i] - px, z[i] - pz);
    if (d < bd) { bd = d; best = i; }
  }
  return best;
}
