#include "ui/Toque.hpp"
#include "game/Radio.hpp"
#include "ui/Escala.hpp"
#include "render/Hud.hpp"
#include "raymath.h"
#include <cmath>

using Ui::gUi; using Ui::uiW; using Ui::uiH;

namespace ToqueUi {
BotoesToque botoes() { return botoesEm(uiW(), uiH()); }
BotoesToque botoesEm(float W, float H) {
  BotoesToque b{};
  b.rE = 39; b.rM = 29; b.rT = 24;                                   // 78, 58 e 48 px
  const float col2 = W - 22 - b.rE, col1 = W - 22 - 2 * b.rE - 14 - b.rM;
  b.e = {col2, H - 26 - b.rE};
  b.taxi = {col1, H - 26 - b.rM};
  b.freio = {col1, H - 26 - 2 * b.rM - 14 - b.rM};
  b.buzina = {col1 - 2 * b.rM - 14, H - 26 - b.rM};                 // à esquerda do TÁXI (o alto da direita é do minimapa e do GUIA)
  b.guia = {W - 14 - b.rT, 234 + b.rT};                              // abaixo do minimapa (topo, direita)
  b.camera = {b.buzina.x, b.freio.y};                                // em cima da BUZINA/BATER (embaixo do GUIA ela cobria o botão E)
  b.pausa = {W - 194, 188};                                          // à esquerda do minimapa, longe do PULAR
  const bool baixa = b.guia.y + b.rT + 4 > b.e.y - b.rE;             // tela baixa (iPhone deitado com a barra do navegador): não cabe o GUIA entre o minimapa e o E, nem o MENU em cima do ABAIXA
  if (baixa) { b.freio.x -= 11; /* o minimapa desce até ele */ b.guia = {b.camera.x - 2 * b.rT - 6, b.camera.y}; b.pausa = {b.camera.x, b.camera.y - 2 * b.rT - 6}; }
  b.notas = {b.pausa.x, b.pausa.y - 2 * b.rT - 10};                    // em cima do MENU: caderno da fofoca
  b.cel = comNotas ? Vector2{b.notas.x, b.notas.y - 2 * b.rT - 10} : b.notas; // em cima do NOTAS (ou no lugar dele): celular do personagem
  return b;
}
FaixaLivre faixaLivre(float y0, float y1) {
  const BotoesToque b = botoes(); const float folga = 8.f; FaixaLivre f{folga, uiW() - folga};
  const auto corta = [&](Vector2 c, float r) { if (c.y + r > y0 && c.y - r < y1) f.x1 = std::fmin(f.x1, c.x - r - folga); };
  corta(b.e, b.rE); corta(b.freio, b.rM); corta(b.buzina, b.rM); corta(b.taxi, b.rM); corta(b.guia, b.rT); corta(b.camera, b.rT); corta(b.pausa, b.rT); corta(b.cel, b.rT); if (comNotas) corta(b.notas, b.rT);
  if (y1 > uiH() - 160.f) f.x0 = 160.f + folga; // base do joystick
  return f;
}
static bool dentro(Vector2 p, Vector2 c, float r) { const float dx = p.x - c.x, dy = p.y - c.y; return dx * dx + dy * dy <= (r + 6) * (r + 6); }
/** Zona morta de um eixo, reescalada (a saída ainda vai de 0 a ±1). */
static float eixo(float v, float zona) {
  const float a = std::fabs(v);
  return a <= zona ? 0.f : std::copysign(std::fmin(1.f, (a - zona) / (1.f - zona)), v);
}
void ler(Toque &tq, FrameInput &in) {
  const int n = GetTouchPointCount();
  const float W = uiW(), H = uiH();
  const BotoesToque b = botoes();
  bool eA = false, tA = false, gA = false, vA = false, sA = false, aA = false, nA = false, cA = false, stickViu = false, camViu = false; int rA = 0; Rectangle rr[Radio::BOTOES]; Radio::botoes(rr, W);
  const bool pulavaAntes = tq.freio; tq.freio = tq.buzina = false;
  for (int i = 0; i < n; ++i) {
    const Vector2 p = Vector2Scale(GetTouchPosition(i), 1.f / gUi);
    const int id = GetTouchPointId(i);
    if (id == tq.stickId) { stickViu = true; continue; } // segue no joystick mesmo saindo da área
    if (id == tq.camId) { // segue girando a câmera
      in.lookYaw = -(p.x - tq.camAntes.x) * 0.008f; in.lookPitch = (p.y - tq.camAntes.y) * 0.005f; tq.camAntes = p; camViu = true; continue;
    }
    if (tq.dirigindo && p.y < 60) for (int k = 0; k < Radio::BOTOES; ++k) if (CheckCollisionPointRec(p, rr[k])) rA = k + 1;
    if (rA) continue;
    if (dentro(p, b.e, b.rE)) eA = true;
    else if (dentro(p, b.freio, b.rM)) tq.freio = true; // a pé, o mesmo lugar é o PULAR
    else if (tq.dirigindo && dentro(p, b.buzina, b.rM)) tq.buzina = true;
    else if (!tq.dirigindo && dentro(p, b.buzina, b.rM)) sA = true;
    else if (!tq.dirigindo && dentro(p, b.camera, b.rT)) aA = true;
    else if (dentro(p, b.taxi, b.rM)) tA = true;
    else if (dentro(p, b.guia, b.rT)) gA = true;
    else if (comNotas && dentro(p, b.notas, b.rT)) nA = true;
    else if (dentro(p, b.cel, b.rT)) cA = true;
    else if (dentro(p, b.pausa, b.rT)) tq.pausa = true;
    else if (tq.dirigindo && dentro(p, b.camera, b.rT)) vA = true;
    else if (tq.stickId < 0 && p.x < W * 0.42f && p.y > H * 0.38f) { tq.stickId = id; tq.stickO = p; stickViu = true; }
    else if (tq.camId < 0) { tq.camId = id; tq.camAntes = p; camViu = true; }
  }
  if (rA && rA != tq.tRadio) tq.radio = rA; // borda de subida
  tq.tRadio = rA;
  tq.sobe = tq.voo && tA; const bool desce = tq.voo && (sA || tq.freio); // aeronave: TÁXI vira ACELERA/SOBE; BATER vira FREIA/DESCE
  const bool rA2 = tq.voo && tq.rota && aA; if (rA2 && !tq.tRota) in.camera = true; tq.tRota = rA2; // quem abre a lista é o laço do jogo, como a tecla V
  if (tq.dentro || tq.voo) sA = aA = tA = false; else if (tq.nada) sA = aA = false;
  if (tq.voo) { tq.freio = false; tq.descendo = desce; } else tq.descendo = false;
  tq.jx = tq.jy = 0;
  const AjusteJoystick &aj = tq.ajuste;
  float ux = 0, uy = 0, bruto = 0; // direção do dedo (unitária) e deflexão bruta (0..1)
  if (stickViu) {
    for (int i = 0; i < n; ++i) if (GetTouchPointId(i) == tq.stickId) {
      const Vector2 p = Vector2Scale(GetTouchPosition(i), 1.f / gUi);
      float dx = p.x - tq.stickO.x, dy = p.y - tq.stickO.y;
      float d = std::sqrt(dx * dx + dy * dy);
      const float R = aj.raio;
      if (d > R && aj.arrasta > 0) { // base flutuante segue o dedo: o pino fica na borda e voltar responde na hora
        tq.stickO.x += dx * (1.f - R / d); tq.stickO.y += dy * (1.f - R / d);
        dx = p.x - tq.stickO.x; dy = p.y - tq.stickO.y; d = R;
      }
      const float k = d > R ? R / d : 1.f;
      tq.jx = dx * k / R; tq.jy = dy * k / R; // posição do pino (desenho)
      bruto = std::fmin(1.f, d / R);
      if (d > 1e-3f) { ux = dx / d; uy = dy / d; }
    }
  } else tq.stickId = -1;
  // curva: zona morta → 0, `cheio` → 1 (o que sobra até a borda é correr)
  const float m = Clamp((bruto - aj.zonaMorta) / (aj.cheio - aj.zonaMorta), 0.f, 1.f);
  if (!camViu) tq.camId = -1;
  tq.e = eA && !tq.e ? (in.pressE = true, true) : eA; // borda de subida = apertou
  if (tq.voo) { in.run = tq.voo == 1 ? tq.sobe : tq.descendo; in.handbrake = tq.voo == 1 ? tq.descendo : tq.sobe; }
  if (tq.dirigindo) { // cada eixo com a sua zona morta, reescalado para chegar a 100%
    in.fwd = eixo(-uy * m, aj.zonaEixo); in.side = eixo(ux * m, aj.zonaEixo);
  } else { in.fwd = -uy * m; in.side = ux * m; }
  in.handbrake = in.handbrake || (tq.dirigindo && tq.freio);
  in.pular = in.pular || (!tq.dirigindo && tq.freio && !pulavaAntes);
  in.run = in.run || (!tq.dirigindo && !tq.voo && bruto >= aj.correrA); // joystick perto da borda = correr (como no JS)
  if (vA && !tq.v) in.camera = true;
  if (sA && !tq.soco) { tq.tSoco = GetTime(); tq.empurrou = false; }
  if (sA && !tq.empurrou && GetTime() - tq.tSoco > 0.28) { in.empurrar = true; tq.empurrou = true; }
  if (!sA && tq.soco && !tq.empurrou) in.golpe = true;
  if (aA && !tq.agacha) in.agachar = true;
  if (nA && !tq.tNotas) tq.notas = true; // quem abre é o laço do jogo
  if (cA && !tq.tCel) tq.cel = true;
  tq.tCel = cA; tq.tNotas = nA; tq.t = tA; tq.g = gA; tq.v = vA; tq.soco = sA; tq.agacha = aA;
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
  const Vector2 k{c.x + tq.jx * tq.ajuste.raio, c.y + tq.jy * tq.ajuste.raio};
  DrawCircleV({k.x, k.y + 2}, 25, Color{0, 0, 0, (unsigned char)(60 * a / 255)});
  DrawCircleV(k, 25, Color{255, 255, 255, (unsigned char)(204 * a / 255)});
  botao(fb, b.e, b.rE, "E", 30, tq.e);
  if (comNotas) botao(fb, b.notas, b.rT, "NOTAS", 10, tq.tNotas); botao(fb, b.cel, b.rT, "CELULAR", 8.5f, tq.tCel);
  if (tq.novas > 0) { DrawCircleV({b.cel.x + 15, b.cel.y - 15}, 8, Color{178, 50, 50, 255}); Hud::texto(fb, TextFormat("%d", tq.novas), b.cel.x + 12, b.cel.y - 21, 11, WHITE, false); }
  if (tq.voo) { const bool a = tq.voo == 1; botao(fb, b.taxi, b.rM, a ? "ACELERA" : "SOBE", a ? 10 : 13, tq.sobe); botao(fb, b.buzina, b.rM, a ? "FREIA" : "DESCE", 12, tq.descendo); if (tq.rota) botao(fb, b.camera, b.rT, "ROTA", 11, tq.tRota); botao(fb, b.guia, b.rT, "GUIA", 11, tq.g); botao(fb, b.pausa, b.rT, "MENU", 10, false); return; }
  if (tq.dirigindo) { botao(fb, b.freio, b.rM, "FREIO", 12, tq.freio); botao(fb, b.buzina, b.rM, "BUZINA", 11, tq.buzina); botao(fb, b.camera, b.rT, "CÂM", 11, tq.v); }
  else { botao(fb, b.freio, b.rM, tq.nada ? "RÁPIDO" : "PULAR", tq.nada ? 11 : 12, tq.freio); if (!tq.dentro && !tq.nada) { botao(fb, b.buzina, b.rM, "BATER", 12, tq.soco); botao(fb, b.camera, b.rT, "ABAIXA", 9, tq.agacha); } }
  if (!tq.dentro) botao(fb, b.taxi, b.rM, "TÁXI", 14, tq.t);
  botao(fb, b.guia, b.rT, "GUIA", 11, tq.g);
  botao(fb, b.pausa, b.rT, "MENU", 10, false);
}
}
