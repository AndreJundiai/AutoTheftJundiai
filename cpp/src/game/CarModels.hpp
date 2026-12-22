#pragma once
#include "raylib.h"
/**
 * Modelos de carro: esculpidos no Blender por script (tools/blender/carros.py) e gravados em data/models/carros/*.glb,
 * com vidros, faróis, grade, portas e caixas de roda recortados na própria lataria.
 * Espaço do carro: x = direita, y = cima, z = frente; origem no centro da caixa de colisão.
 * Uma malha por tipo, compartilhada por todos os carros: a cor da pintura entra na hora do desenho (sem cópia por cor).
 * Cada tipo tem uma versão de perto e uma de longe. As medidas abaixo valem para a física e para o script.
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

namespace ModelosCarro {
/** Carrega os 7 tipos de `pasta` (uma vez, fora do laço). */
bool carregar(const char *pasta);
void descarregar();
/** Quadril do motorista no espaço do carro (x positivo = lado esquerdo, o do volante no Brasil). */
Vector3 banco(CarType t);
/** Carroceria na cor pedida. */
void desenharCorpo(CarType t, Color cor, const Material &mat, const Matrix &m, bool longe);
/** Uma roda (eixo = Y local). */
void desenharRoda(CarType t, const Material &mat, const Matrix &m, bool longe);
}
