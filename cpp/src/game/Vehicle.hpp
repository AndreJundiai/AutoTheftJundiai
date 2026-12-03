#pragma once
#include "raylib.h"
#include "physics/Physics.hpp"
#include <Jolt/Physics/Vehicle/VehicleConstraint.h>

/** Comandos do motorista (vêm do teclado, do joystick de toque ou da IA). Separado da física. */
struct DriveInput { float throttle = 0, steer = 0, brake = 0, handbrake = 0; };

/**
 * Carro com física real do Jolt: corpo rígido + VehicleConstraint (4 rodas com suspensão, motor,
 * câmbio e diferencial traseiro). Criado fora do loop; no loop só recebe comandos e é desenhado.
 */
class Vehicle {
public:
  void create(Physics &phys, JPH::RVec3 pos, float headingRad, Color color);
  void drive(Physics &phys, const DriveInput &in);  // aplica os comandos (antes do passo da física)
  void draw(Physics &phys) const;
  Vector3 position(Physics &phys) const;
  Vector3 forward(Physics &phys) const;
  Vector3 right(Physics &phys) const;
  float speed(Physics &phys) const; // m/s (positivo para frente)
  JPH::BodyID body;
  static constexpr float halfW = 0.9f, halfH = 0.45f, halfL = 2.1f, wheelR = 0.33f;
private:
  JPH::Ref<JPH::VehicleConstraint> vc;
  Color color{200, 30, 30, 255};
};
