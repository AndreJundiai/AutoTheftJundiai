#pragma once
#include "raylib.h"
#include "platform/Plataforma.hpp"
#include <cmath>
/**
 * ESCALA DA INTERFACE (resolução base fixa + escala proporcional): o HUD, o título e os controles de toque são
 * desenhados num espaço lógico (uiW × uiH) ampliado por gUi. No PC gUi = 1; no celular a tela tem muitos pixels
 * (ex.: 2400×1080) e o espaço lógico tem ~400 de altura, como o HUD do jogo JS em px de CSS.
 */
namespace Ui {
inline float gUi = 1.f;
inline float uiW() { return float(GetScreenWidth()) / gUi; }
inline float uiH() { return float(GetScreenHeight()) / gUi; }
/** Celular: ~400 de altura lógica; PC: 1 (nada muda). */
inline float escalaUi() { return Plataforma::celular() ? std::fmax(1.f, float(GetScreenHeight()) / 400.f) : 1.f; }
}
