#include "world/Objetos.hpp"
#include "world/Rocha.hpp"
#include "ai/RoadGraph.hpp"
#include "ai/Semaforos.hpp"
#include "map/Streamer.hpp"
#include "raymath.h"
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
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
    JPH::RefConst<JPH::Shape> f;
    if (i == Mobiliario::BARRIL || i == Mobiliario::BARRIL_FOGO) f = new JPH::CylinderShape(h * 0.5f, hw, 0.02f); // deitado, rola
    else if (i == Mobiliario::CONE) { // pirâmide: volta a ficar de pé se só encostarem nele
      Vec3 q[8]; for (int k = 0; k < 8; ++k) { const float r = k < 4 ? hw : 0.03f; q[k] = Vec3((k & 1) ? r : -r, k < 4 ? -h * 0.5f : h * 0.5f, (k & 2) ? r : -r); }
      f = JPH::ConvexHullShapeSettings(q, 8, 0.01f).Create().Get();
    } else f = new JPH::BoxShape(Vec3(hw, h * 0.5f, hl), 0.02f);
    forma[i] = new JPH::RotatedTranslatedShape(Vec3(0, h * 0.5f, dz), Quat::sIdentity(), f);
  }
  formaCaco[0] = new JPH::BoxShape(Vec3(0.27f, 0.02f, 0.062f), 0.01f); formaCaco[1] = new JPH::BoxShape(Vec3(0.11f, 0.09f, 0.03f), 0.01f); formaCaco[2] = new JPH::BoxShape(Vec3(0.15f, 0.11f, 0.13f), 0.03f);
  for (int k = 0; k < CACOS; ++k) {
    JPH::BodyCreationSettings s(formaCaco[0].GetPtr(), RVec3(float(k) * 2.f, -960.f, 0), Quat::sIdentity(), JPH::EMotionType::Dynamic, Layer::SOLTO); // não atrapalham carro nem gente
    s.mFriction = 0.7f; s.mRestitution = 0.25f; s.mAngularDamping = 0.5f; s.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia; s.mMassPropertiesOverride.mMass = 2.f;
    caco[std::size_t(k)].id = p.bodies().CreateAndAddBody(s, JPH::EActivation::DontActivate);
  }
  for (int k = 0; k < N; ++k) {
    JPH::BodyCreationSettings s(tronco[0].GetPtr(), RVec3(float(k) * 2.f, -950.f, 0), Quat::sIdentity(), JPH::EMotionType::Static, Layer::OBJETO);
    s.mAllowDynamicOrKinematic = true; s.mFriction = 0.6f; s.mRestitution = 0.15f; s.mLinearDamping = 0.1f; s.mAngularDamping = 0.4f;
    vaga[std::size_t(k)].id = p.bodies().CreateAndAddBody(s, JPH::EActivation::DontActivate);
  }
}

void Objetos::malhas() {
  for (int i = 0; i < Mobiliario::N_PECAS; ++i) if ((i == Mobiliario::TABUA || i == Mobiliario::CACO || Mobiliario::fixacao(Mobiliario::Peca(i)).massa > 0) && Mobiliario::tem(Mobiliario::Peca(i))) {
    MeshData m; Mobiliario::colocar(m, nullptr, Mobiliario::Peca(i), 0, 0, 0, 0, 1); m.indexar(); malha[i] = m.upload();
  }
  MeshData m; m.mat = Mat::PEDREIRA; std::vector<Vector3> v; std::vector<std::uint16_t> t; Rocha::pedra(0, 1, v, t);
  for (std::size_t i = 0; i + 2 < t.size(); i += 3) { Vector3 q[3]; for (int k = 0; k < 3; ++k) q[k] = Vector3Scale(v[t[i + std::size_t(k)]], 0.42f); m.tri(q[0], q[1], q[2], {146, 132, 114, 255}); }
  m.indexar(); malha[PEDRA] = m.upload();
}
void Objetos::descarregar() { for (Mesh &m : malha) if (m.vertexCount) { UnloadMesh(m); m = {}; } }

void Objetos::guardar(Physics &p, int k) {
  Vaga &v = vaga[std::size_t(k)];
  if (v.uso == CAIDO) p.bodies().SetMotionType(v.id, JPH::EMotionType::Static, JPH::EActivation::DontActivate);
  p.bodies().SetPositionAndRotation(v.id, RVec3(float(k) * 2.f, -950.f, 0), Quat::sIdentity(), JPH::EActivation::DontActivate);
  v.uso = LIVRE; v.pavio = 0; v.estoura = false;
}

void Objetos::soltar(Physics &p, Streamer &mapa, int k, float vel, EventBus<> &bus) {
  Vaga &v = vaga[std::size_t(k)]; const Mobiliario::Fixacao f = Mobiliario::fixacao(Mobiliario::Peca(v.peca));
  p.bodies().SetMotionType(v.id, JPH::EMotionType::Dynamic, JPH::EActivation::Activate);
  { JPH::BodyLockWrite l(p.sys.GetBodyLockInterface(), v.id);
    if (l.Succeeded()) { JPH::MassProperties m = l.GetBody().GetShape()->GetMassProperties(); m.ScaleToMass(f.massa); l.GetBody().GetMotionProperties()->SetMassProperties(JPH::EAllowedDOFs::All, m); } }
  p.bodies().SetLinearAndAngularVelocity(v.id, Vec3::sZero(), Vec3::sZero());
  v.uso = CAIDO; v.doJogador = false; v.vida = 100; v.pavio = 0; v.estoura = false; v.vel = {}; ++quebrados; mapa.arrancar(v.x, v.z);
  { float hw = 0.3f, hl = 0.3f, h, d; Mobiliario::colisor(Mobiliario::Peca(v.peca), hw, hl, h, d); v.raio = std::max(hw, hl);
    // na ladeira, o canto de cima da base começa enterrado e a peça atravessaria o chão: sobe até a base ficar livre
    const RVec3 q = p.bodies().GetPosition(v.id); const float y0 = float(q.GetY()); float sobe = 0;
    for (int c = 0; c < 4; ++c) { const float a = c & 1 ? hw : -hw, b = c & 2 ? hl : -hl; sobe = std::max(sobe, mapa.height(v.x + v.fz * a + v.fx * b, v.z - v.fx * a + v.fz * b) + 0.03f - y0); }
    if (sobe > 0 && sobe < 0.8f) p.bodies().SetPosition(v.id, RVec3(q.GetX(), y0 + sobe, q.GetZ()), JPH::EActivation::Activate); }
  bus.push({Ev::Quebrou, vel, float(v.peca)});
  if (f.solta >= 1.f) return;
  const float y = float(p.bodies().GetPosition(v.id).GetY());
  for (int q = 0; q < N; ++q) { // perdeu o apoio: cai também
    const Vaga &c = vaga[std::size_t(q)]; if (c.uso != PRESO || Mobiliario::fixacao(Mobiliario::Peca(c.peca)).solta >= 1.f) continue;
    const float dx = c.x - v.x, dz = c.z - v.z;
    if (dx * dx + dz * dz < 0.36f && float(p.bodies().GetPosition(c.id).GetY()) > y + 0.3f) soltar(p, mapa, q, 0.f, bus);
  }
}

int Objetos::por(Physics &p, Streamer &mapa, Mobiliario::Peca peca, Vector3 onde, float rumo, EventBus<> &bus) {
  if (!forma[peca]) return -1;
  for (int k = 0; k < N; ++k) if (Vaga &v = vaga[std::size_t(k)]; v.uso == LIVRE) {
    v.uso = PRESO; v.peca = std::uint8_t(peca); v.x = onde.x; v.z = onde.z; v.fx = std::sin(rumo); v.fz = std::cos(rumo); v.piso = 0;
    p.bodies().SetShape(v.id, forma[peca].GetPtr(), false, JPH::EActivation::DontActivate);
    p.bodies().SetPositionAndRotation(v.id, RVec3(onde.x, onde.y, onde.z), Quat::sRotation(Vec3::sAxisY(), rumo), JPH::EActivation::DontActivate);
    soltar(p, mapa, k, 0.f, bus); return k;
  }
  return -1;
}

void Objetos::despedacar(Physics &p, int k, EventBus<> &bus) {
  Vaga &v = vaga[std::size_t(k)]; if (v.uso != CAIDO) return;
  if (v.peca == Mobiliario::BARRIL_FOGO) { v.estoura = true; return; }
  const RVec3 q = p.bodies().GetPosition(v.id); const Quat r = p.bodies().GetRotation(v.id); const Vec3 vel = p.bodies().GetLinearVelocity(v.id);
  const bool madeira = v.peca == Mobiliario::CAIXA; const int n = madeira ? 7 : 4;
  for (int i = 0; i < n; ++i) {
    Caco &c = caco[std::size_t(proxCaco)]; proxCaco = (proxCaco + 1) % CACOS;
    c.peca = std::uint8_t(madeira ? Mobiliario::TABUA : Mobiliario::CACO); c.vida = ajuste.vidaCaco * (0.7f + 0.3f * frand()); c.piso = v.piso;
    const Vec3 lado(frand() - 0.5f, 0.15f + 0.75f * frand(), frand() - 0.5f);
    p.bodies().SetShape(c.id, formaCaco[madeira ? 0 : 1].GetPtr(), false, JPH::EActivation::DontActivate);
    p.bodies().SetPositionAndRotation(c.id, q + r * (lado * 0.5f), Quat::sEulerAngles(Vec3(frand(), frand(), frand()) * 6.28f), JPH::EActivation::Activate);
    p.bodies().SetLinearAndAngularVelocity(c.id, vel * (0.35f + 0.4f * frand()) + Vec3((frand() - 0.5f) * 3.5f, 1.2f + 2.4f * frand(), (frand() - 0.5f) * 3.5f), Vec3(frand() - 0.5f, frand() - 0.5f, frand() - 0.5f) * 14.f);
  }
  ++despedacados; bus.push({Ev::Despedacou, vel.Length(), float(v.peca)}); guardar(p, k);
}

void Objetos::lascar(Physics &p, Vector3 o, int n, float forca) {
  for (int i = 0; i < n; ++i) {
    Caco &c = caco[std::size_t(proxCaco)]; proxCaco = (proxCaco + 1) % CACOS; c.peca = std::uint8_t(PEDRA); c.vida = ajuste.vidaCaco * (0.5f + 0.5f * frand()); c.piso = 0;
    const Vec3 lado(frand() - 0.5f, 0.2f + 0.6f * frand(), frand() - 0.5f);
    p.bodies().SetShape(c.id, formaCaco[2].GetPtr(), false, JPH::EActivation::DontActivate);
    p.bodies().SetPositionAndRotation(c.id, RVec3(o.x, o.y, o.z) + lado * 0.6f, Quat::sEulerAngles(Vec3(frand(), frand(), frand()) * 6.28f), JPH::EActivation::Activate);
    p.bodies().SetLinearAndAngularVelocity(c.id, lado * (2.f * forca * (0.6f + 0.6f * frand())), Vec3(frand() - 0.5f, frand() - 0.5f, frand() - 0.5f) * 12.f);
  }
}

void Objetos::machucar(Physics &p, int k, float dano, EventBus<> &bus) {
  Vaga &v = vaga[std::size_t(k)]; if (v.uso != CAIDO || Mobiliario::fixacao(Mobiliario::Peca(v.peca)).quebra <= 0) return;
  if ((v.vida -= dano) > 0) return;
  if (v.peca == Mobiliario::BARRIL_FOGO) { if (v.pavio <= 0) v.pavio = ajuste.pavio; } else despedacar(p, k, bus);
}

void Objetos::encostar(Physics &p, Streamer &mapa, Vector3 pe, float vx, float vz, EventBus<> &bus) {
  if (vx * vx + vz * vz < 0.25f) return;
  for (int k = 0; k < N; ++k) {
    const Vaga &v = vaga[std::size_t(k)]; if (v.uso != PRESO) continue;
    const float dx = v.x - pe.x, dz = v.z - pe.z; if (dx * dx + dz * dz > 1.f || dx * vx + dz * vz < 0) continue;
    const Mobiliario::Fixacao f = Mobiliario::fixacao(Mobiliario::Peca(v.peca)); if (f.solta >= 1.f) continue;
    const float y = float(p.bodies().GetPosition(v.id).GetY()); if (pe.y > y + 0.55f || pe.y + 1.7f < y) continue; // em cima dela, não contra ela
    float hw, hl, h, d; Mobiliario::colisor(Mobiliario::Peca(v.peca), hw, hl, h, d);
    if (std::hypot(dx, dz) < std::max(hw, hl) + 0.42f) soltar(p, mapa, k, 0.f, bus);
  }
}

bool Objetos::golpear(Physics &p, Streamer &mapa, Vector3 pe, float rumo, int golpe, EventBus<> &bus) {
  static constexpr float IMPULSO[5] = {0, 45.f, 55.f, 130.f, 100.f}, DANO[5] = {0, 26.f, 30.f, 52.f, 12.f}; // kg·m/s e pontos, por Player::Golpe
  const float sx = std::sin(rumo), sz = std::cos(rumo); int melhor = -1; float d = 1e9f;
  for (int k = 0; k < N; ++k) {
    const Vaga &v = vaga[std::size_t(k)]; if ((v.uso != PRESO && v.uso != CAIDO) || (Mobiliario::fixacao(Mobiliario::Peca(v.peca)).solta >= 1.f && v.peca != Mobiliario::LIXEIRA)) continue;
    const float y = float(p.bodies().GetPosition(v.id).GetY()); if (std::fabs(y - pe.y) > 1.3f) continue;
    const float dx = v.x - pe.x, dz = v.z - pe.z, l = std::hypot(dx, dz), nota = l + (golpe == 3 ? 0.4f : -0.2f) * (y - pe.y); /* numa pilha, o chute pega a de baixo e o soco a de cima */ if (l < 1.55f && nota < d && dx * sx + dz * sz > l * 0.55f) { d = nota; melhor = k; }
  }
  if (melhor < 0) return false;
  Vaga &v = vaga[std::size_t(melhor)]; const float massa = Mobiliario::fixacao(Mobiliario::Peca(v.peca)).massa, dv = std::min(6.5f, IMPULSO[golpe] / massa);
  if (v.uso == PRESO) soltar(p, mapa, melhor, 1.f, bus);
  v.doJogador = true;
  const RVec3 q = p.bodies().GetPosition(v.id);
  p.bodies().AddImpulse(v.id, Vec3(sx, 0.35f, sz) * (dv * massa), q + Vec3(0, golpe == 3 ? 0.35f : 0.75f, 0)); // o chute pega embaixo; soco e empurrão tombam
  const Vec3 nv = p.bodies().GetLinearVelocity(v.id); v.vel = {nv.GetX(), nv.GetY(), nv.GetZ()}; // golpe não conta como pancada: o dano é o da tabela
  machucar(p, melhor, DANO[golpe], bus); return true;
}

void Objetos::abalar(Physics &p, Streamer &mapa, Vector3 c, float raio, float forca, EventBus<> &bus, bool jogador) {
  for (int k = 0; k < N; ++k) {
    Vaga &v = vaga[std::size_t(k)]; if (v.uso != PRESO && v.uso != CAIDO) continue;
    const RVec3 q = p.bodies().GetPosition(v.id); const float dx = float(q.GetX()) - c.x, dy = float(q.GetY()) + 0.4f - c.y, dz = float(q.GetZ()) - c.z, l = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (l > raio) continue;
    const Mobiliario::Fixacao f = Mobiliario::fixacao(Mobiliario::Peca(v.peca)); const float vel = forca * (1.f - l / raio) * std::min(1.f, 6.f / std::sqrt(f.massa)); // m/s que a onda dá a ela
    if (v.uso == PRESO) { if (vel < f.solta) continue; soltar(p, mapa, k, vel, bus); }
    const float i = 1.f / std::max(l, 0.3f);
    p.bodies().AddLinearVelocity(v.id, Vec3(dx * i, std::max(0.35f, dy * i), dz * i) * vel); p.bodies().AddAngularImpulse(v.id, Vec3(dz * i, frand() - 0.5f, -dx * i) * (f.massa * 0.12f * vel));
    const Vec3 nv = p.bodies().GetLinearVelocity(v.id); v.vel = {nv.GetX(), nv.GetY(), nv.GetZ()};
    v.doJogador |= jogador;
    if (v.peca == Mobiliario::BARRIL_FOGO) { if (v.pavio <= 0 || v.pavio > 0.7f) v.pavio = 0.25f + 0.45f * frand(); } // em cadeia, um depois do outro
    else if (f.quebra > 0 && vel > f.quebra) despedacar(p, k, bus);
  }
  for (Caco &t : caco) if (t.vida > 0) {
    const Vec3 d = Vec3(p.bodies().GetPosition(t.id)) - Vec3(c.x, c.y, c.z); const float l = d.Length();
    if (l < raio) p.bodies().AddLinearVelocity(t.id, (d / std::max(l, 0.3f) + Vec3(0, 0.4f, 0)) * (forca * 0.7f * (1.f - l / raio)));
  }
}

bool Objetos::tirarEstouro(Physics &p, Vector3 &onde, bool &jogador) {
  for (int k = 0; k < N; ++k) if (vaga[std::size_t(k)].uso == CAIDO && vaga[std::size_t(k)].estoura) {
    const RVec3 q = p.bodies().GetCenterOfMassPosition(vaga[std::size_t(k)].id); onde = {float(q.GetX()), float(q.GetY()), float(q.GetZ())}; jogador = vaga[std::size_t(k)].doJogador; guardar(p, k); return true;
  }
  return false;
}

void Objetos::update(Physics &p, Streamer &mapa, const Semaforos &sinais, const RoadGraph &g, float dt, float x, float z, EventBus<> &bus) {
  for (int k = 0; k < N; ++k) { // o que caiu: esquece de longe; perto, acompanha o piso desenhado (acima do chão da física)
    Vaga &v = vaga[std::size_t(k)]; if (v.uso != CAIDO) continue;
    const RVec3 q = p.bodies().GetPosition(v.id); v.x = float(q.GetX()); v.z = float(q.GetZ());
    if (std::hypot(v.x - x, v.z - z) > ajuste.guarda || q.GetY() < -900.f) { guardar(p, k); continue; }
    if (p.bodies().IsActive(v.id)) v.piso += (g.elevacao(v.x, v.z) - v.piso) * std::min(1.f, dt * 6.f);
    const Quat r = p.bodies().GetRotation(v.id);
    v.pose = MatrixMultiply(QuaternionToMatrix({r.GetX(), r.GetY(), r.GetZ(), r.GetW()}), MatrixTranslate(v.x, float(q.GetY()) + v.piso, v.z));
    const Vec3 a = p.bodies().GetLinearVelocity(v.id); const float dv = (a - Vec3(v.vel.x, v.vel.y, v.vel.z)).Length(); v.vel = {a.GetX(), a.GetY(), a.GetZ()};
    if (const float q0 = Mobiliario::fixacao(Mobiliario::Peca(v.peca)).quebra; q0 > 0 && dv > q0 * 0.5f) { if (dv > q0) { despedacar(p, k, bus); continue; } machucar(p, k, 60.f * dv / q0, bus); if (v.uso != CAIDO) continue; }
    if (v.pavio > 0 && (v.pavio -= dt) <= 0) v.estoura = true;
  }
  for (Caco &c : caco) if (c.vida > 0) {
    const RVec3 q = p.bodies().GetPosition(c.id); c.vida -= dt;
    if (c.vida <= 0 || q.GetY() < -900.f) { c.vida = 0; p.bodies().DeactivateBody(c.id); p.bodies().SetPositionAndRotation(c.id, RVec3(q.GetX(), -960.f, q.GetZ()), Quat::sIdentity(), JPH::EActivation::DontActivate); continue; }
    if (p.bodies().IsActive(c.id)) c.piso += (g.elevacao(float(q.GetX()), float(q.GetZ())) - c.piso) * std::min(1.f, dt * 6.f);
    const Quat r = p.bodies().GetRotation(c.id); const float e = std::min(1.f, c.vida * 1.6f); // encolhe no fim
    c.pose = MatrixMultiply(MatrixMultiply(MatrixScale(e, e, e), QuaternionToMatrix({r.GetX(), r.GetY(), r.GetZ(), r.GetW()})), MatrixTranslate(float(q.GetX()), float(q.GetY()) + c.piso, float(q.GetZ())));
  }
  if ((t -= dt) > 0) return;
  t = ajuste.intervalo; nCand = 0;
  const float r2 = ajuste.raio * ajuste.raio;
  const auto por = [&](const Cand &c) { if (c.d2 < r2 && nCand < int(cand.size())) cand[std::size_t(nCand++)] = c; };
  const auto fixo = [&](const Vector3 &q) { por({(q.x - x) * (q.x - x) + (q.z - z) * (q.z - z), q.x, q.z, 0, 0, 1, q.y, -1, 0}); };
  mapa.forEachTronco(fixo); mapa.forEachArvoreMata(fixo); sinais.forEachPoste(fixo);
  mapa.forEachSolto([&](const Solto &s) { if (!s.arrancado) por({(s.x - x) * (s.x - x) + (s.z - z) * (s.z - z), s.x, s.z, s.y, s.fx, s.fz, 0, s.peca, s.alto}); });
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
    if (k == N) { // cheio: esquece a peça caída mais longe, se estiver longe mesmo
      int l = -1; float m = 45.f; for (int q = 0; q < N; ++q) if (const Vaga &o = vaga[std::size_t(q)]; o.uso == CAIDO && o.pavio <= 0) if (const float d = std::hypot(o.x - x, o.z - z); d > m) { m = d; l = q; }
      if (l < 0) break;
      guardar(p, l); k = l;
    }
    Vaga &v = vaga[std::size_t(k)];
    v.uso = c.peca < 0 ? FIXO : PRESO; v.peca = std::uint8_t(std::max(0, c.peca)); v.x = c.x; v.z = c.z; v.fx = c.fx; v.fz = c.fz;
    const float chao = mapa.height(c.x, c.z); v.piso = c.peca < 0 ? 0.f : c.y - c.alto - chao;
    p.bodies().SetShape(v.id, c.peca < 0 ? tronco[c.r > 0.25f].GetPtr() : forma[c.peca].GetPtr(), false, JPH::EActivation::DontActivate);
    p.bodies().SetPositionAndRotation(v.id, RVec3(c.x, c.peca < 0 ? chao + TRONCO_H - 0.2f : chao + 0.02f + c.alto, c.z), Quat::sRotation(Vec3::sAxisY(), std::atan2(c.fx, c.fz)), JPH::EActivation::DontActivate);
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
      const int k = int(&v - vaga.data()); soltar(p, mapa, k, vel, bus); v.doJogador = b[q].jogador;
      if (f.quebra > 0 && vel > f.quebra) { p.bodies().SetLinearVelocity(v.id, Vec3(b[q].vx, 0, b[q].vz) * 0.6f); despedacar(p, k, bus); }
    }
  }
}

void Objetos::desenhar(const Material &mat) const {
  for (const Vaga &v : vaga) if (v.uso == CAIDO && malha[v.peca].vertexCount) {
    DrawMesh(malha[v.peca], mat, v.pose);
  }
  for (const Caco &c : caco) if (c.vida > 0 && malha[c.peca].vaoId) DrawMesh(malha[c.peca], mat, c.pose);
}
