#pragma once
#include "raylib.h"
/**
 * Modelos de carro: esculpidos no Blender por script (tools/blender/carros.py) e gravados em data/models/carros/ (.glb),
 * com vidros, faróis, grade, portas e caixas de roda recortados na própria lataria.
 * Espaço do carro: x = direita, y = cima, z = frente; origem no centro da caixa de colisão.
 * Uma malha por tipo, compartilhada por todos os carros: a cor da pintura entra na hora do desenho (sem cópia por cor).
 * Cada tipo tem uma versão de perto e uma de longe. As medidas abaixo valem para a física e para o script.
 */
enum class CarType { SEDAN, HATCH, PICAPE, TAXI, ESPORTIVO, SUV, FURGAO, VIATURA, AMBULANCIA, ONIBUS, CAMINHAO, MOTO, TRATOR, VERSONAO /* sedã do aplicativo de corridas */, COUNT };
constexpr int N_TIPOS_CARRO = int(CarType::COUNT);
/** Os que o jogador pode dirigir (têm física de 4 rodas ajustada); ônibus, caminhão, viatura, ambulância e trator são do trânsito ou das missões. */
constexpr bool dirigivel(CarType t) { return t <= CarType::FURGAO || t == CarType::MOTO; }
/** Do serviço: o jogador só dirige no trabalho do celular (linha de ônibus, ambulância). */
constexpr bool deServico(CarType t) { return t == CarType::ONIBUS || t == CarType::AMBULANCIA; }
/** Duas rodas: outra física (deita na curva), sem portas e com o piloto à vista. */
constexpr bool duasRodas(CarType t) { return t == CarType::MOTO; }
/** Sem cabine: quem dirige está sempre à vista. */
constexpr bool aberto(CarType t) { return t == CarType::MOTO || t == CarType::TRATOR; }

struct CarSpec {
  const char *nome;
  float halfW, halfL;        // meia largura / meio comprimento da carroceria (m)
  float bottom, belt, roof;  // altura do assoalho, da linha de cintura e do teto
  float cabRearBot, cabRearTop, cabFrontTop, cabFrontBot; // z da cabine: base traseira, teto traseiro, teto dianteiro, base dianteira
  float roofK;               // largura do teto em relação à carroceria
  float wheelR, wheelX, wheelZ; // raio, distância lateral e longitudinal das rodas
  float massKg;
  float torque;              // N·m no motor
  float rodaTras = 0;        // z das rodas de trás quando não é simétrico (0 = -wheelZ)
  float escalaTras = 1;      // tamanho da roda de trás em relação à da frente (trator)
};
const CarSpec &carSpec(CarType t);

namespace ModelosCarro {
/** O que se mexe num carro: portas da frente (0..1), volante (-1 esquerda .. 1 direita) e luzes. */
struct Pose { float portaE = 0, portaD = 0, volante = 0; bool freio = false, setaE = false, setaD = false; float dano[4] = {0, 0, 0, 0}; }; // dano: amassado na frente, atrás, à esquerda, à direita
/** Carrega todos os tipos de `pasta` (uma vez, fora do laço). `mundo`: shader do mundo (uniforms das peças móveis). */
bool carregar(const char *pasta, const Shader &mundo);
/** O shader do mundo foi trocado (Fog::variante): procura de novo os uniforms dos carros. */
void religar();
void descarregar();
/** Quadril do motorista no espaço do carro (x positivo = lado esquerdo, o do volante no Brasil). */
Vector3 banco(CarType t);
/** Versões do modelo. MEIO: os vértices de perto com ~1/4 dos triângulos (carros/meio.bin, tools/malhas/compactar.cpp). `true` = LONGE. */
enum Detalhe : int { PERTO = 0, LONGE = 1, MEIO = 2 };
/** Carroceria na cor pedida (de perto e de meio, sem os vidros: ver desenharVidros). */
void desenharCorpo(CarType t, Color cor, const Material &mat, const Matrix &m, int detalhe, const Pose &pose = {});
/** Vidros transparentes do modelo de perto: depois de tudo que é opaco, entre comecarVidros e fimVidros. */
void comecarVidros();
void desenharVidros(CarType t, const Material &mat, const Matrix &m, const Pose &pose = {});
void fimVidros();
/** Uma roda (eixo = Y local). */
void desenharRoda(CarType t, const Material &mat, const Matrix &m, bool longe);
/** Carro inteiro parado, com as rodas no chão em (x, y, z). */
void desenharParado(CarType t, Color cor, const Material &mat, float x, float y, float z, float yaw, bool longe);
}
