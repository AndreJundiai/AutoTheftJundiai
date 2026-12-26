#pragma once
#include "map/Projection.hpp"
#include "raylib.h"
#include <vector>
/**
 * AERÓDROMO DO MAPA: pista, faixas de táxi e pátios que existem de verdade perto de um ponto, lidos em tempo de execução do Overture Maps
 * (tema base, camada infrastructure). Nada de coordenadas no código. Chamar só em thread de fundo (baixa e decodifica).
 */
struct Aerodromo {
  struct Linha { std::vector<Vector2> p; };
  bool ok = false; Vector2 a{}, b{};      // cabeceiras da pista mais comprida (x, z em metros locais)
  std::vector<Linha> taxis; std::vector<Linha> patios; // eixo das faixas · contorno dos pátios
  float comprimento() const;
  /** Procura num quadrado de `raio` metros em volta de (x, z). */
  bool procurar(const Projection &proj, float x, float z, float raio);
};
