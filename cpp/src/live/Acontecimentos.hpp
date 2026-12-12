#pragma once
/**
 * ACONTECIMENTOS: transforma cada notícia real (live/Noticias) em coisas que ACONTECEM no jogo, usando os
 * sistemas de verdade (trânsito, polícia, física), quando o jogador chega perto do lugar:
 *  - Acidente: dois carros batidos parados na rua + viatura no local; o trânsito em volta fica lento;
 *  - Ocorrência policial: um carro em fuga e duas viaturas de sirene ligada atrás dele (perseguição pela malha
 *    de ruas); depois de um tempo o fugitivo é cercado e para;
 *  - Trânsito: carro quebrado na pista e engarrafamento (todos devagar na região);
 *  - Alagamento: trânsito devagar onde tem água;
 *  - Incêndio: viatura no local e trânsito devagar.
 * Longe do jogador tudo é desfeito (o trânsito só existe perto, como no resto do jogo).
 * Estado em arrays fixos, atualização por quadro sem alocação.
 */
#include "live/Noticias.hpp"

class Traffic;
class Physics;
class RoadGraph;
class Terrain;

namespace Live {

class Acontecimentos {
public:
  /** Raio (m) em que o acontecimento "acorda" e em que é desfeito. */
  float raioAtivar = 230.f, raioDesfazer = 380.f;
  /** Tempo (s) até as viaturas cercarem o fugitivo. */
  float tempoFuga = 75.f;

  /** A lista de notícias mudou: desfaz tudo (o que estiver perto acorda de novo no próximo quadro). */
  void reiniciar(Physics &phys, Traffic &tr);
  /** Um quadro: acorda/desfaz conforme a distância do jogador (px, pz) e conduz a fuga. */
  void update(const Noticias &n, Physics &phys, Traffic &tr, RoadGraph &g, const Terrain &ter, float px, float pz, float dt);
  /** Quantos estão acontecendo agora (perto do jogador). */
  int ativos() const;
  /** O acontecimento da vaga k está acontecendo? E o índice no Traffic do carro j dele (-1 = nenhum). */
  bool ativo(int k) const { return k >= 0 && k < MAX_EVENTOS && e_[k].on; }
  int carro(int k, int j) const { return ativo(k) && j >= 0 && j < 4 ? e_[k].carros[j] : -1; }

private:
  struct Estado {
    bool on = false;
    std::uint32_t id = 0;
    int carros[4] = {-1, -1, -1, -1}; // índices no Traffic (carro 0 = fugitivo, na ocorrência policial)
    float t = 0;                      // s desde que acordou
    bool cercado = false;
  };
  Estado e_[MAX_EVENTOS];
  void desfazer(int k, Physics &phys, Traffic &tr);
};

} // namespace Live
