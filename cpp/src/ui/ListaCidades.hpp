#pragma once
#include "core/Controle.hpp"
#include "raylib.h"
#include "render/Hud.hpp"
#include <algorithm>
#include <cstdio>
/**
 * LISTA DE CIDADES do balcão de passagens: uma grade com todos os destinos e o preço de cada um (toque, mouse, setas + Enter e controle).
 * Quem abre lê a escolha em `entrada`. Só conta o toque que começou com a lista já aberta. Nada aloca por quadro.
 */
class ListaCidades {
public:
  static constexpr int MAX = 60, NADA = -1, FECHOU = -2;
  bool aberta = false;
  void abrir() { aberta = true; foco = -1; tocou = false; } void fechar() { aberta = false; }
  int entrada(Vector2 mouse, bool apertou, bool soltou, const ComandoMenu &c) {
    if (!aberta) return NADA;
    if (apertou) tocou = true;
    if (c.voltar || (soltou && tocou && CheckCollisionPointRec(mouse, voltar))) { fechar(); return FECHOU; }
    if (c.passo && n) foco = foco < 0 ? 0 : (foco + c.passo + n) % n;
    if (c.ok && foco >= 0) { fechar(); return foco; }
    if (soltou && tocou) { tocou = false; for (int i = 0; i < n; ++i) if (CheckCollisionPointRec(mouse, r[i])) { fechar(); return i; } }
    return NADA;
  }
  /** `nome(i)` e `preco(i)` (R$, 0 = grátis) de cada destino. */
  template <class Nome, class Preco> void desenhar(const Hud::Fontes &f, float W, float H, int quantas, const Nome &nome, const Preco &preco) {
    if (!aberta) return;
    n = std::min(quantas, MAX); const Color amarelo{255, 212, 0, 255};
    DrawRectangle(0, 0, int(W) + 1, int(H) + 1, Color{8, 12, 20, 244});
    const int col = W > H ? 6 : 3, lin = (n + col - 1) / col; const float mx = 0.03f * W, vao = 6, y0 = 58, w = (W - 2 * mx - vao * float(col - 1)) / float(col), h = std::min(54.f, (H - y0 - 50.f - vao * float(lin)) / float(lin));
    const bool gratis = n > 0 && preco(0) <= 0; Hud::textoCentro(f.bold, "PARA ONDE VOCÊ QUER VOAR?", W / 2, 12, 20, amarelo); Hud::textoCentro(f.reg, gratis ? "Primeira viagem GRÁTIS, ida e volta, para qualquer cidade" : "Preço da passagem de ida; a volta se compra no aeroporto de lá", W / 2, 36, 13, RAYWHITE);
    for (int i = 0; i < n; ++i) {
      r[i] = {mx + float(i % col) * (w + vao), y0 + float(i / col) * (h + vao), w, h}; const float t = w < 130 ? 12.f : 14.f, p = preco(i), y = r[i].y + h / 2;
      DrawRectangleRounded(r[i], 0.25f, 6, i == foco ? Color{34, 116, 82, 255} : Color{48, 60, 82, 255});
      if (p <= 0) { Hud::textoCentro(f.bold, nome(i), r[i].x + w / 2, y - t * 0.55f, t, RAYWHITE); continue; }
      char b[24]; std::snprintf(b, sizeof b, "R$ %.0f", double(p)); Hud::textoCentro(f.bold, nome(i), r[i].x + w / 2, y - t * 1.05f, t, RAYWHITE); Hud::textoCentro(f.reg, b, r[i].x + w / 2, y + t * 0.1f, t * 0.86f, amarelo);
    }
    voltar = {W / 2 - 60, H - 42, 120, 34}; DrawRectangleRounded(voltar, 0.3f, 6, RAYWHITE); Hud::textoCentro(f.bold, "VOLTAR", W / 2, voltar.y + 9, 15, Color{17, 17, 17, 255});
  }
private:
  Rectangle r[MAX]{}, voltar{}; int n = 0, foco = -1; bool tocou = false;
};
