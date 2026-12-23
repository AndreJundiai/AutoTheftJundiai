// atj --teste-fisica: dirigibilidade em pista sintética, sem janela nem mapa (determinístico, poucos segundos).
// Para cada carro dirigível: segura parado na ladeira, sobe saindo do zero, desce ganhando velocidade, passa o topo da
// ladeira sem decolar, para em distância plausível e nunca atravessa o chão.
#include "game/Vehicle.hpp"
#include "raymath.h"
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
constexpr float DT = 1.f / 60.f;
struct Rampa { float graus, z0; }; // sobe em +z a partir de z0

/** Laje inclinada de `comp` m cujo topo passa por (x, y, z) no meio, girada `graus` (sobe para +z). */
void laje(Physics &p, float x, float y, float z, float comp, float graus) {
  const JPH::Quat q = JPH::Quat::sRotation(JPH::Vec3::sAxisX(), -graus * DEG2RAD);
  const JPH::Vec3 c = JPH::Vec3(x, y, z) - q.RotateAxisY() * 0.5f;
  JPH::BodyCreationSettings s(new JPH::BoxShape(JPH::Vec3(8.f, 0.5f, comp * 0.5f)), JPH::RVec3(c), q, JPH::EMotionType::Static, Layer::STATIC);
  s.mFriction = 0.9f;
  p.bodies().CreateAndAddBody(s, JPH::EActivation::DontActivate);
}
float chaoEm(float z, float g) { // perfil: plano até 0, rampa de 60 m, topo plano de 80 m
  const float h = std::tan(g * DEG2RAD);
  return z <= 0 ? 0.f : z < 60 ? z * h : 60 * h;
}
}

int testeFisica() {
  int falhas = 0;
  auto confere = [&](bool ok, const char *carro, const char *oque, float valor) { std::printf("  %s %-10s %-34s %.2f\n", ok ? "ok   " : "FALHA", carro, oque, double(valor)); falhas += !ok; };
  for (float g : {8.f, 15.f, 20.f}) { // as ruas mais íngremes de Jundiaí ficam por volta de 15 a 20 %; 20 graus = 36 %
    std::printf("ladeira de %.0f graus (%.0f %%)\n", double(g), double(100 * std::tan(g * DEG2RAD)));
    Physics p;
    const float h = std::tan(g * DEG2RAD), cg = std::cos(g * DEG2RAD);
    laje(p, 0, 0, -100, 200, 0); laje(p, 0, 30 * h, 30, 60 / cg, g); laje(p, 0, 60 * h, 110, 100, 0);
    for (int t = 0; t < N_TIPOS_CARRO; ++t) {
      if (!dirigivel(CarType(t))) continue;
      const char *nome = carSpec(CarType(t)).nome;
      Vehicle v; v.create(p, JPH::RVec3(0, 1, -20), 0, CarType(t), WHITE);
      const JPH::Quat naRampa = JPH::Quat::sRotation(JPH::Vec3::sAxisX(), -g * DEG2RAD);
      auto roda = [&](float seg, DriveInput in, auto &&cada) { for (int k = 0; k < int(seg / DT); ++k) { v.drive(p, in, DT); p.step(DT), v.suavizar(p, 1); cada(); } };
      auto nada = [] {};
      auto naLadeira = [&](float z) { v.teleport(p, 0, chaoEm(z, g) + 0.75f / cg, z, 0); p.bodies().SetRotation(v.body, naRampa, JPH::EActivation::Activate); };
      float fundo = 0; auto confereChao = [&] { const Vector3 q = v.position(p); fundo = std::min(fundo, q.y - chaoEm(q.z, g)); };
      // 1) parado na ladeira, sem tocar em nada
      naLadeira(30); roda(1.5f, {}, nada);
      const Vector3 a = v.position(p); roda(6.f, {}, confereChao);
      confere(Vector3Distance(a, v.position(p)) < 0.15f, nome, "escorregou parado (m)", Vector3Distance(a, v.position(p)));
      // 2) arranca na subida
      naLadeira(8); roda(1.f, {}, nada); roda(4.f, {1, 0, 0, 0}, confereChao);
      confere(v.speed(p) > 4.5f, nome, "velocidade apos 4 s subindo (m/s)", v.speed(p));
      // 3) descida solto a partir de 3 m/s: a gravidade acelera
      naLadeira(50); roda(0.5f, {}, nada); p.bodies().SetLinearVelocity(v.body, naRampa.RotateAxisZ() * -3.f); roda(2.5f, {}, confereChao);
      confere(-v.speed(p) > 3.2f, nome, "descendo solto (m/s)", -v.speed(p));
      // 4) topo da ladeira a 14 m/s: quanto sai do chão
      v.teleport(p, 0, 0.8f, -15, 0); roda(0.5f, {}, nada); p.bodies().SetLinearVelocity(v.body, JPH::Vec3(0, 0, 14.f)); roda(0.1f, {}, nada);
      v.consertar(); float alto = 0, vTopo = 0; const float repouso = v.position(p).y;
      roda(7.f, {0.7f, 0, 0, 0}, [&] { confereChao(); const Vector3 q = v.position(p); if (q.z < 60) vTopo = v.speed(p); if (q.z > 62 && q.z < 100) alto = std::max(alto, q.y - chaoEm(q.z, g) - repouso); });
      const float vy = vTopo * std::sin(g * DEG2RAD), balistica = vy * vy / 19.62f; // nunca mais alto que um corpo solto na mesma velocidade
      confere(alto <= balistica + 0.05f, nome, "altura no topo a 50 km/h (m)", alto);
      // 5) freada de 60 km/h no plano
      if (g < 10) {
        v.teleport(p, 0, 0.8f, -150, 0); roda(0.5f, {}, nada); p.bodies().SetLinearVelocity(v.body, JPH::Vec3(0, 0, 16.7f)); roda(0.1f, {}, nada);
        const float z0 = v.position(p).z; float tp = 0; for (; tp < 6 && v.speed(p) > 0.8f; tp += DT) { v.drive(p, {0, 0, 1, 0}, DT); p.step(DT), v.suavizar(p, 1); }
        const float dist = v.position(p).z - z0; confere(dist > 10 && dist < 32, nome, "freada de 60 km/h (m)", dist);
        v.teleport(p, 0, 0.8f, -190, 0); roda(0.5f, {}, nada); float t100 = 0; v.consertar();
        for (; t100 < 20 && v.speed(p) < 22.2f && v.position(p).z < -5; t100 += DT) { v.drive(p, {1, 0, 0, 0}, DT); p.step(DT), v.suavizar(p, 1); }
        confere(v.speed(p) > 19.f && t100 > 3.f, nome, "0 a 80 km/h (s)", t100);
        for (float &d : v.dano) if (d > 0.01f) { confere(false, nome, "amassou sem bater", d); break; }
      }
      confere(fundo > -0.05f, nome, "afundou no chao (m)", fundo);
      v.teleport(p, 500.f + t * 10, -50, 0, 0);
    }
  }
  { // telas rápidas: a física anda a 60 Hz; o que se vê tem de andar por igual em cada quadro (Vehicle::suavizar)
    std::printf("movimento por quadro a 16 m/s (maior diferenca para o quadro ideal, em %%)\n");
    Physics p; laje(p, 0, 0, 0, 400, 0);
    Vehicle v; v.create(p, JPH::RVec3(0, 0.8f, -150), 0, CarType::SEDAN, WHITE);
    for (int k = 0; k < 60; ++k) { v.drive(p, {}, DT); p.step(DT); }
    for (float hz : {60.f, 75.f, 90.f, 120.f, 144.f}) {
      v.teleport(p, 0, 0.75f, -150, 0); p.bodies().SetLinearVelocity(v.body, JPH::Vec3(0, 0, 16.f));
      const float dt = 1.f / hz; float acc = 0, zv = 0, zf = 0, piorV = 0, piorF = 0;
      for (int k = 0; k < int(hz * 3); ++k) {
        v.drive(p, {0.3f, 0, 0, 0}, dt); acc += dt;
        while (acc >= DT) { v.antesDoPasso(p); p.step(DT); acc -= DT; }
        v.suavizar(p, acc / DT);
        const float a = v.position(p).z, b = float(p.bodies().GetPosition(v.body).GetZ()), ideal = std::max(1.f, v.speed(p)) * dt;
        if (k > int(hz)) { piorV = std::max(piorV, std::fabs(a - zv - ideal) / ideal * 100.f); piorF = std::max(piorF, std::fabs(b - zf - ideal) / ideal * 100.f); }
        zv = a; zf = b;
      }
      char oque[48]; std::snprintf(oque, sizeof oque, "%.0f Hz (sem suavizar: %.0f %%)", double(hz), double(piorF));
      confere(piorV < 6.f, "sedan", oque, piorV);
    }
  }
  std::printf(falhas ? "REPROVADO: %d falha(s)\n" : "APROVADO\n", falhas);
  return falhas ? 1 : 0;
}
