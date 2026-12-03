#pragma once
#include "ai/RoadGraph.hpp"
#include "core/EventBus.hpp"
#include "raylib.h"
#include <string>

class PlacesIndex;
class Guia;
class Terrain;
class Peds;
/**
 * Trabalho de TAXISTA (porte do Taxi.js): dentro de um táxi, T liga/desliga o taxímetro. Um passageiro acena na
 * calçada; pare do lado dele e ele pede um lugar do Guia de Jundiaí. Taxímetro: bandeirada + km rodado
 * (bandeira 2 à noite/domingo: R$ 5,04/km, Prefeitura de Jundiaí; bandeira 1 e bandeirada estimadas).
 * Gorjeta se chegar rápido sem bater; batida deixa o passageiro bravo; com polícia atrás ele desce sem pagar.
 * Máquina de estados orientada a eventos; no quadro só contas com números.
 */
struct TaxiTuning { float bandeirada = 6.0f, km1 = 4.2f, km2 = 5.04f, kmJogo = 3.f, raioEmbarque = 7.f, raioChegada = 18.f, gorjetaMax = 0.35f; };
class Taxi {
public:
  enum Estado { LIVRE, BUSCANDO, LEVANDO };
  TaxiTuning tune;
  bool on = false;
  Estado estado = LIVRE;
  int corridas = 0; float ganhos = 0;
  void toggle(bool noTaxi, EventBus<> &bus);
  /** Retorna dinheiro ganho neste quadro (corrida paga) ou 0. */
  float update(float dt, bool noTaxi, float px, float pz, float vel, int procurado, RoadGraph &g, const Terrain &ter, const PlacesIndex &pi, const Guia &guia, EventBus<> &bus);
  void batida() { if (estado == LEVANDO) bravo = true; }
  void draw(const Peds &peds, const Material &mat, float simT) const;
  const char *linha() const { return buf; }
  bool marcador(float &x, float &z) const;
  float paxX = 0, paxZ = 0, paxY = 0, destX = 0, destZ = 0;
  const char *destNome = ""; // aponta para o nome sem acento já guardado no Guia (sem alocar)
private:
  float metros = 0, t = 0, prazo = 0, lx = 0, lz = 0, espera = 0;
  bool bravo = false;
  int variante = 0;
  unsigned rng = 99;
  char buf[160] = "";
  float frand() { rng = rng * 1664525u + 1013904223u; return (rng >> 8) * (1.f / 16777216.f); }
};
