#pragma once
#include "raylib.h"
#include "core/Controle.hpp"
#include "render/Hud.hpp"
#include <cmath>
#include <cstdio>
/**
 * TELA DE TÍTULO (porte de src/ui/TitleScreen.js + regras #title de src/ui/hud.css): céu de pôr do sol animado,
 * sol, serra e silhueta da cidade, rua com faróis passando, o letreiro "RESENHA JUNDIAÍ" e o menu à direita
 * (JOGAR/CONTINUAR, NOVO JOGO, GRÁFICOS, SOM, CRÉDITOS). O mapa carrega por trás (barra embaixo); depois de
 * JOGAR num jogo novo, a introdução em cartelas.
 * Medidas no espaço lógico do HUD (W × H): no celular ~400 de altura, como os px de CSS do jogo JS; no PC, pixels.
 * Nada aloca por quadro: a silhueta da cidade e a serra são calculadas uma vez (arrays fixos).
 */
namespace Titulo {

enum class Acao { NADA, JOGAR, NOVO, QUALIDADE, SOM, TENTAR };

inline const char *INTRO[4] = {"Jundiaí, interior de São Paulo.", "Rua do Retiro. Sete da manhã.", "André só queria comprar pão no Empório da Resenha...",
                               "...mas a cidade tinha outros planos."};

struct Estado {
  float t = 0;
  bool creditos = false; // a tela de créditos (ui/Creditos) está por cima: o menu espera
  int foco = 0;          // botão com o teclado
  int apertado = -1;     // botão sob o dedo
  // silhueta: prédios (x, largura, altura) no viewBox 1600×300 do JS
  float px[160], pw[160], ph[160]; int np = 0;
  float serra[81];       // altura da serra em 81 colunas (viewBox 1600×300)
  bool pronto = false;
};

// ----- geometria do JS (sementes fixas) -----
inline float semente(int i) { const float v = std::sin(float(i) * 91.7f) * 43758.5f; return v - std::floor(v); }
inline float bez(float a, float b, float c, float d, float t) { const float u = 1 - t; return u * u * u * a + 3 * u * u * t * b + 3 * u * t * t * c + t * t * t * d; }

inline void iniciar(Estado &e) {
  float x = 0;
  for (int i = 0; x < 1600 && e.np < 160; ++i) {
    const float w = 26 + semente(i) * 60, h = 40 + semente(i + 7) * (i % 7 == 3 ? 230 : 120);
    e.px[e.np] = x; e.pw[e.np] = w; e.ph[e.np] = h; ++e.np;
    x += w + 4 + semente(i + 3) * 10;
  }
  // serra: o caminho SVG do JS (M0,190 C... ) amostrado; y em 0..300 (0 = topo)
  const float P[][8] = {{0, 190, 120, 150, 220, 120, 330, 140}, {330, 140, 420, 155, 470, 95, 560, 80}, {560, 80, 650, 66, 700, 120, 790, 110},
                        {790, 110, 900, 98, 960, 40, 1060, 52}, {1060, 52, 1160, 64, 1210, 130, 1320, 120}, {1320, 120, 1420, 112, 1500, 150, 1600, 140}};
  for (int c = 0; c <= 80; ++c) {
    const float X = c * 20.f;
    for (const auto &s : P) if (X >= s[0] && X <= s[6]) {
      float lo = 0, hi = 1; // acha t com x(t) = X (x é monótono em cada trecho)
      for (int k = 0; k < 20; ++k) { const float m = (lo + hi) / 2; (bez(s[0], s[2], s[4], s[6], m) < X ? lo : hi) = m; }
      e.serra[c] = bez(s[1], s[3], s[5], s[7], (lo + hi) / 2);
      break;
    }
  }
}

inline Color hex(unsigned c, unsigned char a = 255) { return Color{(unsigned char)(c >> 16), (unsigned char)(c >> 8), (unsigned char)c, a}; }
inline Color mistura(Color a, Color b, float k) { return Color{(unsigned char)(a.r + (b.r - a.r) * k), (unsigned char)(a.g + (b.g - a.g) * k), (unsigned char)(a.b + (b.b - a.b) * k), (unsigned char)(a.a + (b.a - a.a) * k)}; }
inline float lim(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

/** Botões do menu (mesma conta para o desenho e o toque). */
struct Menu { Rectangle r[7]; int n; };
inline Menu menu(float W, float H, bool temSave) {
  Menu m{}; const float w = std::fmax(220.f, std::fmin(300.f, 0.38f * W)), gap = 12.f;
  const float hPlay = lim(0.028f * W, 18, 28) + 26, hB = lim(0.02f * W, 14, 20) + 22;
  m.n = temSave ? 5 : 4;
  const float total = hPlay + (m.n - 1) * (hB + gap);
  float y = H * 0.5f - total * 0.55f; const float x = W - 0.06f * W - w;
  for (int i = 0; i < m.n; ++i) { const float h = i == 0 ? hPlay : hB; m.r[i] = {x, y, w, h}; y += h + gap; }
  return m;
}

/** Céu, serra, cidade e rua com faróis (título e abertura). */
inline void fundo(const Estado &e, float W, float H) {
  const float t = e.t;
  // ---- céu (gradiente de 4 cores; anima devagar, como o ttsky do CSS) ----
  const float a = 0.5f - 0.5f * std::cos(t * 3.14159f / 12.f);
  const Color c0 = mistura(hex(0x1b1640), hex(0x241a4e), a), c1 = hex(0x5a2a5e), c2 = mistura(hex(0xe0663a), hex(0xe8743c), a), c3 = hex(0xffb347);
  DrawRectangleGradientV(0, 0, int(W) + 1, int(H * 0.35f) + 1, c0, c1);
  DrawRectangleGradientV(0, int(H * 0.35f), int(W) + 1, int(H * 0.33f) + 1, c1, c2);
  DrawRectangleGradientV(0, int(H * 0.68f), int(W) + 1, int(H * 0.14f) + 1, c2, c3);
  DrawRectangle(0, int(H * 0.82f), int(W) + 1, int(H * 0.18f) + 1, c3);
  // ---- sol (radial: branco-amarelado → laranja → some) ----
  const float sr = H * 0.11f, sx = W * 0.62f + sr, sy = H * 0.52f + sr + std::sin(t * 0.45f) * H * 0.01f;
  DrawCircleGradient(Vector2{sx, sy}, sr * 1.25f, hex(0xffb347, 140), hex(0xff8a3d, 0));
  DrawCircleGradient(Vector2{sx, sy}, sr * 0.85f, hex(0xfff6c8), hex(0xffb347));
  // ---- serra (fundo 18%, altura 40%) e cidade (fundo 14%, altura 34%) ----
  {
    const float base = H * (1 - 0.18f), alt = H * 0.40f; const Color cs = hex(0x3b2346, 230);
    for (int c = 0; c < 80; ++c) {
      const float x0 = W * c / 80.f, x1 = W * (c + 1) / 80.f;
      const float y0 = base - alt + e.serra[c] / 300.f * alt, y1 = base - alt + e.serra[c + 1] / 300.f * alt;
      Hud::tri({x0, y0}, {x0, base}, {x1, y1}, cs); Hud::tri({x1, y1}, {x0, base}, {x1, base}, cs);
    }
  }
  {
    const float base = H * (1 - 0.14f), alt = H * 0.34f, k = W / 1600.f; const Color cc = hex(0x1a1226);
    for (int i = 0; i < e.np; ++i) {
      const float h = e.ph[i] / 300.f * alt;
      DrawRectangleRec({e.px[i] * k, base - h, e.pw[i] * k + 0.5f, h + 1}, cc);
      // janelinhas acesas (poucas, fixas por prédio)
      if (int(e.px[i]) % 3 == 0 && h > 30) for (int j = 0; j < 3; ++j) DrawRectangleRec({e.px[i] * k + 4 + j * 7.f, base - h + 8 + (j % 2) * 9.f, 3, 4}, hex(0xffd27a, 150));
    }
  }
  // ---- rua com faróis passando ----
  {
    const float y0 = H * 0.85f;
    DrawRectangleGradientV(0, int(y0), int(W) + 1, int(H - y0) + 1, hex(0x141018), hex(0x0b0910));
    DrawRectangle(0, int(y0), int(W) + 1, 3, hex(0xe3a03a, 85));
    const float dur[3] = {6.f, 4.2f, 7.5f}, atraso[3] = {0, -2.f, -5.f}, yy[3] = {0.40f, 0.62f, 0.50f};
    for (int i = 0; i < 3; ++i) {
      float u = std::fmod(t - atraso[i], dur[i]) / dur[i]; if (i == 2) u = 1 - u;
      const float x = -60 + u * (W + 120), y = y0 + (H - y0) * yy[i];
      DrawCircleGradient(Vector2{x + 23, y + 4}, 26, hex(0xffd27a, 90), hex(0xffd27a, 0));
      DrawRectangleRounded({x, y, 46, 8}, 1.f, 6, hex(0xff3a2a));
      DrawRectangleRounded({x + 23, y, 23, 8}, 1.f, 6, hex(0xfff3c0));
    }
  }
}

/** Nome do jogo: um balão de conversa (resenha) com o cacho de uva de Jundiaí. `w`: largura do balão. */
inline void logo(const Hud::Fontes &f, float x, float y, float w) {
  const float h = w * 0.27f, r = w * 0.028f; const Color balao = hex(0xffc83d), tinta = hex(0x2a1650), sombra = hex(0x140a26, 120);
  const auto forma = [&](float dx, float dy, Color c) { DrawRectangleRounded({x + dx, y + dy, w, h}, 0.55f, 14, c); Hud::tri({x + dx + w * 0.13f, y + dy + h * 0.9f}, {x + dx + w * 0.10f, y + dy + h * 1.34f}, {x + dx + w * 0.27f, y + dy + h * 0.9f}, c); };
  forma(w * 0.012f, w * 0.016f, sombra); forma(0, 0, balao);
  float tam = h * 0.78f; tam *= w * 0.84f / Hud::largura(f.bold, "RESENHA", tam); Hud::textoCentro(f.bold, "RESENHA", x + w * 0.5f, y + (h - tam) * 0.5f, tam, tinta);
  float tj = h * 0.62f; const float ex = tj * 0.16f, lj = MeasureTextEx(f.bold, "JUNDIAÍ", tj, ex).x, xj = x + w * 0.31f, yj = y + h * 1.12f;
  DrawTextEx(f.bold, "JUNDIAÍ", {xj + tj * 0.05f, yj + tj * 0.06f}, tj, ex, sombra); DrawTextEx(f.bold, "JUNDIAÍ", {xj, yj}, tj, ex, RAYWHITE);
  const float ux = xj + lj + r * 2.6f, uy = yj + tj * 0.34f; // cacho: 3, 2 e 1 bagos e a folha
  Hud::tri({ux + r * 1.9f, uy - r * 0.6f}, {ux + r * 3.6f, uy - r * 2.3f}, {ux + r * 1.2f, uy - r * 2.1f}, hex(0x6fbf4a));
  for (int l = 0; l < 3; ++l) for (int k = 0; k < 3 - l; ++k) { const Vector2 c{ux + r * (1.7f * float(k) + 0.85f * float(l)), uy + r * 1.5f * float(l)}; DrawCircleV(c, r, hex(0x7b3fb5)); DrawCircleV({c.x - r * 0.3f, c.y - r * 0.3f}, r * 0.28f, hex(0xd9b8f5)); }
}

/**
 * Um quadro da tela de título. progresso 0..1 e texto do carregamento; pronto = mapa carregado.
 * falhou = o mapa não baixou: o botão principal vira TENTAR DE NOVO. avisoQual = frase sobre a qualidade escolhida sozinha (ou nulo).
 * missaoSave < 0 = sem jogo salvo. Devolve a ação escolhida (JOGAR só quando pronto).
 */
inline Acao quadro(Estado &e, const Hud::Fontes &f, float W, float H, float esc, float dt, float progresso, const char *texto, bool pronto,
                   int missaoSave, const char *rotQual, const char *rotSom, bool falhou = false, const char *avisoQual = nullptr) {
  e.t += dt; e.pronto = pronto;
  const float t = e.t;
  const Font &FB = f.bold, &FR = f.reg;
  fundo(e, W, H);
  { const float w = std::fmin(std::fmin(W * 0.46f, H * 0.95f), (menu(W, H, missaoSave >= 0).r[0].x - 0.07f * W) / 1.24f); logo(f, 0.05f * W, 0.09f * H, w); Hud::texto(FR, "MUNDO ABERTO · RUAS REAIS DA CIDADE", 0.055f * W, 0.09f * H + w * 0.52f, lim(0.016f * W, 11, 17), Color{255, 255, 255, 225}); }
  // ---- menu ----
  const Menu m = menu(W, H, missaoSave >= 0);
  const Vector2 mp{GetMousePosition().x / esc, GetMousePosition().y / esc};
  Acao acao = Acao::NADA;
  if (!e.creditos) {
    // teclado: cima/baixo/enter
    const ComandoMenu c = Controle::menu();
    if (c.passo) e.foco = (e.foco + c.passo + m.n) % m.n;
    int clicado = -1;
    if (c.ok) clicado = e.foco;
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { e.apertado = -1; for (int i = 0; i < m.n; ++i) if (CheckCollisionPointRec(mp, m.r[i])) e.apertado = i; }
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) { if (e.apertado >= 0 && CheckCollisionPointRec(mp, m.r[e.apertado])) clicado = e.apertado; e.apertado = -1; }
    for (int i = 0; i < m.n; ++i) {
      // ordem: JOGAR/CONTINUAR, [NOVO JOGO], GRÁFICOS, SOM, CRÉDITOS
      const int tipo = missaoSave >= 0 ? i : (i == 0 ? 0 : i + 1);
      const Rectangle r = m.r[i];
      const bool sobre = CheckCollisionPointRec(mp, r) || e.foco == i || e.apertado == i;
      const bool play = tipo == 0;
      Color fundo = play ? hex(0xe0663a, 204) : Color{0, 0, 0, 119};
      if (play && !pronto && !falhou) fundo.a = 140;
      if (play && (pronto || falhou)) { const float p = 0.5f + 0.5f * std::sin(t * 4.5f); fundo = mistura(fundo, hex(0xff8a4a, 230), p * 0.6f); }
      if (sobre && (!play || pronto || falhou)) fundo = hex(0xffd400);
      DrawRectangleRounded(r, 12.f / std::fmin(r.width, r.height), 8, fundo);
      DrawRectangleRoundedLinesEx(r, 12.f / std::fmin(r.width, r.height), 8, 2.f, Color{255, 255, 255, 85});
      char rot[64];
      switch (tipo) {
        case 0: if (falhou) std::snprintf(rot, sizeof rot, "TENTAR DE NOVO"); else if (!pronto) std::snprintf(rot, sizeof rot, "CARREGANDO..."); else if (missaoSave >= 0) std::snprintf(rot, sizeof rot, "▶ CONTINUAR (missão %d)", missaoSave + 1); else std::snprintf(rot, sizeof rot, "▶ JOGAR"); break;
        case 1: std::snprintf(rot, sizeof rot, "★ NOVO JOGO"); break;
        case 2: std::snprintf(rot, sizeof rot, "GRÁFICOS: %s", rotQual); break;
        case 3: std::snprintf(rot, sizeof rot, "SOM: %s", rotSom); break;
        default: std::snprintf(rot, sizeof rot, "CRÉDITOS"); break;
      }
      float tam = play ? lim(0.028f * W, 18, 28) : lim(0.02f * W, 14, 20);
      tam *= std::fmin(1.f, (r.width - 32.f) / Hud::largura(FB, rot, tam)); // "CONTINUAR (missão 50)" cabe no botão
      Hud::texto(FB, rot, r.x + 18, r.y + (r.height - tam) / 2 - 1, tam, sobre && (!play || pronto || falhou) ? hex(0x111111) : RAYWHITE, false);
      if (clicado == i) {
        if (tipo == 0 && falhou) acao = Acao::TENTAR;
        else if (tipo == 0 && pronto) acao = Acao::JOGAR;
        else if (tipo == 1 && pronto) acao = Acao::NOVO;
        else if (tipo == 2) acao = Acao::QUALIDADE;
        else if (tipo == 3) acao = Acao::SOM;
        else if (tipo == 4) e.creditos = true;
      }
    }
    // ---- barra de carregamento (some quando pronto) ----
    if (!pronto) {
      const float x0 = 0.06f * W, w = W - 0.12f * W, tl = 15.f, linhas = Hud::quebrar(FR, TextFormat("%d%% · %s", int(progresso * 100), texto), 0, 0, w, tl, WHITE, false), y = H - 0.03f * H - 8 - linhas;
      if (falhou) DrawRectangleRounded({x0 - 10, y - 8, w + 20, linhas + 22}, 0.2f, 6, Color{0, 0, 0, 190});
      DrawRectangleRounded({x0, y, w, 5}, 1.f, 4, Color{255, 255, 255, 34});
      DrawRectangleRounded({x0, y, w * lim(progresso, 0, 1), 5}, 1.f, 4, hex(0xffd400));
      Hud::quebrar(FR, TextFormat("%d%% · %s", int(progresso * 100), texto), x0, y + 8, w, tl, falhou ? hex(0xffd7a8) : RAYWHITE);
    }
    if (avisoQual && !falhou) {
      Rectangle u = m.r[m.n - 1]; u.y += u.height + 8; u.height = Hud::quebrar(FR, avisoQual, 0, 0, u.width - 20, 14, WHITE, false) + 14;
      if (u.y + u.height > H - (pronto ? 6.f : 50.f)) { u.x = 0.05f * W; u.y = H - u.height - 56; } // tela baixa com CONTINUAR e NOVO JOGO: não cabe embaixo dos botões
      DrawRectangleRounded(u, 0.15f, 6, Color{0, 0, 0, 150}); Hud::quebrar(FR, avisoQual, u.x + 10, u.y + 8, u.width - 20, 14, RAYWHITE);
    }
  }
  return acao;
}

/** Introdução em cartelas (4 frases, 2,6 s cada, entram e saem suavemente). Devolve true quando acabou (ou tocou para pular). */
inline bool intro(float &t, const Hud::Fontes &f, float W, float H, float dt) {
  t += dt;
  ClearBackground(BLACK);
  const int i = int(t / 2.6f);
  if (i >= 4 || IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || Controle::menu().ok || Controle::menu().voltar) return true;
  const float u = std::fmod(t, 2.6f);
  const float alfa = lim(std::fmin((u - 0.25f) / 0.6f, (2.6f - u) / 0.35f), 0, 1);
  const float tam = lim(0.04f * W, 20, 40), sobe = (1 - alfa) * 8;
  // itálico leve: o texto inclinado é imitado com a fonte normal (a Inter do jogo não tem itálico)
  const Color c{255, 255, 255, (unsigned char)(alfa * 255)};
  if (Hud::largura(f.reg, INTRO[i], tam) <= W * 0.84f) Hud::texto(f.reg, INTRO[i], (W - Hud::largura(f.reg, INTRO[i], tam)) / 2, H * 0.5f - tam * 0.6f + sobe, tam, c, false);
  else Hud::quebrar(f.reg, INTRO[i], W * 0.08f, H * 0.5f - tam + sobe, W * 0.84f, tam, c, true, false);
  Hud::textoCentro(f.reg, "toque para pular", W / 2, H - 0.04f * H - 14, 13, Color{255, 255, 255, 128});
  return false;
}
}
