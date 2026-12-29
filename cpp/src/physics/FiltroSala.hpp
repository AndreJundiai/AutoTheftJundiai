#pragma once
#include "physics/Physics.hpp"
#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Body/BodyFilter.h>
/**
 * SALA NO LUGAR REAL: a igreja (e as outras que vierem) fica atrás da parede do prédio do mapa, no nível da rua. As duas paredes ocupam o mesmo
 * lugar, então cada uma vale numa hora: na RUA, só o mapa; na frente da PORTA, o chão da rua e a sala (a parede da sala tem o vão, a do prédio não);
 * DENTRO, só a sala. Vale para o jogador e para a câmera. Os outros corpos nunca veem a camada SALA.
 */
struct FiltroSala final : JPH::ObjectLayerFilter, JPH::BodyFilter {
  enum Onde : unsigned char { RUA, PORTA, DENTRO };
  static constexpr JPH::uint64 PREDIO = 1; // UserData dos prédios do mapa (Streamer)
  Onde onde = RUA; bool soFixo = false;    // soFixo: a câmera ignora o que se move
  bool ShouldCollide(JPH::ObjectLayer l) const override {
    if (l == Layer::SALA) return onde != RUA;
    return onde != DENTRO && (l == Layer::STATIC || (!soFixo && (l == Layer::MOVING || l == Layer::OBJETO)));
  }
  bool ShouldCollideLocked(const JPH::Body &b) const override { return onde != PORTA || b.GetUserData() != PREDIO; }
};
