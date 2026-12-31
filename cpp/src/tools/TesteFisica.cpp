// atj --teste-fisica: dirigibilidade em pista sintética, sem janela nem mapa (determinístico, poucos segundos).
// Para cada carro dirigível: segura parado na ladeira, sobe saindo do zero, desce ganhando velocidade, passa o topo da
// ladeira sem decolar, para em distância plausível e nunca atravessa o chão. No plano: curvas de 18 a 108 km/h sem virar
// pião, ré curta, freio de mão, e a moto deita na curva e levanta do tombo.
#include "game/Comercio.hpp"
#include "core/CameraRig.hpp"
#include "game/Player.hpp"
#include "game/Vehicle.hpp"
#include "world/Clima.hpp"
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
  s.mFriction = ATRITO_CHAO;
  p.bodies().CreateAndAddBody(s, JPH::EActivation::DontActivate);
}
float chaoEm(float z, float g) { // perfil: plano até 0, rampa de 60 m, topo plano de 80 m
  const float h = std::tan(g * DEG2RAD);
  return z <= 0 ? 0.f : z < 60 ? z * h : 60 * h;
}
/** Plano: curva em cada velocidade, ré, freio de mão e freada na curva. Um veículo por vez, na pista larga. */
struct Curva { float giro = 0, derrapa = 0, inclina = 0, vfim = 0, vmin = 0; };
Curva manobra(Physics &p, Vehicle &v, float v0, const DriveInput &in, float seg) {
  v.volante = 0; v.teleport(p, 0, 0.8f, 0, 0);
  for (int k = 0; k < 40; ++k) { v.drive(p, {}, DT); p.step(DT); v.suavizar(p, 1); }
  p.bodies().SetLinearVelocity(v.body, JPH::Vec3(0, 0, v0));
  Curva r; Vector3 fa = v.forward(p);
  for (int k = 0; k < int(seg / DT); ++k) {
    v.drive(p, in, DT); p.step(DT); v.suavizar(p, 1);
    const Vector3 f = v.forward(p); r.giro += std::atan2(fa.z * f.x - fa.x * f.z, fa.x * f.x + fa.z * f.z) * RAD2DEG; fa = f; // − = direita
    const JPH::Vec3 l = p.bodies().GetRotation(v.body).Conjugated() * p.bodies().GetLinearVelocity(v.body);
    if (l.Length() > 3.f) r.derrapa = std::max(r.derrapa, std::fabs(std::atan2(l.GetX(), std::fabs(l.GetZ()))) * RAD2DEG); // ângulo entre para onde aponta e para onde vai
    r.inclina = std::max(r.inclina, std::fabs(std::asin(std::clamp(v.right(p).y, -1.f, 1.f))) * RAD2DEG); r.vmin = std::min(r.vmin, v.speed(p));
  }
  r.vfim = v.speed(p); return r;
}
/** A pé: pulo perdoado na beirada, botão guardado antes do pouso, comando fraco no ar e a altura da queda. */
template <class F> void testePulo(F &&confere) {
  std::printf("a pe: pulo e queda\n");
  Physics p; laje(p, 0, 0, 0, 200, 0); laje(p, 0, 6, -20, 20, 0); // chão e uma laje a 6 m que acaba em z = -10
  Player j; j.create(p, JPH::RVec3(0, 6.1f, -14)); FootInput frente{0, 1, true, false}, nada{};
  const auto passo = [&](FootInput i) { j.updateFoot(p, i, DT); p.step(DT); j.suavizar(1); };
  const auto beirada = [&] { j.teleport(JPH::RVec3(0, 6.1f, -14)); for (int k = 0; k < 20; ++k) passo(nada); for (int k = 0; k < 200 && j.position().y > 5.97f; ++k) passo(frente); };
  for (const bool cedo : {true, false}) { // pede o pulo logo depois da beirada (vale) e tarde demais (não vale)
    beirada(); for (int k = 0; k < (cedo ? 1 : 14); ++k) passo(frente);
    const float y0 = j.position().y; FootInput pula = frente; pula.pular = true; passo(pula); float alto = 0;
    for (int k = 0; k < 40; ++k) { passo(frente); alto = std::max(alto, j.position().y - y0); }
    confere(cedo ? alto > 0.7f : alto < 0.05f, "andre", cedo ? "pulo logo depois da beirada sobe (m)" : "pulo tarde demais nao sobe (m)", alto);
  }
  beirada(); for (int k = 0; k < 200 && j.position().y > 0.05f; ++k) passo(nada);
  for (int k = 0; k < 5; ++k) passo(nada);
  const float h = j.caiuDe(); confere(h > 5.6f && h < 6.4f, "andre", "mede a queda de 6 m", h);
  j.teleport(JPH::RVec3(0, 0.05f, 0)); for (int k = 0; k < 40; ++k) passo(nada);
  j.caiuDe(); FootInput pula{}; pula.pular = true; passo(pula); bool pediu = false; float segundo = 0; // pula, e aperta de novo ainda no ar, a menos de 0,12 s do chão
  for (int k = 0; k < 90; ++k) { const float y = j.position().y; const bool agora = !pediu && k > 30 && y < 0.3f; passo(agora ? pula : nada); pediu |= agora; if (pediu && k > 62) segundo = std::max(segundo, j.position().y); }
  confere(pediu && segundo > 0.6f, "andre", "botao apertado antes do pouso pula (m)", segundo);
}
/** Ônibus e ambulância (dirigidos só no trabalho do celular): andam, freiam, fazem curva sem tombar e saem do mundo e voltam. */
template <class F> void testeServico(F &&confere) {
  std::printf("onibus, ambulancia, caminhao, trator e bicicleta no plano\n");
  Physics p; JPH::BodyCreationSettings s(new JPH::BoxShape(JPH::Vec3(900.f, 0.5f, 900.f)), JPH::RVec3(0, -0.5f, 0), JPH::Quat::sIdentity(), JPH::EMotionType::Static, Layer::STATIC);
  s.mFriction = ATRITO_CHAO; p.bodies().CreateAndAddBody(s, JPH::EActivation::DontActivate);
  for (const CarType t : {CarType::ONIBUS, CarType::AMBULANCIA, CarType::CAMINHAO, CarType::TRATOR, CarType::BICICLETA}) {
    const char *nome = carSpec(t).nome; const bool lento = t == CarType::TRATOR || t == CarType::BICICLETA, pesado = t != CarType::AMBULANCIA; Vehicle v; v.create(p, JPH::RVec3(0, 1.2f, 0), 0, t, WHITE);
    v.noMundo(p, false); for (int k = 0; k < 10; ++k) p.step(DT); v.noMundo(p, true);
    Curva c = manobra(p, v, 0, {1, 0, 0, 0}, 12); confere(c.vfim > (lento ? 6.5f : pesado ? 11.f : 20.f) && (!lento || c.vfim < 11.5f), nome, "velocidade apos 12 s (m/s)", c.vfim);
    c = manobra(p, v, 14, {0, 0, 1, 0}, 3); confere(c.vfim < 1.f, nome, "freia de 50 km/h em 3 s (m/s)", c.vfim);
    for (float v0 : {5.f, 10.f, 16.f}) { if (lento && v0 > 11.f) continue; c = manobra(p, v, v0, {0.4f, 1, 0, 0}, 3); confere(c.inclina < (duasRodas(t) ? 45.f : 14.f) && c.derrapa < 18.f, nome, "curva sem tombar (graus)", c.inclina); confere(-c.giro > (pesado ? 500.f : 1500.f) / (v0 + 10.f), nome, "faz a curva em 3 s (graus)", -c.giro); }
    c = manobra(p, v, 0, {0, 0, 1, 0}, 5); confere(c.vmin < -1.f && c.vmin > -10.f, nome, "re (m/s)", c.vmin);
    if (!deServico(t)) { // ladeira de 15 graus: parado não escorrega e sobe devagar
      Physics q; laje(q, 0, 0, 0, 160, 15.f); Vehicle w; const JPH::Quat naRampa = JPH::Quat::sRotation(JPH::Vec3::sAxisX(), -15.f * DEG2RAD); w.create(q, JPH::RVec3(0, 1.f, 0), 0, t, WHITE); q.bodies().SetRotation(w.body, naRampa, JPH::EActivation::Activate);
      const auto roda = [&](float seg, DriveInput in) { for (int k = 0; k < int(seg / DT); ++k) { w.drive(q, in, DT); q.step(DT); w.suavizar(q, 1); } };
      roda(1.5f, {}); const Vector3 a = w.position(q); roda(4.f, {}); confere(Vector3Distance(a, w.position(q)) < 0.2f, nome, "ladeira: escorregou parado (m)", Vector3Distance(a, w.position(q)));
      roda(4.f, {1, 0, 0, 0}); confere(w.speed(q) > 1.5f, nome, "ladeira: sobe (m/s)", w.speed(q));
      w.guardar(q); w.drive(q, {1, 0, 0, 0}, DT); q.step(DT); w.suavizar(q, 1); confere(w.fora && w.position(q).x > 1e4f, nome, "guardado fica longe (m)", w.position(q).x); w.teleport(q, 0, 1.f, -60, 0); confere(!w.fora, nome, "volta da garagem", 1);
    }
    v.noMundo(p, false);
  }
}
template <class F> void testeCurvas(F &&confere) {
  std::printf("curvas, re e freio de mao no plano\n");
  Physics p;
  JPH::BodyCreationSettings s(new JPH::BoxShape(JPH::Vec3(900.f, 0.5f, 900.f)), JPH::RVec3(0, -0.5f, 0), JPH::Quat::sIdentity(), JPH::EMotionType::Static, Layer::STATIC);
  s.mFriction = ATRITO_CHAO; p.bodies().CreateAndAddBody(s, JPH::EActivation::DontActivate);
  for (int t = 0; t < N_TIPOS_CARRO; ++t) {
    if (!dePasseio(CarType(t))) continue;
    const char *nome = carSpec(CarType(t)).nome; const bool moto = duasRodas(CarType(t));
    Vehicle v; v.create(p, JPH::RVec3(0, 0.8f, 0), 0, CarType(t), WHITE);
    for (float v0 : {5.f, 12.f, 20.f, 30.f}) {
      const Curva c = manobra(p, v, v0, {v0 < 25 ? 0.4f : 0.6f, 1, 0, 0}, 3); char q[48];
      std::snprintf(q, sizeof q, "derrapa na curva a %.0f km/h (graus)", double(v0 * 3.6f)); confere(c.derrapa < 18.f, nome, q, c.derrapa);
      std::snprintf(q, sizeof q, "vira a %.0f km/h em 3 s (graus)", double(v0 * 3.6f)); confere(-c.giro > (moto ? 1000.f : 1500.f) / (v0 + 10.f), nome, q, -c.giro);
      if (moto) { std::snprintf(q, sizeof q, "deita a %.0f km/h (graus)", double(v0 * 3.6f)); confere(c.inclina > 15 && c.inclina < 45, nome, q, c.inclina); }
    }
    Curva c = manobra(p, v, 0, {0, 0, 1, 0}, 5); confere(c.vmin < -1.f && c.vmin > (moto ? -3.f : -10.f), nome, "re (m/s)", c.vmin);
    c = manobra(p, v, 0, {0, 1, 1, 0}, 4); confere(c.derrapa < 25.f, nome, "derrapa na re com curva (graus)", c.derrapa);
    c = manobra(p, v, 14, {0, 1, 0, 1}, 2); confere(-c.giro > 40.f, nome, "freio de mao vira (graus)", -c.giro);
    if (!moto) { // derrapagem: 0,8 s de freio de mão com volante a 60 km/h, depois solta e acelera reto
      v.teleport(p, 0, 0.8f, 0, 0); for (int k = 0; k < 40; ++k) { v.drive(p, {}, DT); p.step(DT); }
      p.bodies().SetLinearVelocity(v.body, JPH::Vec3(0, 0, 16.7f)); float maior = 0, fim = 0;
      for (int k = 0; k < 190; ++k) {
        v.drive(p, k < 48 ? DriveInput{0, 1, 0, 1} : DriveInput{0.6f, 0, 0, 0}, DT); p.step(DT); v.suavizar(p, 1);
        const JPH::Vec3 l = p.bodies().GetRotation(v.body).Conjugated() * p.bodies().GetLinearVelocity(v.body); fim = l.Length() > 2.f ? std::fabs(std::atan2(l.GetX(), l.GetZ())) * RAD2DEG : 0; maior = std::max(maior, fim);
      }
      confere(maior > 18.f && maior < 75.f, nome, "freio de mao solta a traseira (graus)", maior); confere(fim < 6.f && v.speed(p) > 5.f, nome, "sai da derrapagem reto (graus)", fim);
      std::printf("         velocidade na saida %.1f m/s\n", double(v.speed(p)));
    }
    c = manobra(p, v, 20, {0, 1, 1, 0}, 2.5f); confere(c.derrapa < 25.f && c.inclina < 45.f, nome, "freada na curva derrapa (graus)", c.derrapa);
    c = manobra(p, v, 0, {1, 0, 0, 0}, 14); confere(c.vfim > 30.f && c.vfim < 45.f, nome, "velocidade apos 14 s (m/s)", c.vfim);
    c = manobra(p, v, 6, {}, 8); confere(std::fabs(c.vfim) < 0.1f, nome, "solto no plano para sozinho (m/s)", c.vfim);
    { // freia, solta o pedal ainda andando: as rodas têm de voltar a girar com o carro
      v.teleport(p, 0, 0.8f, 0, 0); for (int k = 0; k < 40; ++k) { v.drive(p, {}, DT); p.step(DT); }
      p.bodies().SetLinearVelocity(v.body, JPH::Vec3(0, 0, 20.f)); for (int k = 0; k < 90; ++k) { v.drive(p, k < 45 ? DriveInput{0, 0, 1, 0} : DriveInput{}, DT); p.step(DT); v.suavizar(p, 1); }
      const float raz = v.giroRoda(0) / std::max(1.f, v.speed(p)); confere(v.speed(p) > 3.f && raz > 0.85f && raz < 1.15f, nome, "roda gira depois de soltar o freio (x)", raz);
    }
    if (moto) { // depois de derrubar o piloto ela deita e fica no chão; ao subir de novo, volta a andar
      v.teleport(p, 0, 0.8f, 0, 0); v.tombar(p); for (int k = 0; k < 180; ++k) { v.drive(p, {0, 0, 0, 0, true}, DT); p.step(DT); v.suavizar(p, 1); }
      const float deitada = std::fabs(std::asin(std::clamp(v.right(p).y, -1.f, 1.f))) * RAD2DEG; confere(deitada > 55.f, nome, "caida fica deitada (graus)", deitada);
      v.erguer(p); c = manobra(p, v, 0, {1, 0, 0, 0}, 4); confere(c.vfim > 10.f, nome, "erguida volta a andar (m/s)", c.vfim);
    }
    v.aderenciaPista = 0.72f; // chuva
    c = manobra(p, v, 0, {1, 0, 0, 0}, 4); confere(c.vfim > 9.f, nome, "chuva: velocidade apos 4 s (m/s)", c.vfim);
    c = manobra(p, v, 14, {0.4f, 1, 0, 0}, 3); confere(c.derrapa < 25.f && -c.giro > 30.f, nome, "chuva: derrapa a 50 km/h (graus)", c.derrapa);
    v.aderenciaPista = 1.f;
    { // com a pessoa entrando o carro fica parado (freio de mão; antes o jogo pisava no freio, que parado é ré)
      v.teleport(p, 0, 0.8f, 0, 0); Vector3 q0{};
      for (int k = 0; k < 180; ++k) { if (k == 60) q0 = v.position(p); v.drive(p, {0, 0, 0, 0, true}, DT); p.step(DT); v.suavizar(p, 1); } // 1 s para assentar da manobra anterior
      const Vector3 q = v.position(p); const float d = std::hypot(q.x - q0.x, q.z - q0.z); confere(d < 0.05f, nome, "anda com a pessoa entrando (m)", d);
    }
    if (moto) { // tombo: volta a ficar em pé sozinha
      v.teleport(p, 0, 0.8f, 0, 0); p.bodies().SetRotation(v.body, JPH::Quat::sRotation(JPH::Vec3::sAxisZ(), 57 * DEG2RAD), JPH::EActivation::Activate);
      for (int k = 0; k < 180; ++k) { v.drive(p, {}, DT); p.step(DT); v.suavizar(p, 1); }
      confere(std::fabs(v.right(p).y) < 0.06f, nome, "em pe 3 s depois do tombo", std::fabs(v.right(p).y));
    }
    v.teleport(p, 800.f, -50.f - float(t) * 5, 0, 0);
  }
}
/** Câmera: beco de paredes finas (0,2 m) e um poste no caminho; ela nunca encosta, e a volta é suave. */
template <class F> void testeCamera(F &&confere) {
  std::printf("camera contra parede\n");
  Physics p; laje(p, 0, 0, 0, 200, 0);
  constexpr struct { float x, z, mx, mz; } W[] = {{1.6f, 0, 0.1f, 12}, {-1.6f, 0, 0.1f, 12}, {0.9f, 14.f, 0.12f, 0.12f}};
  for (const auto &w : W) p.bodies().CreateAndAddBody(JPH::BodyCreationSettings(new JPH::BoxShape(JPH::Vec3(w.mx, 4.f, w.mz)), JPH::RVec3(w.x, 4.f, w.z), JPH::Quat::sIdentity(), JPH::EMotionType::Static, Layer::STATIC), JPH::EActivation::DontActivate);
  for (const bool carro : {false, true}) {
    CameraRig c; c.iniciar(0); float perto = 99.f, salto = 0, dAntes = 0;
    for (int k = 0; k < 1200; ++k) { // anda pelo beco e sai dele girando a câmera
      c.olhar(0.012f, 0); c.update(DT, carro, {0, 0.05f, -10.f + float(k) * 0.03f}, {0, 0, 1}, carro ? 1.8f : 0.f, true, p, nullptr, nullptr);
      const Vector3 q = c.cam.position; const float d = Vector3Distance(q, c.cam.target);
      for (const auto &w : W) perto = std::min(perto, std::hypot(std::max(0.f, std::fabs(q.x - w.x) - w.mx), std::max(0.f, std::fabs(q.z - w.z) - w.mz)));
      if (k > 60) salto = std::max(salto, d - dAntes);
      dAntes = d;
    }
    confere(perto > 0.2f, "camera", carro ? "no carro: distancia da parede (m)" : "a pe: distancia da parede (m)", perto);
    confere(salto < 0.8f, "camera", carro ? "no carro: maior recuo em um quadro (m)" : "a pe: maior recuo em um quadro (m)", salto);
  }
}
}

int testeFisica() {
  int falhas = 0;
  auto confere = [&](bool ok, const char *carro, const char *oque, float valor) { std::printf("  %s %-10s %-38s %.2f\n", ok ? "ok   " : "FALHA", carro, oque, double(valor)); falhas += !ok; };
  for (float g : {8.f, 15.f, 20.f}) { // as ruas mais íngremes de Jundiaí ficam por volta de 15 a 20 %; 20 graus = 36 %
    std::printf("ladeira de %.0f graus (%.0f %%)\n", double(g), double(100 * std::tan(g * DEG2RAD)));
    Physics p;
    const float h = std::tan(g * DEG2RAD), cg = std::cos(g * DEG2RAD);
    laje(p, 0, 0, -100, 200, 0); laje(p, 0, 30 * h, 30, 60 / cg, g); laje(p, 0, 60 * h, 110, 100, 0);
    for (int t = 0; t < N_TIPOS_CARRO; ++t) {
      if (!dePasseio(CarType(t))) continue;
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
      // (o carro desce de costas; a moto, de frente: engrenada, ela não rola para trás)
      const float sentido = duasRodas(CarType(t)) ? 1.f : -1.f;
      naLadeira(50); if (sentido > 0) p.bodies().SetRotation(v.body, JPH::Quat::sRotation(JPH::Vec3::sAxisY(), PI) * JPH::Quat::sRotation(JPH::Vec3::sAxisX(), g * DEG2RAD), JPH::EActivation::Activate);
      roda(0.5f, {}, nada); p.bodies().SetLinearVelocity(v.body, naRampa.RotateAxisZ() * -3.f); roda(2.5f, {}, confereChao);
      confere(sentido * v.speed(p) > 3.2f, nome, "descendo solto (m/s)", sentido * v.speed(p));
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
  { // peças da oficina: o nível máximo tem de melhorar, sem desequilibrar (preços e fatores em data/economia.json)
    std::printf("pecas da oficina (original x nivel maximo)\n"); Economia e; e.carregar(ATJ_MISSOES "/economia.json");
    Physics p; laje(p, 0, 0, 0, 600, 0); float rico = 1e6f; for (int k = 0; k < Economia::PECAS; ++k) for (int n = 0; n < Economia::NIVEIS; ++n) e.melhorar(0, Economia::Peca(k), rico, true);
    for (int t = 0; t < N_TIPOS_CARRO; ++t) {
      if (!dePasseio(CarType(t))) continue;
      const char *nome = carSpec(CarType(t)).nome; float arranca[2]{}, freia[2]{}, amassa[2]{}, inclina = 1;
      for (int m = 0; m < 2; ++m) {
        Vehicle v; v.create(p, JPH::RVec3(0, 1, -280), 0, CarType(t), WHITE); // um veículo novo por medição: nada sobra da anterior
        Comercio::montar(e, v, m ? 0 : 1, p); const auto anda = [&](float s, DriveInput in) { for (int k = 0; k < int(s / DT); ++k) { v.drive(p, in, DT); p.step(DT); v.suavizar(p, 1); inclina = std::min(inclina, p.bodies().GetRotation(v.body).RotateAxisY().GetY()); } };
        v.teleport(p, 0, 0.8f, -280, 0); anda(0.5f, {}); for (; arranca[m] < 25 && v.speed(p) < 22.2f; arranca[m] += DT) anda(DT * 1.01f, {1, 0, 0, 0});
        v.teleport(p, 0, 0.8f, -150, 0); anda(0.5f, {}); for (float s = 0; s < 20 && v.speed(p) < 16.7f; s += DT) anda(DT * 1.01f, {1, 0, 0, 0}); /* chega a 60 km/h acelerando, como no jogo */ const float z0 = v.position(p).z; for (float s = 0; s < 6 && v.speed(p) > 0.8f; s += DT) anda(DT * 1.01f, {0, 0, 1, 0}); freia[m] = v.position(p).z - z0;
        v.consertar(); v.teleport(p, 0, 0.8f, -150, 0); anda(0.5f, {}); p.bodies().SetLinearVelocity(v.body, JPH::Vec3(0, 0, 12.f)); anda(0.05f, {}); p.bodies().SetLinearVelocity(v.body, JPH::Vec3(0, 0, 2.f)); anda(0.05f, {}); amassa[m] = v.dano[0]; // tranco de 10 m/s
        std::printf("       %s %s: 0 a 80 em %.1f s, freada %.1f m, amassado %.2f\n", nome, m ? "com pecas" : "original", double(arranca[m]), double(freia[m]), double(amassa[m]));
        v.teleport(p, 500.f + float(t) * 20 + float(m) * 10, -50, 0, 0);
      }
      confere(arranca[1] < arranca[0] * 0.97f, nome, "arrancada com pecas / original", arranca[1] / arranca[0]);
      confere(freia[1] < freia[0] * 0.97f, nome, "freada com pecas / original", freia[1] / freia[0]);
      confere(amassa[0] > 0.1f && amassa[1] < amassa[0] * 0.6f, nome, "amassado com pecas / original", amassa[1] / std::max(0.01f, amassa[0]));
      confere(inclina > 0.7f, nome, "continuou de pe", inclina);
    }
  }
  testeCurvas(confere); testeServico(confere); testePulo(confere); testeCamera(confere);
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
  { // trovoada: 10 minutos em cada tempo
    std::printf("trovoada em 10 minutos\n");
    const auto roda = [](float chuva, bool sem, float &maior, int &ordem) {
      Clima c; c.fixar(chuva); int n = 0; maior = 0; ordem = 0; bool viu = false;
      for (int k = 0; k < 36000; ++k) { const float t = c.tempestade(DT, sem); maior = std::max(maior, c.raio()); viu |= c.raio() > 0.1f; if (t > 0) { ++n; ordem += !viu; viu = false; } }
      return n;
    };
    float luz = 0; int semLuzAntes = 0, n = roda(1.f, false, luz, semLuzAntes);
    confere(n >= 18 && n <= 55, "chuva forte", "trovoes", float(n)); confere(luz > 0.5f && luz <= 1.f, "chuva forte", "clarao mais forte", luz); confere(semLuzAntes == 0, "chuva forte", "trovoes sem clarao antes", float(semLuzAntes));
    n = roda(1.f, true, luz, semLuzAntes); confere(n >= 18 && luz == 0, "efeitos reduzidos", "clarao (so o som)", luz);
    n = roda(0.3f, false, luz, semLuzAntes); confere(n == 0 && luz == 0, "garoa", "trovoes", float(n));
  }
  std::printf(falhas ? "REPROVADO: %d falha(s)\n" : "APROVADO\n", falhas);
  return falhas ? 1 : 0;
}
