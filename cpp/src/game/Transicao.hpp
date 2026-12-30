#pragma once
#include "raylib.h"
#include "render/Hud.hpp"
#include <algorithm>
#include <cstdio>
/**
 * TRANSIÇÃO: a tela escurece, o jogador é levado a outro lugar (delegacia, hospital, casa, aeroporto) e clareia quando o mapa de lá está pronto.
 * Uma só para o jogo todo. Nunca trava: se o lugar não ficar pronto em LIMITE segundos, clareia assim mesmo.
 *   if (tr.update(dt, pronto)) { ...é a hora de trocar tudo de lugar (tela preta)... }
 */
struct Transicao {
  enum Motivo : int { NADA, DELEGACIA, HOSPITAL, VIAGEM, PORTA, SONO, PRISAO, CORRIDA };
  enum Fase : int { PARADA, ESCURECE, ESPERA, CLAREIA };
  static constexpr float LIMITE = 25.f; float limite = LIMITE; // quem leva para mais longe pode esperar mais (vale até a tela clarear)
  Motivo motivo = NADA; Fase fase = PARADA; float preto = 0, t = 0, minimo = 1.6f, vel = 1.3f; char titulo[56] = "", texto[220] = "";
  float x = 0, z = 0; int tipo = -1; bool posto = false; // para onde (tipo de interior, -1 = ao ar livre) e se o jogador já foi colocado lá
  bool ativa() const { return fase != PARADA; }
  void iniciar(Motivo m, const char *tit, float escurecer, float ficar) { if (ativa()) return; motivo = m; fase = ESCURECE; t = 0; vel = 1.f / std::max(0.1f, escurecer); minimo = ficar; posto = false; limite = LIMITE; std::snprintf(titulo, sizeof titulo, "%s", tit); texto[0] = 0; }
  bool update(float dt, bool pronto) {
    if (fase == ESCURECE && (preto = std::min(1.f, preto + dt * vel)) >= 1.f) { fase = ESPERA; t = 0; return true; }
    if (fase == ESPERA && (t += dt) > minimo && (pronto || t > limite)) fase = CLAREIA;
    if (fase == CLAREIA && (preto -= dt * 1.4f) <= 0) { preto = 0; fase = PARADA; motivo = NADA; }
    return false;
  }
  void desenhar(const Hud::Fontes &f, float W, float H) const {
    if (preto <= 0) return;
    DrawRectangleRec({-2, -2, W + 4, H + 4}, Color{6, 7, 10, (unsigned char)(255.f * preto)});
    if (preto < 0.9f) return;
    Hud::texto(f.bold, titulo, W * 0.5f - Hud::largura(f.bold, titulo, 28) * 0.5f, H * 0.38f, 28, WHITE, false);
    const char *p = texto; float y = H * 0.38f + 44.f; // uma linha por '\n'
    while (*p) { char l[120]; int n = 0; while (*p && *p != '\n' && n < 119) l[n++] = *p++; l[n] = 0; if (*p == '\n') ++p; Hud::texto(f.reg, l, W * 0.5f - Hud::largura(f.reg, l, 17) * 0.5f, y, 17, Color{214, 220, 228, 255}, false); y += 25.f; }
  }
};
