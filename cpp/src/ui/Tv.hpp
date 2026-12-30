#pragma once
#include "game/Noticiario.hpp"
#include "raylib.h"
#include "render/Hud.hpp"
#include <algorithm>
#include <cmath>
/**
 * TELEVISÃO: quatro canais originais desenhados em código numa textura só (384×216), refeita ~12 vezes por segundo e só com a TV ligada e perto.
 *   1 Jornal da Terra (cita o que o jogador fez) · 2 desenho da Capivara Filó · 3 futebol · 4 previsão do tempo (a mesma chuva do jogo).
 */
class Tv {
public:
  static constexpr int W = 384, H = 216, CANAIS = 4;
  int canal = 0; bool ligada = false;
  int manchete() const { return int(t / 11.f); } // muda a notícia: quem toca o som acompanha
  void recomecar() { t = 0; prox = 0; }
  static const char *nome(int c) { static const char *const N[CANAIS] = {"Jornal da Terra", "Desenho", "Esporte", "Tempo"}; return N[c]; }
  void carregar() { if (!tela.id) { tela = LoadRenderTexture(W, H); SetTextureFilter(tela.texture, TEXTURE_FILTER_BILINEAR); } }
  void descarregar() { if (tela.id) UnloadRenderTexture(tela); tela = {}; }
  const Texture2D &textura() const { return tela.texture; }
  /** `previsao(ud, horas)`: chuva 0..1 naquela hora do jogo. Fora de BeginDrawing/3D (troca de alvo). */
  void quadro(float dt, const Hud::Fontes &f, const Noticiario &nt, int dia, float hora, float (*previsao)(const void *, float), const void *ud) {
    if (!ligada || !tela.id) return;
    t += dt; if ((prox -= dt) > 0) return; prox = 0.08f;
    BeginTextureMode(tela); ClearBackground(BLACK);
    switch (canal) { case 0: jornal(f, nt, dia, hora); break; case 1: desenho(f); break; case 2: esporte(f); break; default: tempo(f, dia, hora, previsao, ud); break; }
    DrawCircle(W - 18, 16, 11, Color{0, 0, 0, 110}); Hud::texto(f.bold, TextFormat("%d", canal + 1), W - 22, 8, 15, WHITE, false);
    EndTextureMode();
  }
private:
  RenderTexture2D tela{}; float t = 0, prox = 0;
  static void pessoa(float x, float y, float e, Color pele, Color cabelo, Color roupa, float boca, bool longo) { // busto de apresentador
    DrawRectangleRounded({x - 34 * e, y + 26 * e, 68 * e, 70 * e}, 0.5f, 8, roupa); Hud::tri({x - 9 * e, y + 26 * e}, {x, y + 48 * e}, {x + 9 * e, y + 26 * e}, WHITE); DrawRectangleRec({x - 7 * e, y + 16 * e, 14 * e, 14 * e}, pele);
    if (longo) DrawEllipse(int(x), int(y + 8 * e), 25 * e, 32 * e, cabelo);
    DrawEllipse(int(x), int(y), 18 * e, 22 * e, pele); DrawEllipse(int(x), int(y - 15 * e), 19 * e, 11 * e, cabelo);
    for (const float s : {-1.f, 1.f}) DrawCircle(int(x + s * 7 * e), int(y - 1 * e), 2.2f * e, Color{30, 26, 24, 255});
    DrawEllipse(int(x), int(y + 11 * e), 5.5f * e, 1.2f * e + 3.2f * e * boca, Color{140, 50, 50, 255});
  }
  void jornal(const Hud::Fontes &f, const Noticiario &nt, int dia, float hora) {
    DrawRectangleGradientV(0, 0, W, H, Color{20, 44, 92, 255}, Color{10, 20, 46, 255}); for (int i = 0; i < 9; ++i) DrawRectangle(int(std::fmod(float(i) * 52.f + t * 9.f, 440.f)) - 40, 0, 16, H, Color{60, 110, 190, 34});
    for (int i = 0; i < 14; ++i) { const int h = 24 + (i * 37) % 52; DrawRectangle(150 + i * 17, 128 - h, 14, h, Color{34, 60, 108, 255}); if ((i + int(t)) % 3) DrawRectangle(154 + i * 17, 134 - h, 3, 3, Color{250, 220, 140, 255}); } // cidade ao fundo
    if (const Noticiario::Item *n = nt.da(int(t / 11.f)); n && (n->acao == Noticiario::QUEDA || n->acao == Noticiario::ENTERRO)) { // imagem do dia no telão
      DrawRectangle(150, 22, 224, 102, Color{12, 16, 28, 255}); DrawRectangleGradientV(153, 25, 218, 96, Color{120, 138, 158, 255}, Color{196, 188, 176, 255});
      if (n->acao == Noticiario::QUEDA) { // escombros, fumaça e a faixa do isolamento
        for (int i = 0; i < 9; ++i) { const float u = std::fmod(t * 0.12f + float(i) / 9.f, 1.f); DrawCircle(int(262 + 26 * u * std::sin(float(i) * 2.f + t * 0.3f) + 16 * u), int(92 - 60 * u), 7 + 13 * u, Color{58, 56, 58, (unsigned char)(150 * (1.f - u))}); }
        for (int i = 0; i < 15; ++i) { const int h = 10 + (i * 29) % 26 - std::abs(i - 7) * 2; DrawRectangle(196 + i * 9, 108 - std::max(4, h), 10, std::max(4, h), i % 3 ? Color{112, 104, 98, 255} : Color{146, 88, 66, 255}); }
        DrawRectangle(153, 108, 218, 13, Color{74, 74, 78, 255}); for (int i = 0; i < 14; ++i) DrawRectangle(153 + i * 16, 100, 8, 4, i % 2 ? Color{250, 210, 40, 255} : Color{30, 30, 30, 255});
      } else { // gramado, árvore e flores brancas
        DrawRectangle(153, 84, 218, 37, Color{92, 134, 78, 255}); DrawRectangle(338, 56, 6, 34, Color{96, 70, 48, 255}); DrawCircle(341, 50, 20, Color{62, 104, 58, 255});
        for (int i = 0; i < 5; ++i) { DrawRectangleRounded({176.f + float(i) * 30.f, 72, 16, 24}, 0.5f, 6, Color{214, 212, 206, 255}); for (int k = 0; k < 4; ++k) DrawCircle(178 + i * 30 + k * 4, 99 - k % 2 * 2, 2.6f, k % 2 ? Color{246, 226, 130, 255} : WHITE); }
      }
    }
    const float boca = std::fabs(std::sin(t * 9.f)) * (std::sin(t * 1.3f) > -0.6f ? 1.f : 0.f); const bool ela = int(t / 12.f) % 2 == 0;
    pessoa(82, 66 + std::sin(t * 1.7f), 1.05f, ela ? Color{196, 140, 104, 255} : Color{120, 78, 54, 255}, ela ? Color{52, 32, 24, 255} : Color{24, 20, 20, 255}, ela ? Color{170, 44, 60, 255} : Color{40, 48, 70, 255}, boca, ela); DrawRectangle(0, 128, W, 12, Color{190, 150, 90, 255});
    DrawRectangle(0, 140, W, 76, Color{14, 18, 30, 255}); DrawRectangle(0, 140, W, 17, Color{188, 30, 38, 255});
    bool dele = false; const Noticiario::Item *q = nt.da(int(t / 11.f), &dele); const char *txt = q ? q->texto.c_str() : "";
    Hud::texto(f.bold, dele ? "PLANTÃO DA CIDADE" : "NOSSA TERRA", 8, 141, 14, WHITE, false); Hud::texto(f.bold, TextFormat("%02d:%02d · dia %d", int(hora), int(hora * 60.f) % 60, dia), W - 96, 142, 12, WHITE, false);
    Hud::quebrar(f.reg, txt, 8, 162, W - 16.f, 16, WHITE); Hud::texto(f.bold, "JORNAL DA TERRA", 224, 10, 14, Color{255, 255, 255, 190}, false);
  }
  void desenho(const Hud::Fontes &f) { // a Capivara Filó corre pelo parreiral atrás do chapéu que o vento levou
    DrawRectangleGradientV(0, 0, W, H, Color{120, 206, 250, 255}, Color{214, 240, 220, 255}); DrawCircle(318, 42, 22 + 2 * std::sin(t * 3.f), Color{255, 222, 90, 255});
    for (int i = 0; i < 4; ++i) DrawEllipse(int(std::fmod(float(i) * 150.f - t * 14.f + 1200.f, 600.f)) - 100, 150, 110, 52, Color{120, 190, 110, 255}); DrawRectangle(0, 150, W, 66, Color{96, 170, 78, 255});
    for (int i = 0; i < 8; ++i) { const float x = std::fmod(float(i) * 62.f - t * 70.f + 6200.f, 496.f) - 56.f; DrawRectangle(int(x), 112, 5, 46, Color{120, 84, 50, 255}); DrawCircle(int(x) + 3, 108, 15, Color{66, 140, 60, 255}); for (int k = 0; k < 5; ++k) DrawCircle(int(x) - 4 + (k % 3) * 6, 118 + (k / 3) * 6, 4, Color{116, 54, 140, 255}); } // parreiras
    const float ciclo = std::fmod(t, 6.f), pulo = ciclo > 4.2f && ciclo < 5.2f ? std::sin((ciclo - 4.2f) * PI) * 44.f : 0.f, bal = std::fabs(std::sin(t * 9.f)) * 4.f, x = 130, y = 160 - pulo - bal; const Color pelo{164, 112, 66, 255}, esc{124, 82, 48, 255};
    if (ciclo > 3.2f && ciclo < 5.8f) DrawEllipse(int(x + (4.7f - ciclo) * 105.f), 184, 28, 6, Color{90, 160, 220, 255}); // poça
    for (int k = 0; k < 4; ++k) { const float a = std::sin(t * 14.f + float(k) * 1.6f) * 9.f; DrawLineEx({x - 26 + float(k) * 16, y + 12}, {x - 26 + float(k) * 16 + a, y + 28 + bal * 0.5f}, 6, esc); }
    DrawEllipse(int(x), int(y), 42, 23, pelo); DrawRectangleRounded({x + 24, y - 34, 40, 30}, 0.5f, 8, pelo); DrawCircle(int(x + 32), int(y - 34), 5, esc); DrawCircle(int(x + 50), int(y - 24), 3.4f, BLACK); DrawCircle(int(x + 51), int(y - 25), 1.2f, WHITE); DrawEllipse(int(x + 62), int(y - 19), 4, 3, esc);
    const float cx = 236 + std::sin(t * 1.9f) * 26, cy = 74 + std::sin(t * 2.7f) * 18; DrawEllipse(int(cx), int(cy + 6), 24, 5, Color{232, 196, 110, 255}); DrawEllipse(int(cx), int(cy), 12, 9, Color{232, 196, 110, 255}); DrawRectangle(int(cx - 12), int(cy), 24, 4, Color{190, 50, 50, 255});
    static const char *const FALA[3] = {"Volta aqui, chapéu!", "Upa! Quase molhei a pata.", "Hoje tem suco de uva!"}; const char *q = FALA[int(t / 3.f) % 3]; const float w = Hud::largura(f.bold, q, 15); DrawRectangleRounded({150, 20, w + 18, 24}, 0.5f, 6, WHITE); Hud::texto(f.bold, q, 159, 23, 15, Color{40, 40, 46, 255}, false); Hud::texto(f.bold, "AS AVENTURAS DA CAPIVARA FILÓ", 8, 196, 13, Color{255, 255, 255, 220});
  }
  void esporte(const Hud::Fontes &f) {
    for (int i = 0; i < 8; ++i) DrawRectangle(i * 48, 0, 48, H, i % 2 ? Color{52, 138, 60, 255} : Color{60, 150, 68, 255}); const Color L{240, 248, 240, 200};
    DrawRectangleLinesEx({14, 34, 356, 172}, 2, L); DrawLine(192, 34, 192, 206, L); DrawCircleLines(192, 120, 28, L); DrawRectangleLinesEx({14, 82, 44, 76}, 2, L); DrawRectangleLinesEx({326, 82, 44, 76}, 2, L);
    const float bx = 192 + 150 * std::sin(t * 0.53f) * std::cos(t * 0.21f) + 14 * std::sin(t * 2.3f), by = 120 + 66 * std::sin(t * 0.79f + 1.f);
    for (int k = 0; k < 20; ++k) { const bool a = k % 2; const float hx = (a ? 1.f : -1.f) * (22.f + float(k / 2 % 5) * 30.f), hy = float(k / 4) * 32.f - 64.f + 12.f * std::sin(float(k)), atrai = k < 6 ? 0.75f : 0.28f; float x = 192 + hx, y = 120 + hy; x += (bx - x) * atrai + 7 * std::sin(t * 1.9f + float(k) * 2.f); y += (by - y) * atrai + 7 * std::cos(t * 1.6f + float(k) * 3.f); const int px = std::clamp(int(x), 18, 366), py = std::clamp(int(y), 38, 202); DrawEllipse(px, py + 5, 5, 2, Color{0, 0, 0, 60}); DrawCircle(px, py, 4.6f, a ? Color{112, 44, 140, 255} : Color{246, 246, 250, 255}); DrawCircle(px, py - 4, 2.4f, Color{120, 80, 56, 255}); }
    for (const float s : {-1.f, 1.f}) DrawCircle(int(192 + s * 168), int(120 + (by - 120) * 0.35f), 4.6f, Color{250, 180, 40, 255}); DrawCircle(int(bx), int(by), 3, WHITE); DrawCircleLines(int(bx), int(by), 3, BLACK);
    const int seg = int(t * 6.f) % 5400, roxo = seg / 1900, branco = seg / 3100; const bool gol = (seg % 1900 < 40 && seg > 1800) || (seg % 3100 < 40 && seg > 3000);
    DrawRectangle(8, 6, 216, 20, Color{12, 16, 24, 225}); Hud::texto(f.bold, TextFormat("SERRA %d × %d UVA ROXA   %02d:%02d", branco, roxo, seg / 60, seg % 60), 15, 8, 14, WHITE, false); if (gol && int(t * 5.f) % 2) Hud::texto(f.bold, "GOOOL!", 128, 88, 44, Color{255, 226, 60, 255});
  }
  void tempo(const Hud::Fontes &f, int dia, float hora, float (*prev)(const void *, float), const void *ud) {
    DrawRectangleGradientV(0, 0, W, H, Color{42, 104, 168, 255}, Color{120, 180, 214, 255}); Hud::texto(f.bold, "PREVISÃO DO TEMPO", 12, 8, 19, WHITE);
    static const char *const D[4] = {"Agora", "Mais tarde", "Amanhã cedo", "Amanhã à tarde"}; const float base = float(dia) * 24.f, H4[4] = {base + hora, base + hora + 4.f, base + 32.f, base + 39.f};
    for (int k = 0; k < 4; ++k) {
      const float x = 10 + float(k) * 92.f, ch = prev ? prev(ud, H4[k]) : 0.f, hh = std::fmod(H4[k], 24.f); const bool noite = hh < 6 || hh > 18.5f; const int graus = int(19.f + 8.f * std::max(0.f, std::sin((hh - 7.f) / 12.f * PI)) - ch * 4.f);
      DrawRectangleRounded({x, 42, 86, 130}, 0.12f, 6, Color{255, 255, 255, 46}); Hud::texto(f.bold, D[k], x + 43 - Hud::largura(f.bold, D[k], 11.5f) * 0.5f, 47, 11.5f, WHITE, false); const float cx = x + 43, cy = 92;
      DrawCircle(int(cx + (ch > 0.1f ? 10 : 0)), int(cy - (ch > 0.1f ? 8 : 0)), 17, noite ? Color{236, 238, 214, 255} : Color{255, 214, 60, 255});
      if (ch > 0.1f) { const Color n = ch > 0.6f ? Color{120, 130, 146, 255} : Color{226, 232, 240, 255}; DrawCircle(int(cx - 11), int(cy + 2), 11, n); DrawCircle(int(cx + 2), int(cy - 3), 14, n); DrawCircle(int(cx + 15), int(cy + 3), 10, n); for (int g = 0; g < 5; ++g) { const float yy = std::fmod(t * 40.f + float(g) * 7.f, 22.f); DrawLineEx({cx - 16 + float(g) * 8, cy + 14 + yy}, {cx - 18 + float(g) * 8, cy + 20 + yy}, 2, Color{190, 224, 255, 255}); } }
      const char *g = TextFormat("%d°", graus); Hud::texto(f.bold, g, cx - Hud::largura(f.bold, g, 24) * 0.5f, 138, 24, WHITE, false);
    }
    Hud::texto(f.reg, prev && prev(ud, H4[1]) > 0.1f ? "Leve o guarda-chuva: vem chuva por aí." : "Tempo firme nas próximas horas. Bom para secar roupa!", 12, 184, 14, WHITE);
  }
};
