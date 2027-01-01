#pragma once
#include "core/Entrada.hpp"
#include "game/Relogio.hpp"
#include "raylib.h"
#include <cmath>
#include <cstdio>
#include <cstring>
/**
 * TESTE "O RELÓGIO ESPERA" (ATJ_RELOGIO=1 com --teste-mapa): a hora anda no ritmo certo jogando; não anda na pausa (5 min de quadros do menu, mais 5 s de relógio de
 * verdade) nem com o celular ou o Guia abertos; a primeira missão cabe de dia; e a fome é explicada na primeira vez que a barra aparece.
 */
struct RoteiroRelogio {
  bool ligado = false, fim = false;
  struct Mundo { float &hora; int dia; float &fome; bool celular, guia; const char *aviso; };
  enum Pede { NADA, PAUSA, CELULAR, GUIA, FECHA };
  /** Um quadro de jogo. Devolve o que o teste quer abrir agora. */
  Pede quadro(float dt, FrameInput &in, Mundo w) {
    if (fim) return NADA; in = FrameInput{}; t += dt; const float agora = float(w.dia) * 24.f + w.hora;
    const auto ok = [&](bool v, const char *n) { std::printf("relogio: %-66s %s\n", n, v ? "ok" : "FALHOU"); falhas += !v; }; const auto vai = [&] { ++passo; t = 0; };
    switch (passo) {
    case 0: if (t < 1.f) return NADA; antes = agora; w.fome = 80.f; vai(); return NADA;
    case 1: if (t < 18.f) return NADA; std::printf("  18 s jogados = %.3f h\n", double(agora - antes)); ok(std::fabs(agora - antes - 18.f / Relogio::SEGUNDOS_POR_HORA) < 0.01f, "jogando, a hora anda no ritmo combinado"); antes = agora; real = GetTime(); nPausa = 0; vai(); return PAUSA;
    case 2: std::printf("  pausa: %d quadros do menu, %.1f s\n", nPausa, GetTime() - real); ok(nPausa >= 18000 && agora - antes < 0.001f, "na pausa a hora não anda"); antes = agora; vai(); return CELULAR;
    case 3: if (t < 0.5f) return NADA; if (t < 30.f) { if (!w.celular) abriu = false; return NADA; } ok(abriu && agora - antes < 0.004f, "com o celular aberto a hora não anda"); antes = agora; abriu = true; vai(); return FECHA;
    case 4: if (t < 0.5f) { antes = agora; return NADA; } vai(); return GUIA;
    case 5: if (t < 0.5f) return NADA; if (t < 30.f) { if (!w.guia) abriu = false; return NADA; } ok(abriu && agora - antes < 0.004f, "com o Guia aberto a hora não anda"); vai(); return FECHA;
    case 6: ok(Relogio::HORA_INICIAL + 20.f * 60.f / Relogio::SEGUNDOS_POR_HORA < 18.f, "20 min de jogo novo terminam de dia"); w.fome = 50.5f; vai(); return NADA;
    case 7: if (t < 0.5f) { w.fome = 49.5f; return NADA; } if (std::strstr(w.aviso, "barra laranja")) { std::printf("  \"%s\"\n", w.aviso); ok(std::strstr(w.aviso, "padaria") != nullptr, "a fome é explicada e diz onde comer"); vai(); } else if (t > 8.f) { ok(false, "a fome é explicada e diz onde comer"); vai(); } return NADA;
    default: fim = true; return NADA;
    }
  }
  /** Um quadro do menu de pausa; verdadeiro = pode fechar. */
  bool pausado() { return ++nPausa >= 18000 && GetTime() - real > 5.0; }
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  int passo = 0, falhas = 0, nPausa = 0; float t = 0, antes = 0; double real = 0; bool abriu = true;
};
