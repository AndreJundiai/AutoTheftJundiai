#pragma once
#include "physics/Physics.hpp"
#include "raylib.h"
#include <Jolt/Physics/Collision/ContactListener.h>
#include <atomic>
#include <mutex>
/**
 * RASPÃO: ouve os contatos do Jolt (threads da física) e guarda o ponto em que o veículo vigiado mais desliza contra uma coisa
 * em pé (parede, muro, poste, outro carro). O laço lê uma vez por quadro: faíscas, chiado de lata e risco na pintura.
 */
class Raspao final : public JPH::ContactListener {
public:
  JPH::BodyID vigiado; // só muda entre passos
  void OnContactAdded(const JPH::Body &a, const JPH::Body &b, const JPH::ContactManifold &m, JPH::ContactSettings &) override { ver(a, b, m); }
  void OnContactPersisted(const JPH::Body &a, const JPH::Body &b, const JPH::ContactManifold &m, JPH::ContactSettings &) override { ver(a, b, m); }
  /** Raspão desde a última leitura: ponto, sentido e m/s; false = nenhum. */
  bool tirar(Vector3 &p, Vector3 &v, float &vel) { if (!tem.exchange(false)) return false; const std::lock_guard<std::mutex> l(m); p = ponto; v = sentido; vel = maior; maior = 0; return true; }
private:
  void ver(const JPH::Body &a, const JPH::Body &b, const JPH::ContactManifold &c) {
    if (vigiado.IsInvalid() || (a.GetID() != vigiado && b.GetID() != vigiado) || std::abs(c.mWorldSpaceNormal.GetY()) > 0.6f) return;
    const JPH::RVec3 p = c.GetWorldSpaceContactPointOn1(0);
    JPH::Vec3 v = a.GetPointVelocity(p) - b.GetPointVelocity(p); if (b.GetID() == vigiado) v = -v;
    v -= c.mWorldSpaceNormal * v.Dot(c.mWorldSpaceNormal);
    const float s = v.Length(); if (s < 3.f) return;
    const std::lock_guard<std::mutex> l(m);
    if (s > maior) { maior = s; ponto = {float(p.GetX()), float(p.GetY()), float(p.GetZ())}; sentido = {v.GetX() / s, v.GetY() / s, v.GetZ() / s}; }
    tem = true;
  }
  std::mutex m; std::atomic<bool> tem{false};
  Vector3 ponto{}, sentido{}; float maior = 0;
};
