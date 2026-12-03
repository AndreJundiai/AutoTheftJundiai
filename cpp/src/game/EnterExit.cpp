#include "game/EnterExit.hpp"
#include "raymath.h"
#include <algorithm>
#include <cmath>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/NarrowPhaseQuery.h>
#include <Jolt/Physics/Body/BodyFilter.h>

// só os nomes do Jolt usados aqui (o Jolt também tem Color/Matrix, que colidem com os do raylib)
using JPH::Vec3;
using JPH::RVec3;
using JPH::RRayCast;
using JPH::RayCastResult;
using JPH::IgnoreSingleBodyFilter;

// porta do motorista: lado esquerdo do carro (lado = −1) ou direito (+1), no nível do chão
Vector3 EnterExit::portaMotorista(Physics &phys, const Vehicle &v, float lado) {
  const Vector3 c = v.position(phys), r = v.right(phys), f = v.forward(phys);
  return {c.x + r.x * lado * (v.halfW() + 0.7f) + f.x * 0.3f, c.y - 0.1f, c.z + r.z * lado * (v.halfW() + 0.7f) + f.z * 0.3f}; // altura do carro (relevo)
}

// o lugar para sair está livre? raio do centro do carro até o ponto (ignorando o próprio carro)
bool EnterExit::livre(Physics &phys, const Vehicle &v, Vector3 p) const {
  const Vector3 c = v.position(phys);
  const RVec3 o(c.x, c.y + 0.4f, c.z);
  const Vec3 d(p.x - c.x, 0, p.z - c.z);
  RRayCast ray{o, d};
  RayCastResult hit;
  IgnoreSingleBodyFilter ignore(v.body);
  return !phys.sys.GetNarrowPhaseQuery().CastRay(ray, hit, {}, {}, ignore);
}

void EnterExit::update(Physics &phys, Player &pl, Vehicle *const *cars, int nCars, bool pressE, float dt, EventBus<> &bus) {
  switch (estado) {
  case Estado::APE: {
    if (!pressE) return;
    // carro mais perto da porta do motorista
    Vehicle *best = nullptr; float bd = tune.raioPorta;
    const Vector3 p = pl.position();
    for (int i = 0; i < nCars; ++i) {
      const Vector3 door = portaMotorista(phys, *cars[i], -1);
      const float d = std::hypot(p.x - door.x, p.z - door.z); // no plano (o relevo não conta)
      if (d < bd) { bd = d; best = cars[i]; }
    }
    if (!best) return;
    if (std::fabs(best->speed(phys)) > tune.velMaxEntrar) { bus.push({Ev::EntradaRecusada, best->speed(phys)}); return; }
    carro = best; estado = Estado::ENTRANDO; t = 0;
    de = p; para = portaMotorista(phys, *best, -1);
    return;
  }
  case Estado::ENTRANDO: {
    t += dt;
    const float k = std::min(1.f, t / tune.tempoEntrar);
    const Vector3 q = Vector3Lerp(de, para, k);
    pl.teleport(RVec3(q.x, q.y, q.z));
    pl.heading = std::atan2(para.x - de.x, para.z - de.z);
    if (k >= 1) { estado = Estado::DIRIGINDO; pl.visible = false; bus.push({Ev::EntrouNoCarro}); }
    return;
  }
  case Estado::DIRIGINDO: {
    if (!pressE) return;
    if (std::fabs(carro->speed(phys)) > tune.velMaxSair) { bus.push({Ev::SaidaBloqueada, carro->speed(phys)}); return; }
    // sai pela esquerda; se tiver parede, pela direita; se os dois lados estiverem bloqueados, não sai
    Vector3 s = portaMotorista(phys, *carro, -1);
    if (!livre(phys, *carro, s)) { s = portaMotorista(phys, *carro, +1); if (!livre(phys, *carro, s)) { bus.push({Ev::SaidaBloqueada, -1}); return; } }
    estado = Estado::SAINDO; t = 0; para = s;
    return;
  }
  case Estado::SAINDO: {
    t += dt;
    if (t >= tune.tempoSair) {
      pl.teleport(RVec3(para.x, para.y + 0.3f, para.z));
      pl.visible = true; estado = Estado::APE; carro = nullptr;
      bus.push({Ev::SaiuDoCarro});
    }
    return;
  }
  }
}
