#pragma once
#include "physics/Physics.hpp"
#include "raylib.h"
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <algorithm>
/**
 * CORPOS ARREMESSADOS: física de verdade (Jolt) para quem é atingido em alta velocidade. Cada corpo é uma esfera que só
 * bate no mundo parado (chão, prédio, muro): cai, quica pouco, rola e para; não atrapalha a direção de ninguém.
 * Pool fixo criado no início; fora de uso, o corpo fica guardado e parado debaixo do mapa. Nada aloca no laço.
 */
class Corpos {
public:
  static constexpr int N = 4;
  static constexpr float R = 0.28f; // raio: meia altura de uma pessoa deitada
  void init(Physics &p) {
    phys = &p;
    for (int k = 0; k < N; ++k) {
      JPH::BodyCreationSettings s(new JPH::SphereShape(R), guardado(k), JPH::Quat::sIdentity(), JPH::EMotionType::Dynamic, Layer::SOLTO);
      s.mFriction = 0.9f; s.mRestitution = 0.12f; s.mLinearDamping = 0.25f; s.mAngularDamping = 4.f;
      s.mMotionQuality = JPH::EMotionQuality::LinearCast; // rápido e pequeno: não atravessa parede
      id[k] = p.bodies().CreateAndAddBody(s, JPH::EActivation::DontActivate);
    }
  }
  /** Lança um corpo; devolve o número dele ou -1 (todos em uso). */
  int lancar(Vector3 pos, Vector3 vel) {
    if (!phys) return -1;
    for (int k = 0; k < N; ++k) if (!uso[k]) {
      uso[k] = true;
      phys->bodies().SetPositionAndRotation(id[k], JPH::RVec3(pos.x, pos.y, pos.z), JPH::Quat::sIdentity(), JPH::EActivation::Activate);
      phys->bodies().SetLinearAndAngularVelocity(id[k], JPH::Vec3(vel.x, vel.y, vel.z), JPH::Vec3::sZero());
      return k;
    }
    return -1;
  }
  /** Posição do ponto mais baixo do corpo e a velocidade dele. */
  Vector3 ler(int k, float &v) const {
    const JPH::RVec3 p = phys->bodies().GetPosition(id[k]); v = phys->bodies().GetLinearVelocity(id[k]).Length();
    return {float(p.GetX()), float(p.GetY()) - R, float(p.GetZ())};
  }
  void soltar(int k) {
    if (k < 0 || k >= N || !uso[k]) return;
    uso[k] = false;
    phys->bodies().SetPositionAndRotation(id[k], guardado(k), JPH::Quat::sIdentity(), JPH::EActivation::DontActivate);
    phys->bodies().SetLinearAndAngularVelocity(id[k], JPH::Vec3::sZero(), JPH::Vec3::sZero());
    phys->bodies().DeactivateBody(id[k]);
  }
private:
  static JPH::RVec3 guardado(int k) { return JPH::RVec3(float(k) * 2.f, -900.f, 0); }
  Physics *phys = nullptr; JPH::BodyID id[N]; bool uso[N]{};
};
