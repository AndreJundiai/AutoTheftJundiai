#pragma once
#include "raylib.h"
#include "core/Controle.hpp"
#include "render/Hud.hpp"
#include <cmath>
#include <cstdio>
/**
 * TELA DE TÍTULO (porte de src/ui/TitleScreen.js + regras #title de src/ui/hud.css): céu de pôr do sol animado,
 * sol, serra e silhueta da cidade, rua com faróis passando, logo "AUTO THEFT / JUNDIAÍ" e o menu à direita
 * (JOGAR/CONTINUAR, NOVO JOGO, GRÁFICOS, SOM, CRÉDITOS). O mapa carrega por trás (barra embaixo); depois de
 * JOGAR num jogo novo, a introdução em cartelas.
 * Medidas no espaço lógico do HUD (W × H): no celular ~400 de altura, como os px de CSS do jogo JS; no PC, pixels.
 * Nada aloca por quadro: a silhueta da cidade e a serra são calculadas uma vez (arrays fixos).
 */
namespace Titulo {

enum class Acao { NADA, JOGAR, NOVO, QUALIDADE, SOM };

inline const char *INTRO[4] = {"Jundiaí, interior de São Paulo.", "Rua do Retiro. Sete da manhã.", "André só queria comprar pão no Bela Vinha...",
                               "...mas a cidade tinha outros planos."};

struct Estado {
  float t = 0;
  bool creditos = false;
  int foco = 0;          // botão com o teclado
  bool cidades = false; int focoCidade = 0, cidade = -1; // lista de cidades aberta; a escolhida (-1 = Jundiaí)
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
struct Menu { Rectangle r[6]; int n; };
inline Menu menu(float W, float H, bool temSave, bool comCidade) {
  Menu m{}; const float w = std::fmax(220.f, std::fmin(300.f, 0.38f * W)), gap = comCidade && temSave ? 8.f : 12.f;
  const float hPlay = lim(0.028f * W, 18, 28) + 26, hB = lim(0.02f * W, 14, 20) + 22;
  m.n = (temSave ? 5 : 4) + comCidade;
  const float total = hPlay + (m.n - 1) * (hB + gap);
  float y = H * 0.5f - total * 0.55f; const float x = W - 0.06f * W - w;
  for (int i = 0; i < m.n; ++i) { const float h = i == 0 ? hPlay : hB; m.r[i] = {x, y, w, h}; y += h + gap; }
  return m;
}

/**
 * Um quadro da tela de título. progresso 0..1 e texto do carregamento; pronto = mapa carregado.
 * missaoSave < 0 = sem jogo salvo. Devolve a ação escolhida (JOGAR só quando pronto).
 */
inline Acao quadro(Estado &e, const Hud::Fontes &f, float W, float H, float esc, float dt, float progresso, const char *texto, bool pronto,
                   int missaoSave, const char *rotQual, const char *rotSom, const char *rotCidade = nullptr /* modo de teste das viagens: cidade onde começar */) {
  e.t += dt; e.pronto = pronto;
  const float t = e.t;
  const Font &FB = f.bold, &FR = f.reg;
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
  // ---- logo (girado -4°, com sombra colorida, como o CSS) ----
  {
    const float tA = lim(0.09f * W, 34, 110), tJ = lim(0.065f * W, 26, 82), tS = lim(0.018f * W, 12, 18);
    const Vector2 o{0.06f * W, 0.09f * H};
    const float rot = -4.f;
    auto txt = [&](const Font &fo, const char *s, float dx, float dy, float tam, Color c, float esp) { DrawTextPro(fo, s, {o.x + dx, o.y + dy}, {0, 0}, rot, tam, esp, c); };
    // AUTO THEFT: contorno escuro + sombra laranja + branco
    const float yA = 0;
    txt(FB, "AUTO THEFT", 0, yA + 6, tA, hex(0xe0663a), -2);
    for (int k = 0; k < 8; ++k) { const float an = k * 0.785f; txt(FB, "AUTO THEFT", std::cos(an) * 2.f, yA + std::sin(an) * 2.f, tA, hex(0x1b1640), -2); }
    txt(FB, "AUTO THEFT", 0, yA, tA, hex(0xfff2dc), -2);
    // JUNDIAÍ: amarelo com sombra vermelha, letras espaçadas
    const float yJ = yA + tA * 0.9f + 6;
    txt(FB, "JUNDIAÍ", 0, yJ + 4, tJ, hex(0x8a1a1a), tJ * 0.32f);
    txt(FB, "JUNDIAÍ", 0, yJ, tJ, hex(0xffd400), tJ * 0.32f);
    txt(FR, "MUNDO ABERTO · RUAS REAIS DA CIDADE", 2, yJ + tJ + 10, tS, Color{255, 255, 255, 215}, tS * 0.2f);
  }
  // ---- menu ----
  const Menu m = menu(W, H, missaoSave >= 0, rotCidade != nullptr);
  const Vector2 mp{GetMousePosition().x / esc, GetMousePosition().y / esc};
  Acao acao = Acao::NADA;
  if (!e.creditos && !e.cidades) {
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
      if (play && !pronto) fundo.a = 140;
      if (play && pronto) { const float p = 0.5f + 0.5f * std::sin(t * 4.5f); fundo = mistura(fundo, hex(0xff8a4a, 230), p * 0.6f); }
      if (sobre && (!play || pronto)) fundo = hex(0xffd400);
      DrawRectangleRounded(r, 12.f / std::fmin(r.width, r.height), 8, fundo);
      DrawRectangleRoundedLinesEx(r, 12.f / std::fmin(r.width, r.height), 8, 2.f, Color{255, 255, 255, 85});
      char rot[64];
      switch (tipo) {
        case 0: if (!pronto) std::snprintf(rot, sizeof rot, "CARREGANDO..."); else if (missaoSave >= 0) std::snprintf(rot, sizeof rot, "▶ CONTINUAR (missão %d)", missaoSave + 1); else std::snprintf(rot, sizeof rot, "▶ JOGAR"); break;
        case 1: std::snprintf(rot, sizeof rot, "★ NOVO JOGO"); break;
        case 2: std::snprintf(rot, sizeof rot, "GRÁFICOS: %s", rotQual); break;
        case 3: std::snprintf(rot, sizeof rot, "SOM: %s", rotSom); break;
        case 5: std::snprintf(rot, sizeof rot, "CIDADE: %s", rotCidade); break;
        default: std::snprintf(rot, sizeof rot, "CRÉDITOS"); break;
      }
      const float tam = play ? lim(0.028f * W, 18, 28) : lim(0.02f * W, 14, 20);
      Hud::texto(FB, rot, r.x + 18, r.y + (r.height - tam) / 2 - 1, tam, sobre && (!play || pronto) ? hex(0x111111) : RAYWHITE, false);
      if (clicado == i) {
        if (tipo == 0 && pronto) acao = Acao::JOGAR;
        else if (tipo == 1 && pronto) acao = Acao::NOVO;
        else if (tipo == 2) acao = Acao::QUALIDADE;
        else if (tipo == 3) acao = Acao::SOM;
        else if (tipo == 4) e.creditos = true;
        else if (tipo == 5) { e.cidades = true; e.focoCidade = 0; }
      }
    }
    // ---- barra de carregamento (some quando pronto) ----
    if (!pronto) {
      const float x0 = 0.06f * W, w = W - 0.12f * W, y = H - 0.03f * H - 18;
      DrawRectangleRounded({x0, y, w, 5}, 1.f, 4, Color{255, 255, 255, 34});
      DrawRectangleRounded({x0, y, w * lim(progresso, 0, 1), 5}, 1.f, 4, hex(0xffd400));
      Hud::texto(FR, TextFormat("%d%% · %s", int(progresso * 100), texto), x0, y + 8, 12, Color{255, 255, 255, 215}, false);
    }
  } else if (e.creditos) {
    // ---- créditos ----
    DrawRectangle(0, 0, int(W) + 1, int(H) + 1, Color{0, 0, 0, 204});
    const float tam = 15, y0 = H * 0.5f - 70;
    Hud::textoCentro(FB, "Auto Theft Jundiaí — protótipo de fã, sem ligação com Rockstar Games.", W / 2, y0, tam, RAYWHITE);
    Hud::textoCentro(FR, "Mapa © colaboradores do OpenStreetMap · Overture Maps Foundation · Relevo: AWS Terrain Tiles", W / 2, y0 + 27, tam * 0.85f, RAYWHITE);
    Hud::textoCentro(FR, "Versão C++: raylib · Jolt Physics · Lua · Vozes sintéticas: Kokoro-82M (Apache 2.0) · Texturas: fotos de ambientCG e Poly Haven (CC0)", W / 2, y0 + 50, tam * 0.85f, RAYWHITE);
    Hud::textoCentro(FR, "Modelo humano “Nathan Animated 003” por Renderpeople (CC-BY 4.0) · Pessoas da rua: “Scitizia” (CC0) · Recast & Detour (zlib) · Fonte Inter (OFL)", W / 2, y0 + 73, tam * 0.85f, RAYWHITE);
    const Rectangle b{W / 2 - 60, y0 + 104, 120, 34};
    DrawRectangleRounded(b, 0.3f, 6, RAYWHITE);
    Hud::textoCentro(FB, "VOLTAR", W / 2, b.y + 9, 15, hex(0x111111));
    if ((IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(mp, b)) || Controle::menu().ok || Controle::menu().voltar || IsKeyPressed(KEY_BACKSPACE)) e.creditos = false;
  }
  return acao;
}

/** Lista de cidades por cima do título (toque, mouse, teclado e controle). Devolve true quando uma foi escolhida (`e.cidade`; -1 = Jundiaí). */
template <class Nome> bool listaCidades(Estado &e, const Hud::Fontes &f, float W, float H, float esc, int n, const Nome &nome) {
  if (!e.cidades) return false;
  DrawRectangle(0, 0, int(W) + 1, int(H) + 1, Color{0, 0, 0, 228});
  const int col = W > H ? 6 : 3, lin = (n + 1 + col - 1) / col; const float mx = 0.03f * W, gap = 6, y0 = 58, w = (W - 2 * mx - gap * float(col - 1)) / float(col), h = std::fmin(48.f, (H - y0 - 52.f - gap * float(lin)) / float(lin));
  Hud::textoCentro(f.bold, "PARA ONDE VOCÊ QUER IR?", W / 2, 12, 20, hex(0xffd400)); Hud::textoCentro(f.reg, "A primeira viagem é grátis, ida e volta, para qualquer uma", W / 2, 36, 13, RAYWHITE);
  const Vector2 mp{GetMousePosition().x / esc, GetMousePosition().y / esc}; const bool solta = IsMouseButtonReleased(MOUSE_BUTTON_LEFT); const ComandoMenu c = Controle::menu();
  if (c.passo) e.focoCidade = (e.focoCidade + c.passo + n + 1) % (n + 1);
  int qual = c.ok ? e.focoCidade : -1;
  for (int i = 0; i <= n; ++i) {
    const Rectangle r{mx + float(i % col) * (w + gap), y0 + float(i / col) * (h + gap), w, h}; const bool sobre = CheckCollisionPointRec(mp, r) || (i == e.focoCidade && !IsMouseButtonDown(MOUSE_BUTTON_LEFT)), atual = i - 1 == e.cidade;
    DrawRectangleRounded(r, 0.25f, 6, atual ? hex(0xe0663a) : sobre ? Color{255, 255, 255, 70} : Color{255, 255, 255, 30}); Hud::textoCentro(f.bold, i ? nome(i - 1) : "Jundiaí", r.x + w / 2, r.y + h / 2 - 7, w < 130 ? 12.f : 14.f, RAYWHITE);
    if (solta && CheckCollisionPointRec(mp, r)) qual = i;
  }
  const Rectangle b{W / 2 - 60, H - 44, 120, 34}; DrawRectangleRounded(b, 0.3f, 6, RAYWHITE); Hud::textoCentro(f.bold, "VOLTAR", W / 2, b.y + 9, 15, hex(0x111111));
  if (qual >= 0) { e.cidade = qual - 1; e.cidades = false; return true; }
  if (c.voltar || (solta && CheckCollisionPointRec(mp, b))) e.cidades = false;
  return false;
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
