#pragma once
#include "raylib.h"
#include "game/CarModels.hpp"
#include "physics/Physics.hpp"
#include <Jolt/Physics/Vehicle/VehicleConstraint.h>

/**
 * AJUSTE DO CÂMBIO (dados). O padrão do Jolt corta o motor 0,5 s a cada troca de marcha e ainda solta a
 * embreagem em 0,3 s: de 0 a 80 km/h são umas três trocas, ~2 s sem força — o carro parecia "preso". Câmbio
 * automático de jogo: troca rápida e embreagem firme. O torque máximo continua o de cada modelo.
 */
struct AjusteCambio {
  float troca = 0.12f;      // s sem torque durante a troca (Jolt: 0,5)
  float embreagem = 0.12f;  // s para a embreagem voltar a pegar tudo (Jolt: 0,3)
  float espera = 0.3f;      // s mínimos entre duas trocas (Jolt: 0,5)
};
inline constexpr AjusteCambio AJUSTE_CAMBIO{};

/** AJUSTE DA DIRIGIBILIDADE (dados). Os torques e massas de cada modelo ficam em CarSpec. */
struct AjusteCarro {
  float arrasto = 0.42f;      // N por (m/s)²: 0,5 · ar · Cd · área frontal de um carro de passeio
  float aderencia = 0.9f;     // N por (m/s)² para baixo: a carroceria não decola em lombada e topo de ladeira
  float parado = 0.7f;        // m/s: abaixo disto, sem acelerar, o freio segura o carro na ladeira
  float freioMotor = 0.02f;   // fração do freio quando solta o acelerador
  float pesoNoAr = 5.f;       // m/s² a mais de queda com as 4 rodas no ar: assenta logo depois do topo da ladeira
  float molaHz = 1.7f, molaAmort = 0.75f; // suspensão: frequência e amortecimento (0,5 do Jolt quica)
  float volanteRapidez = 6.f; // 1/s
  float esterco = 34.f, estercoRapido = 9.f; // graus das rodas da frente parado e a 35 m/s
  float batidaMin = 3.2f, batidaDano = 0.055f; // m/s de tranco para amassar; dano por m/s acima disso
};
inline constexpr AjusteCarro AJUSTE_CARRO{};

/** Comandos do motorista (vêm do teclado, do joystick de toque ou da IA). Separado da física. */
struct DriveInput { float throttle = 0, steer = 0, brake = 0, handbrake = 0; };

/**
 * Carro com física real do Jolt: corpo rígido (carroceria + cabine) + VehicleConstraint (4 rodas com
 * suspensão, motor, câmbio e diferencial traseiro). Modelo do tipo escolhido (CarModels): 1 malha da
 * carroceria + 4 rodas desenhadas na pose real da suspensão. Criado fora do laço; no laço só recebe
 * comandos e é desenhado.
 */
class Vehicle {
public:
  float aderenciaPista = 1.f; // atrito dos pneus: 1 seco, menos na chuva (world/Clima)
  void create(Physics &phys, JPH::RVec3 pos, float headingRad, CarType type, Color color);
  /** `dt`: duração do quadro (arrasto do ar e batidas). */
  void drive(Physics &phys, const DriveInput &in, float dt);
  /** Matriz do banco do motorista no mundo (Multidao::desenharNoBanco). */
  Matrix banco(Physics &phys) const;
  /** Vidros transparentes: no passo dos vidros (ModelosCarro::comecarVidros). */
  void drawVidros(Physics &phys, const Material &mat) const;
  /** O que se vê do carro: portas, volante, freio, setas e amassados. */
  ModelosCarro::Pose pose() const;
  void consertar() { for (float &d : dano) d = 0; }
  /** `longe`: versão simples do modelo (mapa de sombra, carro distante). */
  void draw(Physics &phys, const Material &mat, bool longe = false) const;
  /** Põe o carro parado em (x,y,z) virado para `heading` (testes, reaparecer). */
  void teleport(Physics &phys, float x, float y, float z, float heading);
  /** Desenho suave em telas rápidas: a física anda de 1/60 em 1/60 s e a tela pode andar a 90, 120 ou 144 Hz.
   *  `antesDoPasso` guarda a pose antes de cada passo; `suavizar(k)` põe a pose visível a k (0..1) do caminho até a atual.
   *  position/forward/right, o desenho e o banco usam a pose visível: câmera, carro e motorista andam juntos. */
  void antesDoPasso(Physics &phys);
  void suavizar(Physics &phys, float k);
  Vector3 position(Physics &phys) const;
  Vector3 forward(Physics &phys) const;
  Vector3 right(Physics &phys) const;
  float speed(Physics &phys) const; // m/s (positivo para frente)
  float halfW() const { return carSpec(type).halfW; }
  JPH::BodyID body;
  CarType type = CarType::SEDAN;
  float piso = 0;    // m: altura do piso desenhado acima do chão da física (as rodas não afundam no asfalto)
  float porta[2] = {0, 0}; // abertura das portas da frente (0 fechada .. 1 aberta): esquerda, direita
  float volante = 0;       // -1 esquerda .. 1 direita (suavizado: o volante e as rodas não pulam)
  float dano[4] = {0, 0, 0, 0}; // amassado: frente, trás, esquerda, direita (0..1)
  bool freando = false;
  int seta = 0;            // -1 esquerda, 1 direita (pisca)
  Color cor = WHITE; // pintura (o carro roubado do trânsito passa a cor dele para cá)
private:
  JPH::Vec3 vAntes = JPH::Vec3::sZero(); // velocidade no quadro anterior (batida = mudança brusca)
  void firmar(Physics &phys);  // teleporte: não há caminho entre a pose velha e a nova
  JPH::RMat44 visivel() const { return JPH::RMat44::sRotationTranslation(rotV, posV); }
  JPH::RVec3 posA = JPH::RVec3::sZero(), posV = JPH::RVec3::sZero(); // antes do último passo · visível agora
  JPH::Quat rotA = JPH::Quat::sIdentity(), rotV = JPH::Quat::sIdentity();
  float tSeta = 0;         // s até a seta desligar sozinha
  JPH::Ref<JPH::VehicleConstraint> vc;
};
