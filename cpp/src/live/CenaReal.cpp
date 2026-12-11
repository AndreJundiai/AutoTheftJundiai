#include "live/CenaReal.hpp"

#include "rlgl.h"

#include <cmath>
#include <cstdio>

namespace CenaReal {
namespace {
constexpr float DIST_CENA = 260.f;   // m: até aqui desenha a cena completa
constexpr float DIST_FEIXE = 900.f;  // m: até aqui desenha o feixe de luz
constexpr float DIST_CARTAO = 45.f;  // m: perto assim aparece o cartão com a manchete

const Color LARANJA{255, 120, 20, 255}, BRANCO{240, 240, 240, 255};

void cone(float x, float y, float z) {
  DrawCylinder({x, y, z}, 0.02f, 0.2f, 0.7f, 8, LARANJA);
  DrawCylinder({x, y + 0.3f, z}, 0.12f, 0.15f, 0.12f, 8, BRANCO);
}

/** Giroflex em cima de um poste/carro: alterna vermelho e azul. */
void giroflex(float x, float y, float z, float simT, float fase) {
  const bool a = int((simT + fase) * 5.f) % 2 == 0;
  DrawCube({x - 0.35f, y, z}, 0.5f, 0.18f, 0.25f, a ? Color{255, 30, 30, 255} : Color{90, 10, 10, 255});
  DrawCube({x + 0.35f, y, z}, 0.5f, 0.18f, 0.25f, a ? Color{20, 20, 90, 255} : Color{40, 90, 255, 255});
}

/** Carro simples (caixa + cabine) girado `ang` graus em torno de Y. */
void carro(float x, float y, float z, float ang, Color c) {
  rlPushMatrix();
  rlTranslatef(x, y, z);
  rlRotatef(ang, 0, 1, 0);
  DrawCube({0, 0.55f, 0}, 1.8f, 0.7f, 4.2f, c);
  DrawCube({0, 1.1f, -0.2f}, 1.6f, 0.55f, 2.2f, Color{40, 50, 60, 255});
  rlPopMatrix();
}
} // namespace

Color cor(Live::TipoEvento t) {
  switch (t) {
  case Live::TipoEvento::Acidente: return Color{255, 90, 40, 255};
  case Live::TipoEvento::Roubo: return Color{70, 120, 255, 255};
  case Live::TipoEvento::Transito: return Color{255, 190, 0, 255};
  case Live::TipoEvento::Alagamento: return Color{60, 200, 255, 255};
  case Live::TipoEvento::Incendio: return Color{255, 50, 20, 255};
  default: return WHITE;
  }
}

void desenhar3D(const Live::Noticias &n, Vector3 cam, float simT, AlturaFn altura, void *ud) {
  for (int i = 0; i < n.n; ++i) {
    const Live::EventoReal &e = n.eventos[std::size_t(i)];
    const float dx = e.x - cam.x, dz = e.z - cam.z, d = std::sqrt(dx * dx + dz * dz);
    if (d > DIST_FEIXE) continue;
    const float y = altura ? altura(ud, e.x, e.z) : 0.f;
    Color fc = cor(e.tipo); fc.a = 70;
    DrawCylinder({e.x, y, e.z}, 0.5f, 0.5f, 45.f, 8, fc); // feixe de luz (acha de longe)
    if (d > DIST_CENA) continue;
    const float fase = float(e.id % 97u) * 0.01f;
    switch (e.tipo) {
    case Live::TipoEvento::Acidente:
      carro(e.x - 1.2f, y, e.z, 25.f, Color{150, 20, 25, 255});
      carro(e.x + 1.6f, y, e.z + 2.4f, -70.f, Color{200, 200, 205, 255});
      for (int k = 0; k < 6; ++k) { const float a = float(k) * 1.047f; cone(e.x + std::cos(a) * 6.f, y, e.z + std::sin(a) * 6.f); }
      DrawCylinder({e.x - 5.f, y, e.z - 3.f}, 0.06f, 0.06f, 2.2f, 6, Color{60, 60, 60, 255});
      giroflex(e.x - 5.f, y + 2.3f, e.z - 3.f, simT, fase);
      break;
    case Live::TipoEvento::Roubo:
      carro(e.x - 3.f, y, e.z, 90.f, Color{230, 230, 235, 255});
      giroflex(e.x - 3.f, y + 1.5f, e.z, simT, fase);
      carro(e.x + 4.f, y, e.z + 3.f, 10.f, Color{230, 230, 235, 255});
      giroflex(e.x + 4.f, y + 1.5f, e.z + 3.f, simT, fase + 0.1f);
      for (int k = 0; k < 4; ++k) { // fita zebrada amarela em volta (quadrado de 14 m)
        const float a = float(k) * 1.5708f, ca = std::cos(a), sa = std::sin(a);
        DrawCube({e.x + ca * 7.f, y + 1.f, e.z + sa * 7.f}, std::fabs(sa) * 14.f + 0.05f, 0.08f, std::fabs(ca) * 14.f + 0.05f, Color{255, 220, 0, 255});
      }
      break;
    case Live::TipoEvento::Transito:
      for (int k = -4; k <= 4; ++k) cone(e.x + float(k) * 2.f, y, e.z);
      DrawCube({e.x, y + 1.3f, e.z - 1.5f}, 1.6f, 1.1f, 0.1f, int((simT + fase) * 2.f) % 2 ? Color{255, 190, 0, 255} : Color{90, 60, 0, 255});
      break;
    case Live::TipoEvento::Alagamento:
      DrawCylinder({e.x, y + 0.04f, e.z}, 14.f, 14.f, 0.06f, 28, Color{70, 120, 150, 150});
      break;
    case Live::TipoEvento::Incendio: {
      for (int k = 0; k < 5; ++k) {
        const float t = simT * 6.f + float(k) * 1.3f, h = 1.2f + 0.6f * std::sin(t);
        DrawCube({e.x + float(k - 2) * 0.7f, y + h * 0.5f, e.z + 0.3f * std::cos(t)}, 0.6f, h, 0.6f, k % 2 ? Color{255, 90, 0, 230} : Color{255, 200, 40, 230});
      }
      for (int k = 0; k < 4; ++k) {
        const float s = std::fmod(simT * 0.6f + float(k) * 0.25f, 1.f);
        DrawSphere({e.x + s * 2.f, y + 2.f + s * 9.f, e.z}, 0.8f + s * 2.2f, Color{50, 50, 55, (unsigned char)(150 * (1.f - s))});
      }
      break;
    }
    default: break;
    }
  }
}

void desenharCartao(const Live::Noticias &n, float px, float pz, const Hud::Fontes &f, float W, float H) {
  int melhor = -1; float md = DIST_CARTAO;
  for (int i = 0; i < n.n; ++i) {
    const Live::EventoReal &e = n.eventos[std::size_t(i)];
    const float d = std::hypot(e.x - px, e.z - pz);
    if (d < md) { md = d; melhor = i; }
  }
  if (melhor < 0) return;
  const Live::EventoReal &e = n.eventos[std::size_t(melhor)];
  const float w = std::fmin(360.f, W - 40.f), x = (W - w) * 0.5f, y = H * 0.16f;
  const float hTit = Hud::quebrar(f.reg, e.titulo, 0, 0, w - 24.f, 11.f, WHITE, false);
  Hud::cartao(x, y, w, 40.f + hTit, 215);
  DrawRectangle(int(x), int(y + 8), 4, int(24 + hTit), cor(e.tipo));
  static char cab[160];
  std::snprintf(cab, sizeof cab, "NOTÍCIA REAL · %s%s%s", e.rotulo, e.localExato ? " · " : " · local aproximado", e.localExato ? e.lugar : "");
  Hud::texto(f.bold, cab, x + 12, y + 8, 10.f, cor(e.tipo), false);
  Hud::quebrar(f.reg, e.titulo, x + 12, y + 22, w - 24.f, 11.f, WHITE);
  static char fonte[80];
  std::snprintf(fonte, sizeof fonte, "Fonte: %s", e.fonte);
  Hud::texto(f.reg, fonte, x + 12, y + 26 + hTit, 8.5f, Color{190, 190, 190, 255}, false);
}

int pontos(const Live::Noticias &n, Minimapa::Ponto *out, int cap) {
  int k = 0;
  for (int i = 0; i < n.n && k < cap; ++i) {
    const Live::EventoReal &e = n.eventos[std::size_t(i)];
    out[k++] = Minimapa::Ponto{e.x, e.z, cor(e.tipo)};
  }
  return k;
}
} // namespace CenaReal
