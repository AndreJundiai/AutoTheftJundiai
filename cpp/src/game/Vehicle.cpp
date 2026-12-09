#include "game/Vehicle.hpp"
#include "raymath.h"
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Vehicle/WheeledVehicleController.h>
#include <Jolt/Physics/Vehicle/VehicleCollisionTester.h>

// só os nomes do Jolt usados aqui (o Jolt também tem Color/Matrix, que colidem com os do raylib)
using JPH::Vec3;
using JPH::RVec3;
using JPH::Quat;
using JPH::RMat44;

static Vector3 toRl(Vec3 v) { return {v.GetX(), v.GetY(), v.GetZ()}; }
/** Matriz do Jolt (colunas) → Matrix do raylib (campos m0..m15 = colunas, como no OpenGL). */
static Matrix toRlMatrix(const RMat44 &m) {
  float f[16]; m.StoreFloat4x4(reinterpret_cast<JPH::Float4 *>(f));
  Matrix r;
  r.m0 = f[0]; r.m1 = f[1]; r.m2 = f[2]; r.m3 = f[3]; r.m4 = f[4]; r.m5 = f[5]; r.m6 = f[6]; r.m7 = f[7];
  r.m8 = f[8]; r.m9 = f[9]; r.m10 = f[10]; r.m11 = f[11]; r.m12 = f[12]; r.m13 = f[13]; r.m14 = f[14]; r.m15 = f[15];
  return r;
}

void Vehicle::create(Physics &phys, RVec3 pos, float heading, CarType t, Color col) {
  type = t;
  const CarSpec &s = carSpec(t);
  bodyMesh = makeCarBodyMesh(t, col);
  wheelMesh = makeWheelMesh(s.wheelR, 0.22f);
  // colisão: carroceria + cabine (duas caixas), centro de massa baixo (não capota fácil, como no GTA)
  JPH::StaticCompoundShapeSettings cs;
  const float hb = (s.belt - s.bottom) * 0.5f;
  cs.AddShape(Vec3(0, s.bottom + hb, 0), Quat::sIdentity(), new JPH::BoxShape(Vec3(s.halfW, hb, s.halfL)));
  const float hc = (s.roof - s.belt) * 0.5f, zc = (s.cabRearBot + s.cabFrontBot) * 0.5f, lc = (s.cabFrontBot - s.cabRearBot) * 0.5f;
  cs.AddShape(Vec3(0, s.belt + hc, zc), Quat::sIdentity(), new JPH::BoxShape(Vec3(s.halfW * 0.85f, hc, lc)));
  JPH::RefConst<JPH::Shape> shape = JPH::OffsetCenterOfMassShapeSettings(Vec3(0, -0.35f, 0), cs.Create().Get()).Create().Get();
  JPH::BodyCreationSettings bs(shape, pos, Quat::sRotation(Vec3::sAxisY(), heading), JPH::EMotionType::Dynamic, Layer::MOVING);
  bs.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
  bs.mMassPropertiesOverride.mMass = s.massKg;
  body = phys.bodies().CreateAndAddBody(bs, JPH::EActivation::Activate);

  JPH::VehicleConstraintSettings vs;
  vs.mMaxPitchRollAngle = JPH::DegreesToRadians(60.f);
  const float wy = s.bottom + 0.38f; // ponto de fixação da suspensão
  const Vec3 pos4[4] = {{s.wheelX, wy, s.wheelZ}, {-s.wheelX, wy, s.wheelZ}, {s.wheelX, wy, -s.wheelZ}, {-s.wheelX, wy, -s.wheelZ}}; // 0,1 frente · 2,3 trás
  for (int i = 0; i < 4; ++i) {
    auto *w = new JPH::WheelSettingsWV;
    w->mPosition = pos4[i];
    w->mRadius = s.wheelR; w->mWidth = 0.22f;
    w->mSuspensionMinLength = 0.20f; w->mSuspensionMaxLength = 0.42f;
    w->mMaxSteerAngle = i < 2 ? JPH::DegreesToRadians(32.f) : 0.f;
    w->mMaxHandBrakeTorque = i < 2 ? 0.f : 4000.f; // freio de mão só atrás
    vs.mWheels.push_back(w);
  }
  auto *ctl = new JPH::WheeledVehicleControllerSettings;
  ctl->mEngine.mMaxTorque = t == CarType::ESPORTIVO ? 620.f : t == CarType::PICAPE ? 520.f : 420.f;
  ctl->mTransmission.mSwitchTime = AJUSTE_CAMBIO.troca;
  ctl->mTransmission.mClutchReleaseTime = AJUSTE_CAMBIO.embreagem;
  ctl->mTransmission.mSwitchLatency = AJUSTE_CAMBIO.espera;
  ctl->mDifferentials.resize(1);
  ctl->mDifferentials[0].mLeftWheel = 3; ctl->mDifferentials[0].mRightWheel = 2; // tração traseira
  vs.mController = ctl;
  JPH::Body *b = phys.sys.GetBodyLockInterfaceNoLock().TryGetBody(body);
  vc = new JPH::VehicleConstraint(*b, vs);
  vc->SetVehicleCollisionTester(new JPH::VehicleCollisionTesterCastCylinder(Layer::MOVING));
  phys.sys.AddConstraint(vc);
  phys.sys.AddStepListener(vc);
}

void Vehicle::drive(Physics &phys, const DriveInput &in) {
  auto *ctl = static_cast<JPH::WheeledVehicleController *>(vc->GetController());
  // ré: com o carro quase parado, "frear" vira acelerar para trás (como nos jogos de mundo aberto)
  float fwd = in.throttle, brk = in.brake;
  if (in.brake > 0 && speed(phys) < 1.0f) { fwd = -in.brake; brk = 0; }
  ctl->SetDriverInput(fwd, in.steer, brk, in.handbrake);
  if (fwd != 0 || in.steer != 0 || brk != 0 || in.handbrake != 0) phys.bodies().ActivateBody(body);
}

Vector3 Vehicle::position(Physics &phys) const { RVec3 p = phys.bodies().GetPosition(body); return {float(p.GetX()), float(p.GetY()), float(p.GetZ())}; }
Vector3 Vehicle::forward(Physics &phys) const { return toRl(phys.bodies().GetRotation(body).RotateAxisZ()); }
Vector3 Vehicle::right(Physics &phys) const { return toRl(phys.bodies().GetRotation(body).RotateAxisX()); }
float Vehicle::speed(Physics &phys) const { return phys.bodies().GetLinearVelocity(body).Dot(phys.bodies().GetRotation(body).RotateAxisZ()); }

void Vehicle::draw(Physics &phys, const Material &mat) const {
  DrawMesh(malhaEmprestada ? *malhaEmprestada : bodyMesh, mat, toRlMatrix(phys.bodies().GetWorldTransform(body)));
  for (unsigned i = 0; i < 4; ++i) DrawMesh(wheelMesh, mat, toRlMatrix(vc->GetWheelWorldTransform(i, Vec3::sAxisY(), Vec3::sAxisX())));
}

void Vehicle::unload() { UnloadMesh(bodyMesh); UnloadMesh(wheelMesh); }

void Vehicle::teleport(Physics &phys, float x, float y, float z, float heading) {
  auto &bi = phys.bodies();
  bi.SetPositionAndRotation(body, RVec3(x, y, z), Quat::sRotation(Vec3::sAxisY(), heading), JPH::EActivation::Activate);
  bi.SetLinearAndAngularVelocity(body, Vec3::sZero(), Vec3::sZero());
}
