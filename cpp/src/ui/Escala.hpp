#pragma once
#include "raylib.h"
#include "platform/Plataforma.hpp"
#include <cmath>
/**
 * ESCALA DA INTERFACE (resolução base fixa + escala proporcional): o HUD, o título e os controles de toque são
 * desenhados num espaço lógico (uiW × uiH) ampliado por gUi. No PC gUi = 1 (até 1080p); no celular a tela tem muitos pixels
 * (ex.: 2400×1080) e o espaço lógico tem ~400 de altura, como o HUD do jogo JS em px de CSS.
 */
namespace Ui {
inline float gUi = 1.f;
inline float uiW() { return float(GetScreenWidth()) / gUi; }
inline float uiH() { return float(GetScreenHeight()) / gUi; }
/** Celular: ~400 de altura lógica, mas nunca menos de 680 de largura (tablet 4:3: os botões não se encostam).
 *  PC: 1 até 1080 linhas; acima disso (1440p, 4K) cresce junto, senão as letras ficam minúsculas. */
inline float escala(float w, float h, bool celular) { return std::fmax(1.f, celular ? std::fmin(h / 400.f, w / 680.f) : std::fmin(h / 1080.f, w / 1280.f)); }
inline float escalaUi() { return escala(float(GetScreenWidth()), float(GetScreenHeight()), Plataforma::celular()); }
}
