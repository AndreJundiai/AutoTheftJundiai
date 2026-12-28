#pragma once
#include "core/Entrada.hpp"
#include "raylib.h"
#include "render/Efeitos.hpp"
#include "render/Hud.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
/**
 * COMPARAR EFEITOS (menu de pausa): a cena continua sendo desenhada, com o tempo parado, e cada efeito liga e desliga na hora com o FPS
 * na tela. Colunas nos lados para o meio ficar livre. Só desenha e muda a escolha; nada aloca por quadro, nada é salvo.
 */
namespace PainelEfeitos {
struct Estado { bool aberto = false; int foco = 0, apertado = -1, quadros = 0; float soma = 0, ms = 0; };
inline void abrir(Estado &e) { e = {}; e.aberto = true; }
constexpr int TODOS = Efeitos::N, VOLTAR = Efeitos::N + 1, TOTAL = Efeitos::N + 2;
inline Rectangle caixa(int i, float W, float H) {
  const int porLado = (Efeitos::N + 1) / 2; const float w = std::min(210.f, W * 0.30f), passo = std::min(46.f, (H - 104.f) / float(porLado)), h = passo * 0.84f;
  if (i >= Efeitos::N) return {W * 0.5f + (i == TODOS ? -w - 6.f : 6.f), H - 46.f, w, 34.f};
  return {i < porLado ? 10.f : W - w - 10.f, 46.f + float(i % porLado) * passo, w, h};
}
/** Antes do jogo ler a entrada: escolhe, liga e desliga. Falso = fechou. */
inline bool entrada(Estado &e, Efeitos::Estado &ef, float W, float H, float esc, ComandoMenu c, float dtQuadro) {
  e.soma += dtQuadro; if (++e.quadros, e.soma >= 0.5f) { e.ms = e.soma * 1000.f / float(e.quadros); e.soma = 0; e.quadros = 0; } // média de meio segundo
  if (c.passo) e.foco = (e.foco + c.passo + TOTAL) % TOTAL;
  int escolhido = c.ok ? e.foco : -1; const Vector2 m{GetMousePosition().x / esc, GetMousePosition().y / esc};
  for (int i = 0; i < TOTAL; ++i) {
    if (!CheckCollisionPointRec(m, caixa(i, W, H))) continue;
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) e.apertado = e.foco = i;
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && e.apertado == i) escolhido = i;
  }
  if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) e.apertado = -1;
  if (escolhido >= 0 && escolhido < Efeitos::N) { auto &l = ef.ligado[std::size_t(escolhido)]; if (ef.previsto(escolhido)) { l = !l; e.soma = 0; e.quadros = 0; } }
  if (escolhido == TODOS) { const bool tudo = std::all_of(ef.ligado.begin(), ef.ligado.end(), [](bool b) { return b; }); ef.ligado.fill(!tudo); e.soma = 0; e.quadros = 0; }
  if (escolhido == VOLTAR || c.voltar) e.aberto = false;
  return e.aberto;
}
/**
 * Medição (ATJ_PAUSA + ATJ_CUSTO=1): com a cena parada, liga e desliga cada efeito em rodízio e escreve quanto cada um custa.
 * Mesmo lugar, mesmo processo: a variação da máquina atinge os dois lados por igual. Falso = acabou.
 */
struct Medida { static constexpr int VOLTAS = 5, QUADROS = 7, PULA = 2; int passo = 0, quadro = 0; std::array<std::array<float, VOLTAS>, Efeitos::N + 1> com{}, sem{}; };
inline bool medir(Medida &m, Efeitos::Estado &ef, float dtQuadro) {
  constexpr int LADOS = 2 * (Efeitos::N + 1); const int volta = m.passo / LADOS, i = m.passo % LADOS / 2; const bool liga = m.passo % 2 == volta % 2; // a ordem inverte a cada volta; i = N: tudo
  if (volta >= Medida::VOLTAS) {
    for (int k = 0; k <= Efeitos::N; ++k) { auto &a = m.com[std::size_t(k)], &b = m.sem[std::size_t(k)]; std::sort(a.begin(), a.end()); std::sort(b.begin(), b.end()); const float x = a[Medida::VOLTAS / 2], y = b[Medida::VOLTAS / 2]; std::printf("custo %-20s com %7.2f ms · sem %7.2f ms · diferença %+6.2f ms\n", k < Efeitos::N ? Efeitos::NOME[std::size_t(k)] : "TUDO", double(x), double(y), double(x - y)); }
    ef.ligado.fill(true); return false;
  }
  if (m.quadro > Medida::PULA) (liga ? m.com : m.sem)[std::size_t(i)][std::size_t(volta)] += dtQuadro * 1000.f / float(Medida::QUADROS - Medida::PULA);
  if (++m.quadro > Medida::QUADROS) { m.quadro = 0; ++m.passo; return true; }
  ef.ligado.fill(true); if (!liga) { if (i < Efeitos::N) ef.ligado[std::size_t(i)] = false; else ef.ligado.fill(false); }
  return true;
}
inline void desenhar(const Estado &e, const Efeitos::Estado &ef, const Hud::Fontes &f, float W, float H, const char *qualidade) {
  char t[96]; std::snprintf(t, sizeof t, "%.0f FPS · %.1f ms · %s", e.ms > 0 ? double(1000.f / e.ms) : 0.0, double(e.ms), qualidade);
  DrawRectangleRounded({W * 0.5f - 130.f, 6.f, 260.f, 32.f}, 0.4f, 8, Color{8, 10, 20, 200}); Hud::textoCentro(f.bold, t, W * 0.5f, 13.f, 17, Color{255, 212, 0, 255});
  const bool tudo = std::all_of(ef.ligado.begin(), ef.ligado.end(), [](bool b) { return b; });
  for (int i = 0; i < TOTAL; ++i) {
    const Rectangle r = caixa(i, W, H); const bool sel = e.foco == i, tem = i >= Efeitos::N || ef.previsto(i), on = i < Efeitos::N && ef.nivel(i);
    DrawRectangleRounded(r, 0.28f, 6, Color{8, 10, 20, 190}); if (sel) DrawRectangleRoundedLinesEx(r, 0.28f, 6, 2.f, Color{255, 212, 0, 255});
    const char *nome = i == TODOS ? (tudo ? "DESLIGAR TUDO" : "LIGAR TUDO") : i == VOLTAR ? "VOLTAR" : Efeitos::NOME[i]; const float tam = std::min(13.f, r.height * 0.42f);
    if (i >= Efeitos::N) { Hud::textoCentro(f.bold, nome, r.x + r.width * 0.5f, r.y + (r.height - 15.f) * 0.5f, 14, RAYWHITE); continue; }
    const float y = r.y + (r.height - tam) * 0.5f; const char *est = !tem ? "NÃO USA" : on ? "LIGADO" : "DESLIGADO";
    Hud::texto(f.bold, nome, r.x + 9.f, y, tam, tem ? RAYWHITE : Color{150, 154, 165, 255}, false);
    Hud::texto(f.bold, est, r.x + r.width - 9.f - Hud::largura(f.bold, est, tam * 0.85f), y + tam * 0.08f, tam * 0.85f, !tem ? Color{130, 134, 145, 255} : on ? Color{110, 230, 140, 255} : Color{255, 130, 110, 255}, false);
  }
}
}
