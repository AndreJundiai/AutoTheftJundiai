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
  float puxar = 1.05f, puxarMoto = 0.35f; // s: abrir a porta e tirar quem dirigia; tombar o piloto da moto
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
  /** Quem dirigia o carro tomado do trânsito: fica no banco até a porta abrir, sai por ela e só então vira pedestre (`saiu`). */
  struct Dono {
    enum Modo : int { PUXADO, FOGE, TOMBA }; // pela mão do jogador; sozinho pela outra porta; piloto da moto
    int variante = -1, carona = -1; Modo modo = PUXADO; Vehicle *de = nullptr;
    bool saiu = false;            // já está do lado de fora: a rua assume a pessoa (e chama soltarDono)
    float k = 0, fase = 1, lado = 1, yaw = 0; // 0 no banco .. 1 em pé do lado de fora
    Vector3 p{}, vel{};           // pés e velocidade com que deixa o carro
  } dono;
  /** Chão ao lado da porta da frente: a do motorista (lado = +1) ou a do passageiro (-1). */
  static Vector3 portaMotorista(Physics &phys, const Vehicle &v, float lado);
  /** O jogador vai entrar em `v`, que tem `variante` ao volante: chamar antes de `update` com E apertado. */
  void comDono(Vehicle *v, int variante, int carona = -1) { dono = {}; dono.de = v; dono.variante = variante; dono.carona = carona; } // carona: quem vai ao lado (-1 = ninguém)
  void soltarDono() { dono = {}; }
  /** 0..1 enquanto o jogador estende o braço para tirar o motorista; -1 fora disso. */
  float puxando() const { return estado == Estado::ENTRANDO && dono.variante >= 0 && dono.modo != Dono::FOGE && t > tAndar ? std::fmin(1.f, (t - tAndar) / tPuxa) : -1.f; }
  Vehicle *carro = nullptr; // carro em que está (ou entrando/saindo)
  /** Coloca o jogador direto dentro do carro (testes). */
  void forcar(Player &pl, Vehicle *v, EventBus<> &bus) { carro = v; estado = Estado::DIRIGINDO; pl.visible = false; pl.clipeForcado = -1; bus.push({Ev::EntrouNoCarro}); }
private:
  float t = 0;
  Vector3 de{}, para{}; // trajeto da animação de entrar/sair
  bool montado = false; // moto: já passou a perna
  float ladoEntrada = 1, tAndar = 0, tPuxa = 0;
  void tirarDono(Physics &phys, const Player &pl);
  void sentar(Physics &phys, Player &pl, float k); // k: 0 em pé na porta .. 1 sentado
  bool livre(Physics &phys, const Vehicle &v, Vector3 p) const;
public:
  /** O veículo em que o E faria o jogador entrar agora (o de porta mais perto, dentro de `raioPorta`), ou nullptr. O aviso da tela e a entrada usam a mesma conta. */
  Vehicle *alvo(Physics &phys, Vector3 p, Vehicle *const *cars, int nCars, float *lado = nullptr) const;
  /** Distância (m) do jogador até a porta mais perto (esquerda ou direita) do carro. */
  static float distPorta(Physics &phys, const Vehicle &v, Vector3 p, float *lado = nullptr);
};
