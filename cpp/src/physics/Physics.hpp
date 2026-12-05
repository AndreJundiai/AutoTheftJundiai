#pragma once
#include <Jolt/Jolt.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayerInterfaceTable.h>
#include <Jolt/Physics/Collision/BroadPhase/ObjectVsBroadPhaseLayerFilterTable.h>
#include <Jolt/Physics/Collision/ObjectLayerPairFilterTable.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <memory>

// Camadas de colisão: estático (chão, prédios) e móvel (carro, personagem).
namespace Layer { constexpr JPH::ObjectLayer STATIC = 0, MOVING = 1, COUNT = 2; }

/**
 * Mundo físico (Jolt). Tudo que aloca é criado aqui, ANTES do loop: alocador temporário de 16 MB
 * pré-reservado (o passo da física usa só ele), pool de threads para o passo multithread.
 */
class Physics {
public:
  Physics();
  ~Physics();
  JPH::PhysicsSystem sys;
  JPH::BodyInterface &bodies() { return sys.GetBodyInterface(); }
  JPH::TempAllocator &temp() { return *tempAlloc; }
  /** Caixa estática (prédio, muro). Só na montagem do mundo, nunca no loop. */
  JPH::BodyID addStaticBox(JPH::Vec3 halfExtent, JPH::RVec3 center);
  /** Caixa estática girada `yaw` rad em torno de Y (prédio modelado, ex.: Dom Olívio). */
  JPH::BodyID addStaticBox(JPH::Vec3 halfExtent, JPH::RVec3 center, float yaw);
  /** Avança a física dt segundos (com 2 sub-passos de colisão: carro estável a 120 Hz efetivos). */
  void step(float dt);
private:
  std::unique_ptr<JPH::TempAllocatorImpl> tempAlloc;
  std::unique_ptr<JPH::JobSystemThreadPool> jobs;
  std::unique_ptr<JPH::BroadPhaseLayerInterfaceTable> bpLayers;
  std::unique_ptr<JPH::ObjectLayerPairFilterTable> pairFilter;
  std::unique_ptr<JPH::ObjectVsBroadPhaseLayerFilterTable> objVsBp;
};
