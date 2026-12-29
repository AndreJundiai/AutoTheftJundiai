#pragma once
#include "raylib.h"
#include "raymath.h"
#include "render/Fog.hpp"
#include "render/Timecyc.hpp"
/**
 * CLIMA: tempo seco, garoa e chuva forte. Decide a chuva pela hora do jogo (blocos de 3 h, sorteio fixo por bloco: o mesmo dia
 * tem sempre o mesmo tempo), molha e seca o chão aos poucos e escurece o céu. Desenha os pingos num desenho só (malha fixa,
 * animada na GPU). Quem usa: shader do mundo (uMolhado, uChuva), pneus (Vehicle::aderenciaPista), trânsito e pedestres.
 * Nada aloca depois de carregar().
 */
class Clima {
public:
  void carregar();
  void descarregar();
  /** Uma vez por quadro. `horas` = horas de jogo desde o começo (dia·24 + hora); `dtHoras` = quanto passou. */
  void atualizar(float horas, float dtHoras);
  /** Fixa a chuva (0..1) e o chão já molhado: testes e capturas (ATJ_CHUVA). Negativo volta ao sorteio. */
  void fixar(float c);
  /** Chuva pedida por uma missão (0..1), a cada quadro: fecha o tempo em ~12 s. Negativo devolve o tempo de sempre. */
  void pedir(float c, float dt);
  /** Escurece céu, sol e ambiente conforme a chuva. */
  void colorir(Timecyc::Amostra &a) const;
  /** Pingos em volta da câmera; `perto` = distância mínima (dentro do carro os pingos ficam fora da cabine). */
  void desenhar(const Camera3D &cam, float tempo, const Timecyc::Amostra &a, float perto) const;
  /** Quanto vai chover (0..1) naquela hora de jogo: a previsão do tempo da TV e do rádio acerta sempre. */
  static float previsao(const void *, float horas);
  float chuva() const { return chuva_; }
  float molhado() const { return molhado_; }
  /** Atrito da pista: 1 seca, ~0,68 na chuva forte. */
  float aderencia() const { return 1.f - 0.32f * molhado_; }

  /** Trovoada: só na chuva forte. `dt` em segundos reais; `semClarao` = opção de efeitos reduzidos. Devolve a força (0..1) do trovão que chega agora, 0 = nenhum. */
  float tempestade(float dt, bool semClarao);
  float raio() const { return clarao; }

private:
  float tRaio = 6.f, tTrovao = -1.f, forca = 0, tClarao = 9.f, clarao = 0; unsigned rngRaio = 77; // s até o próximo raio · até o som chegar (distância / 340 m/s)
  static constexpr int PINGOS = 2600;
  float chuva_ = 0, molhado_ = 0, fixo = -1; bool pediu = false;
  Mesh malha{}; Material mat{};
  int locTempo = -1, locCor = -1, locForca = -1, locPerto = -1, locOlho = -1;
};
