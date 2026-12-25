#include "core/CameraRig.hpp"
#include "physics/Physics.hpp"
#include "raymath.h"
#include <Jolt/Physics/Collision/RayCast.h>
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

float CameraRig::livre(const Physics &phys, Vector3 de, Vector3 ate) {
  const JPH::RRayCast ray{JPH::RVec3(de.x, de.y, de.z), JPH::Vec3(ate.x - de.x, ate.y - de.y, ate.z - de.z)};
  JPH::RayCastResult hit;
  const JPH::SpecifiedObjectLayerFilter soEstatico(Layer::STATIC);
  return phys.sys.GetNarrowPhaseQuery().CastRay(ray, hit, {}, soEstatico) ? hit.mFraction : 1.f;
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
  if (distFixa > 0) dist = distFixa;
  cam.target = target;
  cam.position = {target.x + std::sin(yaw) * std::cos(pitch) * dist, target.y + std::sin(pitch) * dist, target.z + std::cos(yaw) * std::cos(pitch) * dist};
  if (const float f = livre(phys, target, cam.position); f < 1.f) { // não atravessa parede: para 30 cm antes
    const float k = std::max(0.08f, f - 0.3f / std::max(dist, 0.5f));
    cam.position = {target.x + (cam.position.x - target.x) * k, target.y + (cam.position.y - target.y) * k, target.z + (cam.position.z - target.z) * k};
  }
  if (altura) { const float g = altura(ud, cam.position.x, cam.position.z) + 0.5f; if (cam.position.y < g) cam.position.y = g; } // não entra no morro
}
