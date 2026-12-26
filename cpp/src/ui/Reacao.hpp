#pragma once
#include "raylib.h"
#include "render/Hud.hpp"
#include <algorithm>
#include <cmath>
/**
 * REAÇÃO NA TELA ao que muda no jogador: dinheiro que entra ou sai (o valor do HUD corre até o novo e um "+ R$" sobe) e
 * dano (clarão vermelho nas bordas, conforme a pancada). Só compara com o quadro anterior: não muda dinheiro nem vida.
 */
struct Reacao {
  float mostrado = 0; // dinheiro escrito no HUD (corre até o de verdade)
  /** Todo quadro. Devolve o que acabou de entrar (> 0) ou sair (< 0): quem chama toca o som. */
  float update(float dt, float dinheiro, float vida) {
    if (!pronto) { pronto = true; mostrado = dinAntes = dinheiro; vidaAntes = vida; }
    const float dif = dinheiro - dinAntes, dano = vidaAntes - vida; dinAntes = dinheiro; vidaAntes = vida;
    if (std::fabs(dif) >= 0.01f) { valor = t > 0.9f && (dif > 0) == (valor > 0) ? valor + dif : dif; t = DURA; } // dois ganhos seguidos somam
    if (dano > 0.5f) clarao = std::max(clarao, std::min(1.f, 0.3f + dano / 45.f));
    t = std::max(0.f, t - dt); clarao = std::max(0.f, clarao - dt * 1.8f);
    mostrado += (dinheiro - mostrado) * std::min(1.f, dt * 7.f); if (std::fabs(dinheiro - mostrado) < 0.05f) mostrado = dinheiro;
    return std::fabs(dif) >= 0.01f ? dif : 0.f;
  }
  /** Dentro do BeginMode2D do HUD. `reduzido`: opção do menu, clarão bem fraco. */
  void desenhar(const Hud::Fontes &f, float W, float H, bool cel, bool reduzido) const {
    if (clarao > 0) {
      const Color c{200, 20, 16, static_cast<unsigned char>(clarao * (reduzido ? 45.f : 170.f))}, z{200, 20, 16, 0};
      const int w = int(W) + 1, h = int(H) + 1, bx = int(W * 0.13f), by = int(H * 0.17f);
      DrawRectangleGradientH(0, 0, bx, h, c, z); DrawRectangleGradientH(w - bx, 0, bx, h, z, c);
      DrawRectangleGradientV(0, 0, w, by, c, z); DrawRectangleGradientV(0, h - by, w, by, z, c);
    }
    if (t > 0) {
      const char *s = TextFormat("%s %s", valor > 0 ? "+" : "-", Hud::reais(std::fabs(valor)));
      const float tm = cel ? 17.f : 22.f, u = 1.f - t / DURA, x = W - (cel ? 150.f : 200.f) - Hud::largura(f.bold, s, tm), y = (cel ? 60.f : 74.f) - 16.f * (1.f - (1.f - u) * (1.f - u));
      const auto al = static_cast<unsigned char>(255.f * std::min(1.f, t * 2.5f));
      Hud::texto(f.bold, s, x, y, tm, valor > 0 ? Color{132, 232, 108, al} : Color{255, 122, 104, al});
    }
  }
private:
  static constexpr float DURA = 2.f;
  bool pronto = false; float dinAntes = 0, vidaAntes = 0, valor = 0, t = 0, clarao = 0;
};
