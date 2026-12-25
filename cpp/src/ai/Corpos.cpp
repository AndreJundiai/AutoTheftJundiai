#include "ai/Corpos.hpp"
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Constraints/HingeConstraint.h>
#include <Jolt/Physics/Constraints/SwingTwistConstraint.h>
#include <algorithm>
#include <cmath>

using JPH::Quat; using JPH::RVec3; using JPH::Vec3;
namespace {
// medidas do esqueleto comum (tools/blender/humano.py), na pose de repouso: braços abertos a 45 graus
struct Parte { int osso, pai; float jx, jy, jz; float ax, ay, az, bx, by, bz, raio, massa; }; // junta em relação à do pai · cápsula de a até b (na parte) · kg
constexpr Parte P[Corpos::PARTES] = {
  {0, -1, 0, 0, 0, -0.07f, 0.02f, 0, 0.07f, 0.02f, 0, 0.115f, 12},                 // quadril
  {2, 0, 0, 0.222f, -0.031f, 0, 0.0f, 0.02f, 0, 0.22f, 0.02f, 0.135f, 28},          // peito
  {4, 1, 0, 0.45f, 0.073f, 0, 0.07f, 0.01f, 0, 0.12f, 0.01f, 0.095f, 5},            // cabeça
  {6, 1, 0.191f, 0.245f, 0.046f, 0.02f, -0.02f, 0, 0.16f, -0.16f, 0, 0.05f, 2.6f},  // braço e antebraço esquerdos
  {7, 3, 0.183f, -0.183f, 0, 0.02f, -0.02f, 0, 0.23f, -0.23f, 0, 0.042f, 2.2f},
  {10, 1, -0.191f, 0.245f, 0.046f, -0.02f, -0.02f, 0, -0.16f, -0.16f, 0, 0.05f, 2.6f},
  {11, 5, -0.183f, -0.183f, 0, -0.02f, -0.02f, 0, -0.23f, -0.23f, 0, 0.042f, 2.2f},
  {13, 0, 0.111f, -0.006f, -0.011f, 0, -0.05f, 0, 0.043f, -0.40f, 0.03f, 0.07f, 9}, // coxa e canela esquerdas
  {14, 7, 0.043f, -0.424f, 0.035f, 0, -0.03f, 0, 0.05f, -0.48f, 0.02f, 0.052f, 5},
  {16, 0, -0.111f, -0.006f, -0.011f, 0, -0.05f, 0, -0.043f, -0.40f, 0.03f, 0.07f, 9},
  {17, 9, -0.043f, -0.424f, 0.035f, 0, -0.03f, 0, -0.05f, -0.48f, 0.02f, 0.052f, 5}};
const Quat DE_PE = Quat::sIdentity();
RVec3 guardado(int k) { return RVec3(float(k) * 4.f, -900.f, 0); }
}

void Corpos::init(Physics &p) {
  phys = &p;
  for (int k = 0; k < N; ++k) {
    RVec3 j[PARTES];
    for (int i = 0; i < PARTES; ++i) {
      const Parte &q = P[i]; j[i] = i ? j[q.pai] + Vec3(q.jx, q.jy, q.jz) : guardado(k);
      const Vec3 a(q.ax, q.ay, q.az), b(q.bx, q.by, q.bz), d = b - a;
      JPH::BodyCreationSettings s(new JPH::RotatedTranslatedShape((a + b) * 0.5f, Quat::sFromTo(Vec3::sAxisY(), d.Normalized()), new JPH::CapsuleShape(d.Length() * 0.5f, q.raio)), j[i], DE_PE, JPH::EMotionType::Dynamic, Layer::SOLTO);
      s.mFriction = 0.8f; s.mRestitution = 0.08f; s.mLinearDamping = 0.12f; s.mAngularDamping = 0.9f; s.mMaxAngularVelocity = 18.f;
      s.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia; s.mMassPropertiesOverride.mMass = q.massa; s.mInertiaMultiplier = i > 2 ? 2.f : 1.f; // ponta leve com inércia maior: a junta não treme
      if (i < 3) s.mMotionQuality = JPH::EMotionQuality::LinearCast; // o tronco não atravessa parede
      id[k][i] = p.bodies().CreateAndAddBody(s, JPH::EActivation::DontActivate);
    }
    const auto &li = p.sys.GetBodyLockInterfaceNoLock();
    for (int i = 1; i < PARTES; ++i) {
      JPH::Body *pai = li.TryGetBody(id[k][P[i].pai]), *eu = li.TryGetBody(id[k][i]);
      const float s = P[i].jx >= 0 ? 1.f : -1.f; JPH::Ref<JPH::TwoBodyConstraint> c;
      if (i == 4 || i == 6 || i == 8 || i == 10) { // cotovelo e joelho
        JPH::HingeConstraintSettings h; h.mPoint1 = h.mPoint2 = j[i];
        const bool joelho = i >= 8;
        h.mHingeAxis1 = h.mHingeAxis2 = joelho ? Vec3::sAxisX() : Vec3(-1, -s, 0).Normalized();
        h.mNormalAxis1 = h.mNormalAxis2 = joelho ? Vec3(0, -1, 0) : Vec3(s, -1, 0).Normalized();
        h.mLimitsMin = 0; h.mLimitsMax = 2.3f; h.mMaxFrictionTorque = joelho ? 4.f : 1.5f; c = h.Create(*pai, *eu);
      } else {
        JPH::SwingTwistConstraintSettings t; t.mPosition1 = t.mPosition2 = j[i];
        const bool braco = i == 3 || i == 5, coxa = i == 7 || i == 9;
        t.mTwistAxis1 = t.mTwistAxis2 = braco ? Vec3(s, -1, 0).Normalized() : coxa ? Vec3(0, -1, 0) : Vec3(0, 1, 0);
        t.mPlaneAxis1 = t.mPlaneAxis2 = braco ? Vec3(0, 0, 1) : Vec3(1, 0, 0);
        const float cone = braco ? 1.35f : coxa ? 0.95f : 0.45f; t.mNormalHalfConeAngle = t.mPlaneHalfConeAngle = cone;
        t.mTwistMaxAngle = braco ? 0.7f : 0.35f; t.mTwistMinAngle = -t.mTwistMaxAngle; t.mMaxFrictionTorque = braco ? 1.5f : 5.f; c = t.Create(*pai, *eu);
      }
      p.sys.AddConstraint(c);
    }
  }
}

void Corpos::por(int k, RVec3 quadril, const Quat *q, JPH::EActivation a) {
  RVec3 j[PARTES];
  for (int i = 0; i < PARTES; ++i) {
    j[i] = i ? j[P[i].pai] + q[P[i].pai] * Vec3(P[i].jx, P[i].jy, P[i].jz) : quadril;
    phys->bodies().SetPositionAndRotation(id[k][i], j[i], q[i], a);
  }
}

int Corpos::lancar(Vector3 pos, Vector3 vel, const Quaternion *rot, float yaw) {
  if (!phys) return -1;
  int k = 0; while (k < N && uso[k]) ++k;
  if (k == N) return -1;
  uso[k] = true;
  Quat q[PARTES];
  for (int i = 0; i < PARTES; ++i) { if (rot) { const Quaternion &r = rot[P[i].osso]; q[i] = Quat(r.x, r.y, r.z, r.w).Normalized(); } else q[i] = Quat::sRotation(Vec3::sAxisY(), yaw); }
  por(k, RVec3(pos.x, pos.y, pos.z), q, JPH::EActivation::Activate);
  for (int i = 0; i < PARTES; ++i) {
    const float f = i == 0 ? 1.05f : i <= 2 ? 0.92f : i >= 7 ? 1.12f : 0.9f;
    phys->bodies().SetLinearAndAngularVelocity(id[k][i], Vec3(vel.x * f, vel.y, vel.z * f), Vec3::sZero());
  }
  return k;
}

Vector3 Corpos::ler(int k, float &v) const {
  const auto &bi = phys->bodies(); const RVec3 p = bi.GetPosition(id[k][0]);
  v = std::max(bi.GetLinearVelocity(id[k][0]).Length(), bi.GetLinearVelocity(id[k][1]).Length());
  return {float(p.GetX()), float(p.GetY()) - 0.12f, float(p.GetZ())};
}

void Corpos::pose(int k, Quaternion *rot, Vector3 &quadril) const {
  const auto &bi = phys->bodies(); Quat q[PARTES];
  for (int i = 0; i < PARTES; ++i) q[i] = bi.GetRotation(id[k][i]);
  const RVec3 p = bi.GetPosition(id[k][0]); quadril = {float(p.GetX()), float(p.GetY()), float(p.GetZ())};
  const auto rl = [](Quat r) { return Quaternion{r.GetX(), r.GetY(), r.GetZ(), r.GetW()}; };
  for (int i = 0; i < PARTES; ++i) rot[P[i].osso] = rl(q[i]);
  rot[1] = rl(q[0].SLERP(q[1], 0.5f)); rot[3] = rl(q[1].SLERP(q[2], 0.5f)); // coluna e pescoço: no meio do caminho
  rot[5] = rot[9] = rot[2]; rot[8] = rot[7]; rot[12] = rot[11]; rot[15] = rot[14]; rot[18] = rot[17];
}

void Corpos::soltar(int k) {
  if (k < 0 || !phys) return;
  Quat q[PARTES]; std::fill_n(q, PARTES, DE_PE);
  por(k, guardado(k), q, JPH::EActivation::DontActivate);
  for (int i = 0; i < PARTES; ++i) { phys->bodies().SetLinearAndAngularVelocity(id[k][i], Vec3::sZero(), Vec3::sZero()); phys->bodies().DeactivateBody(id[k][i]); }
  uso[k] = false;
}
