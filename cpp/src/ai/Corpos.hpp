#pragma once
#include "physics/Physics.hpp"
#include "raylib.h"
#include <Jolt/Physics/Constraints/TwoBodyConstraint.h>
/**
 * CORPOS SOLTOS (ragdoll, Jolt): quem é atingido com força, cai de alto ou é jogado da moto. Onze partes (quadril, peito, cabeça,
 * braços e pernas) ligadas por juntas com limite: cotovelo e joelho só dobram para o lado certo. Batem no chão, em parede, poste e
 * nas coisas da rua; não atrapalham a direção de ninguém. Pool fixo criado no início e guardado parado debaixo do mapa: nada aloca no laço.
 * Cada parte tem a origem na junta e rotação identidade na pose de repouso: a rotação do corpo É a do osso (render/Multidao).
 */
class Corpos {
public:
  static constexpr int N = 4, PARTES = 11, OSSOS = 19;
  void init(Physics &p);
  /** Solta um corpo: quadril em `pos`, velocidade `vel` (as pernas saem na frente: quem bate é o para-choque) e a pose `rot`
   *  (rotação de cada osso no mundo; nulo = de pé virado para `yaw`). Devolve o número dele ou -1 (todos em uso). */
  int lancar(Vector3 pos, Vector3 vel, const Quaternion *rot, float yaw);
  /** Ponto do chão embaixo do quadril e a velocidade do tronco. */
  Vector3 ler(int k, float &v) const;
  /** Rotação dos 19 ossos no mundo e a posição do quadril. */
  void pose(int k, Quaternion *rot, Vector3 &quadril) const;
  void soltar(int k);
private:
  Physics *phys = nullptr; JPH::BodyID id[N][PARTES]; bool uso[N]{};
  void por(int k, JPH::RVec3 quadril, const JPH::Quat *q, JPH::EActivation a);
};
