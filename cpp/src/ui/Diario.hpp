#pragma once
#include "raylib.h"
#include "core/Entrada.hpp"
#include "game/Missions.hpp"
#include "render/Hud.hpp"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
/**
 * DIÁRIO DO ANDRÉ (aberto pela pausa): o objetivo de agora e o que já aconteceu, do mais novo para o mais antigo. Os textos vêm do
 * roteiro (campo `diario` da missão) e mudam com as decisões. São montados ao abrir: por quadro só se desenha. Medidas no espaço
 * lógico do HUD (ui/Escala.hpp).
 */
namespace Diario {
enum class Acao { NADA, MARCADOR, VOLTAR };
struct Pagina { std::string titulo, texto; };
struct Estado { bool aberto = false; float rolar = 0, total = 0; int apertado = -1; std::vector<Pagina> paginas; };

inline void abrir(Estado &e, Missions &m) {
  e = Estado{}; e.aberto = true;
  if (!m.terminou()) { Pagina p; std::string r; m.diario(m.missao(), p.titulo, r); p.titulo = "Agora: " + p.titulo; p.texto = m.emPausa() ? "Esperando uma ligação." : m.objetivo(); e.paginas.push_back(std::move(p)); }
  for (int k = std::min(m.missao(), m.total()) - 1; k >= 0; --k) { Pagina p; m.diario(k, p.titulo, p.texto); e.paginas.push_back(std::move(p)); }
}

inline Acao quadro(Estado &e, const Hud::Fontes &f, float W, float H, float esc, ComandoMenu c, bool marcador) {
  const float w = std::fmin(720.f, W - 40.f), x = (W - w) * 0.5f, topo = 58.f, base = H - 66.f, col = w - 36.f;
  DrawRectangle(0, 0, int(W) + 1, int(H) + 1, Color{8, 10, 20, 200});
  Hud::textoCentro(f.bold, "DIÁRIO", W * 0.5f, 14, 28, Color{255, 212, 0, 255});
  const Vector2 m{GetMousePosition().x / esc, GetMousePosition().y / esc};
  if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && m.y < base) e.rolar -= GetMouseDelta().y / esc; // dedo ou mouse arrasta
  e.rolar = std::clamp(e.rolar - GetMouseWheelMove() * 48.f + float(c.passo) * 60.f, 0.f, std::fmax(0.f, e.total - (base - topo)));
  BeginScissorMode(int(x * esc), int(topo * esc), int(w * esc), int((base - topo) * esc));
  float y = topo - e.rolar;
  for (std::size_t k = 0; k < e.paginas.size(); ++k) {
    const Pagina &p = e.paginas[k]; const bool agora = k == 0 && p.titulo.compare(0, 6, "Agora:") == 0;
    const float h = Hud::quebrar(f.reg, p.texto.c_str(), 0, 0, col, 16, WHITE, false) + 42.f;
    if (y + h > topo && y < base) {
      Hud::cartao(x, y, w, h, 170);
      if (agora) DrawRectangleRounded({x, y, 5, h}, 1.f, 4, Color{255, 212, 0, 255});
      Hud::texto(f.bold, p.titulo.c_str(), x + 18, y + 9, 18, agora ? Color{255, 212, 0, 255} : Color{125, 210, 255, 255}, false);
      Hud::quebrar(f.reg, p.texto.c_str(), x + 18, y + 33, col, 16, RAYWHITE);
    }
    y += h + 9.f;
  }
  e.total = y + e.rolar - topo;
  EndScissorMode();
  Acao a = c.voltar ? Acao::VOLTAR : c.ok ? Acao::MARCADOR : Acao::NADA;
  const char *rot[2] = {marcador ? "MARCADOR NO MAPA: SIM" : "MARCADOR NO MAPA: NÃO", "VOLTAR"};
  const float lw[2] = {270.f, 130.f}; float bx = (W - lw[0] - lw[1] - 12.f) * 0.5f;
  for (int k = 0; k < 2; ++k) {
    const Rectangle r{bx, H - 54.f, lw[k], 42.f}; bx += lw[k] + 12.f;
    const bool em = CheckCollisionPointRec(m, r);
    if (em && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) e.apertado = k;
    if (em && IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && e.apertado == k) a = k == 0 ? Acao::MARCADOR : Acao::VOLTAR;
    DrawRectangleRounded(r, 0.28f, 8, em ? Color{255, 212, 0, 255} : Color{0, 0, 0, 170}); DrawRectangleRoundedLinesEx(r, 0.28f, 8, 2.f, Color{255, 255, 255, 85});
    Hud::texto(f.bold, rot[k], r.x + r.width * 0.5f - Hud::largura(f.bold, rot[k], 16) * 0.5f, r.y + 12.f, 16, em ? Color{17, 17, 17, 255} : RAYWHITE, false);
  }
  if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) e.apertado = -1;
  return a;
}
}
