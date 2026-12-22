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
  void create(Physics &phys, JPH::RVec3 pos, float headingRad, CarType type, Color color);
  void drive(Physics &phys, const DriveInput &in);
  /** `longe`: versão simples do modelo (mapa de sombra, carro distante). */
  void draw(Physics &phys, const Material &mat, bool longe = false) const;
  /** Põe o carro parado em (x,y,z) virado para `heading` (testes, reaparecer). */
  void teleport(Physics &phys, float x, float y, float z, float heading);
  Vector3 position(Physics &phys) const;
  Vector3 forward(Physics &phys) const;
  Vector3 right(Physics &phys) const;
  float speed(Physics &phys) const; // m/s (positivo para frente)
  float halfW() const { return carSpec(type).halfW; }
  JPH::BodyID body;
  CarType type = CarType::SEDAN;
  float piso = 0;    // m: altura do piso desenhado acima do chão da física (as rodas não afundam no asfalto)
  float porta[2] = {0, 0}; // abertura das portas da frente (0 fechada .. 1 aberta): esquerda, direita
  Color cor = WHITE; // pintura (o carro roubado do trânsito passa a cor dele para cá)
private:
  JPH::Ref<JPH::VehicleConstraint> vc;
};
