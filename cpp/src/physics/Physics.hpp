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
// SOLTO: corpo que só bate no que está parado (pessoa arremessada, ai/Corpos). OBJETO: coisas da rua (world/Objetos): poste, árvore, placa.
namespace Layer { constexpr JPH::ObjectLayer STATIC = 0, MOVING = 1, SOLTO = 2, OBJETO = 3, SALA = 4 /* ambiente no lugar real: só o jogador e a câmera (FiltroSala) */, COUNT = 5; }

/** Atrito do chão (asfalto, calçada, terra) com o pneu. O padrão do Jolt é 0,2: sabão. O mapa, a cidade de teste e --teste-fisica usam este mesmo. */
inline constexpr float ATRITO_CHAO = 0.9f;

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
  JPH::BodyID addStaticBox(JPH::Vec3 halfExtent, JPH::RVec3 center, bool chao = false);
  /** Caixa estática girada `yaw` rad em torno de Y (prédio modelado, ex.: Empório da Resenha). */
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
