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

// altura do chão embaixo do ponto (só o que é fixo: rua, calçada, piso); sem chão por perto, fica a altura dada
static float chaoEm(Physics &phys, float x, float y, float z) {
  static const JPH::SpecifiedObjectLayerFilter fixo(Layer::STATIC);
  RRayCast ray{RVec3(x, y + 0.7f, z), Vec3(0, -2.4f, 0)}; RayCastResult hit;
  return phys.sys.GetNarrowPhaseQuery().CastRay(ray, hit, {}, fixo) ? y + 0.7f - 2.4f * hit.mFraction : y;
}

// porta da frente: lado esquerdo do carro (lado = +1: o eixo x do carro aponta para a esquerda de quem dirige) ou direito (−1), no nível do chão
Vector3 EnterExit::portaMotorista(Physics &phys, const Vehicle &v, float lado) {
  const Vector3 c = v.position(phys), r = v.right(phys), f = v.forward(phys);
  if (duasRodas(v.type)) { // moto: ao lado do banco. A lateral vem da frente, para não subir quando ela está deitada
    const float n = std::fmax(0.01f, std::hypot(f.x, f.z)), lx = f.z / n, lz = -f.x / n;
    const float px = c.x + lx * lado * 0.62f - f.x * 0.2f, pz = c.z + lz * lado * 0.62f - f.z * 0.2f; return {px, chaoEm(phys, px, c.y - 0.1f, pz), pz};
  }
  const float z = carSpec(v.type).halfL > 3.f ? ModelosCarro::banco(v.type).z : 0.3f; // caminhão e ônibus: a porta fica lá na frente
  const float px = c.x + r.x * lado * (v.halfW() + 0.7f) + f.x * z, pz = c.z + r.z * lado * (v.halfW() + 0.7f) + f.z * z; return {px, chaoEm(phys, px, c.y - 0.1f, pz), pz}; // pés no chão, não na altura do carro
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
  const float bx = b.x * (ladoEntrada > 0 ? 1.f : -1.f + 2.f * S(0.72f, 1.f, k)); // pela porta do passageiro: senta e passa para o banco de quem dirige
  const Vector3 dentro{c.x + l.x * bx + f.x * b.z, c.y + b.y - 0.56f, c.z + l.z * bx + f.z * b.z};
  const float vai = S(0.45f, 0.95f, k);
  const Vector3 q = Vector3Lerp(fora, dentro, vai);
  pl.teleport(RVec3(q.x, q.y, q.z));
  const float paraCarro = std::atan2(-l.x * ladoEntrada, -l.z * ladoEntrada), adiante = std::atan2(f.x, f.z);
  float d = adiante - paraCarro; while (d > PI) d -= 2 * PI; while (d < -PI) d += 2 * PI;
  pl.heading = paraCarro + d * S(0.30f, 0.62f, k);
  pl.speed = 0;
  pl.clipeForcado = Multidao::ENTRAR; pl.faseForcada = k;
  carro->porta[ladoEntrada > 0 ? 0 : 1] = (tPuxa > 0 ? 1.f : S(0.10f, 0.36f, k)) * (1.f - S(0.86f, 1.f, k)); // já aberta quando alguém acabou de sair por ela
}

// quem dirigia deixa o banco pela porta, no mesmo passo da mão que puxa (ou sozinho, pela outra porta); na moto, tomba para o lado
void EnterExit::tirarDono(Physics &phys, const Player &pl) {
  if (dono.variante < 0 || dono.saiu) return;
  Vehicle *v = dono.de; const Vector3 c = v->position(phys), l = v->right(phys), f = v->forward(phys);
  const auto S = [](float a, float b, float x) { const float u = std::clamp((x - a) / (b - a), 0.f, 1.f); return u * u * (3 - 2 * u); };
  const Vector3 fora = portaMotorista(phys, *v, dono.lado); const bool largou = estado != Estado::ENTRANDO || carro != v;
  if (dono.modo == Dono::TOMBA) {
    dono.p = {c.x + l.x * dono.lado * 0.5f, fora.y, c.z + l.z * dono.lado * 0.5f}; dono.yaw = std::atan2(f.x, f.z); dono.vel = {l.x * dono.lado * 1.7f, 0.3f, l.z * dono.lado * 1.7f};
    if (largou || t > tAndar + tPuxa * 0.6f) dono.saiu = true;
    return;
  }
  const float u = dono.modo == Dono::FOGE ? t / 0.85f : (t - tAndar) / tPuxa; // FOGE: abre a porta dele assim que vê alguém entrando
  v->porta[dono.lado > 0 ? 0 : 1] = std::fmax(v->porta[dono.lado > 0 ? 0 : 1], S(0.10f, 0.42f, u));
  dono.fase = 0.97f - 0.62f * std::clamp((u - 0.3f) / 0.68f, 0.f, 1.f); dono.k = 1.f - S(0.45f, 0.95f, dono.fase); // o clipe de entrar, de trás para a frente
  const Vector3 b = ModelosCarro::banco(v->type), dentro{c.x + l.x * b.x + f.x * b.z, c.y + b.y - 0.44f, c.z + l.z * b.x + f.z * b.z};
  dono.p = Vector3Lerp(dentro, fora, dono.k);
  const float fo = std::atan2(l.x * dono.lado, l.z * dono.lado), fr = std::atan2(f.x, f.z); // sai de frente para a rua
  dono.yaw = fr + std::remainder(fo - fr, 2 * PI) * S(0.36f, 0.75f, u);
  const float forca = dono.modo == Dono::PUXADO ? 2.3f : 1.4f; (void)pl;
  dono.vel = {l.x * dono.lado * forca, 0.2f, l.z * dono.lado * forca};
  if (largou || u >= 1.f) dono.saiu = true;
}

void EnterExit::ejetar(Physics &phys, Player &pl, EventBus<> &bus) {
  if (estado != Estado::DIRIGINDO || !carro) return;
  const Vector3 c = carro->position(phys), f = carro->forward(phys);
  pl.heading = std::atan2(f.x, f.z); pl.teleport(RVec3(c.x, c.y + 0.25f, c.z)); pl.visible = true; pl.clipeForcado = -1;
  carro->tombar(phys); montado = false; estado = Estado::APE; carro = nullptr;
  bus.push({Ev::SaiuDoCarro, 1.f}); // 1 = jogado
}

Vehicle *EnterExit::alvo(Physics &phys, Vector3 p, Vehicle *const *cars, int nCars, float *lado) const {
  Vehicle *best = nullptr; float bd = tune.raioPorta;
  for (int i = 0; i < nCars; ++i) {
    float l = 1; const float d = distPorta(phys, *cars[i], p, &l); // as duas portas da frente (o relevo não conta)
    if (d < bd) { bd = d; best = cars[i]; if (lado) *lado = l; }
  }
  return best;
}

void EnterExit::update(Physics &phys, Player &pl, Vehicle *const *cars, int nCars, bool pressE, float dt, EventBus<> &bus) {
  switch (estado) {
  case Estado::VOANDO: case Estado::CARONA: return;
  case Estado::APE: {
    if (!pressE) return;
    // carro mais perto da porta do motorista
    const Vector3 p = pl.position(); float bl = 1;
    Vehicle *best = alvo(phys, p, cars, nCars, &bl);
    if (!best) break;
    if (std::fabs(best->speed(phys)) > tune.velMaxEntrar) { bus.push({Ev::EntradaRecusada, best->speed(phys)}); break; }
    carro = best; estado = Estado::ENTRANDO; t = 0; best->erguer(phys);
    de = p; para = portaMotorista(phys, *best, bl); ladoEntrada = bl;
    tPuxa = 0;
    if (dono.variante >= 0 && dono.de == best) {
      if (duasRodas(best->type)) { dono.modo = Dono::TOMBA; dono.lado = livre(phys, *best, portaMotorista(phys, *best, -bl)) ? -bl : bl; tPuxa = tune.puxarMoto; }
      else {
        dono.lado = bl < 0 && livre(phys, *best, portaMotorista(phys, *best, 1)) ? 1.f : bl; dono.modo = dono.lado == bl ? Dono::PUXADO : Dono::FOGE;
        if (dono.modo == Dono::PUXADO) { tPuxa = tune.puxar; const Vector3 f = best->forward(phys); para.x -= f.x * 0.75f; para.z -= f.z * 0.75f; } // atrás da folha da porta, para dar passagem a quem sai
      }
    }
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
      break;
    }
    if (t < tAndar + tPuxa) { // tira quem dirigia; no fim, dá o passo até a porta
      const Vector3 c = dono.variante >= 0 ? dono.p : carro->position(phys); const float u = (t - tAndar) / tPuxa, q = std::clamp((u - 0.8f) / 0.2f, 0.f, 1.f); const Vector3 porta = portaMotorista(phys, *carro, ladoEntrada), o = Vector3Lerp(para, porta, q);
      pl.teleport(RVec3(o.x, chaoEm(phys, o.x, porta.y, o.z), o.z)); pl.speed = q > 0 ? 1.4f : 0.f;
      pl.heading += std::remainder(std::atan2(c.x - o.x, c.z - o.z) - pl.heading, 2 * PI) * std::min(1.f, dt * 12.f);
      break;
    }
    const float k = std::min(1.f, (t - tAndar - tPuxa) / (duasRodas(carro->type) ? tune.tempoMontar : tune.tempoSentar));
    sentar(phys, pl, k);
    if (k >= 1) { estado = Estado::DIRIGINDO; pl.visible = false; pl.clipeForcado = -1; carro->porta[0] = carro->porta[1] = 0; bus.push({Ev::EntrouNoCarro}); }
    break;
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
    estado = Estado::SAINDO; t = tPuxa = 0; para = s;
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
      pl.teleport(RVec3(para.x, para.y + (ladoEntrada != 0 ? 0.04f : 0.3f), para.z));
      pl.visible = true; estado = Estado::APE; carro = nullptr;
      bus.push({Ev::SaiuDoCarro});
    }
    return;
  }
  }
  tirarDono(phys, pl);
}
