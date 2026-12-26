#pragma once
#include "raylib.h"
#include <cmath>
#include <initializer_list>
#include <cstdio>
#include <cstring>
/**
 * HUD no estilo do jogo JS: fonte Inter (com acentos), cartões escuros arredondados, relógio no topo,
 * estrelas de procurado, dinheiro "R$ 1.234,56", cartão do Guia com texto quebrado em linhas.
 * Tudo desenhado com buffers fixos: nada aloca por quadro.
 */
namespace Hud {
struct Fontes { Font reg{}, bold{}; bool ok = false; };

/** Carrega a Inter (SemiBold e Bold) com ASCII + Latin-1 (acentos do português) e alguns símbolos. */
inline Fontes load(const char *semibold, const char *bold) {
  static int cps[256 + 16];
  int n = 0;
  for (int c = 32; c < 127; ++c) cps[n++] = c;
  for (int c = 160; c < 256; ++c) if (c != 0xAD) cps[n++] = c; // 0xAD (hífen invisível) não existe na Inter
  for (int c : {0x2605, 0x2606, 0x2192, 0x2022, 0x2014, 0x2026, 0x2713, 0x25B6, 0x2013, 0x2018, 0x2019, 0x201C, 0x201D}) cps[n++] = c; // ★ ☆ → • — … ✓ ▶ – ‘ ’ “ ” (manchetes)
  Fontes f;
  f.reg = LoadFontEx(semibold, 40, cps, n);
  f.bold = LoadFontEx(bold, 48, cps, n);
  f.ok = f.reg.glyphCount > 0 && f.bold.glyphCount > 0 && f.reg.texture.id && f.bold.texture.id;
  if (!f.ok) { f.reg = GetFontDefault(); f.bold = GetFontDefault(); }
  SetTextureFilter(f.reg.texture, TEXTURE_FILTER_BILINEAR);
  SetTextureFilter(f.bold.texture, TEXTURE_FILTER_BILINEAR);
  return f;
}
inline void unload(Fontes &f) { if (f.ok) { UnloadFont(f.reg); UnloadFont(f.bold); } }

/** Triângulo visível em qualquer ordem de vértices (o raylib descarta os horários). */
inline void tri(Vector2 a, Vector2 b, Vector2 c, Color col) { DrawTriangle(a, b, c, col); DrawTriangle(a, c, b, col); }
inline float largura(const Font &f, const char *s, float tam) { return MeasureTextEx(f, s, tam, 0).x; }
/** Texto com sombra leve (legível em cima do céu claro). */
inline void texto(const Font &f, const char *s, float x, float y, float tam, Color c, bool sombra = true) {
  if (sombra) DrawTextEx(f, s, {x + 1.5f, y + 1.5f}, tam, 0, Color{0, 0, 0, (unsigned char)(c.a * 0.55f)});
  DrawTextEx(f, s, {x, y}, tam, 0, c);
}
inline void textoCentro(const Font &f, const char *s, float cx, float y, float tam, Color c) { texto(f, s, cx - largura(f, s, tam) / 2, y, tam, c); }
/** Cartão escuro arredondado (fundo dos painéis). */
inline void cartao(float x, float y, float w, float h, unsigned char a = 200) {
  DrawRectangleRounded({x, y, w, h}, std::fmin(0.5f, 14.f / std::fmin(w, h)), 8, Color{18, 20, 24, a});
  DrawRectangleRoundedLinesEx({x, y, w, h}, std::fmin(0.5f, 14.f / std::fmin(w, h)), 8, 1.f, Color{255, 255, 255, 28});
}
/** Texto quebrado em linhas dentro da largura w. Devolve a altura usada. */
inline float quebrar(const Font &f, const char *s, float x, float y, float w, float tam, Color c, bool desenhar = true, bool sombra = false) {
  char linha[512]; std::size_t nl = 0;
  float yy = y;
  const char *p = s;
  while (*p) {
    const char *fim = p; while (*fim && *fim != ' ' && *fim != '\n') ++fim; // próxima palavra
    char teste[512]; const std::size_t lw = std::size_t(fim - p);
    if (nl + 1 + lw >= sizeof teste) break;
    std::memcpy(teste, linha, nl); std::size_t nt = nl;
    if (nt) teste[nt++] = ' ';
    std::memcpy(teste + nt, p, lw); nt += lw; teste[nt] = 0;
    if (nl && largura(f, teste, tam) > w) { // não cabe: fecha a linha
      linha[nl] = 0; if (desenhar) texto(f, linha, x, yy, tam, c, sombra);
      yy += tam * 1.22f; std::memcpy(linha, p, lw); nl = lw;
    } else { std::memcpy(linha, teste, nt); nl = nt; }
    if (*fim == '\n') { linha[nl] = 0; if (desenhar) texto(f, linha, x, yy, tam, c, sombra); yy += tam * 1.22f; nl = 0; } // quebra pedida
    p = *fim ? fim + 1 : fim;
  }
  if (nl) { linha[nl] = 0; if (desenhar) texto(f, linha, x, yy, tam, c, sombra); yy += tam * 1.22f; }
  return yy - y;
}
/** Estrela de 5 pontas (procurado). */
inline void estrela(float cx, float cy, float r, Color c) {
  Vector2 v[10];
  for (int i = 0; i < 10; ++i) { const float a = -1.5707963f + i * 0.6283185f, rr = i % 2 ? r * 0.45f : r; v[i] = {cx + std::cos(a) * rr, cy + std::sin(a) * rr}; }
  for (int i = 0; i < 10; ++i) tri(Vector2{cx, cy}, v[(i + 1) % 10], v[i], c);
}
/** "R$ 1.234,56" (padrão brasileiro). */
inline const char *reais(float v) {
  static char b[40];
  const long long c = (long long)std::llround(std::fabs(v) * 100.0);
  const long long inteiro = c / 100; const int cent = int(c % 100);
  char t[24]; std::snprintf(t, sizeof t, "%lld", inteiro);
  char m[32]; std::size_t n = 0; const std::size_t L = std::strlen(t);
  for (std::size_t i = 0; i < L; ++i) { m[n++] = t[i]; if ((L - i - 1) % 3 == 0 && i + 1 < L) m[n++] = '.'; }
  m[n] = 0;
  std::snprintf(b, sizeof b, "%sR$ %s,%02d", v < 0 ? "-" : "", m, cent);
  return b;
}
}
