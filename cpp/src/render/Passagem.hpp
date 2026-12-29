#pragma once
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include "world/Moldura.hpp"
#include <algorithm>
#include <cmath>
/**
 * PASSAGEM: ver um ambiente pelo vão de uma porta sem furar a parede do mapa (e sem `discard` no shader, caro no celular).
 *  - câmera na rua: desenha a sala só no retângulo da porta, limpa a profundidade e põe um "lacre" (só profundidade) no vão; o mapa vem depois e perde ali.
 *  - câmera dentro: desenha o mapa com o plano de perto encostado na porta (projeção oblíqua), limpa, lacra o vão e desenha a sala em volta.
 * `f`: moldura com v para dentro; o vão vai de u = -meia a meia e de y0 a y1. Nada aloca.
 */
struct Passagem {
  static constexpr float PLANO = -0.06f; // m: o lacre fica um pouco para fora da parede do prédio
  Moldura f{0, 0, 1, 0, 0, 1}; float meia = 1, y0 = 0, y1 = 2;
  float v(const Vector3 &p) const { return (p.x - f.ox) * f.ix + (p.z - f.oz) * f.iz; }
  float u(const Vector3 &p) const { return (p.x - f.ox) * f.ex + (p.z - f.oz) * f.ez; }
  /** Onde o vão cai numa tela de w × h (origem embaixo, como no OpenGL). Falso: não aparece. Dentro de BeginMode3D. */
  bool recorte(int w, int h, int r[4]) const {
    const Matrix V = rlGetMatrixModelview(), P = rlGetMatrixProjection(); float x0 = 1, x1 = -1, b0 = 1, b1 = -1; int atras = 0;
    for (int k = 0; k < 4; ++k) {
      const Vector3 q = Vector3Transform(f.p(k & 1 ? meia : -meia, PLANO, k & 2 ? y1 : y0), V);
      if (q.z > -0.05f) { ++atras; continue; }
      const float x = (P.m0 * q.x + P.m8 * q.z) / -q.z, y = (P.m5 * q.y + P.m9 * q.z) / -q.z; x0 = std::min(x0, x); x1 = std::max(x1, x); b0 = std::min(b0, y); b1 = std::max(b1, y);
    }
    if (atras == 4) return false;
    if (atras) { x0 = b0 = -1; x1 = b1 = 1; } // um canto atrás da câmera: vale a tela toda
    x0 = std::max(x0, -1.f); x1 = std::min(x1, 1.f); b0 = std::max(b0, -1.f); b1 = std::min(b1, 1.f); if (x0 >= x1 || b0 >= b1) return false;
    r[0] = std::max(0, int((x0 * 0.5f + 0.5f) * float(w)) - 1); r[1] = std::max(0, int((b0 * 0.5f + 0.5f) * float(h)) - 1);
    r[2] = std::min(w - r[0], int((x1 - x0) * 0.5f * float(w)) + 3); r[3] = std::min(h - r[1], int((b1 - b0) * 0.5f * float(h)) + 3); return true;
  }
  static void cortar(const int r[4]) { rlDrawRenderBatchActive(); rlEnableScissorTest(); rlScissor(r[0], r[1], r[2], r[3]); }
  /** Apaga só a profundidade (no corte em uso); a imagem fica. */
  static void limparFundo() { rlDrawRenderBatchActive(); rlColorMask(false, false, false, false); rlClearScreenBuffers(); rlColorMask(true, true, true, true); }
  static void inteiro() { rlDrawRenderBatchActive(); rlDisableScissorTest(); }
  /** Só profundidade no vão: o que for desenhado depois, atrás da porta, não aparece por cima. */
  void lacrar() const {
    rlDrawRenderBatchActive(); rlColorMask(false, false, false, false); rlDisableBackfaceCulling(); rlSetTexture(rlGetTextureIdDefault()); rlBegin(RL_QUADS); rlColor4ub(0, 0, 0, 255);
    for (const auto &c : {Vector2{-meia, y0}, Vector2{meia, y0}, Vector2{meia, y1}, Vector2{-meia, y1}}) { const Vector3 q = f.p(c.x, PLANO, c.y); rlTexCoord2f(0, 0); rlVertex3f(q.x, q.y, q.z); }
    rlEnd(); rlSetTexture(0); rlDrawRenderBatchActive(); rlEnableBackfaceCulling(); rlColorMask(true, true, true, true);
  }
  /** Projeção com o plano de perto no vão (Lengyel): o que está entre a câmera e a rua some, inclusive a parede do prédio. */
  Matrix obliqua() const {
    Matrix P = rlGetMatrixProjection(); const Matrix V = rlGetMatrixModelview();
    // plano no mundo: -v + PLANO >= 0; na vista: n' = R·n, d' = -(ponto do plano · n')
    const Vector3 n0{-f.ix, 0, -f.iz}, n{V.m0 * n0.x + V.m4 * n0.y + V.m8 * n0.z, V.m1 * n0.x + V.m5 * n0.y + V.m9 * n0.z, V.m2 * n0.x + V.m6 * n0.y + V.m10 * n0.z};
    const Vector3 q = Vector3Transform(f.p(0, PLANO, y0), V); const float d = -Vector3DotProduct(n, q); const auto sinal = [](float a) { return a > 0 ? 1.f : a < 0 ? -1.f : 0.f; };
    const float qx = (sinal(n.x) + P.m8) / P.m0, qy = (sinal(n.y) + P.m9) / P.m5, qw = (1.f + P.m10) / P.m14, s = 2.f / (n.x * qx + n.y * qy - n.z + d * qw);
    P.m2 = n.x * s; P.m6 = n.y * s; P.m10 = n.z * s + 1.f; P.m14 = d * s; return P;
  }
};
