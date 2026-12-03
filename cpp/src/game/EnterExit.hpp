#pragma once
#include "core/EventBus.hpp"
#include "game/Player.hpp"
#include "game/Vehicle.hpp"

/**
 * Entrar e sair do carro (estilo GTA) como MÁQUINA DE ESTADOS, separada da física do carro e do HUD:
 *   APE ──E perto da porta e carro devagar──▶ ENTRANDO (0,6 s: anda até a porta) ──▶ DIRIGINDO
 *   DIRIGINDO ──E com o carro devagar──▶ SAINDO (0,5 s) ──▶ APE (do lado livre: esquerda, senão direita)
 * Recusas viram eventos (EntradaRecusada / SaidaBloqueada); o HUD e o áudio só escutam o barramento.
 */
enum class Estado { APE, ENTRANDO, DIRIGINDO, SAINDO };

struct EnterExitTuning {
  float raioPorta = 2.6f;      // m da porta do motorista para poder entrar
  float velMaxEntrar = 4.0f;   // m/s: carro andando mais rápido que isso não dá para entrar
  float velMaxSair = 3.0f;     // m/s para sair
  float tempoEntrar = 0.6f, tempoSair = 0.5f;
};

class EnterExit {
public:
  EnterExitTuning tune;
  Estado estado = Estado::APE;
  /** Um passo da máquina. `pressE` = apertou E neste quadro. Publica eventos no barramento. */
  void update(Physics &phys, Player &pl, Vehicle *const *cars, int nCars, bool pressE, float dt, EventBus<> &bus);
  Vehicle *carro = nullptr; // carro em que está (ou entrando/saindo)
  /** Coloca o jogador direto dentro do carro (testes). */
  void forcar(Player &pl, Vehicle *v, EventBus<> &bus) { carro = v; estado = Estado::DIRIGINDO; pl.visible = false; bus.push({Ev::EntrouNoCarro}); }
private:
  float t = 0;
  Vector3 de{}, para{}; // trajeto da animação de entrar/sair
  static Vector3 portaMotorista(Physics &phys, const Vehicle &v, float lado);
  bool livre(Physics &phys, const Vehicle &v, Vector3 p) const;
};
