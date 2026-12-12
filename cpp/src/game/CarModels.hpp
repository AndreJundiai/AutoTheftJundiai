#pragma once
#include "raylib.h"
/**
 * Modelos de carro gerados por código (sem arquivo de arte): carroceria chanfrada, cabine com para-brisa
 * e vidro traseiro inclinados, janelas, colunas, teto, para-choques, grade, faróis, lanternas e
 * retrovisores. Picape com caçamba aberta, táxi com placa no teto. Rodas com pneu + aro de 5 raios.
 * Espaço do carro: x = direita, y = cima, z = frente; origem no centro da caixa de colisão.
 * A luz fica gravada nas cores (sem custo por quadro); cada carro é 1 malha = 1 draw call (+ 4 rodas).
 */
enum class CarType { SEDAN, HATCH, PICAPE, TAXI, ESPORTIVO, SUV, FURGAO, COUNT };
constexpr int N_TIPOS_CARRO = int(CarType::COUNT);

struct CarSpec {
  const char *nome;
  float halfW, halfL;        // meia largura / meio comprimento da carroceria (m)
  float bottom, belt, roof;  // altura do assoalho, da linha de cintura e do teto
  float cabRearBot, cabRearTop, cabFrontTop, cabFrontBot; // z da cabine: base traseira, teto traseiro, teto dianteiro, base dianteira
  float roofK;               // largura do teto em relação à carroceria
  float wheelR, wheelX, wheelZ; // raio, distância lateral e longitudinal das rodas
  float massKg;
};
const CarSpec &carSpec(CarType t);

/** Malha da carroceria na cor pedida (uma por carro). */
Mesh makeCarBodyMesh(CarType t, Color body);
/** Malha da roda (pneu + aro), eixo da roda = Y local. Compartilhada por todos os carros. */
Mesh makeWheelMesh(float radius, float width);
