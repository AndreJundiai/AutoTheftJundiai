#pragma once
#include "core/CameraRig.hpp"
#include "core/Entrada.hpp"
#include "game/EnterExit.hpp"
#include "map/Streamer.hpp"
#include "world/Emporio.hpp"
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <cmath>
#include <cstdio>
/**
 * TESTE "NINGUÉM ENTRA NA PAREDE" (ATJ_PRESO=1 com --teste-mapa): empurra o jogador contra as paredes, a sebe e a vitrine do Empório e contra as casas da
 * rua; joga a bicicleta e a moto contra elas; solta o jogador em cima da marquise e da laje; usa o DESTRAVAR de dentro da loja, da laje, da sebe, da rua e
 * em cima da bicicleta; e confere a câmera encostada na parede e no ônibus. Atravessar = o segmento entre dois quadros seguidos corta algo fixo.
 */
struct RoteiroPreso {
  bool ligado = false, fim = false, pedeDestravar = false, destravou = false, pronta = false; char foto[32] = "";
  struct Mundo { Player &pl; EnterExit &ee; Physics &phys; const DomPose &dom; const Streamer &m; Vehicle *carros; Vehicle &onibus; CameraRig &rig; int etapaMissao; };
  static bool corta(const Physics &f, Vector3 a, Vector3 b) { const JPH::RRayCast r(JPH::RVec3(a.x, a.y, a.z), JPH::Vec3(b.x - a.x, b.y - a.y, b.z - a.z)); JPH::RayCastResult h; return f.sys.GetNarrowPhaseQuery().CastRay(r, h, {}, JPH::SpecifiedObjectLayerFilter(Layer::STATIC)); }
  /** Há parede ou veículo entre a cabeça e a câmera? */
  static bool tapada(const Physics &f, Vector3 a, Vector3 b) { const JPH::RRayCast r(JPH::RVec3(a.x, a.y, a.z), JPH::Vec3(b.x - a.x, b.y - a.y, b.z - a.z)); JPH::RayCastResult h; return f.sys.GetNarrowPhaseQuery().CastRay(r, h, {}, JPH::SpecifiedObjectLayerFilter(Layer::STATIC)) || f.sys.GetNarrowPhaseQuery().CastRay(r, h, {}, JPH::SpecifiedObjectLayerFilter(Layer::MOVING)); }
  static bool cabe(const Physics &f, const JPH::Shape &s, Vector3 p, bool tudo) {
    JPH::AnyHitCollisionCollector<JPH::CollideShapeCollector> c; JPH::CollideShapeSettings cfg; cfg.mBackFaceMode = JPH::EBackFaceMode::CollideWithBackFaces; const JPH::SpecifiedObjectLayerFilter fixo(Layer::STATIC); const JPH::ObjectLayerFilter qualquer;
    f.sys.GetNarrowPhaseQuery().CollideShape(&s, JPH::Vec3::sReplicate(1.f), JPH::RMat44::sTranslation(JPH::RVec3(p.x, p.y, p.z)), cfg, JPH::RVec3::sZero(), c, {}, tudo ? qualquer : static_cast<const JPH::ObjectLayerFilter &>(fixo)); return !c.HadHit(); }
  void quadro(float dt, float simT, FrameInput &in, Mundo w) {
    if (simT < 2.f || fim || pronta) return; in = FrameInput{}; pedeDestravar = false; const Vector3 p = w.pl.position(); t += dt;
    const auto ok = [&](bool v, const char *n) { std::printf("preso: %-66s %s\n", n, v ? "ok" : "FALHOU"); std::fflush(stdout); falhas += !v; };
    const auto vai = [&] { ++passo; t = 0; k = 0; posto = false; ruins = 0; };
    const auto emMundo = [&](float lx, float lz, float y) { float x, z; w.dom.mundo(lx, lz, x, z); return Vector3{x, w.dom.y + y, z}; };
    const auto poe = [&](Vector3 q) { w.pl.teleport(JPH::RVec3(q.x, q.y, q.z)); antes = q; posto = true; t = 0; };
    switch (passo) {
    case 0: if (w.m.pending() > 0) { t = 0; break; } if (t > 1.f) { etapa0 = w.etapaMissao; vai(); } break;
    case 1: { // a pé: 24 pontos em volta da loja, correndo e pulando contra o que estiver na frente
      static constexpr float P[][3] = {{-36, 2, PI}, {-30, 2, PI}, {-20, 1.8f, PI}, {-10, 2, PI}, {10, 2, PI}, {20, 2, PI}, {30, 2, PI}, {37, 2, PI}, {43, -8, -PI / 2}, {43, -20, -PI / 2}, {43, -32, -PI / 2}, {43, -44, -PI / 2},
        {-43, -8, PI / 2}, {-43, -20, PI / 2}, {-43, -34, PI / 2}, {-30, -54, 0}, {0, -54, 0}, {30, -54, 0}, {-30, 10, PI}, {-12, 10, PI}, {12, 10, PI}, {30, 10, PI}, {-20, 5, 0}, {20, 5, 0}, {38, -20, PI / 2}, {38, -40, PI / 2}, {-38, -20, -PI / 2}, {0, -48, PI}};
      constexpr int N = int(sizeof P / sizeof P[0]); if (k >= N) { std::printf("  %d de %d lugares atravessados\n", ruins, N); ok(ruins == 0, "a pé, ninguém atravessa parede, vitrine nem sebe do Empório"); vai(); break; }
      if (!posto) { const Vector3 q = emMundo(P[k][0], P[k][1], 0.3f); poe({q.x, std::max(q.y, w.m.height(q.x, q.z) + 0.3f), q.z}); passou = false; break; }
      if (t > 0.2f) { const Vector3 a{antes.x, antes.y + 0.9f, antes.z}, b{p.x, p.y + 0.9f, p.z}; if (std::hypot(a.x - b.x, a.z - b.z) < 3.f && corta(w.phys, a, b)) passou = true; }
      antes = p; w.rig.yaw = w.dom.h + P[k][2] + PI + std::sin(t * 2.f) * 0.5f; in.fwd = 1; in.run = true; in.pular = std::fmod(t, 0.9f) < dt;
      if (t > 2.4f) { if (passou) { float lx, lz; w.dom.local(p.x, p.z, lx, lz); std::printf("  atravessou em %d: de %.0f, %.0f até %.1f, %.1f, altura %.1f\n", k, double(P[k][0]), double(P[k][1]), double(lx), double(lz), double(p.y - w.dom.y)); ++ruins; } ++k; posto = false; } } break;
    case 2: { // solto em cima da marquise e da laje: fica em cima, não cai para dentro
      static constexpr float P[][3] = {{10, 2, 5.5f}, {-42, -15, 5.5f}, {0, -25, 13.5f}, {30, -10, 13.5f}}; if (k >= 4) { ok(ruins == 0, "marquise e laje seguram quem cai em cima"); vai(); break; }
      if (!posto) { poe(emMundo(P[k][0], P[k][1], P[k][2])); break; } if (t > 1.6f) { if (p.y - w.dom.y < P[k][2] - 2.6f) { std::printf("  caiu para dentro em %.0f, %.0f: altura %.1f\n", double(P[k][0]), double(P[k][1]), double(p.y - w.dom.y)); ++ruins; } ++k; posto = false; } } break;
    case 3: { // moto e bicicleta a 30 km/h contra a sebe, a loja e as casas em volta
      constexpr int N = 40; if (k >= N) { std::printf("  %d de %d batidas atravessaram\n", ruins, N); ok(ruins == 0, "bicicleta e moto não atravessam sebe, muro, casa nem calçada"); w.carros[8].teleport(w.phys, 0, -400, 0, 0); vai(); break; }
      Vehicle &v = w.carros[k % 2 ? 7 : 8]; const float v0 = k < 24 ? 9.f : k % 2 ? 24.f : 14.f;
      if (!posto) { Vector3 q; float h; if (k < 8) { static constexpr float P[][3] = {{-30, 13, PI}, {-12, 13, PI}, {12, 13, PI}, {30, 13, PI}, {46, -20, -PI / 2}, {46, -36, -PI / 2}, {-25, 3, 0}, {20, 3, 0}}; q = emMundo(P[k][0], P[k][1], 0.3f); h = w.dom.h + P[k][2]; }
        else { const Vector3 c = emMundo(0, 30, 0); float r0; const float a = float(k) * 2.4f, d = 20.f + 7.f * float(k - 8); if (!w.m.nearestRoad(c.x + std::sin(a) * d, c.z + std::cos(a) * d, q, r0)) { ++k; break; } h = r0 + (k % 4 < 2 ? 1.f : -1.f) * (1.1f + 0.08f * float(k % 5)); }
        const float y = w.m.height(q.x, q.z); q.y = std::max(k < 8 ? q.y : y, y) + 0.5f; v.teleport(w.phys, q.x, q.y, q.z, h); dir = {std::sin(h), 0, std::cos(h)}; w.pl.teleport(JPH::RVec3(q.x - dir.x * 6, q.y, q.z - dir.z * 6)); antes = q; posto = true; passou = afunda = false; t = 0; break; }
      const Vector3 c = v.position(w.phys); if (t < 1.6f && t > 0.2f && !passou) w.phys.bodies().SetLinearVelocity(v.body, JPH::Vec3(dir.x * v0, w.phys.bodies().GetLinearVelocity(v.body).GetY(), dir.z * v0));
      if (t > 0.1f) { const Vector3 a{antes.x, antes.y + 0.55f, antes.z}, b{c.x, c.y + 0.55f, c.z}; if (std::hypot(a.x - b.x, a.z - b.z) < 3.f && corta(w.phys, a, b) && std::fabs(a.y - b.y) < 0.25f) passou = true; afunda |= c.y < w.m.height(c.x, c.z) - 0.7f; }
      antes = c; if (t > 2.6f) { if (passou || afunda) { std::printf("  %s %s na batida %d\n", v.type == CarType::MOTO ? "moto" : "bicicleta", passou ? "atravessou" : "afundou no chão", k); ++ruins; } ++k; posto = false; } } break;
    case 4: { // DESTRAVAR
      static constexpr float P[][3] = {{10, -20, 0.3f}, {10, 1.5f, 3.4f}, {39.8f, -20, 0.4f}, {-20, 7.5f, 0.3f}, {0, 17, 0.5f}}; static constexpr const char *NOME[] = {"dentro da loja", "dentro da marquise", "dentro da parede leste", "dentro da sebe", "na rua"};
      if (k >= 5) { ok(w.etapaMissao == etapa0, "destravar não mexe na missão"); vai(); break; } if (!posto) { poe(emMundo(P[k][0], P[k][1], P[k][2])); break; }
      if (!passou && t > 0.15f) { pedeDestravar = passou = true; t = 0; break; }
      if (passou && t > 0.8f) { char b[96]; static const JPH::CapsuleShape *corpo = [] { auto *q = new JPH::CapsuleShape(0.5f, 0.27f); q->SetEmbedded(); return q; }(); const Vector3 q = emMundo(P[k][0], P[k][1], 0); const float d = std::hypot(p.x - q.x, p.z - q.z), alto = p.y - w.m.height(p.x, p.z); float lx, lz; w.dom.local(p.x, p.z, lx, lz); const bool livre = destravou && cabe(w.phys, *corpo, {p.x, p.y + 0.95f, p.z}, false) && !(std::fabs(lx) < 41.f && lz < 0.5f && lz > -51.f); destravou = false;
        std::snprintf(b, sizeof b, "destravar %s: livre, no chão e a menos de 90 m", NOME[k]); if (!(livre && std::fabs(alto) < 0.7f && d < 90.f)) std::printf("  livre %d, altura %.1f, a %.0f m\n", livre, double(alto), double(d)); ok(livre && std::fabs(alto) < 0.7f && d < 90.f, b); passou = false; ++k; posto = false; } } break;
    case 5: { Vehicle &v = w.carros[8]; if (!posto) { const Vector3 q = emMundo(-20, 7.5f, 1.2f); v.teleport(w.phys, q.x, q.y, q.z, 0); w.ee.estado = Estado::DIRIGINDO; w.ee.carro = &v; posto = true; passou = false; t = 0; break; }
      if (!passou && t > 0.2f) { pedeDestravar = passou = true; t = 0; break; } if (passou && t > 1.5f) { const Vector3 c = v.position(w.phys); Vector3 r; float h; w.m.nearestRoad(c.x, c.z, r, h); ok(w.ee.estado == Estado::DIRIGINDO && std::hypot(r.x - c.x, r.z - c.z) < 7.f && std::fabs(c.y - w.m.height(c.x, c.z)) < 1.2f, "destravar na bicicleta: continua nela, na rua mais perto"); w.ee.estado = Estado::APE; w.ee.carro = nullptr; w.pl.visible = true; vai(); } } break;
    case 6: { // câmera: encostado de costas na parede, na vitrine, no ônibus e no muro
      static constexpr float P[][3] = {{20, 0.5f, 0}, {41, -20, PI / 2}, {0, -49.3f, 0}, {39.2f, -30, -PI / 2}, {-20, 5.6f, PI}}; constexpr int N = 9;
      if (k >= N) { std::printf("  câmera dentro de alguma coisa em %d de %d lugares\n", ruins, N); ok(ruins == 0, "a câmera não entra em parede, sebe nem ônibus"); w.onibus.guardar(w.phys); vai(); break; }
      if (!posto) { float h; if (k < 5) { poe(emMundo(P[k][0], P[k][1], 0.3f)); h = w.dom.h + P[k][2]; } else { const Vector3 c = emMundo(0, 30, 0); Vector3 q; float r; w.m.nearestRoad(c.x, c.z, q, r); w.onibus.noMundo(w.phys, true); w.onibus.teleport(w.phys, q.x, w.m.height(q.x, q.z) + 0.6f, q.z, r);
          static constexpr float O[][2] = {{1, 0}, {-1, 2}, {1, -3}, {-1, -1}}; const float l = O[k - 5][0] * (w.onibus.halfW() + 0.35f), f = O[k - 5][1]; q = {q.x + std::cos(r) * l + std::sin(r) * f, 0, q.z - std::sin(r) * l + std::cos(r) * f}; q.y = w.m.height(q.x, q.z) + 0.3f; poe(q); h = r + O[k - 5][0] * PI / 2; }
        w.rig.yaw = h + PI; w.rig.pitch = 0.15f; passou = false; break; }
      if (t > 0.8f) { static const JPH::SphereShape *bola = [] { auto *q = new JPH::SphereShape(0.06f); q->SetEmbedded(); return q; }(); const Vector3 c = w.rig.cam.position; if (!cabe(w.phys, *bola, c, true) || tapada(w.phys, {p.x, p.y + 1.55f, p.z}, c)) passou = true; }
      if (t > 1.6f) { if (passou) { std::printf("  câmera dentro no lugar %d\n", k); ++ruins; } if (k == 0 || k == 5) { std::snprintf(foto, sizeof foto, "camera-%d.png", k); pronta = true; } ++k; posto = false; } } break;
    default: fim = true;
    }
  }
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  int passo = 0, k = 0, falhas = 0, ruins = 0, etapa0 = 0; bool posto = false, passou = false, afunda = false; float t = 0; Vector3 antes{}, dir{};
};
