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

void CameraRig::olhar(float dYaw, float dPitch) { yaw += dYaw; pitch = Clamp(pitch + dPitch, 0.05f, 1.2f); }

void CameraRig::update(float dt, bool dirigindo, Vector3 alvo, Vector3 frenteCarro, float vCarro, bool mexeu, const Physics &phys,
                       float (*altura)(const void *, float, float), const void *ud) {
  ocioso = mexeu ? 0.f : ocioso + dt;
  Vector3 target = alvo;
  if (dirigindo) {
    target.y += 1.2f;
    if (ocioso > 1.f) { // volta sozinha para trás do carro
      const float want = std::atan2(-frenteCarro.x, -frenteCarro.z);
      float diff = want - yaw; while (diff > PI) diff -= 2 * PI; while (diff < -PI) diff += 2 * PI;
      yaw += diff * std::min(1.f, 2.5f * dt);
      pitch += (0.28f - pitch) * std::min(1.f, 2.f * dt);
    }
  } else { target.y += 1.55f; vCarro = 0; }
  const float wantD = dirigindo ? 8.f + vCarro * 0.08f : 4.2f;
  dist += (wantD - dist) * std::min(1.f, 3.f * dt);
  cam.fovy += (70.f + vCarro * 0.35f - cam.fovy) * std::min(1.f, 3.f * dt);
  if (distFixa > 0) dist = distFixa;
  cam.target = target;
  cam.position = {target.x + std::sin(yaw) * std::cos(pitch) * dist, target.y + std::sin(pitch) * dist, target.z + std::cos(yaw) * std::cos(pitch) * dist};
  { // não atravessa parede: raio do alvo até a câmera só contra o que é estático (prédios, muros, chão)
    const JPH::RRayCast ray{JPH::RVec3(target.x, target.y, target.z), JPH::Vec3(cam.position.x - target.x, cam.position.y - target.y, cam.position.z - target.z)};
    JPH::RayCastResult hit;
    const JPH::SpecifiedObjectLayerFilter soEstatico(Layer::STATIC);
    if (phys.sys.GetNarrowPhaseQuery().CastRay(ray, hit, {}, soEstatico)) {
      const float k = std::max(0.08f, hit.mFraction - 0.3f / std::max(dist, 0.5f)); // 30 cm antes da parede
      cam.position = {target.x + (cam.position.x - target.x) * k, target.y + (cam.position.y - target.y) * k, target.z + (cam.position.z - target.z) * k};
    }
  }
  if (altura) { const float g = altura(ud, cam.position.x, cam.position.z) + 0.5f; if (cam.position.y < g) cam.position.y = g; } // não entra no morro
}
