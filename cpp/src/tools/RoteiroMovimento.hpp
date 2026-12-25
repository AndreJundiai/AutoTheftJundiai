#pragma once
#include "ai/Peds.hpp"
#include "ai/Traffic.hpp"
#include "map/Streamer.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
/**
 * TESTE DO MOVIMENTO DA RUA (ATJ_MOVIMENTO=1 com --teste-mapa): o jogador fica parado na calçada e o teste conta, uma vez por segundo, quantos
 * carros e pessoas estão perto dele, que tipos de pessoa apareceram e trabalharam, e se algum carro fica travado (fora de sinal, sem ninguém na frente que ande) por mais de 30 s.
 */
struct RoteiroMovimento {
  bool ligado = false, fim = false;
  void quadro(float dt, const Traffic &tr, const Peds &pe, const Streamer &m, float px, float pz) {
    if (fim || (t < 0 && m.pending() > 0)) return;
    if (t < 0) t = 0;
    t += dt;
    if (t < 25.f) return; // a rua enche
    for (std::size_t i = 0; i < std::size_t(Traffic::N); ++i) {
      if (!tr.act[i] || tr.parado[i] || tr.speed[i] > 0.5f || tr.fis[i] == Traffic::AVARIADO) parou[i] = 0;
      else if ((parou[i] += dt) > pior) pior = parou[i];
    }
    if ((seg += dt) < 1.f) return;
    seg = 0; ++n;
    for (std::size_t i = 0; i < std::size_t(Traffic::N); ++i) if (tr.act[i]) { const float d = std::hypot(tr.x[i] - px, tr.z[i] - pz); c60 += d < 60.f; c120 += d < 120.f; ++total; }
    for (std::size_t i = 0; i < std::size_t(Peds::N); ++i) if (pe.act[i]) {
      p40 += std::hypot(pe.x[i] - px, pe.z[i] - pz) < 40.f; ++gente;
      if (pe.tipo[i] >= 0) { vistos[std::size_t(pe.tipo[i])] = true; ++comTipo; }
    }
    fim = t > 150.f;
  }
  int resumo(const Peds &pe, int trabalhos) const {
    const double k = n ? 1.0 / n : 0; bool b = n > 100 && c60 * k > 3 && pior < PIOR_MAX;
    std::printf("movimento: %.1f carros a ate 60 m, %.1f a ate 120 m, %.1f no total · %.1f pessoas a ate 40 m, %.1f no total · maior parada de um carro %.0f s\n", c60 * k, c120 * k, total * k, p40 * k, gente * k, double(pior));
    int nv = 0; for (int q = 0; pe.tipos && q < pe.tipos->n(); ++q) if (vistos[std::size_t(q)]) { ++nv; std::printf("%s%s", nv == 1 ? "tipos: " : ", ", (*pe.tipos)[q].id.c_str()); }
    int daHora = 0; for (int q = 0; pe.tipos && q < pe.tipos->n(); ++q) daHora += (*pe.tipos)[q].naHora(pe.hora);
    const bool t9 = daHora > 0 && nv * 2 >= daHora && trabalhos > 10; // pelo menos metade dos tipos daquela hora (no aparelho fraco são 16 pessoas) std::printf(" · %d tipos vistos, %.0f%% da rua, %d paradas para trabalhar\n", nv, gente ? 100.0 * comTipo / gente : 0.0, trabalhos);
    if (!t9) b = false;
    std::printf("%s\n", b ? "APROVADO" : "REPROVADO"); return b ? 0 : 1;
  }
private:
  static constexpr float PIOR_MAX = 45.f; // s: um vermelho inteiro mais a fila; acima disso é nó
  float t = -1, seg = 0, pior = 0; int n = 0; double c60 = 0, c120 = 0, total = 0, p40 = 0, gente = 0;
  std::array<bool, TiposRua::MAX> vistos{}; int comTipo = 0;
  std::array<float, Traffic::N> parou{};
};
