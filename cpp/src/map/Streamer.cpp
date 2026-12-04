#include "map/Streamer.hpp"
#include "core/AllocCounter.hpp"
#include "raymath.h"
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <algorithm>
#include <chrono>
#include <cmath>

Streamer::Streamer(Physics &p, const Projection &proj, Terrain &t, int n) : phys(p), ter(t), builder(proj, t) {
  live.reserve(32); requested.reserve(32);
  for (int i = 0; i < n; ++i) threads.emplace_back([this] { worker(); });
}

Streamer::~Streamer() {
  { std::lock_guard<std::mutex> lk(m); stop = true; }
  cv.notify_all();
  for (std::thread &t : threads) t.join();
  while (!live.empty()) unload(live.size() - 1);
}

void Streamer::worker() {
  Alloc::threadDeFundo();
  for (;;) {
    std::pair<int, int> k;
    {
      std::unique_lock<std::mutex> lk(m);
      cv.wait(lk, [&] { return stop || !todo.empty(); });
      if (stop) return;
      k = todo.front(); todo.pop_front();
    }
    auto c = std::make_unique<ChunkData>();
    c->cx = k.first; c->cz = k.second;
    builder.build(*c); // baixa (ou lê do cache), decodifica e monta — longe da thread principal
    std::lock_guard<std::mutex> lk(m);
    prontos.push_back(std::move(c));
  }
}

bool Streamer::isLive(int cx, int cz) const { for (const Live &l : live) if (l.cx == cx && l.cz == cz) return true; return false; }
bool Streamer::isRequested(int cx, int cz) const { for (const auto &r : requested) if (r.first == cx && r.second == cz) return true; return false; }

void Streamer::upload(ChunkData &c) {
  Live L{};
  L.cx = c.cx; L.cz = c.cz; L.nBuildings = c.nBuildings; L.nRoads = c.nRoads;
  auto mk = [](const MeshData &d) { Model md{}; if (d.verts()) md = LoadModelFromMesh(d.upload()); return md; };
  L.terrain = mk(c.terrain); L.roads = mk(c.roads); L.areas = mk(c.areas); L.buildings = mk(c.buildings); L.buildingsFar = mk(c.buildingsFar); L.props = mk(c.props);
  L.places = std::move(c.places);
  auto &bi = phys.bodies();
  if (c.groundShape) L.ground = bi.CreateAndAddBody(JPH::BodyCreationSettings(c.groundShape, JPH::RVec3::sZero(), JPH::Quat::sIdentity(), JPH::EMotionType::Static, Layer::STATIC), JPH::EActivation::DontActivate);
  if (c.buildShape) L.build = bi.CreateAndAddBody(JPH::BodyCreationSettings(c.buildShape, JPH::RVec3::sZero(), JPH::Quat::sIdentity(), JPH::EMotionType::Static, Layer::STATIC), JPH::EActivation::DontActivate);
  L.pieces = std::move(c.roadPieces);
  L.nomesRuas = std::move(c.nomesRuas);
  live.push_back(std::move(L));
  ++version;
}

void Streamer::unload(std::size_t i) {
  Live &L = live[i];
  for (Model *md : {&L.terrain, &L.roads, &L.areas, &L.buildings, &L.buildingsFar, &L.props}) if (md->meshCount) UnloadModel(*md);
  auto &bi = phys.bodies();
  for (JPH::BodyID id : {L.ground, L.build}) if (!id.IsInvalid()) { bi.RemoveBody(id); bi.DestroyBody(id); }
  live.erase(live.begin() + std::ptrdiff_t(i));
  ++version;
}

void Streamer::update(float px, float pz) {
  busy = false;
  const int pcx = int(std::floor(px / ChunkData::SIZE)), pcz = int(std::floor(pz / ChunkData::SIZE));
  // pede os blocos que faltam (os mais perto primeiro)
  for (int r = 0; r <= RADIUS; ++r)
    for (int dx = -r; dx <= r; ++dx) for (int dz = -r; dz <= r; ++dz) {
      if (std::max(std::abs(dx), std::abs(dz)) != r) continue;
      const int cx = pcx + dx, cz = pcz + dz;
      if (isLive(cx, cz) || isRequested(cx, cz)) continue;
      bool esperando = false;
      for (const Falha &f : falhas) if (f.cx == cx && f.cz == cz && GetTime() < f.ate) esperando = true;
      if (esperando) continue;
      requested.push_back({cx, cz});
      { std::lock_guard<std::mutex> lk(m); todo.push_back({cx, cz}); }
      ++inFlight; cv.notify_one(); busy = true;
    }
  // envia 1 bloco pronto por quadro
  std::unique_ptr<ChunkData> c;
  { std::lock_guard<std::mutex> lk(m); if (!prontos.empty()) { c = std::move(prontos.front()); prontos.pop_front(); } }
  if (c) {
    requested.erase(std::remove(requested.begin(), requested.end(), std::make_pair(c->cx, c->cz)), requested.end());
    --inFlight;
    const bool near = std::max(std::abs(c->cx - pcx), std::abs(c->cz - pcz)) <= RADIUS + 1;
    if (c->ok && near && !isLive(c->cx, c->cz)) upload(*c);
    if (!c->ok) { // sem internet e sem cache: espera antes de pedir de novo (não fica martelando a rede)
      falhas.erase(std::remove_if(falhas.begin(), falhas.end(), [&](const Falha &f) { return f.cx == c->cx && f.cz == c->cz; }), falhas.end());
      falhas.push_back({c->cx, c->cz, GetTime() + 10.0});
    }
    busy = true;
  }
  // descarta 1 bloco longe por quadro
  for (std::size_t i = 0; i < live.size(); ++i)
    if (std::max(std::abs(live[i].cx - pcx), std::abs(live[i].cz - pcz)) > RADIUS + 1) { unload(i); busy = true; break; }
}

bool Streamer::loadBlocking(float px, float pz, float timeoutS) {
  const int cx = int(std::floor(px / ChunkData::SIZE)), cz = int(std::floor(pz / ChunkData::SIZE));
  const auto t0 = std::chrono::steady_clock::now();
  while (!isLive(cx, cz)) {
    update(px, pz);
    if (std::chrono::duration<float>(std::chrono::steady_clock::now() - t0).count() > timeoutS) return false;
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  }
  return true;
}

bool Streamer::nearestRoad(float x, float z, Vector3 &pos, float &heading) const {
  float best = 1e18f; bool found = false;
  for (const Live &l : live) for (const RoadPiece &r : l.pieces) {
    if (r.w < 6.5f) continue; // rua de verdade (não acesso de serviço)
    const float dx = r.bx - r.ax, dz = r.bz - r.az, L2 = dx * dx + dz * dz;
    if (L2 < 1) continue;
    const float t = std::clamp(((x - r.ax) * dx + (z - r.az) * dz) / L2, 0.f, 1.f);
    const float qx = r.ax + dx * t, qz = r.az + dz * t, d = (qx - x) * (qx - x) + (qz - z) * (qz - z);
    if (d < best) {
      best = d; found = true;
      const float L = std::sqrt(L2);
      // mão direita (Brasil): desloca 1/4 da largura para a direita do sentido do trecho
      const float rx = -dz / L, rz = dx / L, off = r.w * 0.25f;
      pos = {qx - rx * off, 0, qz - rz * off};
      heading = std::atan2(dx, dz);
    }
  }
  if (found) pos.y = ter.height(pos.x, pos.z);
  return found;
}

void Streamer::draw(const Camera3D &cam, const Shader &fog) const {
  const Vector3 f = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
  for (const Live &l : live) {
    // descarta blocos inteiros atrás da câmera (o centro bem atrás e longe)
    const float cx = (l.cx + 0.5f) * ChunkData::SIZE, cz = (l.cz + 0.5f) * ChunkData::SIZE;
    const Vector3 d{cx - cam.position.x, 0, cz - cam.position.z};
    const float dist = std::sqrt(d.x * d.x + d.z * d.z);
    if (dist > ChunkData::SIZE * 0.8f && (d.x * f.x + d.z * f.z) / dist < -0.35f) continue;
    if (dist > distLonge) continue;
    // LOD: bloco longe da câmera desenha os prédios sem janelas (metade dos triângulos)
    const Model *pred = dist > distLod && l.buildingsFar.meshCount ? &l.buildingsFar : &l.buildings;
    const Model *arv = dist < distProps ? &l.props : nullptr; // árvores e postes só nos blocos perto
    for (const Model *md : {&l.terrain, &l.areas, &l.roads, pred, arv}) {
      if (!md) continue;
      if (!md->meshCount) continue;
      md->materials[0].shader = fog;
      DrawModel(*md, {0, 0, 0}, 1.f, WHITE);
    }
  }
}

const char *Streamer::nomeRua(float x, float z) const {
  const char *best = nullptr; float bd = 25.f;
  for (const Live &l : live) {
    const float x0 = l.cx * ChunkData::SIZE, z0 = l.cz * ChunkData::SIZE;
    if (x < x0 - 30 || x > x0 + ChunkData::SIZE + 30 || z < z0 - 30 || z > z0 + ChunkData::SIZE + 30) continue;
    for (const RoadPiece &r : l.pieces) {
      if (r.nome < 0) continue;
      const float vx = r.bx - r.ax, vz = r.bz - r.az, l2 = vx * vx + vz * vz;
      const float t = l2 > 0 ? std::clamp(((x - r.ax) * vx + (z - r.az) * vz) / l2, 0.f, 1.f) : 0.f;
      const float d = std::hypot(x - (r.ax + vx * t), z - (r.az + vz * t));
      if (d < bd) { bd = d; best = l.nomesRuas[std::size_t(r.nome)].c_str(); }
    }
  }
  return best;
}

void Streamer::drawCasters(Vector3 foco, float r, const Shader &depth) const {
  for (const Live &l : live) {
    const float x0 = l.cx * ChunkData::SIZE, z0 = l.cz * ChunkData::SIZE;
    if (foco.x + r < x0 || foco.x - r > x0 + ChunkData::SIZE || foco.z + r < z0 || foco.z - r > z0 + ChunkData::SIZE) continue;
    for (const Model *md : {&l.buildings, &l.props}) {
      if (!md->meshCount) continue;
      md->materials[0].shader = depth;
      DrawModel(*md, {0, 0, 0}, 1.f, WHITE);
    }
  }
}

void Streamer::drawSigns(const Camera3D &cam, const Texture2D *tex, int nTex) const {
  for (const Live &l : live) for (const PlaceInfo &p : l.places) {
    if (p.lugar < 0 || p.lugar >= nTex) continue;
    const float d = std::hypot(p.x - cam.position.x, p.z - cam.position.z);
    if (d > 320.f) continue;
    const float g = ter.height(p.x, p.z);
    DrawCylinder({p.x, g, p.z}, 0.12f, 0.12f, 3.2f, 8, Color{90, 92, 96, 255});                      // poste
    DrawBillboard(cam, tex[p.lugar], {p.x, g + 4.0f, p.z}, 3.6f, WHITE);                                // placa marrom com o nome
  }
}
