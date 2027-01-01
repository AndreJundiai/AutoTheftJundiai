#include "core/CameraRig.hpp"
#include "physics/FiltroSala.hpp"
#include "physics/Physics.hpp"
#include "raymath.h"
#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Body/BodyFilter.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/ShapeCast.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/NarrowPhaseQuery.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

void CameraRig::iniciar(float yaw0) {
  cam.up = {0, 1, 0}; cam.fovy = 70; cam.projection = CAMERA_PERSPECTIVE;
  yaw = yaw0; pitch = 0.35f; dist = 4.2f; distFixa = 0; ocioso = 0;
  if (const char *cv = std::getenv("ATJ_CAMERA")) { // capturas: distância, inclinação, giro extra
    float d = dist, p = pitch, gy = 0;
    std::sscanf(cv, "%f,%f,%f", &d, &p, &gy);
    distFixa = d; pitch = p; yaw += gy;
  }
}

float CameraRig::livre(const Physics &phys, Vector3 de, Vector3 ate, const FiltroSala *sala) {
  const JPH::RRayCast ray{JPH::RVec3(de.x, de.y, de.z), JPH::Vec3(ate.x - de.x, ate.y - de.y, ate.z - de.z)};
  JPH::RayCastResult hit;
  const JPH::SpecifiedObjectLayerFilter soEstatico(Layer::STATIC);
  if (sala && sala->onde != FiltroSala::RUA) return phys.sys.GetNarrowPhaseQuery().CastRay(ray, hit, {}, *sala, *sala) ? hit.mFraction : 1.f;
  return phys.sys.GetNarrowPhaseQuery().CastRay(ray, hit, {}, soEstatico) ? hit.mFraction : 1.f;
}

namespace {
/** O que segura a câmera do jogo: o que é fixo, as árvores e os veículos, menos o que o jogador dirige (sem NPC, poste fino nem objeto solto). */
struct SeguraCamera final : JPH::ObjectLayerFilter { bool ShouldCollide(JPH::ObjectLayer l) const override { return l == Layer::STATIC || l == Layer::MOVING || l == Layer::OBJETO; } };
struct MenosOMeu final : JPH::BodyFilter {
  JPH::BodyID meu;
  bool ShouldCollide(const JPH::BodyID &b) const override { return b != meu; }
  bool ShouldCollideLocked(const JPH::Body &b) const override { return b.GetObjectLayer() != Layer::OBJETO || (b.IsStatic() && b.GetWorldSpaceBounds().GetSize().GetX() > 0.3f && b.GetWorldSpaceBounds().GetSize().GetY() > 2.f); }
};
}

float CameraRig::livreEsfera(const Physics &phys, Vector3 de, Vector3 ate, float raio, const FiltroSala *sala, bool veiculos, JPH::BodyID meu) {
  JPH::SphereShape bola(raio); bola.SetEmbedded(); // vive aqui na pilha: nada aloca
  const JPH::RShapeCast tiro(&bola, JPH::Vec3::sReplicate(1.f), JPH::RMat44::sTranslation(JPH::RVec3(de.x, de.y, de.z)), JPH::Vec3(ate.x - de.x, ate.y - de.y, ate.z - de.z));
  JPH::ClosestHitCollisionCollector<JPH::CastShapeCollector> perto;
  const JPH::SpecifiedObjectLayerFilter soEstatico(Layer::STATIC); const SeguraCamera comVeiculos; MenosOMeu menosOMeu; menosOMeu.meu = meu; JPH::ShapeCastSettings cfg; cfg.mBackFaceModeTriangles = JPH::EBackFaceMode::CollideWithBackFaces;
  if (sala && sala->onde != FiltroSala::RUA) phys.sys.GetNarrowPhaseQuery().CastShape(tiro, cfg, JPH::RVec3::sZero(), perto, {}, *sala, *sala);
  else phys.sys.GetNarrowPhaseQuery().CastShape(tiro, cfg, JPH::RVec3::sZero(), perto, {}, veiculos ? static_cast<const JPH::ObjectLayerFilter &>(comVeiculos) : soEstatico, menosOMeu);
  return perto.HadHit() ? std::max(0.f, perto.mHit.GetEarlyOutFraction()) : 1.f;
}

void CameraRig::olhar(float dYaw, float dPitch) { yaw += dYaw; pitch = Clamp(pitch + dPitch, 0.05f, 1.2f); olharLado = Clamp(olharLado + dYaw, -2.2f, 2.2f); olharCima = Clamp(olharCima - dPitch, -0.7f, 0.6f); }

void CameraRig::updateDentro(float dt, const Matrix &b, float vCarro) {
  ocioso += dt;
  if (ocioso > 1.f && vCarro > 2.f) { const float k = std::min(1.f, 2.5f * dt); olharLado -= olharLado * k; olharCima -= olharCima * k; }
  const float cp = std::cos(olharCima - 0.15f), sp = std::sin(olharCima - 0.15f);
  const Vector3 olho{0, 0.71f, 0.05f}, d{std::sin(olharLado) * cp, sp, std::cos(olharLado) * cp};
  cam.position = Vector3Transform(olho, b);
  cam.target = Vector3Transform(Vector3Add(olho, d), b);
  cam.fovy += (72.f + vCarro * 0.2f - cam.fovy) * std::min(1.f, 6.f * dt);
}

void CameraRig::sacudir(float dt) {
  if (tremor < 0.003f) { tremor = 0; return; }
  tSac += dt; const float a = std::sin(tSac * 61.f) * tremor, b = std::sin(tSac * 47.f + 1.f) * tremor;
  cam.position.x += a * std::cos(yaw); cam.position.z -= a * std::sin(yaw); cam.position.y += b * 0.6f; cam.target.y += b * 0.4f;
  tremor *= std::exp(-dt * 7.f);
}

void CameraRig::update(float dt, bool dirigindo, Vector3 alvo, Vector3 frenteCarro, float vCarro, bool mexeu, const Physics &phys,
                       float (*altura)(const void *, float, float), const void *ud) {
  ocioso = mexeu ? 0.f : ocioso + dt;
  cam.up = {0, 1, 0};
  Vector3 target = alvo;
  if (dirigindo) {
    target.y += 1.2f;
    if (ocioso > 1.f) { // volta sozinha para trás do carro
      const float want = std::atan2(-frenteCarro.x, -frenteCarro.z);
      float diff = want - yaw; while (diff > PI) diff -= 2 * PI; while (diff < -PI) diff += 2 * PI;
      yaw += diff * std::min(1.f, 2.5f * dt);
      pitch += (Clamp(0.28f - std::asin(Clamp(frenteCarro.y, -0.6f, 0.6f)) * 0.7f, 0.08f, 0.7f) - pitch) * std::min(1.f, 2.f * dt);
    }
  } else { target.y += 1.55f; vCarro = 0; }
  const float wantD = (dirigindo ? (modo == LONGE ? 12.5f : 8.f) * porte + vCarro * 0.08f : 4.2f) * zoom;
  dist += (wantD - dist) * std::min(1.f, 3.f * dt);
  cam.fovy += (70.f + vCarro * 0.35f - cam.fovy) * std::min(1.f, 3.f * dt);
  if (dt > 0) { const float a = dirigindo ? (vCarro - vAntes) / dt : 0.f; recuo += (std::clamp(a * 0.07f, -0.7f, 0.6f) - recuo) * std::min(1.f, 2.5f * dt); vAntes = vCarro; }
  if (distFixa > 0) dist = distFixa;
  cam.target = target;
  const float D = distFixa > 0 ? dist : dist + recuo;
  cam.position = {target.x + std::sin(yaw) * std::cos(pitch) * D, target.y + std::sin(pitch) * D, target.z + std::cos(yaw) * std::cos(pitch) * D};
  // não atravessa parede: encosta na hora e, quando abre espaço, recua aos poucos (sem pular a cada poste ou esquina)
  constexpr float RAIO = 0.28f; float cabe = livreEsfera(phys, target, cam.position, RAIO, sala, true, meu) * D;
  if (cabe < 0.3f) cabe = std::max(0.f, livreEsfera(phys, target, cam.position, 0.06f, sala, true, meu) * D - 0.2f); // o alvo já está encostado na parede: vale o raio fino
  solta = cabe < solta ? cabe : solta + (cabe - solta) * std::min(1.f, 4.f * dt);
  if (const float k = std::max(0.08f, solta / D); k < 1.f) cam.position = {target.x + (cam.position.x - target.x) * k, target.y + (cam.position.y - target.y) * k, target.z + (cam.position.z - target.z) * k};
  if (altura) { const float g = altura(ud, cam.position.x, cam.position.z) + 0.5f; if (cam.position.y < g) cam.position.y = g; } // não entra no morro
}
