#pragma once
#include "raylib.h"
#include "core/Entrada.hpp"
#include "render/Hud.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
/**
 * MENU DE PAUSA: por cima do último quadro da cena, escurecido. O jogo fica parado (física, relógio, missões) e o que
 * se escolhe aqui vale na hora. Só desenha e devolve a escolha; quem aplica é o laço do jogo. Nada aloca por quadro.
 * Medidas no espaço lógico do HUD (ver ui/Escala.hpp).
 */
namespace Pausa {
enum class Acao { NADA, CONTINUAR, DESTRAVAR, DIARIO, QUALIDADE, COMPARAR, SOM, EFEITOS, DIFICULDADE, SAIR };
struct Estado { bool nova = true /* a tecla que abriu ainda conta como apertada no 1º quadro */, aberta = false; int foco = 0, apertado = -1; };
/** Um quadro do menu. `podeSair` = falso no navegador (quem fecha é a aba). `ajuda` = linha de baixo (controles). */
inline Acao quadro(Estado &e, const Hud::Fontes &f, float W, float H, float esc, ComandoMenu c, const char *qualidade, const char *som, const char *efeitos, const char *dificuldade, bool podeSair, const char *ajuda) {
  const int n = podeSair ? 9 : 8;
  const Acao acoes[9] = {Acao::CONTINUAR, Acao::DESTRAVAR, Acao::DIARIO, Acao::QUALIDADE, Acao::COMPARAR, Acao::SOM, Acao::EFEITOS, Acao::DIFICULDADE, Acao::SAIR};
  char rot[9][48]; std::snprintf(rot[0], 48, "CONTINUAR"); std::snprintf(rot[1], 48, "DESTRAVAR: ESTOU PRESO"); std::snprintf(rot[2], 48, "DIÁRIO"); std::snprintf(rot[3], 48, "GRÁFICOS: %s", qualidade); std::snprintf(rot[4], 48, "COMPARAR EFEITOS"); std::snprintf(rot[5], 48, "SOM: %s", som); std::snprintf(rot[6], 48, "TREMOR E CLARÃO: %s", efeitos); std::snprintf(rot[7], 48, "DIFICULDADE: %s", dificuldade); std::snprintf(rot[8], 48, "SALVAR E SAIR");
  const float w = std::fmin(330.f, W * 0.8f), passo = std::fmin(55.f, (H - 104.f) / float(n)), h = passo * 0.8f, gap = passo - h, y0 = H * 0.5f - (float(n) * (h + gap)) * 0.5f + 12.f, x = (W - w) * 0.5f;
  DrawRectangle(0, 0, int(W) + 1, int(H) + 1, Color{8, 10, 20, 176});
  Hud::textoCentro(f.bold, "PAUSA", W * 0.5f, y0 - 56.f, 34, Color{255, 212, 0, 255});
  if (e.nova) { e.nova = false; c = {}; }
  e.foco = std::clamp(e.foco, 0, n - 1);
  if (c.passo) e.foco = (e.foco + c.passo + n) % n;
  const Vector2 m{GetMousePosition().x / esc, GetMousePosition().y / esc}, dm = GetMouseDelta();
  int escolhido = c.ok ? e.foco : -1;
  for (int i = 0; i < n; ++i) {
    const Rectangle r{x, y0 + float(i) * (h + gap), w, h};
    const bool em = CheckCollisionPointRec(m, r);
    if (em && (dm.x != 0 || dm.y != 0 || IsMouseButtonPressed(MOUSE_BUTTON_LEFT))) e.foco = i;
    if (em && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) e.apertado = i;
    if (em && IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && e.apertado == i) escolhido = i;
    const bool sel = e.foco == i;
    DrawRectangleRounded(r, 0.28f, 8, sel ? Color{255, 212, 0, 255} : Color{0, 0, 0, 150});
    DrawRectangleRoundedLinesEx(r, 0.28f, 8, 2.f, Color{255, 255, 255, 85});
    Hud::texto(f.bold, rot[i], W * 0.5f - Hud::largura(f.bold, rot[i], 18) * 0.5f, r.y + (h - 20.f) * 0.5f, 18, sel ? Color{17, 17, 17, 255} : RAYWHITE, !sel);
  }
  if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) e.apertado = -1;
  if (ajuda) Hud::textoCentro(f.reg, ajuda, W * 0.5f, H - 26.f, 12, Color{255, 255, 255, 190});
  if (c.voltar) return Acao::CONTINUAR;
  return escolhido >= 0 ? acoes[escolhido] : Acao::NADA;
}
}
