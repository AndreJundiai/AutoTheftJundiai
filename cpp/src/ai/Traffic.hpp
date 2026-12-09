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
 * AJUSTE DE CUSTO DO TRÂNSITO (dados):
 *  - LOD de atualização: carro civil longe do jogador roda a IA completa (obstáculos N², nós, relevo, corpo do
 *    Jolt) só a cada `passoLonge` quadros, com o dt acumulado; nos quadros pulados só desliza na direção que já
 *    tinha (barato e sem "pulo" na tela). Viatura e alvo de missão sempre rodam todo quadro;
 *  - LOD de desenho: carro fora do cone da câmera não é desenhado; rodas só perto; na sombra, só a carroceria
 *    dos carros dentro da área da sombra (rodas só bem perto).
 */
struct AjusteTransito {
  float longe = 110.f;      // m do jogador a partir do qual a IA roda em passo reduzido
  int passoLonge = 4;       // quadros entre duas atualizações completas de um carro longe
  float dtMax = 0.25f;      // s: teto do dt acumulado (quadro travado não teleporta o carro)
  float raioCarro = 3.2f;   // m: esfera que envolve o carro (teste de visibilidade)
  float rodasAte = 70.f;    // m da câmera: mais longe que isso, as rodas não são desenhadas
  float rodasSombraAte = 30.f; // m da câmera: rodas na sombra só bem perto
  float suavePos = 0.35f;   // fração por quadro a 60 Hz: troca de faixa nas esquinas
  float suaveRumo = 0.25f;  // fração por quadro a 60 Hz: giro do carro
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
  /** Desenha os carros visíveis pela câmera `cam` (rodas e giroflex só perto). */
  void draw(const Material &mat, float simT, const Camera3D &cam) const;
  /** Passo da sombra: só a carroceria dos carros a até `raio` m de `centro` (rodas perto de `olho`). */
  void drawSombra(const Material &mat, Vector3 centro, float raio, Vector3 olho) const;
  AjusteTransito ajuste;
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
  std::array<float, N> dtAcum{}; // dt desde a última atualização completa (LOD de longe)
  std::array<CarType, N> type{};
  std::array<JPH::BodyID, N> body{};
  std::array<std::array<int, PATH>, N> path{};
private:
  bool spawn(int i, RoadGraph &g, float px, float pz, Vector3 camF, bool police, float rmin, float rmax);
  void pose(int i, const RoadGraph &g, const Terrain &ter, float dt, bool snap = false);
  void desenharCarro(int i, const Material &mat, bool rodas, bool giroflex, bool flash) const;
  void despawn(Physics &phys, int i);
  int nextEdge(const RoadGraph &g, int i) const;
  Mesh bodies[5][6]{}, policeMesh{}, wheels[5]{}, sirenR{}, sirenB{}, sirenOff{};
  std::uint32_t graphVersion = 0, rng = 12345;
  float spawnT = 0;
  std::uint32_t quadro = 0; // conta os quadros (escalona o LOD de atualização entre os carros)
  float frand() { rng = rng * 1664525u + 1013904223u; return (rng >> 8) * (1.f / 16777216.f); }
};
