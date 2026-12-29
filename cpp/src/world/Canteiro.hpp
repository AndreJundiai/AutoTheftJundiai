#pragma once
#include "raymath.h"
#include "world/PatioShopping.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
/** Ferramentas de quem monta um estacionamento (o pátio aberto e a garagem coberta): pinturas do chão, caixas, muros, máquinas e placas. */
namespace CoresPatio {
constexpr Color BRANCO{226, 226, 220, 255}, AMARELO{232, 184, 32, 255}, AZUL{40, 92, 176, 255}, VERDE{44, 150, 84, 255}, MURO{186, 184, 178, 255}, FAIXA_MINI{196, 44, 112, 255}, TEAL{38, 164, 170, 255}, METAL{84, 88, 94, 255}, ESCURO{36, 40, 46, 255}, PISO{78, 79, 82, 255}, PASSEIO{168, 164, 154, 255};
}
/** Obra do pátio: as peças sempre em (a, w), acompanhando a altura do piso. */
struct Canteiro {
  Patio &p; static constexpr Color FAIXA_MINI = CoresPatio::FAIXA_MINI, MURO = CoresPatio::MURO, TEAL = CoresPatio::TEAL, BRANCO = CoresPatio::BRANCO;
  Vector3 em(float a, float w, float y) const { return p.p(a, w, p.alto(a, w) + y); }
  /** Retângulo pintado no chão, em pedaços de até 1 m para seguir o piso. */
  void tinta(float a0, float a1, float w0, float w1, Color c, float y = 0.02f) {
    const int na = std::max(1, int(std::ceil(a1 - a0))), nw = std::max(1, int(std::ceil(w1 - w0)));
    for (int i = 0; i < na; ++i) for (int j = 0; j < nw; ++j) { const float x0 = a0 + (a1 - a0) * float(i) / float(na), x1 = a0 + (a1 - a0) * float(i + 1) / float(na), y0 = w0 + (w1 - w0) * float(j) / float(nw), y1 = w0 + (w1 - w0) * float(j + 1) / float(nw);
      Vector3 q[4] = {em(x0, y0, y), em(x1, y0, y), em(x1, y1, y), em(x0, y1, y)}, c0 = em((x0 + x1) * 0.5f, (y0 + y1) * 0.5f, -5.f); p.solo.quadOut(q[0], q[1], q[2], q[3], c, c0); }
  }
  /** Seta no chão apontando para (da, dw) = ±1 num dos eixos. */
  void seta(float a, float w, int da, int dw) {
    const auto pt = [&](float fr, float la) { return em(a + float(da) * fr + float(dw) * la, w + float(dw) * fr + float(da) * la, 0.02f); }; const Vector3 abaixo = em(a, w, -5.f);
    p.solo.quadOut(pt(-1.2f, -0.09f), pt(0.3f, -0.09f), pt(0.3f, 0.09f), pt(-1.2f, 0.09f), BRANCO, abaixo); p.solo.quadOut(pt(0.3f, -0.38f), pt(1.2f, 0), pt(1.2f, 0), pt(0.3f, 0.38f), BRANCO, abaixo);
  }
  /** Caixa de pé no piso (y a partir do chão no centro dela). */
  void caixa(float a0, float a1, float w0, float w1, float y0, float y1, Color c, bool solida = true, float mat = Mat::LISO) {
    const float am = (a0 + a1) * 0.5f, wm = (w0 + w1) * 0.5f, h = p.alto(am, wm); const Vector3 q[8] = {p.p(a0, w0, h + y0), p.p(a1, w0, h + y0), p.p(a1, w1, h + y0), p.p(a0, w1, h + y0), p.p(a0, w0, h + y1), p.p(a1, w0, h + y1), p.p(a1, w1, h + y1), p.p(a0, w1, h + y1)}, meio = p.p(am, wm, h + (y0 + y1) * 0.5f);
    constexpr int F[6][4] = {{4, 5, 6, 7}, {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}, {0, 1, 2, 3}};
    p.obra.mat = mat; p.obra.param = 0; for (int k = 0; k < (y0 > 0.3f ? 6 : 5); ++k) p.obra.quadOut(q[F[k][0]], q[F[k][1]], q[F[k][2]], q[F[k][3]], c, meio); p.obra.mat = Mat::LISO;
    if (!solida) return; const auto b = std::uint32_t(p.cv.size() / 3); for (const Vector3 &v : q) p.cv.insert(p.cv.end(), {v.x, v.y, v.z});
    for (const auto &k : F) p.ci.insert(p.ci.end(), {b + std::uint32_t(k[0]), b + std::uint32_t(k[1]), b + std::uint32_t(k[2]), b + std::uint32_t(k[0]), b + std::uint32_t(k[2]), b + std::uint32_t(k[3])});
  }
  /** Muro baixo de um ponto a outro (um dos eixos), em lances que acompanham o terreno. */
  void muro(float a0, float w0, float a1, float w1) {
    const float l = std::hypot(a1 - a0, w1 - w0); if (l < 0.05f) return; const int n = std::max(1, int(std::ceil(l / 3.f))); const bool aoLongo = std::fabs(a1 - a0) > std::fabs(w1 - w0);
    for (int k = 0; k < n; ++k) { const float t0 = float(k) / float(n), t1 = float(k + 1) / float(n), x0 = a0 + (a1 - a0) * t0, x1 = a0 + (a1 - a0) * t1, y0 = w0 + (w1 - w0) * t0, y1 = w0 + (w1 - w0) * t1;
      const float ga = aoLongo ? 0.f : 0.09f, gw = aoLongo ? 0.09f : 0.f;
      caixa(std::min(x0, x1) - ga, std::max(x0, x1) + ga, std::min(y0, y1) - gw, std::max(y0, y1) + gw, -0.4f, 0.55f, MURO); caixa(std::min(x0, x1) - ga * 1.3f, std::max(x0, x1) + ga * 1.3f, std::min(y0, y1) - gw * 1.3f, std::max(y0, y1) + gw * 1.3f, 0.55f, 0.65f, k % 2 ? FAIXA_MINI : TEAL, false); }
  }
  void placa(float a, float w, float y, bool praFora, const char *t, float alto) { Patio::Placa q{a, w, p.alto(std::clamp(a, 0.f, p.L), std::clamp(w, 0.f, p.fundo)) + y, praFora, "", alto}; std::snprintf(q.nome, sizeof q.nome, "%s", t); p.placas.push_back(q); }
  /** Máquina do tíquete na entrada e leitor na saída, na janela do motorista. */
  void maquinas() {
    const auto maquina = [&](float a, float w) { caixa(a - 0.2f, a + 0.2f, w - 0.25f, w + 0.25f, 0, 1.3f, FAIXA_MINI); caixa(a - 0.14f, a + 0.14f, w - 0.28f, w + 0.28f, 0.9f, 1.2f, {190, 236, 240, 255}, false, Mat::POSTE_LUZ); };
    const float y = p.rumo(0, 1), ex = std::cos(y), ez = -std::sin(y), da = ex * p.f.ex + ez * p.f.ez, V = Patio::VAO; maquina(p.meio[0] + (da > 0 ? V : -V), p.cancela - 1.9f); maquina(p.meio[1] + (da > 0 ? -V : V), p.cancela + 1.9f); // (cos, -sin) do rumo = esquerda do carro
  }
};
