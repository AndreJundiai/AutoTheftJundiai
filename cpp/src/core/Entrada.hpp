#pragma once
#include "raylib.h"
/** ENTRADA de um quadro (teclado, toque ou roteiro de teste): o resto do jogo não sabe de onde veio. */
struct FrameInput { float fwd = 0, side = 0; bool run = false, pressE = false, handbrake = false, pular = false, deCostas = false, camera = false, agachar = false, golpe = false, empurrar = false, chutar = false; float lookYaw = 0, lookPitch = 0; };

/** Um aperto nos menus, de teclado ou controle: `passo` = +1 desce, −1 sobe. */
struct ComandoMenu { int passo = 0; bool ok = false, voltar = false; };

/** Teclado e mouse do PC: WASD/setas, Shift corre, E/F entra e sai, Espaço freio (a pé: pula), C agacha, X soco (repetindo: combo), Z chute, Q empurrão, mouse gira a câmera. */
inline FrameInput keyboardInput() {
  FrameInput in;
  in.fwd = float(IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) - float(IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN));
  in.side = float(IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) - float(IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT));
  in.run = IsKeyDown(KEY_LEFT_SHIFT);
  in.pressE = IsKeyPressed(KEY_E) || IsKeyPressed(KEY_F);
  in.handbrake = IsKeyDown(KEY_SPACE); in.pular = IsKeyPressed(KEY_SPACE);
  in.deCostas = IsKeyDown(KEY_LEFT_CONTROL) && in.fwd < 0;
  in.camera = IsKeyPressed(KEY_V); // troca a câmera do carro (perto, longe, cabine)
  in.agachar = IsKeyPressed(KEY_C); in.golpe = IsKeyPressed(KEY_X); in.chutar = IsKeyPressed(KEY_Z); in.empurrar = IsKeyPressed(KEY_Q);
  const Vector2 md = GetMouseDelta();
  in.lookYaw = -md.x * 0.0035f; in.lookPitch = md.y * 0.0025f;
  return in;
}
/** Teclado nos menus. */
inline ComandoMenu tecladoMenu() {
  return {int(IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) - int(IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)), IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE),
          IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P) || IsKeyPressed(KEY_BACK)};
}
