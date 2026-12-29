#pragma once
#include "core/EventBus.hpp"
#include "raylib.h"
class Physics; class Streamer; class Terrain; class Objetos; class Traffic; class Peds; class Policia; class Pets; class Percepcao; class Explosoes; class Faiscas; class Vehicle; struct Wanted;
/**
 * EXPLOSÃO NO MUNDO. O desenho é de world/Explosoes e o som de audio/Som; aqui está a onda de choque: quem sente são os objetos soltos,
 * os carros (do trânsito e do jogador), os pedestres, os policiais e o jogador. Parede protege. Perto da igreja nada explode, e bicho
 * só foge, sem se machucar. A arma não é do jogador: o tambor estoura por batida, golpe, fogo ou outra explosão.
 */
struct Detonacao {
  struct Ajuste { float raio = 8.5f, objeto = 13.f, carro = 6.5f, gente = 11.f, dano = 130.f, danoJogador = 90.f; } ajuste; // m · m/s dados no centro da onda · pontos de vida no centro
  struct Mundo {
    Physics &phys; Streamer &mapa; const Terrain &ter; Objetos &objetos; Traffic &transito; Peds &gente; Policia &policia; Pets &bichos; Percepcao &percepcao;
    Explosoes &efeito; Faiscas &faiscas; Wanted &procurado; EventBus<> &bus; Vehicle *const *carros; int nCarros;
  };
  int total = 0, derrubados = 0; // estatística (teste)
  /** Explode em `c`. Devolve quanto o jogador (peito em `jog`) sente: 0 = nada, 1 = em cima. `doJogador`: a culpa é dele. */
  float explodir(const Mundo &m, Vector3 c, bool doJogador, Vector3 jog);
};
