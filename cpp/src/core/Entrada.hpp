#pragma once
#include "raylib.h"
/** ENTRADA de um quadro (teclado, toque ou roteiro de teste): o resto do jogo não sabe de onde veio. */
struct FrameInput { float fwd = 0, side = 0; bool run = false, pressE = false, handbrake = false, pular = false, deCostas = false, camera = false, agachar = false, golpe = false; float lookYaw = 0, lookPitch = 0; };

/** Teclado e mouse do PC: WASD/setas, Shift corre, E/F entra e sai, Espaço freio (a pé: pula), C agacha, X soco, mouse gira a câmera. */
inline FrameInput keyboardInput() {
  FrameInput in;
  in.fwd = float(IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) - float(IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN));
  in.side = float(IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) - float(IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT));
  in.run = IsKeyDown(KEY_LEFT_SHIFT);
  in.pressE = IsKeyPressed(KEY_E) || IsKeyPressed(KEY_F);
  in.handbrake = IsKeyDown(KEY_SPACE); in.pular = IsKeyPressed(KEY_SPACE);
  in.deCostas = IsKeyDown(KEY_LEFT_CONTROL) && in.fwd < 0;
  in.camera = IsKeyPressed(KEY_V); // troca a câmera do carro (perto, longe, cabine)
  in.agachar = IsKeyPressed(KEY_C); in.golpe = IsKeyPressed(KEY_X);
  const Vector2 md = GetMouseDelta();
  in.lookYaw = -md.x * 0.0035f; in.lookPitch = md.y * 0.0025f;
  return in;
}
