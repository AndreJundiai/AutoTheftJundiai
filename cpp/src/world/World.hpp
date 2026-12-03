#pragma once
#include "raylib.h"
#include "physics/Physics.hpp"

/**
 * Cidade de teste da fase 1: chão + grade de quarteirões com prédios. Todos os prédios ficam numa
 * malha só (1 draw call) e cada um vira uma caixa estática no Jolt. Na fase 2 isto passa a ser gerado
 * em blocos a partir do mapa real (Overture/OSM), em threads, com o mesmo formato de malha mesclada.
 */
class World {
public:
  void build(Physics &phys, int blocks = 8, float blockSize = 60.f, float street = 14.f);
  void draw() const;
  void unload();
  float half = 0; // metade do tamanho da cidade (m)
private:
  Model buildings{}, ground{};
  Texture2D groundTex{};
};
