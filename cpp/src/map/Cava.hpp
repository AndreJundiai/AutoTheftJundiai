#pragma once
#include <algorithm>
#include <cmath>
/**
 * TERRENO DA PEDREIRA (lugar fictício). O ponto é escolhido na máquina do jogador, a partir do mapa carregado na hora: um campo vazio, longe
 * das casas e das ruas (ChunkBuilder::acharPedreira). O relevo afunda no miolo do terreno e quem aparece ali é o volume de rocha de world/Rocha.
 */
struct Cava {
  static constexpr float LADO = 96.f, MEIO = LADO * 0.5f; // m
  static constexpr float FUNDO = 4.5f;                    // m do piso até a base do volume (o relevo afundado fica ali, embaixo de tudo)
  static constexpr float BEIRA = 12.f;                    // m da divisa para dentro onde a rocha não quebra: esconde a emenda com o relevo
  bool ok = false;
  float x = 0, z = 0, piso = 0; // centro e altura do piso da pedreira
  float ex = 1, ez = 0;         // para que lado fica a entrada (um dos quatro lados)
  /** Metros da divisa para dentro (negativo = fora). */
  float dentro(float px, float pz) const { return MEIO - std::max(std::fabs(px - x), std::fabs(pz - z)); }
  /** Altura do relevo com o miolo afundado; `h` = altura natural. */
  float altura(float px, float pz, float h) const {
    const float d = dentro(px, pz); if (d <= 5.f) return h;
    const float k = std::min(1.f, (d - 5.f) / 6.f), s = k * k * (3 - 2 * k), base = piso - FUNDO;
    return h + (std::min(h, base) - h) * s;
  }
};
