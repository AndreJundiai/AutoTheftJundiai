#pragma once
#include <algorithm>
#include <cmath>
/**
 * Caixa deitada no chão (vista de cima): centro, frente unitária e meias medidas. Serve para saber, ANTES do passo da
 * física, o que um carro vai tocar — o que está preso (placa, carro da faixa) é solto a tempo de o Jolt empurrar de verdade.
 */
struct Caixa2D {
  float x = 0, z = 0, fx = 0, fz = 1, hw = 0, hl = 0;
  /** Folga entre as duas caixas pelo teorema dos eixos separadores (negativa = sobrepostas; exata só para o teste de contato). */
  static float folga(const Caixa2D &a, const Caixa2D &b) {
    const float dx = b.x - a.x, dz = b.z - a.z; float maior = -1e9f;
    const auto eixo = [&](float ex, float ez) {
      const auto meia = [&](const Caixa2D &c) { return c.hl * std::fabs(c.fx * ex + c.fz * ez) + c.hw * std::fabs(c.fz * ex - c.fx * ez); };
      maior = std::max(maior, std::fabs(dx * ex + dz * ez) - meia(a) - meia(b));
    };
    eixo(a.fx, a.fz); eixo(a.fz, -a.fx); eixo(b.fx, b.fz); eixo(b.fz, -b.fx);
    return maior;
  }
};
/** Quem pode bater nas coisas neste passo: a caixa e a velocidade (m/s) do veículo. */
struct Batedor { Caixa2D c; float vx = 0, vz = 0; bool jogador = false; };
