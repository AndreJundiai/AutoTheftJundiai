#pragma once
#include "core/AllocCounter.hpp"
#include "core/Vigia.hpp"
#include "raylib.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>
/**
 * PARA ONDE VAI O TEMPO DE UM TESTE: abertura (até o 1º quadro), simulação, espera do mapa e desenho, em segundos de relógio.
 * Junto, um VIGIA: se nada avançar por 30 s, diz em que ponto do jogo parou e encerra com erro (só nos testes; o jogo não o liga).
 */
struct TempoTeste {
  static constexpr int TRAVOU = 30; // s sem nenhum sinal de vida
  bool ligado = false; double abertura = 0, simula = 0, espera = 0, desenho = 0, t0 = 0, tq = 0; int quadros = 0, desenhados = 0;
  std::atomic<float> jogo{0}; std::atomic<bool> fim{false}; std::thread th;
  /** Antes do primeiro quadro. */
  void comecar(bool liga) {
    ligado = liga; if (!ligado) return;
    Alloc::marcarPrincipal();
    abertura = GetTime(); tq = abertura;
    th = std::thread([this] {
      unsigned ult = Vigia::pulso; int parado = 0;
      while (!fim) {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        const unsigned p = Vigia::pulso; parado = p == ult ? parado + 1 : 0; ult = p;
        if (parado >= TRAVOU * 5) { std::printf("REPROVADO: TRAVOU - %d s sem avancar, no quadro %d (%.1f s de jogo)\n", TRAVOU, quadros, double(jogo.load())); std::fflush(stdout);
          for (int i = 0; i < 3; ++i) { Alloc::ondeParou(); std::this_thread::sleep_for(std::chrono::milliseconds(400)); } // três fotos: a mesma pilha = preso; pilhas diferentes = lento
          std::_Exit(3); }
      }
    });
  }
  void quadro(float simT) { if (!ligado) return; ++Vigia::pulso; ++quadros; jogo = simT; tq = GetTime(); }
  /** A simulação do quadro acabou (com `esperou` = s parados à espera do mapa). */
  void simulou(double esperou = 0) { if (!ligado) return; const double t = GetTime(); simula += t - tq - esperou; espera += esperou; tq = t; }
  void desenhou() { if (!ligado) return; const double t = GetTime(); desenho += t - tq; tq = t; ++desenhados; }
  void resumo() {
    if (!ligado) return; fim = true; th.join(); const double total = GetTime();
    std::printf("tempo do teste: %.1f s = abertura %.1f + simulacao %.1f + espera do mapa %.1f + desenho %.1f (%d de %d quadros) | %.0f s de jogo, %.0fx mais rapido que o real\n", total, abertura, simula, espera, desenho, desenhados, quadros, double(jogo.load()), double(jogo.load()) / (total > 0 ? total : 1));
  }
};
