#include "game/Vehicle.hpp"
#include "raymath.h"
#include "rlgl.h"
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Vehicle/WheeledVehicleController.h>
#include <Jolt/Physics/Vehicle/VehicleCollisionTester.h>

// só os nomes do Jolt usados aqui (o Jolt também tem Color/Matrix, que colidem com os do raylib)
using JPH::Vec3;
using JPH::RVec3;
using JPH::Quat;
using JPH::RMat44;
using JPH::Float4;
using JPH::Shape;
using JPH::RefConst;
using JPH::Ref;
using JPH::BoxShape;
using JPH::OffsetCenterOfMassShapeSettings;
using JPH::BodyCreationSettings;
using JPH::EMotionType;
using JPH::EOverrideMassProperties;
using JPH::EActivation;
using JPH::VehicleConstraint;
using JPH::VehicleConstraintSettings;
using JPH::WheelSettingsWV;
using JPH::WheeledVehicleControllerSettings;
using JPH::WheeledVehicleController;
using JPH::VehicleCollisionTesterCastCylinder;
using JPH::Body;
using JPH::DegreesToRadians;

static Vector3 toRl(Vec3 v) { return {v.GetX(), v.GetY(), v.GetZ()}; }

void Vehicle::create(Physics &phys, RVec3 pos, float heading, Color col) {
  color = col;
  // centro de massa baixo (não capota fácil, como no GTA)
  RefConst<Shape> shape = OffsetCenterOfMassShapeSettings(Vec3(0, -halfH, 0), new BoxShape(Vec3(halfW, halfH, halfL))).Create().Get();
  BodyCreationSettings bs(shape, pos, Quat::sRotation(Vec3::sAxisY(), heading), EMotionType::Dynamic, Layer::MOVING);
  bs.mOverrideMassProperties = EOverrideMassProperties::CalculateInertia;
  bs.mMassPropertiesOverride.mMass = 1300.f;
  body = phys.bodies().CreateAndAddBody(bs, EActivation::Activate);

  VehicleConstraintSettings vs;
  vs.mMaxPitchRollAngle = DegreesToRadians(60.f);
  const float wx = halfW - 0.05f, wy = -0.9f * halfH, wz = halfL - 2.2f * wheelR;
  const Vec3 pos4[4] = {{wx, wy, wz}, {-wx, wy, wz}, {wx, wy, -wz}, {-wx, wy, -wz}}; // dianteiras: 0,1 · traseiras: 2,3
  for (int i = 0; i < 4; ++i) {
    WheelSettingsWV *w = new WheelSettingsWV;
    w->mPosition = pos4[i];
    w->mRadius = wheelR; w->mWidth = 0.22f;
    w->mSuspensionMinLength = 0.25f; w->mSuspensionMaxLength = 0.45f;
    w->mMaxSteerAngle = i < 2 ? DegreesToRadians(32.f) : 0.f;
    w->mMaxHandBrakeTorque = i < 2 ? 0.f : 4000.f; // freio de mão só atrás
    vs.mWheels.push_back(w);
  }
  WheeledVehicleControllerSettings *ctl = new WheeledVehicleControllerSettings;
  ctl->mEngine.mMaxTorque = 420.f;
  ctl->mDifferentials.resize(1);
  ctl->mDifferentials[0].mLeftWheel = 3; ctl->mDifferentials[0].mRightWheel = 2; // tração traseira
  vs.mController = ctl;

  Body *b = phys.sys.GetBodyLockInterfaceNoLock().TryGetBody(body);
  vc = new VehicleConstraint(*b, vs);
  vc->SetVehicleCollisionTester(new VehicleCollisionTesterCastCylinder(Layer::MOVING));
  phys.sys.AddConstraint(vc);
  phys.sys.AddStepListener(vc);
}

void Vehicle::drive(Physics &phys, const DriveInput &in) {
  auto *ctl = static_cast<WheeledVehicleController *>(vc->GetController());
  // ré: com o carro quase parado, "frear" vira acelerar para trás (como nos jogos de mundo aberto)
  float fwd = in.throttle, brk = in.brake;
  if (in.brake > 0 && speed(phys) < 1.0f) { fwd = -in.brake; brk = 0; }
  ctl->SetDriverInput(fwd, in.steer, brk, in.handbrake);
  if (fwd != 0 || in.steer != 0 || brk != 0 || in.handbrake != 0) phys.bodies().ActivateBody(body);
}

Vector3 Vehicle::position(Physics &phys) const { RVec3 p = phys.bodies().GetCenterOfMassPosition(body); return {float(p.GetX()), float(p.GetY()), float(p.GetZ())}; }
Vector3 Vehicle::forward(Physics &phys) const { return toRl(phys.bodies().GetRotation(body).RotateAxisZ()); }
Vector3 Vehicle::right(Physics &phys) const { return toRl(phys.bodies().GetRotation(body).RotateAxisX()); }
float Vehicle::speed(Physics &phys) const { return phys.bodies().GetLinearVelocity(body).Dot(phys.bodies().GetRotation(body).RotateAxisZ()); }

void Vehicle::draw(Physics &phys) const {
  // carroceria: matriz do corpo aplicada a dois cubos (caixa + cabine); rodas na pose real da suspensão
  const RMat44 m = phys.bodies().GetWorldTransform(body);
  rlPushMatrix();
  float mf[16]; m.StoreFloat4x4(reinterpret_cast<Float4 *>(mf));
  rlMultMatrixf(mf);
  DrawCube({0, 0, 0}, halfW * 2, halfH * 2, halfL * 2, color);
  DrawCube({0, halfH + 0.28f, -0.25f}, halfW * 1.8f, 0.56f, halfL * 1.1f, Color{40, 44, 52, 255});
  DrawCube({0, 0.05f, halfL + 0.01f}, halfW * 1.6f, 0.18f, 0.02f, Color{255, 240, 200, 255}); // faróis
  rlPopMatrix();
  for (unsigned i = 0; i < 4; ++i) {
    const RMat44 wt = vc->GetWheelWorldTransform(i, Vec3::sAxisY(), Vec3::sAxisX());
    const Vec3 c = Vec3(wt.GetTranslation()), ax = wt.GetAxisY() * 0.11f; // eixo da roda
    DrawCylinderEx(toRl(c - ax), toRl(c + ax), wheelR, wheelR, 12, Color{25, 25, 25, 255});
  }
}
