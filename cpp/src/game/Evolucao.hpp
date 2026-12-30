#pragma once
#include "render/Hud.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
/**
 * EVOLUÇÃO DO PERSONAGEM: fôlego, força, direção, moto e respeito sobem com o uso, de 0 a 100. Zero é o jogo de sempre: subir só melhora, nunca tira.
 * O corpo muda um pouco com a comida (−1 magro, 0 normal, +1 cheio) e volta sozinho ao normal. Só regra e estado: quem aplica os efeitos é o laço.
 */
class Evolucao {
public:
  enum Qual : int { FOLEGO, FORCA, DIRECAO, MOTO, RESPEITO, N }; static constexpr const char *NOME[N] = {"Fôlego", "Força", "Direção", "Moto", "Respeito"};
  static constexpr const char *COMO[N] = {"Corra pela cidade ou treine na esteira", "Treine com pesos na academia", "Dirija carros sem bater", "Ande de moto sem bater", "Conclua missões e trabalhos"};
  struct Quadro { float correu = 0; /* m neste quadro */ float carro = 0, moto = 0; /* m rodados acima de 20 km/h */ float relogio = 0; /* h de jogo */ float fome = 100, sobra = 0; /* barriga e o que passou da conta (Fome::sobra) */ };
  std::array<float, N> xp{}; float corpo = 0;
  void usou(int q, float quanto) { auto &x = xp[std::size_t(q)]; x = std::min(100.f, x + quanto * (1.f - x / 130.f)); } // quanto mais alto, mais devagar
  int nivel(int q) const { return int(xp[std::size_t(q)] * 0.1f + 1e-3f); } void update(const Quadro &q); void bateu() { limpo = 0; }
  /** Subiu de nível desde a última pergunta? (qual, ou -1) */ int subiu();
  // efeitos (1 = como sempre)
  float disparada() const { return 1.f + 0.10f * xp[FOLEGO] * 0.01f; } float cansa() const /* demora para chegar à disparada */ { return (1.f - 0.4f * xp[FOLEGO] * 0.01f) * (1.f + 0.25f * std::max(0.f, std::fabs(corpo) - 0.3f)); }
  float golpe() const { return 1.f + 0.35f * xp[FORCA] * 0.01f; } float pneu(bool moto) const { return 1.f + 0.06f * xp[moto ? MOTO : DIRECAO] * 0.01f; } float pagamento() const { return 1.f + 0.10f * xp[RESPEITO] * 0.01f; } float largura() const { return 1.f + 0.08f * corpo; }
  const char *comoEsta() const { return corpo > 0.35f ? "Cheio: comeu demais. Corra um pouco" : corpo < -0.35f ? "Magro: anda pulando refeição" : "Em forma"; }
  std::string salvo() const; void abrir(const std::string &s);
private:
  std::array<int, N> visto{}; float limpo = 0, antes = -1;
};
/**
 * TREINO DA ACADEMIA: dez repetições no ritmo. A bolinha vai e volta; apertar E no verde vale ponto. O aperto cresce a cada repetição.
 */
class Treino {
public:
  static constexpr int REPS = 10; static constexpr float DURA = 20.f; // s: a mesma duração da atividade no shopping
  int tipo = -1, rep = 0, pontos = 0; bool ligado() const { return tipo >= 0; } void comecar(int q) { *this = {}; tipo = q; } void parar() { tipo = -1; }
  void aperta(); void update(float dt); void hud(const Hud::Fontes &f, float W, float H) const; float bola() const; float verde() const { return 0.17f - 0.008f * float(rep); }
  /** Pontos de evolução pelo treino; o terceiro do dia em diante rende pouco. */ static float ganho(int pontos, int treinosHoje) { return (2.f + 0.5f * float(pontos)) * (treinosHoje < 2 ? 1.f : 0.2f); }
private:
  float t = 0, brilho = 0; bool boa = false, usou = false;
};
