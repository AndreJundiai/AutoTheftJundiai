#pragma once
#include "raylib.h"
#include "render/Hud.hpp"
#include <algorithm>
#include <cstdio>
/**
 * PAINEL DE ESCOLHA: título, texto e botões grandes (toque, mouse, teclas 1..8, setas + Enter e controle). Um só para o jogo todo: hospital,
 * casa, TV, passagem, doação… Quem abre põe um número (`dono`) e lê a escolha em `entrada`. Buffers fixos: nada aloca.
 */
class Painel {
public:
  static constexpr int MAX = 12; static constexpr int FECHOU = -1, NADA = 0;
  int dono = 0;
  bool aberto() const { return dono != 0; }
  /** `fechavel`: tem o X (sem ele, é preciso escolher). */
  void abrir(int quem, const char *tit, const char *txt, bool fechavel = true) { dono = quem; n = 0; foco = -1; temX = fechavel; std::snprintf(titulo, sizeof titulo, "%s", tit); std::snprintf(texto, sizeof texto, "%s", txt); }
  /** Botão com o número que `entrada` devolve (> 0). Apagado: aparece, mas não aperta. */
  void botao(int id, const char *txt, bool ativo = true) { if (n < MAX) { op[n].id = id; op[n].ativo = ativo; std::snprintf(op[n].txt, sizeof op[n].txt, "%s", txt); ++n; } }
  void fechar() { dono = 0; n = 0; }
  int entrada(Vector2 mouse, bool clicou, int passo, bool ok, bool voltar) {
    if (!dono) return NADA;
    if (temX && (voltar || (clicou && CheckCollisionPointRec(mouse, rx)))) { fechar(); return FECHOU; }
    if (clicou) for (int k = 0; k < n; ++k) if (op[k].ativo && CheckCollisionPointRec(mouse, op[k].r)) return op[k].id;
    for (int k = 0; k < std::min(n, 9); ++k) if (op[k].ativo && IsKeyPressed(KEY_ONE + k)) return op[k].id;
    if (passo && n) foco = (foco < 0 ? (passo > 0 ? 0 : n - 1) : (foco + passo + n) % n);
    if (ok && foco >= 0 && foco < n && op[foco].ativo) return op[foco].id;
    return NADA;
  }
  void desenhar(const Hud::Fontes &f, float W, float H, bool celular) {
    if (!dono) return;
    const float e = celular ? 1.f : std::clamp(std::min(W / 900.f, H / 460.f), 1.f, 1.7f), w = std::min(W - 24.f, 430.f * e), hb = 48.f * e, vao = 7.f * e, col = n > 8 ? 3.f : n > 4 ? 2.f : 1.f, lb = (w - 28.f * e - (col - 1.f) * vao) / col;
    const float ht = Hud::quebrar(f.reg, texto, 0, 0, w - 28.f * e, 15.f * e, WHITE, false), linhas = float((n + int(col) - 1) / int(col)), h = 48.f * e + ht + 10.f * e + linhas * (hb + vao) + 8.f * e;
    const float x = (W - w) * 0.5f, y = std::max(6.f, (H - h) * 0.5f);
    DrawRectangleRounded({x, y, w, h}, 0.06f, 8, Color{16, 20, 28, 238}); DrawRectangleRoundedLinesEx({x, y, w, h}, 0.06f, 8, 1.5f, Color{255, 212, 0, 90});
    Hud::texto(f.bold, titulo, x + 14.f * e, y + 12.f * e, 21.f * e, Color{255, 212, 0, 255}, false);
    rx = {0, 0, 0, 0}; if (temX) { rx = {x + w - 48.f, y, 48, 48}; Hud::texto(f.bold, "×", x + w - 31.f, y + 6.f, 30, Color{220, 224, 230, 255}, false); }
    Hud::quebrar(f.reg, texto, x + 14.f * e, y + 44.f * e, w - 28.f * e, 15.f * e, Color{226, 230, 236, 255});
    const float y0 = y + 48.f * e + ht + 8.f * e;
    for (int k = 0; k < n; ++k) {
      Op &o = op[k]; o.r = {x + 14.f * e + float(k % int(col)) * (lb + vao), y0 + float(k / int(col)) * (hb + vao), lb, hb};
      DrawRectangleRounded(o.r, 0.25f, 6, !o.ativo ? Color{44, 46, 52, 200} : k == 0 ? Color{34, 116, 82, 255} : Color{48, 60, 82, 255});
      if (foco == k) DrawRectangleRoundedLinesEx(o.r, 0.25f, 6, 2, Color{255, 212, 0, 255});
      float t = 16.f * e; const float lw = Hud::largura(f.bold, o.txt, t); if (lw > lb - 20.f) t *= (lb - 20.f) / lw;
      Hud::texto(f.bold, o.txt, o.r.x + (lb - Hud::largura(f.bold, o.txt, t)) * 0.5f, o.r.y + (hb - t * 1.2f) * 0.5f, t, o.ativo ? WHITE : Color{120, 122, 128, 255}, false);
      if (!celular && k < 9) Hud::texto(f.reg, TextFormat("%d", k + 1), o.r.x + 7, o.r.y + 4, 11.f * e, Color{255, 255, 255, 120}, false);
    }
  }
private:
  struct Op { int id = 0; bool ativo = true; char txt[72] = ""; Rectangle r{}; };
  Op op[MAX]; int n = 0, foco = -1; bool temX = true; Rectangle rx{}; char titulo[56] = "", texto[420] = "";
};
