#pragma once
#include "core/EventBus.hpp"
#include "game/Player.hpp"
#include "game/Vehicle.hpp"

/**
 * Entrar e sair do carro como MÁQUINA DE ESTADOS, separada da física do carro e do HUD:
 *   APE ──E perto da porta e carro devagar──▶ ENTRANDO (anda até a porta, abre, senta e fecha) ──▶ DIRIGINDO
 *   DIRIGINDO ──E com o carro devagar──▶ SAINDO (abre, levanta e fecha) ──▶ APE (do lado livre: esquerda, senão direita)
 * Recusas viram eventos (EntradaRecusada / SaidaBloqueada); o HUD e o áudio só escutam o barramento.
 */
enum class Estado { APE, ENTRANDO, DIRIGINDO, SAINDO, VOANDO /* na aeronave (game/Aeroporto) */, CARONA /* passageiro da corrida (game/Carona) */ };

struct EnterExitTuning {
  float raioPorta = 3.4f;      // m de qualquer porta da frente para poder entrar (no celular é difícil acertar)
  float velMaxEntrar = 4.0f;   // m/s: carro andando mais rápido que isso não dá para entrar
  float velMaxSair = 3.0f;     // m/s para sair
  float vAndar = 3.0f, andarMax = 0.8f; // m/s até a porta; s no máximo
  float tempoMontar = 0.55f, tempoApear = 0.45f; // s: moto não tem porta
  float tempoSentar = 1.0f, tempoSair = 0.9f; // s: abrir a porta e sentar; levantar e fechar
};

class EnterExit {
public:
  EnterExitTuning tune;
  Estado estado = Estado::APE;
  /** Um passo da máquina. `pressE` = apertou E neste quadro. Publica eventos no barramento. */
  void update(Physics &phys, Player &pl, Vehicle *const *cars, int nCars, bool pressE, float dt, EventBus<> &bus);
  /** O jogador já está no assento: quem desenha é o veículo (motorista ao volante ou piloto na moto). */
  bool noAssento() const { return estado == Estado::DIRIGINDO || (carro && duasRodas(carro->type) && (estado == Estado::ENTRANDO || estado == Estado::SAINDO) && montado); }
  /** Jogado para fora numa batida (moto): fica a pé onde estava, sem animação de saída. */
  void ejetar(Physics &phys, Player &pl, EventBus<> &bus);
  Vehicle *carro = nullptr; // carro em que está (ou entrando/saindo)
  /** Coloca o jogador direto dentro do carro (testes). */
  void forcar(Player &pl, Vehicle *v, EventBus<> &bus) { carro = v; estado = Estado::DIRIGINDO; pl.visible = false; pl.clipeForcado = -1; bus.push({Ev::EntrouNoCarro}); }
private:
  float t = 0;
  Vector3 de{}, para{}; // trajeto da animação de entrar/sair
  bool montado = false; // moto: já passou a perna
  float ladoEntrada = 1, tAndar = 0;
  void sentar(Physics &phys, Player &pl, float k); // k: 0 em pé na porta .. 1 sentado
  static Vector3 portaMotorista(Physics &phys, const Vehicle &v, float lado);
  bool livre(Physics &phys, const Vehicle &v, Vector3 p) const;
public:
  /** Distância (m) do jogador até a porta mais perto (esquerda ou direita) do carro. */
  static float distPorta(Physics &phys, const Vehicle &v, Vector3 p, float *lado = nullptr);
};
