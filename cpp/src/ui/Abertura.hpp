#pragma once
#include "ui/Titulo.hpp"
/**
 * ABERTURA feita em código (sem vídeo): o estúdio assina, a cidade aparece no pôr do sol e o nome do jogo cai no lugar.
 * Dura 6,5 s, e toque, clique, Enter, Espaço ou Esc pulam. Usa o céu e o letreiro da tela de título: um desenho só para os dois.
 */
struct Abertura {
  static constexpr float ASSINA = 2.4f, FIM = 6.5f;
  float t = 0;
  /** Um quadro dentro de BeginDrawing/BeginMode2D. Falso = acabou ou pularam. */
  bool quadro(Titulo::Estado &e, const Hud::Fontes &f, float W, float H, float dt) {
    using namespace Titulo;
    t += dt; const ComandoMenu c = Controle::menu();
    if (t < ASSINA) {
      const unsigned char a = (unsigned char)(255.f * lim(std::fmin(t / 0.5f, (ASSINA - t) / 0.4f), 0, 1)); const float tam = lim(0.05f * W, 24, 54);
      DrawRectangle(0, 0, int(W) + 1, int(H) + 1, hex(0x0b0d12));
      Hud::textoCentro(f.bold, "ANDREZÃO GAMES", W * 0.5f, H * 0.5f - tam * 0.8f, tam, Color{255, 212, 0, a}); Hud::textoCentro(f.reg, "apresenta", W * 0.5f, H * 0.5f + tam * 0.4f, tam * 0.45f, Color{255, 255, 255, a});
    } else {
      const float k = t - ASSINA, w = std::fmin(W * 0.62f, H * 1.1f), q = lim(k / 0.55f, 0, 1), volta = 1.f - q; // o letreiro cai, passa um pouco e assenta
      e.t += dt; fundo(e, W, H); logo(f, (W - w) * 0.5f, H * 0.16f - volta * volta * H * 0.7f + std::sin(q * 3.14159f) * H * 0.03f, w);
      if (k < 0.5f) DrawRectangle(0, 0, int(W) + 1, int(H) + 1, hex(0x0b0d12, (unsigned char)(255.f * (1.f - k * 2.f))));
    }
    Hud::textoCentro(f.reg, "toque para pular", W * 0.5f, H - 0.04f * H - 14, 13, Color{255, 255, 255, 128});
    return t < FIM && !(t > 0.4f && (c.ok || c.voltar || IsMouseButtonReleased(MOUSE_BUTTON_LEFT)));
  }
};
