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

float EnterExit::distPorta(Physics &phys, const Vehicle &v, Vector3 p, float *lado) {
  float best = 1e9f;
  for (float l : {-1.f, 1.f}) {
    const Vector3 door = portaMotorista(phys, v, l);
    const float d = std::hypot(p.x - door.x, p.z - door.z);
    if (d < best) { best = d; if (lado) *lado = l; }
  }
  // perto do carro (frente, trás, em cima do capô) também vale: o centro a menos de 2,6 m
  const Vector3 c = v.position(phys);
  const float dc = std::hypot(p.x - c.x, p.z - c.z) - 0.8f;
  return std::fmin(best, dc);
}

void EnterExit::update(Physics &phys, Player &pl, Vehicle *const *cars, int nCars, bool pressE, float dt, EventBus<> &bus) {
  switch (estado) {
  case Estado::APE: {
    if (!pressE) return;
    // carro mais perto da porta do motorista
    Vehicle *best = nullptr; float bd = tune.raioPorta;
    const Vector3 p = pl.position();
    float bl = -1;
    for (int i = 0; i < nCars; ++i) {
      float lado; const float d = distPorta(phys, *cars[i], p, &lado); // as duas portas da frente (o relevo não conta)
      if (d < bd) { bd = d; best = cars[i]; bl = lado; }
    }
    if (!best) return;
    if (std::fabs(best->speed(phys)) > tune.velMaxEntrar) { bus.push({Ev::EntradaRecusada, best->speed(phys)}); return; }
    carro = best; estado = Estado::ENTRANDO; t = 0;
    de = p; para = portaMotorista(phys, *best, bl); ladoEntrada = bl;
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
    // sai pela esquerda; se tiver parede, pela direita; se os dois lados estiverem bloqueados, por onde der
    Vector3 s = portaMotorista(phys, *carro, -1);
    if (!livre(phys, *carro, s)) { s = portaMotorista(phys, *carro, +1);
      if (!livre(phys, *carro, s)) { // apertado dos dois lados: pela frente, por trás ou, em último caso, por cima (nunca fica preso no carro)
        const Vector3 c = carro->position(phys), f = carro->forward(phys);
        s = {c.x + f.x * 3.f, c.y - 0.1f, c.z + f.z * 3.f};
        if (!livre(phys, *carro, s)) s = {c.x - f.x * 3.f, c.y - 0.1f, c.z - f.z * 3.f};
        if (!livre(phys, *carro, s)) s = {c.x, c.y + 1.3f, c.z};
      }
    }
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
