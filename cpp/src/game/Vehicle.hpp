#pragma once
#include "raylib.h"
#include "game/CarModels.hpp"
#include "physics/Physics.hpp"
#include <Jolt/Physics/Vehicle/VehicleConstraint.h>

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
  void draw(Physics &phys, const Material &mat) const;
  void unload();
  /** Põe o carro parado em (x,y,z) virado para `heading` (testes, reaparecer). */
  void teleport(Physics &phys, float x, float y, float z, float heading);
  Vector3 position(Physics &phys) const;
  Vector3 forward(Physics &phys) const;
  Vector3 right(Physics &phys) const;
  float speed(Physics &phys) const; // m/s (positivo para frente)
  float halfW() const { return carSpec(type).halfW; }
  JPH::BodyID body;
  CarType type = CarType::SEDAN;
  /** Malha emprestada (carro roubado do trânsito: mesma cor); nullptr = a própria. */
  const Mesh *malhaEmprestada = nullptr;
private:
  JPH::Ref<JPH::VehicleConstraint> vc;
  Mesh bodyMesh{}, wheelMesh{};
};
