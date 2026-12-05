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
  float raioPorta = 3.4f;      // m de qualquer porta da frente para poder entrar (no celular é difícil acertar)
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
  float ladoEntrada = -1;
  static Vector3 portaMotorista(Physics &phys, const Vehicle &v, float lado);
  bool livre(Physics &phys, const Vehicle &v, Vector3 p) const;
public:
  /** Distância (m) do jogador até a porta mais perto (esquerda ou direita) do carro. */
  static float distPorta(Physics &phys, const Vehicle &v, Vector3 p, float *lado = nullptr);
};
