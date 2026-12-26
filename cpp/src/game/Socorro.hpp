#pragma once
#include "core/EventBus.hpp"
#include "raylib.h"
#include <array>

class Peds;
class Traffic;
class RoadGraph;
class Terrain;
class Physics;
class VidaRua;

/**
 * SOCORRO: o que acontece depois de um atropelamento grave (ai/Peds deixa a pessoa caída, sem sangue).
 *   quem está perto corre até a vítima e liga → a ambulância vem pela rua (ai/Traffic, A*) → dois socorristas descem,
 *   põem a pessoa na maca, levam para dentro → a ambulância vai embora e a vítima está "internada" (Ev::Internado).
 * Uma ambulância por vez; as outras vítimas perto são atendidas na mesma viagem. Tamanho fixo, nada aloca no laço.
 */
class Socorro {
public:
  struct Ajuste {
    float ligacao = 4.f;       // s entre a queda e a chamada
    float nasceDe = 90.f, nasceAte = 170.f; // m do jogador: onde a ambulância aparece
    float paraA = 13.f;        // m da vítima: distância de parar
    float desiste = 50.f;      // s: se a rua não deixa chegar, a ambulância aparece na esquina mais perto fora da vista
    float vPasso = 1.7f, vMaca = 1.15f; // m/s dos socorristas sem e com a maca
    float atende = 4.f;        // s agachados junto da vítima
  } ajuste;
  void evento(const Event &e, const Peds &p);
  void update(float dt, Peds &p, Traffic &tr, Physics &phys, RoadGraph &g, const Terrain &ter, VidaRua &rua, EventBus<> &bus, Vector3 foco, Vector3 camF);
  void draw(const Peds &p) const;
  /** Distância da sirene ligada até (x,z), ou -1. */
  float sirene(const Traffic &tr, float x, float z) const;
  enum Fase : int { NADA, LIGANDO, VINDO, INDO, ATENDENDO, LEVANDO, PARTINDO };
  Fase fase = NADA;
  /** O jogador ferido ligou para a ambulância. false = já tem uma a caminho. */
  bool chamar() { if (fase != NADA) return false; jogador = true; curou = false; fase = LIGANDO; t = total = 0; tentativa = 0; vit = -1; return true; }
  bool jogador = false, curou = false; // atendendo o jogador · terminou o curativo (o jogo lê e limpa)
  int atendidos = 0; // estatística (teste)
  /** Um lugar para onde a ambulância vai embora (hospital do Guia); sem ele, qualquer rua longe. */
  float hospX = 1e9f, hospZ = 0;
private:
  static constexpr int FILA = 4;
  std::array<int, FILA> fila{-1, -1, -1, -1};
  int carro = -1, vit = -1, dono = 2000;
  int tentativa = 0; // ambulâncias que ficaram presas no caminho desta vítima
  float t = 0, total = 0, maisPerto = 1e9f;
  float sx[2]{}, sy[2]{}, sz[2]{}, syaw[2]{}, passo[2]{}; // os dois socorristas
  bool andando = false;
  int proxima(const Peds &p, float x, float z, float raio);
  void encerrar(Traffic &tr, Physics &phys);
  bool ir(int k, float ax, float az, float v, float dt, const Terrain &ter, const RoadGraph &g);
};
