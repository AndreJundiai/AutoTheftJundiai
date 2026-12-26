#pragma once
#include "raylib.h"
#include "core/Entrada.hpp"
#include <cmath>
/**
 * CONTROLE (gamepad de Xbox, PlayStation ou genérico; USB ou Bluetooth) somado ao teclado e ao toque: quem mexer por
 * último manda, sem escolher nada em menu. Só o primeiro controle ligado é lido.
 *
 *   A pé                                   Dirigindo
 *   direcional esq.  andar (leve/fundo)    direcional esq.  volante
 *   gatilho dir. / L3  correr              gatilhos         acelerar (dir.) e frear/ré (esq.)
 *   A  pular   B  abaixar   X  soco        A  freio de mão   B  buzina   R3  câmera
 *   Y  entrar, sair, falar e comprar       Y  sair
 *   LB  Guia   RB  táxi   START  pausa     cruz esq./dir.  opções 1 e 2 · cruz cima  celular
 */
namespace Controle {
/** Ajustes (dados): zona morta dos direcionais e velocidade da câmera em rad/s com o direcional todo para o lado. */
struct Ajuste { float zona = 0.16f, gatilho = 0.06f, giroX = 2.9f, giroY = 1.9f; };
inline constexpr Ajuste AJUSTE{};
/** O que não é movimento: vai para o laço junto com as teclas. */
struct Extra { bool taxi = false, guia = false, pausa = false, buzina = false, celular = false; int opcao = 0; };

/** Zona morta redonda, reescalada: fora dela a saída vai de 0 a 1 sem salto. Devolve a deflexão (0..1). */
inline float direcional(float &x, float &y, float zona) {
  const float d = std::sqrt(x * x + y * y);
  if (d <= zona) { x = y = 0; return 0; }
  const float m = std::fmin(1.f, (d - zona) / (0.96f - zona)); // 0,96: controle gasto não chega a 1
  x *= m / d; y *= m / d; return m;
}
/** Gatilho em 0..1 (o raylib dá −1 solto; um controle recém-ligado pode dar 0 até o primeiro toque). */
inline float gatilho(float v) { const float k = (v + 1.f) * 0.5f; return k <= AJUSTE.gatilho ? 0.f : std::fmin(1.f, (k - AJUSTE.gatilho) / (1.f - AJUSTE.gatilho)); }

inline int ligado() { for (int g = 0; g < 4; ++g) if (IsGamepadAvailable(g)) return g; return -1; }

inline Extra ler(FrameInput &in, bool dirigindo, float dt) {
  Extra ex; const int g = ligado();
  if (g < 0) return ex;
  const auto apertou = [g](int b) { return IsGamepadButtonPressed(g, b); };
  const auto segura = [g](int b) { return IsGamepadButtonDown(g, b); };
  float lx = GetGamepadAxisMovement(g, GAMEPAD_AXIS_LEFT_X), ly = GetGamepadAxisMovement(g, GAMEPAD_AXIS_LEFT_Y);
  float rx = GetGamepadAxisMovement(g, GAMEPAD_AXIS_RIGHT_X), ry = GetGamepadAxisMovement(g, GAMEPAD_AXIS_RIGHT_Y);
  // gatilho sem eixo (controles simples): o botão vale tudo. Um eixo que nunca foi visto solto (−1) ainda não conta
  static bool visto[2] = {false, false}; float gat[2] = {GetGamepadAxisMovement(g, GAMEPAD_AXIS_LEFT_TRIGGER), GetGamepadAxisMovement(g, GAMEPAD_AXIS_RIGHT_TRIGGER)};
  for (int k = 0; k < 2; ++k) {
    visto[k] = visto[k] || gat[k] < -0.9f; gat[k] = visto[k] ? gatilho(gat[k]) : 0.f;
    if (gat[k] == 0.f && segura(k ? GAMEPAD_BUTTON_RIGHT_TRIGGER_2 : GAMEPAD_BUTTON_LEFT_TRIGGER_2)) gat[k] = 1.f;
  }
  direcional(lx, ly, AJUSTE.zona);
  if (const float m = direcional(rx, ry, AJUSTE.zona); m > 0) { in.lookYaw -= rx * m * AJUSTE.giroX * dt; in.lookPitch += ry * m * AJUSTE.giroY * dt; } // × m: fino perto do centro
  if (dirigindo) {
    if (lx != 0) in.side = lx * std::sqrt(std::fabs(lx));
    if (gat[0] > 0 || gat[1] > 0) in.fwd = gat[1] - gat[0];
    in.handbrake = in.handbrake || segura(GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
    ex.buzina = segura(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
    in.camera = in.camera || apertou(GAMEPAD_BUTTON_RIGHT_THUMB);
  } else {
    if (lx != 0 || ly != 0) { in.side = lx; in.fwd = -ly; }
    in.run = in.run || gat[1] > 0.4f || segura(GAMEPAD_BUTTON_LEFT_THUMB);
    in.pular = in.pular || apertou(GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
    in.agachar = in.agachar || apertou(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
    in.golpe = in.golpe || apertou(GAMEPAD_BUTTON_RIGHT_FACE_LEFT);
  }
  in.pressE = in.pressE || apertou(GAMEPAD_BUTTON_RIGHT_FACE_UP);
  ex.taxi = apertou(GAMEPAD_BUTTON_RIGHT_TRIGGER_1); ex.guia = apertou(GAMEPAD_BUTTON_LEFT_TRIGGER_1);
  ex.celular = apertou(GAMEPAD_BUTTON_LEFT_FACE_UP);
  ex.pausa = apertou(GAMEPAD_BUTTON_MIDDLE_RIGHT);
  ex.opcao = apertou(GAMEPAD_BUTTON_LEFT_FACE_LEFT) ? 1 : apertou(GAMEPAD_BUTTON_LEFT_FACE_RIGHT) ? 2 : 0;
  return ex;
}

/** Menus, somado ao teclado: cruz para cima/baixo, A escolhe, B volta (START também fecha a pausa). */
inline ComandoMenu menu() {
  const int g = ligado();
  ComandoMenu c = tecladoMenu();
  if (g < 0) return c;
  const ComandoMenu k = {int(IsGamepadButtonPressed(g, GAMEPAD_BUTTON_LEFT_FACE_DOWN)) - int(IsGamepadButtonPressed(g, GAMEPAD_BUTTON_LEFT_FACE_UP)), IsGamepadButtonPressed(g, GAMEPAD_BUTTON_RIGHT_FACE_DOWN),
          IsGamepadButtonPressed(g, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT) || IsGamepadButtonPressed(g, GAMEPAD_BUTTON_MIDDLE_RIGHT)};
  c.passo += k.passo; c.ok = c.ok || k.ok; c.voltar = c.voltar || k.voltar;
  return c;
}
/** Lista do Guia, aberta com o jogo andando: setas ou cruz e Enter ou A (WASD continua movendo o jogador). */
inline ComandoMenu menuCruz() {
  const int g = ligado(); ComandoMenu c;
  c.passo = int(IsKeyPressed(KEY_DOWN)) - int(IsKeyPressed(KEY_UP)); c.ok = IsKeyPressed(KEY_ENTER);
  if (g >= 0) { c.passo += int(IsGamepadButtonPressed(g, GAMEPAD_BUTTON_LEFT_FACE_DOWN)) - int(IsGamepadButtonPressed(g, GAMEPAD_BUTTON_LEFT_FACE_UP)); c.ok = c.ok || IsGamepadButtonPressed(g, GAMEPAD_BUTTON_RIGHT_FACE_DOWN); }
  return c;
}
}
