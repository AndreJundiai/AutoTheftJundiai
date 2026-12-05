#include "ui/Toque.hpp"
#include "ui/Escala.hpp"
#include "render/Hud.hpp"
#include "raymath.h"
#include <cmath>

using Ui::gUi; using Ui::uiW; using Ui::uiH;

namespace ToqueUi {
BotoesToque botoes() {
  const float W = uiW(), H = uiH();
  BotoesToque b{};
  b.rE = 39; b.rM = 29; b.rT = 21;                                   // 78, 58 e 42 px (como no JS)
  const float col2 = W - 22 - b.rE, col1 = W - 22 - 2 * b.rE - 14 - b.rM;
  b.e = {col2, H - 26 - b.rE};
  b.taxi = {col1, H - 26 - b.rM};
  b.freio = {col1, H - 26 - 2 * b.rM - 14 - b.rM};
  b.buzina = {col1 - 2 * b.rM - 14, H - 26 - b.rM};                 // à esquerda do TÁXI (o alto da direita é do minimapa e do GUIA)
  b.guia = {W - 14 - b.rT, 234 + b.rT};                              // abaixo do minimapa (topo, direita)
  return b;
}
static bool dentro(Vector2 p, Vector2 c, float r) { const float dx = p.x - c.x, dy = p.y - c.y; return dx * dx + dy * dy <= (r + 6) * (r + 6); }
void ler(Toque &tq, FrameInput &in) {
  const int n = GetTouchPointCount();
  const float W = uiW(), H = uiH();
  const BotoesToque b = botoes();
  bool eA = false, tA = false, gA = false, stickViu = false, camViu = false;
  tq.freio = tq.buzina = false;
  for (int i = 0; i < n; ++i) {
    const Vector2 p = Vector2Scale(GetTouchPosition(i), 1.f / gUi);
    const int id = GetTouchPointId(i);
    if (id == tq.stickId) { stickViu = true; continue; } // segue no joystick mesmo saindo da área
    if (id == tq.camId) { // segue girando a câmera
      in.lookYaw = -(p.x - tq.camAntes.x) * 0.008f; in.lookPitch = (p.y - tq.camAntes.y) * 0.005f; tq.camAntes = p; camViu = true; continue;
    }
    if (dentro(p, b.e, b.rE)) eA = true;
    else if (tq.dirigindo && dentro(p, b.freio, b.rM)) tq.freio = true;
    else if (tq.dirigindo && dentro(p, b.buzina, b.rM)) tq.buzina = true;
    else if (dentro(p, b.taxi, b.rM)) tA = true;
    else if (dentro(p, b.guia, b.rT)) gA = true;
    else if (tq.stickId < 0 && p.x < W * 0.42f && p.y > H * 0.38f) { tq.stickId = id; tq.stickO = p; stickViu = true; }
    else if (tq.camId < 0) { tq.camId = id; tq.camAntes = p; camViu = true; }
  }
  tq.jx = tq.jy = 0;
  if (stickViu) {
    for (int i = 0; i < n; ++i) if (GetTouchPointId(i) == tq.stickId) {
      const Vector2 p = Vector2Scale(GetTouchPosition(i), 1.f / gUi);
      const float dx = p.x - tq.stickO.x, dy = p.y - tq.stickO.y, d = std::sqrt(dx * dx + dy * dy), R = 55.f, k = d > R ? R / d : 1.f;
      tq.jx = dx * k / R; tq.jy = dy * k / R;
    }
  } else tq.stickId = -1;
  if (!camViu) tq.camId = -1;
  tq.e = eA && !tq.e ? (in.pressE = true, true) : eA; // borda de subida = apertou
  in.fwd = -tq.jy; in.side = tq.jx; in.handbrake = in.handbrake || tq.freio;
  in.run = in.run || (!tq.dirigindo && std::sqrt(tq.jx * tq.jx + tq.jy * tq.jy) > 0.95f); // joystick no limite = correr (como no JS)
  tq.t = tA; tq.g = gA;
}
/** Botão redondo do JS: fundo escuro translúcido, borda clara; amarelo enquanto apertado. */
static void botao(const Font &f, Vector2 c, float r, const char *rot, float tam, bool apertado) {
  DrawCircleV(c, r, apertado ? Color{255, 212, 0, 170} : Color{0, 0, 0, 102});
  DrawRing(c, r - 2, r, 0, 360, 40, Color{255, 255, 255, 136});
  const float lw = Hud::largura(f, rot, tam);
  Hud::texto(f, rot, c.x - lw / 2, c.y - tam * 0.6f, tam, apertado ? Color{17, 17, 17, 255} : RAYWHITE, !apertado);
}
void desenhar(const Toque &tq, const Font &fb, bool soGuia) {
  const float H = uiH();
  const BotoesToque b = botoes();
  if (soGuia) { botao(fb, b.guia, b.rT, "GUIA", 11, tq.g); return; } // Guia aberto: só o botão que fecha
  // joystick: base de 120 px (no lugar do dedo, ou parada no canto com 55% de opacidade) e pino de 50 px
  const bool ativo = tq.stickId >= 0;
  const Vector2 c = ativo ? tq.stickO : Vector2{40 + 60, H - 40 - 60};
  const unsigned char a = ativo ? 255 : 140;
  DrawCircleV(c, 60, Color{255, 255, 255, (unsigned char)(26 * a / 255)});
  DrawRing(c, 58, 60, 0, 360, 48, Color{255, 255, 255, (unsigned char)(85 * a / 255)});
  const Vector2 k{c.x + tq.jx * 55, c.y + tq.jy * 55};
  DrawCircleV({k.x, k.y + 2}, 25, Color{0, 0, 0, (unsigned char)(60 * a / 255)});
  DrawCircleV(k, 25, Color{255, 255, 255, (unsigned char)(204 * a / 255)});
  botao(fb, b.e, b.rE, "E", 30, tq.e);
  if (tq.dirigindo) { botao(fb, b.freio, b.rM, "FREIO", 12, tq.freio); botao(fb, b.buzina, b.rM, "BUZINA", 11, tq.buzina); }
  botao(fb, b.taxi, b.rM, "TÁXI", 14, tq.t);
  botao(fb, b.guia, b.rT, "GUIA", 11, tq.g);
}
}
