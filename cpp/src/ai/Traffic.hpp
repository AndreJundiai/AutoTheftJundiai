#pragma once
#include "ai/RoadGraph.hpp"
#include "core/EventBus.hpp"
#include "game/CarModels.hpp"
#include "physics/Physics.hpp"
#include "raylib.h"
#include <array>

class Terrain;

/** Procurado (estrelas 0–5): sobe com crimes, desce quando a polícia perde o rastro. Dados simples, sem classe-mãe. */
struct Wanted {
  int level = 0;
  float semPolicia = 0; // s sem viatura por perto
  float cercado = 0;    // s parado com viatura colada (3 s = preso)
  void add(int n) { level = level + n > 5 ? 5 : level + n; semPolicia = 0; }
};

/**
 * TRÂNSITO + POLÍCIA em estilo ECS: cada componente é um array indexado pelo carro (pool fixo de N).
 *  - carros civis andam na mão direita das ruas reais (RoadGraph), freiam atrás de quem está na frente e
 *    escolhem o caminho nos cruzamentos (preferem seguir reto);
 *  - nascem num anel em volta do jogador (fora da vista) e somem longe: só existe o que está perto;
 *  - viaturas (mesmo pool) perseguem o jogador com A* pela malha e, perto, vão direto;
 *  - cada carro é um corpo CINEMÁTICO no Jolt: o carro do jogador bate neles de verdade.
 * Nada aloca no laço (malhas, corpos e buffers são criados no início).
 */
class Traffic {
public:
  static constexpr int N = 26, MAX_POLICE = 4, PATH = 96;
  /** Quantos carros civis no máximo (celular: menos; a polícia e o alvo de missão não contam). */
  int limite = N;
  void init(Physics &phys);
  void unload();
  /** dt do quadro. (px,pz): jogador; (cx,cz,cv): carro do jogador (cv = velocidade, ou -1 a pé); camF: frente da câmera. */
  void update(Physics &phys, RoadGraph &g, const Terrain &ter, Wanted &w, EventBus<> &bus, float dt, float px, float pz, float cv, Vector3 camF, float simT);
  void draw(const Material &mat, float simT) const;
  int active() const { int n = 0; for (int i = 0; i < N; ++i) n += act[i]; return n; }
  int police() const { int n = 0; for (int i = 0; i < N; ++i) n += act[i] && cop[i]; return n; }
  /** Viatura mais perto do ponto (distância), ou 1e9. */
  float nearestPolice(float x, float z) const;
  /** Missões: põe um carro ALVO na rua perto de (x,z) fugindo até o nó `dest` (pelo A*). Devolve o índice ou -1. */
  int spawnAlvo(Physics &phys, RoadGraph &g, const Terrain &ter, float x, float z, int dest);
  void removeAlvo(Physics &phys, int i) { if (i >= 0 && i < N) { alvo[i] = false; despawn(phys, i); } }
  /** Carro civil mais perto de (x,z) até `raio` m (para roubar com E), ou -1. Viatura e alvo de missão não contam. */
  int civilPerto(float x, float z, float raio) const;
  /** Malha da carroceria do carro i (o carro roubado fica com a mesma cor). */
  const Mesh *malha(int i) const { return cop[i] ? &policeMesh : &bodies[int(type[i])][mesh[i]]; }
  /** Tira o carro i do trânsito (ele vira o carro do jogador). */
  void roubar(Physics &phys, int i) { if (i >= 0 && i < N && act[i]) despawn(phys, i); }
  // ---- componentes (arrays por carro) ----
  std::array<bool, N> act{}, cop{}, alvo{}, freio{}; // alvo: carro de missão · freio: a missão manda parar
  std::array<int, N> edge{}, dir{}, mesh{}, pathLen{}, pathPos{}, dest{};
  std::array<float, N> t{}, speed{}, x{}, z{}, y{}, yaw{}, pitch{}, wheelRot{}, repath{}, hitCD{};
  std::array<CarType, N> type{};
  std::array<JPH::BodyID, N> body{};
  std::array<std::array<int, PATH>, N> path{};
private:
  bool spawn(int i, RoadGraph &g, float px, float pz, Vector3 camF, bool police, float rmin, float rmax);
  void pose(int i, const RoadGraph &g, const Terrain &ter, bool snap = false);
  void despawn(Physics &phys, int i);
  int nextEdge(const RoadGraph &g, int i) const;
  Mesh bodies[5][6]{}, policeMesh{}, wheels[5]{}, sirenR{}, sirenB{}, sirenOff{};
  std::uint32_t graphVersion = 0, rng = 12345;
  float spawnT = 0;
  float frand() { rng = rng * 1664525u + 1013904223u; return (rng >> 8) * (1.f / 16777216.f); }
};
