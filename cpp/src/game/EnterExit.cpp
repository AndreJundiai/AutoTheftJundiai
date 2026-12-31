#include "game/EnterExit.hpp"
#include "raymath.h"
#include "render/Multidao.hpp"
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

// porta da frente: lado esquerdo do carro (lado = +1: o eixo x do carro aponta para a esquerda de quem dirige) ou direito (−1), no nível do chão
Vector3 EnterExit::portaMotorista(Physics &phys, const Vehicle &v, float lado) {
  const Vector3 c = v.position(phys), r = v.right(phys), f = v.forward(phys);
  if (duasRodas(v.type)) { // moto: ao lado do banco. A lateral vem da frente, para não subir quando ela está deitada
    const float n = std::fmax(0.01f, std::hypot(f.x, f.z)), lx = f.z / n, lz = -f.x / n;
    return {c.x + lx * lado * 0.62f - f.x * 0.2f, c.y - 0.1f, c.z + lz * lado * 0.62f - f.z * 0.2f};
  }
  const float z = carSpec(v.type).halfL > 3.f ? ModelosCarro::banco(v.type).z : 0.3f; // caminhão e ônibus: a porta fica lá na frente
  return {c.x + r.x * lado * (v.halfW() + 0.7f) + f.x * z, c.y - 0.1f, c.z + r.z * lado * (v.halfW() + 0.7f) + f.z * z}; // altura do carro (relevo)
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
  for (float l : {1.f, -1.f}) { // empate: porta do motorista
    const Vector3 door = portaMotorista(phys, v, l);
    const float d = std::hypot(p.x - door.x, p.z - door.z);
    if (d < best) { best = d; if (lado) *lado = l; }
  }
  // perto do carro (frente, trás, em cima do capô) também vale: o centro a menos de 2,6 m
  const Vector3 c = v.position(phys);
  const float dc = std::hypot(p.x - c.x, p.z - c.z) - 0.8f;
  return std::fmin(best, dc);
}

// abre a porta, senta e fecha: clipe ENTRAR + corpo levado da calçada ao banco + folha da porta
void EnterExit::sentar(Physics &phys, Player &pl, float k) {
  if (duasRodas(carro->type)) { // moto: chega ao lado, olha para a frente dela e passa a perna (sem porta)
    const Vector3 fora = portaMotorista(phys, *carro, ladoEntrada), c = carro->position(phys), f = carro->forward(phys);
    montado = k >= 0.7f;
    const Vector3 q = Vector3Lerp(fora, {c.x - f.x * 0.22f, fora.y + 0.12f, c.z - f.z * 0.22f}, std::clamp(k / 0.7f, 0.f, 1.f));
    pl.teleport(RVec3(q.x, q.y, q.z));
    pl.heading = std::atan2(f.x, f.z); pl.speed = 0; pl.visible = !montado; pl.clipeForcado = -1;
    return;
  }
  montado = false;
  const auto S = [](float a, float b, float x) { const float u = std::clamp((x - a) / (b - a), 0.f, 1.f); return u * u * (3 - 2 * u); };
  const Vector3 fora = portaMotorista(phys, *carro, ladoEntrada), c = carro->position(phys), l = carro->right(phys), f = carro->forward(phys);
  const Vector3 b = ModelosCarro::banco(carro->type); // quadril de quem dirige, no espaço do carro
  const Vector3 dentro{c.x + l.x * b.x * ladoEntrada + f.x * b.z, c.y + b.y - 0.56f, c.z + l.z * b.x * ladoEntrada + f.z * b.z};
  const float vai = S(0.45f, 0.95f, k);
  const Vector3 q = Vector3Lerp(fora, dentro, vai);
  pl.teleport(RVec3(q.x, q.y, q.z));
  const float paraCarro = std::atan2(-l.x * ladoEntrada, -l.z * ladoEntrada), adiante = std::atan2(f.x, f.z);
  float d = adiante - paraCarro; while (d > PI) d -= 2 * PI; while (d < -PI) d += 2 * PI;
  pl.heading = paraCarro + d * S(0.30f, 0.62f, k);
  pl.speed = 0;
  pl.clipeForcado = Multidao::ENTRAR; pl.faseForcada = k;
  carro->porta[ladoEntrada > 0 ? 0 : 1] = S(0.10f, 0.36f, k) * (1.f - S(0.86f, 1.f, k));
}

void EnterExit::ejetar(Physics &phys, Player &pl, EventBus<> &bus) {
  if (estado != Estado::DIRIGINDO || !carro) return;
  const Vector3 c = carro->position(phys), f = carro->forward(phys);
  pl.heading = std::atan2(f.x, f.z); pl.teleport(RVec3(c.x, c.y + 0.25f, c.z)); pl.visible = true; pl.clipeForcado = -1;
  carro->tombar(phys); montado = false; estado = Estado::APE; carro = nullptr;
  bus.push({Ev::SaiuDoCarro, 1.f}); // 1 = jogado
}

void EnterExit::update(Physics &phys, Player &pl, Vehicle *const *cars, int nCars, bool pressE, float dt, EventBus<> &bus) {
  switch (estado) {
  case Estado::VOANDO: case Estado::CARONA: return;
  case Estado::APE: {
    if (!pressE) return;
    // carro mais perto da porta do motorista
    Vehicle *best = nullptr; float bd = tune.raioPorta;
    const Vector3 p = pl.position();
    float bl = 1;
    for (int i = 0; i < nCars; ++i) {
      float lado; const float d = distPorta(phys, *cars[i], p, &lado); // as duas portas da frente (o relevo não conta)
      if (d < bd) { bd = d; best = cars[i]; bl = lado; }
    }
    if (!best) return;
    if (std::fabs(best->speed(phys)) > tune.velMaxEntrar) { bus.push({Ev::EntradaRecusada, best->speed(phys)}); return; }
    carro = best; estado = Estado::ENTRANDO; t = 0; best->erguer(phys);
    de = p; para = portaMotorista(phys, *best, bl); ladoEntrada = bl;
    tAndar = std::clamp(std::hypot(para.x - p.x, para.z - p.z) / tune.vAndar, 0.12f, tune.andarMax);
    return;
  }
  case Estado::ENTRANDO: {
    t += dt;
    if (t < tAndar) { // anda até a porta, virando para o carro no fim
      const float k = t / tAndar;
      const Vector3 q = Vector3Lerp(de, para, k);
      pl.teleport(RVec3(q.x, q.y, q.z));
      pl.speed = std::hypot(para.x - de.x, para.z - de.z) / tAndar;
      if (std::hypot(para.x - de.x, para.z - de.z) > 0.15f) pl.heading = std::atan2(para.x - de.x, para.z - de.z);
      return;
    }
    const float k = std::min(1.f, (t - tAndar) / (duasRodas(carro->type) ? tune.tempoMontar : tune.tempoSentar));
    sentar(phys, pl, k);
    if (k >= 1) { estado = Estado::DIRIGINDO; pl.visible = false; pl.clipeForcado = -1; carro->porta[ladoEntrada > 0 ? 0 : 1] = 0; bus.push({Ev::EntrouNoCarro}); }
    return;
  }
  case Estado::DIRIGINDO: {
    if (!pressE) return;
    if (std::fabs(carro->speed(phys)) > tune.velMaxSair) { bus.push({Ev::SaidaBloqueada, carro->speed(phys)}); return; }
    // sai pela esquerda; se tiver parede, pela direita; se os dois lados estiverem bloqueados, por onde der
    Vector3 s = portaMotorista(phys, *carro, +1); ladoEntrada = 1;
    if (!livre(phys, *carro, s)) { s = portaMotorista(phys, *carro, -1); ladoEntrada = -1;
      if (!livre(phys, *carro, s)) { ladoEntrada = 0; // apertado dos dois lados: pela frente, por trás ou, em último caso, por cima (nunca fica preso no carro)
        const Vector3 c = carro->position(phys), f = carro->forward(phys);
        s = {c.x + f.x * 3.f, c.y - 0.1f, c.z + f.z * 3.f};
        if (!livre(phys, *carro, s)) s = {c.x - f.x * 3.f, c.y - 0.1f, c.z - f.z * 3.f};
        if (!livre(phys, *carro, s)) s = {c.x, c.y + 1.3f, c.z};
      }
    }
    estado = Estado::SAINDO; t = 0; para = s;
    if (ladoEntrada != 0) { sentar(phys, pl, 1); if (!montado) pl.visible = true; }
    return;
  }
  case Estado::SAINDO: {
    t += dt;
    const float tSair = duasRodas(carro->type) ? tune.tempoApear : tune.tempoSair;
    if (ladoEntrada != 0) { sentar(phys, pl, 1.f - std::min(1.f, t / tSair)); para = portaMotorista(phys, *carro, ladoEntrada); }
    if (t >= tSair) {
      montado = false;
      pl.clipeForcado = -1; carro->porta[0] = carro->porta[1] = 0;
      pl.teleport(RVec3(para.x, para.y + 0.3f, para.z));
      pl.visible = true; estado = Estado::APE; carro = nullptr;
      bus.push({Ev::SaiuDoCarro});
    }
    return;
  }
  }
}
