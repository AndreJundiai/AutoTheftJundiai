#pragma once
#include "map/Streamer.hpp"
#include "raylib.h"
#include "rlgl.h"
#include <algorithm>
#include <cmath>
/**
 * LETREIROS: o nome real de cada loja (dados do mapa) escrito na fachada, em 3D, só nos mais perto. À noite acendem.
 * Texto direto do atlas da fonte do HUD, num lote só (placas primeiro, letras depois): sem textura por loja e sem alocar.
 */
class Letreiros {
public:
  static constexpr float ALCANCE = 75.f; static constexpr int MAX = 48;
  /** `luz` = claridade do dia (0..1). Dentro de BeginMode3D, depois do que é opaco. */
  void desenhar(const Streamer &mapa, const Camera3D &cam, const Font &fonte, float luz, float noite) {
    if (!pronta) { // tabela código → glifo (Latin-1): o raylib procura em lista a cada letra
      for (int c = 0; c < 256; ++c) glifo[c] = GetGlyphIndex(fonte, c < 32 ? ' ' : c);
      pronta = true;
    }
    int n = 0;
    const float fx = cam.target.x - cam.position.x, fz = cam.target.z - cam.position.z;
    mapa.forEachLetreiro([&](const LetreiroInfo &l) {
      const float dx = l.x - cam.position.x, dz = l.z - cam.position.z, d2 = dx * dx + dz * dz;
      if (d2 > ALCANCE * ALCANCE || dx * l.nx + dz * l.nz > -0.3f || dx * fx + dz * fz < 0 || n >= MAX) return; // longe, de costas ou atrás da câmera
      lista[n++] = &l;
    });
    if (!n) return;
    static constexpr Color FUNDO[6] = {{178, 28, 30, 255}, {24, 74, 142, 255}, {24, 108, 60, 255}, {232, 168, 26, 255}, {240, 238, 232, 255}, {40, 40, 46, 255}};
    static constexpr Color LETRA[6] = {{255, 244, 220, 255}, {255, 255, 255, 255}, {250, 250, 240, 255}, {44, 26, 14, 255}, {150, 22, 28, 255}, {255, 206, 84, 255}};
    const float k = std::clamp(luz + noite * 0.75f, 0.25f, 1.f);
    auto cor = [k](Color c) { rlColor4ub((unsigned char)(c.r * k), (unsigned char)(c.g * k), (unsigned char)(c.b * k), 255); };
    rlBegin(RL_QUADS);
    for (int i = 0; i < n; ++i) {
      const LetreiroInfo &l = *lista[i];
      if (!l.placa) continue;
      cor(FUNDO[l.cor]); rlNormal3f(l.nx, 0, l.nz);
      const float ex = -l.nz, ez = l.nx, h = 0.30f; // (ex,ez): da esquerda para a direita de quem lê
      rlVertex3f(l.x + ex * l.meia, l.y - h, l.z + ez * l.meia); rlVertex3f(l.x + ex * l.meia, l.y + h, l.z + ez * l.meia);
      rlVertex3f(l.x - ex * l.meia, l.y + h, l.z - ez * l.meia); rlVertex3f(l.x - ex * l.meia, l.y - h, l.z - ez * l.meia);
    }
    rlEnd();
    rlSetTexture(fonte.texture.id);
    rlBegin(RL_QUADS);
    const float tw = float(fonte.texture.width), th = float(fonte.texture.height);
    for (int i = 0; i < n; ++i) {
      const LetreiroInfo &l = *lista[i];
      cor(l.placa ? LETRA[l.cor] : WHITE); rlNormal3f(l.nx, 0, l.nz);
      const float ex = l.nz, ez = -l.nx;
      float larg = 0;
      paraCadaLetra(l.nome, [&](int c) { const GlyphInfo &g = fonte.glyphs[glifo[c]]; larg += g.advanceX ? float(g.advanceX) : fonte.recs[glifo[c]].width; });
      const float esc = std::min(0.46f / float(fonte.baseSize), (l.meia * 2.f - 0.25f) / std::max(larg, 1.f));
      const float ox = l.x + l.nx * 0.025f, oz = l.z + l.nz * 0.025f, y0 = l.y + float(fonte.baseSize) * esc * 0.5f;
      float u = -larg * esc * 0.5f;
      paraCadaLetra(l.nome, [&](int c) {
        const int gi = glifo[c]; const GlyphInfo &g = fonte.glyphs[gi]; const Rectangle &r = fonte.recs[gi];
        const float a = u + float(g.offsetX) * esc, b = a + r.width * esc, t = y0 - float(g.offsetY) * esc, q = t - r.height * esc;
        const float s0 = r.x / tw, s1 = (r.x + r.width) / tw, v0 = r.y / th, v1 = (r.y + r.height) / th;
        if (c != ' ') {
          rlTexCoord2f(s0, v1); rlVertex3f(ox + ex * a, q, oz + ez * a); rlTexCoord2f(s1, v1); rlVertex3f(ox + ex * b, q, oz + ez * b);
          rlTexCoord2f(s1, v0); rlVertex3f(ox + ex * b, t, oz + ez * b); rlTexCoord2f(s0, v0); rlVertex3f(ox + ex * a, t, oz + ez * a);
        }
        u += (g.advanceX ? float(g.advanceX) : r.width) * esc;
      });
    }
    rlEnd();
    rlSetTexture(0);
  }
private:
  template <class F> static void paraCadaLetra(const char *s, F &&f) { // UTF-8 → Latin-1 (o resto vira espaço)
    while (*s) {
      const unsigned char a = (unsigned char)*s++;
      if (a < 0x80) { f(int(a)); continue; }
      const unsigned char b = (unsigned char)*s; if (b) ++s;
      if (a == 0xC2 || a == 0xC3) f(((a & 3) << 6) | (b & 0x3F)); else { while ((*s & 0xC0) == 0x80) ++s; f(' '); }
    }
  }
  const LetreiroInfo *lista[MAX]{};
  int glifo[256]{}; bool pronta = false;
};
