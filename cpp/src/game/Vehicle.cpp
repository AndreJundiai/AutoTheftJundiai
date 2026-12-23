#include "game/Vehicle.hpp"
#include "raymath.h"
#include <algorithm>
#include <cmath>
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
  cor = col;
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
  firmar(phys);

  JPH::VehicleConstraintSettings vs;
  vs.mMaxPitchRollAngle = JPH::DegreesToRadians(60.f);
  const float wy = s.bottom + 0.38f; // ponto de fixação da suspensão
  const Vec3 pos4[4] = {{s.wheelX, wy, s.wheelZ}, {-s.wheelX, wy, s.wheelZ}, {s.wheelX, wy, -s.wheelZ}, {-s.wheelX, wy, -s.wheelZ}}; // 0,1 frente · 2,3 trás
  for (int i = 0; i < 4; ++i) {
    auto *w = new JPH::WheelSettingsWV;
    w->mPosition = pos4[i];
    w->mRadius = s.wheelR; w->mWidth = 0.22f;
    w->mSuspensionMinLength = 0.20f; w->mSuspensionMaxLength = 0.42f;
    w->mSuspensionSpring.mFrequency = AJUSTE_CARRO.molaHz; w->mSuspensionSpring.mDamping = AJUSTE_CARRO.molaAmort;
    w->mMaxSteerAngle = i < 2 ? JPH::DegreesToRadians(AJUSTE_CARRO.esterco) : 0.f;
    w->mMaxHandBrakeTorque = i < 2 ? 0.f : 4000.f; // freio de mão só atrás
    vs.mWheels.push_back(w);
  }
  auto *ctl = new JPH::WheeledVehicleControllerSettings;
  ctl->mEngine.mMaxTorque = s.torque;
  ctl->mTransmission.mSwitchTime = AJUSTE_CAMBIO.troca;
  ctl->mTransmission.mClutchReleaseTime = AJUSTE_CAMBIO.embreagem;
  ctl->mTransmission.mSwitchLatency = AJUSTE_CAMBIO.espera;
  ctl->mDifferentials.resize(1);
  ctl->mDifferentials[0].mLeftWheel = 3; ctl->mDifferentials[0].mRightWheel = 2; // tração traseira
  vs.mController = ctl;
  JPH::Body *b = phys.sys.GetBodyLockInterfaceNoLock().TryGetBody(body);
  vc = new JPH::VehicleConstraint(*b, vs);
  vc->SetVehicleCollisionTester(new JPH::VehicleCollisionTesterCastCylinder(Layer::MOVING));
  vc->SetCombineFriction([this](JPH::uint, float &ao, float &de, const JPH::Body &chao, const JPH::SubShapeID &) { // a conta do Jolt × a pista molhada
    const float k = std::sqrt(chao.GetFriction()) * aderenciaPista; ao = std::sqrt(ao) * k; de = std::sqrt(de) * k;
  });
  phys.sys.AddConstraint(vc);
  phys.sys.AddStepListener(vc);
}

void Vehicle::drive(Physics &phys, const DriveInput &in, float dt) {
  auto *ctl = static_cast<JPH::WheeledVehicleController *>(vc->GetController());
  auto &bi = phys.bodies();
  const AjusteCarro &aj = AJUSTE_CARRO;
  const Quat q = bi.GetRotation(body);
  const Vec3 v = bi.GetLinearVelocity(body), local = q.Conjugated() * v;
  const float vz = local.GetZ(), va = std::fabs(vz), v2 = v.LengthSq();
  // batida: tranco maior que qualquer freada ou curva em um quadro amassa o lado que levou a pancada
  if (dt > 0 && !vAntes.IsNearZero()) {
    const Vec3 d = q.Conjugated() * (v - vAntes); const float tx = d.GetX(), tz = d.GetZ(), tranco = std::sqrt(tx * tx + tz * tz) - 14.f * dt;
    if (tranco > aj.batidaMin) {
      const int lado = std::fabs(tz) > std::fabs(tx) ? (tz < 0 ? 0 : 1) : (tx < 0 ? 2 : 3);
      dano[lado] = std::min(1.f, dano[lado] + (tranco - aj.batidaMin) * aj.batidaDano + 0.08f);
    }
  }
  vAntes = v;
  // pedais: acelerar andando para trás freia primeiro; "frear" quase parado vira ré (como nos jogos de mundo aberto)
  float fwd = in.throttle, brk = in.brake, mao = in.handbrake;
  if (in.brake > 0 && vz < 1.f) { fwd = -in.brake; brk = 0; }
  else if (in.throttle > 0 && vz < -1.5f) { fwd = 0; brk = in.throttle; }
  else if (in.throttle <= 0 && in.brake <= 0) {
    brk = va > aj.parado ? aj.freioMotor : 1.f;     // solto: freio motor; quase parado: segura na ladeira
    if (va <= aj.parado) mao = 1.f;
  }
  freando = in.brake > 0 && fwd >= 0 && brk > 0.1f;
  // volante: suave, e menos esterço quanto mais rápido (32° a 120 km/h seria capotar)
  volante += (in.steer - volante) * std::min(1.f, dt * aj.volanteRapidez);
  if (std::fabs(volante) < 1e-3f) volante = 0;
  const float curso = 1.f + (aj.estercoRapido / aj.esterco - 1.f) * std::min(1.f, va / 35.f);
  if (std::fabs(in.steer) > 0.5f && va < 14.f && va > 1.f) { seta = in.steer > 0 ? 1 : -1; tSeta = 1.6f; }
  else if ((tSeta -= dt) <= 0) seta = 0;
  ctl->SetDriverInput(fwd, volante * curso, brk, mao);
  if (in.throttle != 0 || in.steer != 0 || in.brake != 0 || in.handbrake != 0) bi.ActivateBody(body);
  // ar: arrasto contra o movimento e carga para baixo com roda no chão; no ar, cai um pouco mais depressa
  const bool noChao = vc->GetWheel(0)->HasContact() || vc->GetWheel(1)->HasContact() || vc->GetWheel(2)->HasContact() || vc->GetWheel(3)->HasContact();
  if (v2 > 4.f && dt > 0) {
    Vec3 imp = v * (-aj.arrasto * std::sqrt(v2) * dt);
    if (noChao) imp -= q.RotateAxisY() * (aj.aderencia * v2 * dt);
    else imp -= Vec3::sAxisY() * (aj.pesoNoAr * carSpec(type).massKg * dt);
    bi.AddImpulse(body, imp);
  }
}

ModelosCarro::Pose Vehicle::pose() const {
  ModelosCarro::Pose p; const bool pisca = std::fmod(float(GetTime()), 0.8f) < 0.45f;
  p.portaE = porta[0]; p.portaD = porta[1]; p.volante = volante; p.freio = freando; p.setaE = seta < 0 && pisca; p.setaD = seta > 0 && pisca;
  for (int k = 0; k < 4; ++k) p.dano[k] = dano[k];
  return p;
}

void Vehicle::antesDoPasso(Physics &phys) { phys.bodies().GetPositionAndRotation(body, posA, rotA); }
void Vehicle::suavizar(Physics &phys, float k) {
  RVec3 p; Quat q; phys.bodies().GetPositionAndRotation(body, p, q);
  posV = posA + (p - posA) * k; rotV = k >= 1.f ? q : rotA.SLERP(q, k).Normalized();
}
void Vehicle::firmar(Physics &phys) { antesDoPasso(phys); posV = posA; rotV = rotA; }

Vector3 Vehicle::position(Physics &) const { return {float(posV.GetX()), float(posV.GetY()), float(posV.GetZ())}; }
Vector3 Vehicle::forward(Physics &) const { return toRl(rotV.RotateAxisZ()); }
Vector3 Vehicle::right(Physics &) const { return toRl(rotV.RotateAxisX()); }
float Vehicle::speed(Physics &phys) const { return phys.bodies().GetLinearVelocity(body).Dot(phys.bodies().GetRotation(body).RotateAxisZ()); }

void Vehicle::draw(Physics &, const Material &mat, bool longe) const {
  const auto mundo = [this](const RMat44 &m) { Matrix r = toRlMatrix(m); r.m13 += piso; return r; };
  ModelosCarro::desenharCorpo(type, cor, mat, mundo(visivel()), longe, pose());
  for (unsigned i = 0; i < 4; ++i) ModelosCarro::desenharRoda(type, mat, mundo(visivel() * vc->GetWheelLocalTransform(i, Vec3::sAxisY(), Vec3::sAxisX())), longe);
}

void Vehicle::teleport(Physics &phys, float x, float y, float z, float heading) {
  auto &bi = phys.bodies();
  bi.SetPositionAndRotation(body, RVec3(x, y, z), Quat::sRotation(Vec3::sAxisY(), heading), JPH::EActivation::Activate);
  bi.SetLinearAndAngularVelocity(body, Vec3::sZero(), Vec3::sZero());
  firmar(phys);
  vAntes = Vec3::sZero(); // teleporte não é batida
}

void Vehicle::drawVidros(Physics &, const Material &mat) const {
  Matrix m = toRlMatrix(visivel()); m.m13 += piso;
  ModelosCarro::desenharVidros(type, mat, m, pose());
}

Matrix Vehicle::banco(Physics &) const {
  Matrix m = toRlMatrix(visivel()); m.m13 += piso;
  const Vector3 b = ModelosCarro::banco(type);
  return MatrixMultiply(MatrixTranslate(b.x, b.y, b.z), m);
}
