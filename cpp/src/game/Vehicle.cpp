#include "game/Vehicle.hpp"
#include "raymath.h"
#include <limits>
#include <algorithm>
#include <cmath>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Vehicle/WheeledVehicleController.h>
#include <Jolt/Physics/Vehicle/MotorcycleController.h>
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
  // colisão: carroceria + cabine (duas caixas), centro de massa baixo (não capota fácil)
  JPH::StaticCompoundShapeSettings cs;
  const bool moto = duasRodas(t); const AjusteMoto &am = AJUSTE_MOTO;
  const float porPeso = s.massKg / carSpec(CarType::MOTO).massKg; // a bicicleta usa as contas da moto na medida do peso dela
  const float hb = (s.belt - s.bottom) * 0.5f, larg = moto ? am.meiaLargura : s.halfW;
  cs.AddShape(Vec3(0, s.bottom + hb, 0), Quat::sIdentity(), new JPH::BoxShape(Vec3(larg, hb, s.halfL)));
  const float hc = (s.roof - s.belt) * 0.5f, zc = (s.cabRearBot + s.cabFrontBot) * 0.5f, lc = (s.cabFrontBot - s.cabRearBot) * 0.5f;
  cs.AddShape(Vec3(0, s.belt + hc, zc), Quat::sIdentity(), new JPH::BoxShape(Vec3(larg * 0.85f, hc, lc)));
  JPH::RefConst<JPH::Shape> shape = JPH::OffsetCenterOfMassShapeSettings(Vec3(0, altoDemais(t) ? (s.massKg > 5000.f ? -1.05f : -0.7f) : -0.35f, 0), cs.Create().Get()).Create().Get();
  JPH::BodyCreationSettings bs(shape, pos, Quat::sRotation(Vec3::sAxisY(), heading), JPH::EMotionType::Dynamic, Layer::MOVING);
  bs.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
  bs.mMassPropertiesOverride.mMass = s.massKg;
  if (moto) bs.mMotionQuality = JPH::EMotionQuality::LinearCast; // estreita e ligeira: o movimento inteiro é conferido, para não pular por cima de um muro fino
  body = phys.bodies().CreateAndAddBody(bs, JPH::EActivation::Activate);
  firmar(phys);

  JPH::VehicleConstraintSettings vs;
  vs.mMaxPitchRollAngle = JPH::DegreesToRadians(60.f);
  const float wy = s.bottom + 0.38f; // ponto de fixação da suspensão
  const float zt = s.rodaTras != 0 ? s.rodaTras : -s.wheelZ, forte = std::max(1.f, s.massKg / 2100.f); // freio na medida do peso
  const Vec3 pos4[4] = {{s.wheelX, wy, s.wheelZ}, {-s.wheelX, wy, s.wheelZ}, {s.wheelX, wy, zt}, {-s.wheelX, wy, zt}}; // 0,1 frente · 2,3 trás
  for (int i = 0; i < int(nRodas()); ++i) {
    auto *w = new JPH::WheelSettingsWV;
    if (moto) { // garfo e balança: uma roda no meio de cada eixo
      const bool frente = i == 0;
      w->mPosition = Vec3(0, wy, frente ? s.wheelZ : -s.wheelZ);
      w->mRadius = s.wheelR; w->mWidth = 0.10f;
      w->mSuspensionMinLength = 0.20f; w->mSuspensionMaxLength = 0.42f;
      w->mSuspensionSpring.mFrequency = 1.9f; w->mSuspensionSpring.mDamping = AJUSTE_CARRO.molaAmort;
      w->mMaxSteerAngle = frente ? JPH::DegreesToRadians(am.esterco) : 0.f;
      w->mMaxBrakeTorque = (frente ? am.freioFrente : am.freioTras) * porPeso;
      w->mMaxHandBrakeTorque = frente ? 0.f : am.freioMao * porPeso;
      vs.mWheels.push_back(w);
      continue;
    }
    const float maior = i < 2 ? 1.f : s.escalaTras; // trator: a roda de trás é maior e o eixo dela, mais alto
    w->mPosition = pos4[i] + Vec3(0, (maior - 1.f) * s.wheelR, 0);
    w->mRadius = s.wheelR * maior; w->mWidth = 0.22f;
    w->mSuspensionMinLength = 0.20f; w->mSuspensionMaxLength = 0.42f;
    w->mSuspensionSpring.mFrequency = AJUSTE_CARRO.molaHz; w->mSuspensionSpring.mDamping = AJUSTE_CARRO.molaAmort;
    w->mMaxSteerAngle = i < 2 ? JPH::DegreesToRadians(AJUSTE_CARRO.esterco) : 0.f;
    w->mMaxHandBrakeTorque = i < 2 ? 0.f : 4000.f * forte; w->mMaxBrakeTorque *= forte; // freio de mão só atrás
    vs.mWheels.push_back(w);
  }
  JPH::WheeledVehicleControllerSettings *ctl;
  if (moto) {
    auto *m = new JPH::MotorcycleControllerSettings;
    m->mMaxLeanAngle = JPH::DegreesToRadians(am.deita); m->mLeanSpringConstant = am.mola * porPeso; m->mLeanSpringDamping = am.amort * porPeso;
    m->mEngine.mMinRPM = 1000.f; m->mEngine.mMaxRPM = 9000.f; m->mEngine.mInertia = am.motorInercia * (pedalada(t) ? 0.2f : 1.f); m->mEngine.mAngularDamping = am.motorAtrito;
    m->mTransmission.mShiftDownRPM = 2500.f; m->mTransmission.mShiftUpRPM = 7500.f;
    m->mTransmission.mGearRatios = {2.27f, 1.63f, 1.3f, 1.09f, 0.96f}; m->mTransmission.mReverseGearRatios = {-3.f};
    m->mTransmission.mClutchStrength = 2.f;
    ctl = m;
  } else ctl = new JPH::WheeledVehicleControllerSettings;
  ctl->mEngine.mMaxTorque = s.torque;
  ctl->mTransmission.mSwitchTime = AJUSTE_CAMBIO.troca;
  ctl->mTransmission.mClutchReleaseTime = AJUSTE_CAMBIO.embreagem;
  ctl->mTransmission.mSwitchLatency = AJUSTE_CAMBIO.espera;
  ctl->mDifferentials.resize(1);
  if (moto) { ctl->mDifferentials[0].mLeftWheel = -1; ctl->mDifferentials[0].mRightWheel = 1; ctl->mDifferentials[0].mDifferentialRatio = 4.8f; } // corrente na roda de trás
  else { ctl->mDifferentials[0].mLeftWheel = 3; ctl->mDifferentials[0].mRightWheel = 2; } // tração traseira
  if (s.escalaTras > 1.f) { // trator: tração nas quatro, para subir terra sem patinar
    const JPH::VehicleDifferentialSettings tras = ctl->mDifferentials[0]; ctl->mDifferentials.push_back(tras); /* cópia antes: a lista muda de lugar ao crescer */ ctl->mDifferentials[1].mLeftWheel = 1; ctl->mDifferentials[1].mRightWheel = 0;
    ctl->mDifferentials[0].mDifferentialRatio *= s.escalaTras; ctl->mDifferentials[0].mEngineTorqueRatio = 0.6f; ctl->mDifferentials[1].mEngineTorqueRatio = 0.4f; ctl->mDifferentialLimitedSlipRatio = std::numeric_limits<float>::max(); // cada eixo na rotação da roda dele
  }
  vs.mController = ctl;
  JPH::Body *b = phys.sys.GetBodyLockInterfaceNoLock().TryGetBody(body);
  vc = new JPH::VehicleConstraint(*b, vs);
  static const JPH::SpecifiedObjectLayerFilter soChao(Layer::STATIC); // a roda não sobe em lixeira caída nem no capô dos outros
  JPH::Ref<JPH::VehicleCollisionTester> pneu = moto ? new JPH::VehicleCollisionTesterCastCylinder(Layer::MOVING, 1.f) : new JPH::VehicleCollisionTesterCastCylinder(Layer::MOVING);
  pneu->SetObjectLayerFilter(&soChao); vc->SetVehicleCollisionTester(pneu);
  vc->SetCombineFriction([this](JPH::uint roda, float &ao, float &de, const JPH::Body &chao, const JPH::SubShapeID &) { // a conta do Jolt × a pista molhada
    const float k = std::sqrt(chao.GetFriction()) * aderenciaPista * pecas.pneus; ao = std::sqrt(ao) * k; de = std::sqrt(de) * k;
    if (roda >= nRodas() / 2) de *= AJUSTE_CARRO.traseira * (1.f - (1.f - AJUSTE_CARRO.maoTraseira) * solta); // a frente escorrega antes: o carro abre a curva em vez de rodar
  });
  for (unsigned i = 0; i < nRodas(); ++i) freioDeFabrica[i] = static_cast<const JPH::WheelSettingsWV *>(vc->GetWheel(i)->GetSettings())->mMaxBrakeTorque;
  phys.sys.AddConstraint(vc);
  phys.sys.AddStepListener(vc);
}

void Vehicle::noMundo(Physics &phys, bool sim) {
  if (sim == !fora) return; fora = !sim;
  if (sim) { phys.bodies().AddBody(body, JPH::EActivation::Activate); phys.sys.AddConstraint(vc); phys.sys.AddStepListener(vc); }
  else { phys.sys.RemoveStepListener(vc); phys.sys.RemoveConstraint(vc); phys.bodies().RemoveBody(body); }
}

void Vehicle::guardar(Physics &phys) {
  phys.bodies().SetPositionAndRotation(body, RVec3(3e4f, 0, 3e4f), Quat::sIdentity(), JPH::EActivation::DontActivate); phys.bodies().SetLinearAndAngularVelocity(body, Vec3::sZero(), Vec3::sZero());
  noMundo(phys, false); firmar(phys);
}

void Vehicle::equipar(Physics &, const Pecas &p) {
  pecas = p; auto *ctl = static_cast<JPH::WheeledVehicleController *>(vc->GetController()); ctl->GetEngine().mMaxTorque = carSpec(type).torque * (duasRodas(type) ? 1.f + (p.motor - 1.f) * AJUSTE_MOTO.pecaMotor : p.motor);
  // cada roda tem os próprios dados, criados em `create` só para este veículo: mudar aqui não mexe nos outros
  for (unsigned i = 0; i < nRodas(); ++i) const_cast<JPH::WheelSettingsWV *>(static_cast<const JPH::WheelSettingsWV *>(vc->GetWheel(i)->GetSettings()))->mMaxBrakeTorque = freioDeFabrica[i] * p.freios;
}

void Vehicle::drive(Physics &phys, const DriveInput &in, float dt) {
  if (fora) return;
  auto *ctl = static_cast<JPH::WheeledVehicleController *>(vc->GetController());
  auto &bi = phys.bodies();
  const AjusteCarro &aj = AJUSTE_CARRO;
  const Quat q = bi.GetRotation(body);
  const Vec3 v = bi.GetLinearVelocity(body), local = q.Conjugated() * v;
  const float vz = local.GetZ(), va = std::fabs(vz), v2 = v.LengthSq();
  // batida: tranco maior que qualquer freada ou curva em um quadro amassa o lado que levou a pancada
  if (dt > 0 && !vAntes.IsNearZero()) {
    const Vec3 d = q.Conjugated() * (v - vAntes); const float tx = d.GetX(), tz = d.GetZ(), tranco = std::sqrt(tx * tx + tz * tz) - 14.f * dt;
    if (tranco > (tTranco > 0 ? 0.8f : aj.batidaMin)) { somaTranco += tranco; if (tTranco <= 0) tTranco = 0.1f; }
    if (tTranco > 0 && (tTranco -= dt) <= 0) { pancada = somaTranco; somaTranco = 0; }
    if (tranco > aj.batidaMin) {
      const int lado = std::fabs(tz) > std::fabs(tx) ? (tz < 0 ? 0 : 1) : (tx < 0 ? 2 : 3);
      dano[lado] = std::min(1.f, dano[lado] + ((tranco - aj.batidaMin) * aj.batidaDano + 0.08f) * pecas.lataria);
    }
  }
  vAntes = v;
  // pedais: acelerar andando para trás freia primeiro; "frear" quase parado vira ré (como nos jogos de mundo aberto)
  float fwd = in.throttle, brk = in.brake, mao = in.handbrake, solto = 0;
  if (in.brake > 0 && vz < 1.f) { const float lim = duasRodas(type) ? AJUSTE_MOTO.reMax : aj.reMax; fwd = -in.brake * std::clamp((lim + vz) * 0.35f, 0.f, 1.f); brk = vz < -lim - 0.5f ? 0.15f : 0.f; } // ré curta: perto do limite o motor para de puxar
  else if (in.throttle > 0 && vz < -1.5f) { fwd = 0; brk = in.throttle; }
  else if (in.throttle <= 0 && in.brake <= 0) {
    if (va <= aj.parado) brk = 1.f; // quase parado: segura na ladeira
    else solto = va < aj.lento && std::fabs((q * Vec3::sAxisZ()).GetY()) < 0.06f ? aj.freioLento : aj.freioMotor; // no plano a marcha lenta empurrava o carro para sempre: ele para sozinho
    if (va <= aj.parado) mao = 1.f;
  }
  if (in.estacionado) { solto = fwd = 0; brk = mao = 1.f; }
  if (afogou) fwd = 0;
  if (const float m = carSpec(type).vMax * (pecas.motor > 1.f ? 1.f + (pecas.motor - 1.f) * 0.4f : 1.f); m > 0 && fwd > 0) fwd *= std::clamp((m - vz) / (0.3f * m), 0.f, 1.f); // perto do limite para de empurrar
  if (pedalada(type) && in.throttle > 0 && vz > 0) pedal = std::fmod(pedal + vz * dt * 1.4f, 2 * PI); // só gira pedalando: solto, o pé descansa
  freando = in.brake > 0 && fwd >= 0 && brk > 0.1f;
  // freio de mão andando: a traseira perde aderência de lado e a recupera aos poucos
  if (!duasRodas(type) && in.handbrake > 0 && vz > 4.f && !in.estacionado) solta = 1.f; else solta = std::max(0.f, solta - dt / aj.maoVolta);
  // volante: suave, e menos esterço quanto mais rápido (32° a 120 km/h seria capotar)
  volante += (in.steer - volante) * std::min(1.f, dt * (duasRodas(type) ? AJUSTE_MOTO.guidao : aj.volanteRapidez));
  if (std::fabs(volante) < 1e-3f) volante = 0;
  float curso = 1.f;
  if (!duasRodas(type)) { // carro: até onde o pneu segura nesta velocidade, mais um pouco (na moto, quem limita é a inclinação)
    const CarSpec &s = carSpec(type); const float entreEixos = s.wheelZ - (s.rodaTras != 0 ? s.rodaTras : -s.wheelZ);
    const float pneu = std::atan(entreEixos * aj.curvaMax * (altoDemais(type) ? aj.curvaPesado : 1.f) * (vz < 0 ? aj.curvaRe : 1.f) * aderenciaPista * pecas.pneus / std::max(1.f, va * va)) * JPH::RadiansToDegrees(1.f) + aj.derrapaExtra + aj.maoEsterco * solta;
    curso = std::min({1.f, 1.f + (aj.estercoRapido / aj.esterco - 1.f) * std::min(1.f, va / 35.f), pneu / aj.esterco});
  } else {
    const CarSpec &s = carSpec(type); const AjusteMoto &am = AJUSTE_MOTO; // esterço que faz a moto deitar o quanto pedimos: v²/(g·R) = tan(inclinação)
    const float deitar = am.curva + (am.curvaRapido - am.curva) * std::min(1.f, va / 30.f);
    const float g = 2.f * s.wheelZ * std::tan(deitar * DEG2RAD) * 9.81f * aderenciaPista * pecas.pneus / std::max(1.f, va * va);
    curso = std::min(1.f, std::asin(std::min(1.f, g)) * RAD2DEG / am.esterco);
  }
  if (duasRodas(type) && brk > 0 && in.brake > 0) { // freio com a moto deitada: alivia, senão a roda escorrega e ela cai
    const float s = std::fabs((q * Vec3::sAxisX()).GetY()); brk *= (1.f - s) * (1.f - s);
  }
  if (std::fabs(in.steer) > 0.5f && va < 14.f && va > 1.f) { seta = in.steer > 0 ? 1 : -1; tSeta = 1.6f; }
  else if ((tSeta -= dt) <= 0) seta = 0;
  ctl->SetDriverInput(fwd, volante * curso, brk, mao);
  if (in.throttle != 0 || in.steer != 0 || in.brake != 0 || in.handbrake != 0) bi.ActivateBody(body);
  // ar: arrasto contra o movimento e carga para baixo com roda no chão; no ar, cai um pouco mais depressa
  unsigned tocando = 0; for (unsigned i = 0; i < nRodas(); ++i) tocando += vc->GetWheel(i)->HasContact();
  const bool noChao = tocando > 0;
  if (tombada && dt > 0 && bi.IsActive(body)) { // caída: o peso baixo a poria de pé sozinha; aqui ela vai até o chão e fica
    const Vec3 f = q.RotateAxisZ(), w = bi.GetAngularVelocity(body); const float rola = std::atan2((q * Vec3::sAxisX()).GetY(), (q * Vec3::sAxisY()).GetY());
    bi.SetAngularVelocity(body, w + f * (((1.4f - rola) * 40.f - w.Dot(f) * 9.f) * std::min(dt, 0.05f)));
  }
  if (duasRodas(type) && !tombada && tocando < 2 && dt > 0 && bi.IsActive(body)) { // o Jolt só equilibra com as duas rodas no chão: no salto e depois do tombo, quem levanta é o piloto
    const Vec3 f = q.RotateAxisZ(); const float rola = std::asin(std::clamp((q * Vec3::sAxisX()).GetY(), -1.f, 1.f)); // + = lado esquerdo para cima
    const Vec3 w = bi.GetAngularVelocity(body); const float dw = (-rola * AJUSTE_MOTO.aprumo - w.Dot(f) * AJUSTE_MOTO.aprumoAmort) * std::min(dt, 0.05f);
    bi.SetAngularVelocity(body, w + f * dw);
  }
  if (solta > 0 && noChao && dt > 0 && vz > 3.f) { // passou do ponto: segura o giro, a derrapagem continua
    const float d = std::atan2(local.GetX(), vz) * RAD2DEG, passa = std::fabs(d) - aj.rodaMax; const Vec3 w = bi.GetAngularVelocity(body), cima = q.RotateAxisY(); const float g = w.Dot(cima);
    if (passa > 0 && g * d < 0) bi.SetAngularVelocity(body, w - cima * (g * std::min(1.f, aj.rodaFreio * std::min(1.f, passa / 12.f) * dt)));
  }
  if (solto > 0 && noChao) bi.AddImpulse(body, q.RotateAxisZ() * (std::clamp(-vz, -solto * dt, solto * dt) * carSpec(type).massKg)); // freio motor
  if (v2 > 4.f && dt > 0) {
    Vec3 imp = v * (-(duasRodas(type) ? AJUSTE_MOTO.arrasto : aj.arrasto) * std::sqrt(v2) * dt);
    if (duasRodas(type) && noChao) imp -= Vec3::sAxisY() * (aj.aderencia * 0.5f * v2 * dt); // moto: carga na vertical (no eixo dela, deitaria ainda mais)
    else if (noChao) imp -= q.RotateAxisY() * (aj.aderencia * v2 * dt);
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
  if (fora) return; const float maior = carSpec(type).escalaTras;
  ModelosCarro::desenharCorpo(type, cor, mat, noPiso(), longe, pose());
  for (unsigned i = 0; i < nRodas(); ++i) {
    Matrix r = toRlMatrix(visivel() * vc->GetWheelLocalTransform(i, Vec3::sAxisY(), Vec3::sAxisX())); r.m13 += pisoRoda[i] - afunda;
    if (i > 1 && maior != 1.f) r = MatrixMultiply(MatrixScale(maior, maior, maior), r);
    ModelosCarro::desenharRoda(type, mat, r, longe);
  }
  if (pedalada(type) && !longe) ModelosCarro::desenharPedivela(mat, noPiso(), pedal);
}

void Vehicle::medirPiso(Altura altura, void *u) {
  if (const auto m = visivel(); tombada && m.GetAxisY().GetY() < 0.5f) { // deitada, as rodas não tocam o chão: a medida sai do quadro, que fica a DEITADA m do piso desenhado
    const auto c = m.GetTranslation(); const float falta = std::clamp(altura(u, float(c.GetX()), float(c.GetZ())) + DEITADA - float(c.GetY()), -0.3f, 0.7f);
    for (unsigned i = 0; i < nRodas(); ++i) pisoAlvo[i] = falta;
    return;
  }
  for (unsigned i = 0; i < nRodas(); ++i)
    if (const JPH::Wheel *w = vc->GetWheel(i); w->HasContact()) { // no ar, vale a última medida
      const RVec3 c = w->GetContactPosition();
      pisoAlvo[i] = std::clamp(altura(u, float(c.GetX()), float(c.GetZ())) - float(c.GetY()), -0.3f, 0.7f);
    }
}
void Vehicle::assentar(float dt) { const float k = std::min(1.f, dt * 8.f); for (unsigned i = 0; i < nRodas(); ++i) pisoRoda[i] += (pisoAlvo[i] - pisoRoda[i]) * k; }

Matrix Vehicle::noPiso() const { // altura média das rodas + a inclinação entre elas (cisalhamento de poucos graus: as rodas continuam nas caixas)
  const CarSpec &s = carSpec(type); const float *p = pisoRoda, eixos = s.wheelZ - (s.rodaTras != 0 ? s.rodaTras : -s.wheelZ);
  const bool moto = duasRodas(type);
  const float frente = moto ? p[0] : (p[0] + p[1]) * 0.5f, tras = moto ? p[1] : (p[2] + p[3]) * 0.5f;
  Matrix m = toRlMatrix(visivel());
  m.m13 += (frente + tras) * 0.5f - afunda; m.m9 += (frente - tras) / eixos;
  if (!moto) m.m1 += (p[0] + p[2] - p[1] - p[3]) * 0.25f / s.wheelX;
  return m;
}

void Vehicle::teleport(Physics &phys, float x, float y, float z, float heading) {
  if (fora) noMundo(phys, true);
  auto &bi = phys.bodies();
  bi.SetPositionAndRotation(body, RVec3(x, y, z), Quat::sRotation(Vec3::sAxisY(), heading), JPH::EActivation::Activate);
  bi.SetLinearAndAngularVelocity(body, Vec3::sZero(), Vec3::sZero());
  firmar(phys);
  vAntes = Vec3::sZero(); somaTranco = tTranco = pancada = 0; // teleporte não é batida
  afunda = tAgua = 0; afogou = false;
}

void Vehicle::molhar(Physics &phys, float fundo, float dt) {
  const float ate = std::min(fundo, carSpec(type).halfW > 1.f ? 1.35f : AJUSTE_CARRO.aguaAfunda); afunda += std::clamp(ate - afunda, -1.2f * dt, 0.7f * dt);
  if (fundo <= 0) { if (afunda < 0.05f) afogou = false; tAgua = 0; return; }
  if (fundo > AJUSTE_CARRO.aguaAfoga) afogou = true;
  tAgua = afogou ? tAgua + dt : 0.f;
  auto &bi = phys.bodies(); Vec3 v = bi.GetLinearVelocity(body); const float k = std::exp(-AJUSTE_CARRO.aguaSegura * std::min(fundo, 1.f) * dt);
  v.SetX(v.GetX() * k); v.SetZ(v.GetZ() * k); bi.SetLinearVelocity(body, v); vAntes = v; // a água freia, não amassa
}

void Vehicle::tombar(Physics &phys) {
  if (!duasRodas(type)) return;
  tombada = true; static_cast<JPH::MotorcycleController *>(vc->GetController())->EnableLeanController(false); vc->SetMaxPitchRollAngle(JPH::JPH_PI);
  auto &bi = phys.bodies(); const Vec3 f = bi.GetRotation(body).RotateAxisZ(); // já sai inclinada 25 graus: o resto o peso faz
  bi.SetRotation(body, (Quat::sRotation(f, 25.f * DEG2RAD) * bi.GetRotation(body)).Normalized(), JPH::EActivation::Activate);
  bi.SetAngularVelocity(body, bi.GetAngularVelocity(body) + f * 3.f);
}
void Vehicle::erguer(Physics &phys) {
  if (!tombada) return;
  tombada = false; static_cast<JPH::MotorcycleController *>(vc->GetController())->EnableLeanController(true); vc->SetMaxPitchRollAngle(JPH::DegreesToRadians(60.f));
  const Vector3 c = position(phys), f = forward(phys); teleport(phys, c.x, c.y + 0.35f, c.z, std::atan2(f.x, f.z));
}

void Vehicle::resgatar(Physics &phys, float chao) {
  if (fora) return;
  auto &bi = phys.bodies(); RVec3 p = bi.GetPosition(body);
  if (float(p.GetY()) > chao - 2.5f) return;
  p.SetY(chao + 0.8f); bi.SetPosition(body, p, JPH::EActivation::Activate);
  Vec3 v = bi.GetLinearVelocity(body); v.SetY(0); bi.SetLinearVelocity(body, v);
  vAntes = v; firmar(phys); // não é batida nem movimento
}

void Vehicle::drawVidros(Physics &, const Material &mat) const {
  ModelosCarro::desenharVidros(type, mat, noPiso(), pose());
}

Matrix Vehicle::banco(Physics &) const {
  const Matrix m = noPiso();
  const Vector3 b = ModelosCarro::banco(type);
  return MatrixMultiply(MatrixTranslate(b.x, b.y, b.z), m);
}
bool Vehicle::deslize(Physics &phys, unsigned i, Vector3 &ponto, Vector3 &vel, float &desliza) const {
  const JPH::Wheel *w = vc->GetWheel(i); if (!w->HasContact()) return false;
  const RVec3 c = w->GetContactPosition(); const Vec3 v = phys.bodies().GetPointVelocity(body, c) - w->GetContactPointVelocity();
  const float vLon = v.Dot(w->GetContactLongitudinal()), giro = giroRoda(i), lat = v.Dot(w->GetContactLateral());
  ponto = {float(c.GetX()), float(c.GetY()) + pisoRoda[i], float(c.GetZ())}; vel = {v.GetX(), v.GetY(), v.GetZ()}; 
  const float lon = (vLon - giro) * (std::fabs(giro) > std::fabs(vLon) ? 0.4f : 1.f); // patinar na arrancada conta menos que travar
  desliza = std::sqrt(lon * lon + lat * lat);
  return true;
}
float Vehicle::giroRoda(unsigned i) const { return vc->GetWheel(i)->GetAngularVelocity() * carSpec(type).wheelR * (i > 1 ? carSpec(type).escalaTras : 1.f); }
