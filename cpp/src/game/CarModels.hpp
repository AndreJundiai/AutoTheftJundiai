#pragma once
#include "raylib.h"
/**
 * Modelos de carro: esculpidos no Blender por script (tools/blender/carros.py) e gravados em data/models/carros/ (.glb),
 * com vidros, faróis, grade, portas e caixas de roda recortados na própria lataria.
 * Espaço do carro: x = direita, y = cima, z = frente; origem no centro da caixa de colisão.
 * Uma malha por tipo, compartilhada por todos os carros: a cor da pintura entra na hora do desenho (sem cópia por cor).
 * Cada tipo tem uma versão de perto e uma de longe. As medidas abaixo valem para a física e para o script.
 */
enum class CarType { SEDAN, HATCH, PICAPE, TAXI, ESPORTIVO, SUV, FURGAO, VIATURA, AMBULANCIA, ONIBUS, CAMINHAO, MOTO, TRATOR, VERSONAO /* sedã do aplicativo de corridas */, BICICLETA, COUNT };
constexpr int N_TIPOS_CARRO = int(CarType::COUNT);
/** Carros de passeio e a moto: andam todos na mesma faixa de velocidade e curva (tools/TesteFisica). */
constexpr bool dePasseio(CarType t) { return t <= CarType::FURGAO || t == CarType::MOTO; }
/** Os que o jogador pode pegar na rua e guardar na garagem; ônibus e ambulância só no trabalho, viatura nunca. */
constexpr bool dirigivel(CarType t) { return dePasseio(t) || t == CarType::CAMINHAO || t == CarType::TRATOR || t == CarType::BICICLETA; }
/** Do serviço: o jogador só dirige no trabalho do celular (linha de ônibus, ambulância). */
constexpr bool deServico(CarType t) { return t == CarType::ONIBUS || t == CarType::AMBULANCIA; }
/** Duas rodas: outra física (deita na curva), sem portas e com o piloto à vista. */
constexpr bool duasRodas(CarType t) { return t == CarType::MOTO || t == CarType::BICICLETA; }
/** Sem motor: anda com o pedal. */
constexpr bool pedalada(CarType t) { return t == CarType::BICICLETA; }
/** Sem cabine: quem dirige está sempre à vista. */
constexpr bool aberto(CarType t) { return duasRodas(t) || t == CarType::TRATOR; }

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
  float vMax = 0;            // m/s em que o motor (ou a perna) para de empurrar; 0 = só o ar segura
};
const CarSpec &carSpec(CarType t);
/** Alto e pesado (ônibus, caminhão, trator): peso baixo na física e curva mais aberta, para não tombar. */
inline bool altoDemais(CarType t) { const CarSpec &s = carSpec(t); return s.massKg > 5000.f || s.escalaTras > 1.f; }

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
/** Pedivela da bicicleta (coroa, braços e pedais) girada `giro` rad; PEDAL: centro e braço, no espaço dela. */
/** As rodas no lugar: `giro` rad rodados, `volante` rad das da frente. */
void desenharRodas(CarType t, const Material &mat, const Matrix &m, float giro, float volante, bool longe);
/** As quatro rodas paradas numa malha só (um desenho): carro tão longe que o giro não se vê. Sem elas, o vão preto da caixa de roda aparecia como um quadrado torto. */
void desenharRodasFundo(CarType t, const Material &mat, const Matrix &m);
void desenharPedivela(const Material &mat, const Matrix &m, float giro);
inline constexpr Vector3 PEDAL{0, -0.27f, -0.02f}; inline constexpr float BRACO_PEDAL = 0.165f;
/** Carro inteiro parado, com as rodas no chão em (x, y, z). */
void desenharParado(CarType t, Color cor, const Material &mat, float x, float y, float z, float yaw, bool longe);
}
