#pragma once
#include "raylib.h"
#include "core/Entrada.hpp"
/**
 * Controles de TOQUE no estilo do jogo JS no celular (src/ui/TouchControls.js + hud.css, "pointer: coarse"):
 *  - joystick FLUTUANTE: nasce onde o dedo encosta na área da esquerda (42% × 62% de baixo); raio 55;
 *  - arrastar o dedo no resto da tela gira a câmera;
 *  - botões redondos à direita (grade como a do JS): E grande; FREIO e BUZINA só dirigindo; TÁXI; GUIA abaixo do minimapa.
 * As posições ficam num lugar só (BotoesToque) para o desenho e o toque baterem. Medidas no espaço lógico (uiW × uiH).
 */
struct Toque {
  bool on = false; float jx = 0, jy = 0; bool e = false, t = false, freio = false, g = false, buzina = false;
  int stickId = -1; Vector2 stickO{};        // dedo do joystick e onde encostou
  int camId = -1; Vector2 camAntes{};        // dedo que gira a câmera
  bool dirigindo = false;                    // muda os botões (freio e buzina só no carro)
};
/** Onde fica cada botão (o desenho e o toque usam o mesmo lugar). */
struct BotoesToque { Vector2 e, freio, buzina, taxi, guia; float rE, rM, rT; };

namespace ToqueUi {
BotoesToque botoes();
/** Lê os dedos na tela e preenche a entrada do quadro (joystick, câmera, botões). */
void ler(Toque &tq, FrameInput &in);
/** Desenha joystick e botões (`soGuia`: só o botão que fecha o Guia). */
void desenhar(const Toque &tq, const Font &fb, bool soGuia);
}
