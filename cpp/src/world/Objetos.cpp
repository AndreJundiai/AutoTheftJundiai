#include "world/Objetos.hpp"
#include "ai/RoadGraph.hpp"
#include "ai/Semaforos.hpp"
#include "map/Streamer.hpp"
#include "raymath.h"
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <algorithm>
#include <cmath>

using JPH::Quat; using JPH::RVec3; using JPH::Vec3;
static constexpr float TRONCO_H = 1.6f; // meia altura do poste e da árvore

void Objetos::init(Physics &p) {
  for (int k = 0; k < 2; ++k) tronco[k] = new JPH::CylinderShape(TRONCO_H, k ? 0.28f : 0.16f, 0.02f);
  for (int i = 0; i < Mobiliario::N_PECAS; ++i) {
    float hw, hl, h, dz; if (Mobiliario::fixacao(Mobiliario::Peca(i)).massa <= 0 || !Mobiliario::colisor(Mobiliario::Peca(i), hw, hl, h, dz)) continue;
    forma[i] = new JPH::RotatedTranslatedShape(Vec3(0, h * 0.5f, dz), Quat::sIdentity(), new JPH::BoxShape(Vec3(hw, h * 0.5f, hl), 0.02f));
  }
  for (int k = 0; k < N; ++k) {
    JPH::BodyCreationSettings s(tronco[0].GetPtr(), RVec3(float(k) * 2.f, -950.f, 0), Quat::sIdentity(), JPH::EMotionType::Static, Layer::OBJETO);
    s.mAllowDynamicOrKinematic = true; s.mFriction = 0.6f; s.mRestitution = 0.15f; s.mLinearDamping = 0.1f; s.mAngularDamping = 0.4f;
    vaga[std::size_t(k)].id = p.bodies().CreateAndAddBody(s, JPH::EActivation::DontActivate);
  }
}

void Objetos::malhas() {
  for (int i = 0; i < Mobiliario::N_PECAS; ++i) if (Mobiliario::fixacao(Mobiliario::Peca(i)).massa > 0 && Mobiliario::tem(Mobiliario::Peca(i))) {
    MeshData m; Mobiliario::colocar(m, nullptr, Mobiliario::Peca(i), 0, 0, 0, 0, 1); m.indexar(); malha[i] = m.upload();
  }
}
void Objetos::descarregar() { for (Mesh &m : malha) if (m.vertexCount) { UnloadMesh(m); m = {}; } }

void Objetos::guardar(Physics &p, int k) {
  Vaga &v = vaga[std::size_t(k)];
  if (v.uso == CAIDO) p.bodies().SetMotionType(v.id, JPH::EMotionType::Static, JPH::EActivation::DontActivate);
  p.bodies().SetPositionAndRotation(v.id, RVec3(float(k) * 2.f, -950.f, 0), Quat::sIdentity(), JPH::EActivation::DontActivate);
  v.uso = LIVRE;
}

void Objetos::update(Physics &p, Streamer &mapa, const Semaforos &sinais, const RoadGraph &g, float dt, float x, float z) {
  for (int k = 0; k < N; ++k) { // o que caiu: esquece de longe; perto, acompanha o piso desenhado (acima do chão da física)
    Vaga &v = vaga[std::size_t(k)]; if (v.uso != CAIDO) continue;
    const RVec3 q = p.bodies().GetPosition(v.id); v.x = float(q.GetX()); v.z = float(q.GetZ());
    if (std::hypot(v.x - x, v.z - z) > ajuste.guarda || q.GetY() < -900.f) { guardar(p, k); continue; }
    if (p.bodies().IsActive(v.id)) v.piso += (g.elevacao(v.x, v.z) - v.piso) * std::min(1.f, dt * 6.f);
    const Quat r = p.bodies().GetRotation(v.id);
    v.pose = MatrixMultiply(QuaternionToMatrix({r.GetX(), r.GetY(), r.GetZ(), r.GetW()}), MatrixTranslate(v.x, float(q.GetY()) + v.piso, v.z));
  }
  if ((t -= dt) > 0) return;
  t = ajuste.intervalo; nCand = 0;
  const float r2 = ajuste.raio * ajuste.raio;
  const auto por = [&](const Cand &c) { if (c.d2 < r2 && nCand < int(cand.size())) cand[std::size_t(nCand++)] = c; };
  const auto fixo = [&](const Vector3 &q) { por({(q.x - x) * (q.x - x) + (q.z - z) * (q.z - z), q.x, q.z, 0, 0, 1, q.y, -1}); };
  mapa.forEachTronco(fixo); mapa.forEachArvoreMata(fixo); sinais.forEachPoste(fixo);
  mapa.forEachSolto([&](const Solto &s) { if (!s.arrancado) por({(s.x - x) * (s.x - x) + (s.z - z) * (s.z - z), s.x, s.z, s.y, s.fx, s.fz, 0, s.peca}); });
  if (nCand > PERTO) { std::nth_element(cand.begin(), cand.begin() + PERTO, cand.begin() + nCand, [](const Cand &a, const Cand &b) { return a.d2 < b.d2; }); nCand = PERTO; }
  for (Vaga &v : vaga) v.visto = v.uso == CAIDO || v.uso == LIVRE;
  int novos = 0;
  for (int i = 0; i < nCand; ++i) { // já tem corpo?
    const Cand c = cand[std::size_t(i)]; bool tem = false;
    for (Vaga &v : vaga) if ((v.uso == FIXO || v.uso == PRESO) && v.x == c.x && v.z == c.z) { v.visto = tem = true; break; }
    if (!tem) cand[std::size_t(novos++)] = c;
  }
  for (int k = 0; k < N; ++k) if (!vaga[std::size_t(k)].visto) guardar(p, k);
  int k = 0;
  for (int i = 0; i < novos; ++i) {
    const Cand &c = cand[std::size_t(i)];
    if (c.peca >= 0 && !forma[c.peca]) continue;
    while (k < N && vaga[std::size_t(k)].uso != LIVRE) ++k;
    if (k == N) break;
    Vaga &v = vaga[std::size_t(k)];
    v.uso = c.peca < 0 ? FIXO : PRESO; v.peca = std::uint8_t(std::max(0, c.peca)); v.x = c.x; v.z = c.z; v.fx = c.fx; v.fz = c.fz;
    const float chao = mapa.height(c.x, c.z); v.piso = c.peca < 0 ? 0.f : c.y - chao;
    p.bodies().SetShape(v.id, c.peca < 0 ? tronco[c.r > 0.25f].GetPtr() : forma[c.peca].GetPtr(), false, JPH::EActivation::DontActivate);
    p.bodies().SetPositionAndRotation(v.id, RVec3(c.x, c.peca < 0 ? chao + TRONCO_H - 0.2f : chao + 0.02f, c.z), Quat::sRotation(Vec3::sAxisY(), std::atan2(c.fx, c.fz)), JPH::EActivation::DontActivate);
  }
}

void Objetos::antesDoPasso(Physics &p, Streamer &mapa, const Batedor *b, int n, float dt, EventBus<> &bus) {
  for (int q = 0; q < n; ++q) {
    const float vel = std::hypot(b[q].vx, b[q].vz); if (vel < 1.f) continue;
    for (Vaga &v : vaga) {
      if (v.uso != PRESO) continue;
      const Mobiliario::Fixacao f = Mobiliario::fixacao(Mobiliario::Peca(v.peca)); if (vel < f.solta) continue;
      const float dx = v.x - b[q].c.x, dz = v.z - b[q].c.z; if (dx * dx + dz * dz > 25.f + vel * vel * dt * dt * 9.f || dx * b[q].vx + dz * b[q].vz < 0) continue;
      float hw, hl, h, d; Mobiliario::colisor(Mobiliario::Peca(v.peca), hw, hl, h, d);
      const Caixa2D c{v.x + v.fx * d, v.z + v.fz * d, v.fx, v.fz, hw, hl};
      if (Caixa2D::folga(b[q].c, c) > vel * dt * 1.6f + 0.04f) continue;
      p.bodies().SetMotionType(v.id, JPH::EMotionType::Dynamic, JPH::EActivation::Activate);
      { JPH::BodyLockWrite l(p.sys.GetBodyLockInterface(), v.id);
        if (l.Succeeded()) { JPH::MassProperties m = l.GetBody().GetShape()->GetMassProperties(); m.ScaleToMass(f.massa); l.GetBody().GetMotionProperties()->SetMassProperties(JPH::EAllowedDOFs::All, m); } }
      p.bodies().SetLinearAndAngularVelocity(v.id, Vec3::sZero(), Vec3::sZero());
      v.uso = CAIDO; ++quebrados; mapa.arrancar(v.x, v.z);
      bus.push({Ev::Quebrou, vel, float(v.peca)});
    }
  }
}

void Objetos::desenhar(const Material &mat) const {
  for (const Vaga &v : vaga) if (v.uso == CAIDO && malha[v.peca].vertexCount) {
    DrawMesh(malha[v.peca], mat, v.pose);
  }
}
