#pragma once
#include "render/Fog.hpp"
#include "ai/RoadGraph.hpp"
#include "ai/Traffic.hpp"
#include "core/EventBus.hpp"
#include "raylib.h"
#include <array>

class Terrain;
class Gente;
class Multidao;

/**
 * PEDESTRES em estilo ECS (arrays por pedestre, pool fixo): andam pela calçada das ruas reais (ao lado da faixa),
 * escolhem o caminho nas esquinas, FOGEM de carro rápido por perto e CAEM se forem atropelados (procurado +1).
 * Boneco leve (tronco/cabeça + pernas e braços que balançam), em 6×4 combinações de cor (malhas prontas).
 * Só existem perto do jogador; nada aloca no laço.
 */
class Peds {
public:
  static constexpr int N = 36;
  /** Quantas pessoas no máximo (celular: menos). */
  int limite = N;
  enum State : std::uint8_t { ANDANDO, FUGINDO, CAIDO };
  void init();
  void unload();
  /** (cx,cz,cv): carro do jogador (cv < 0 = a pé). */
  void update(RoadGraph &g, const Terrain &ter, Wanted &w, EventBus<> &bus, float dt, float px, float pz, float cx, float cz, float cv, Vector3 camF);
  void draw(const Material &mat) const;
  /** Gente de verdade (Nathan) para os mais perto da câmera; nulo = só bonecos. `alcance` em metros. */
  Gente *gente = nullptr; const Fog::State *fog = nullptr; float alcance = 35.f;
  /** Pessoas variadas com esqueleto na GPU (render/Multidao): quando existe, desenha TODOS os pedestres (no lugar
   *  do Nathan e dos bonecos). Nulo = jeito antigo. */
  Multidao *multidao = nullptr;
  /** Pessoa parada (passageiro do táxi, NPC com nome): mesmo boneco, cores pela variação. */
  void drawStatic(const Material &mat, float x, float y, float z, float yaw, int variant, float aceno = 0, bool real = true, int genero = -1) const;
  int active() const { int n = 0; for (int i = 0; i < N; ++i) n += act[i]; return n; }
  std::array<bool, N> act{};
  std::array<State, N> state{};
  std::array<int, N> edge{}, dir{}, side{}, shirt{}, pants{};
  std::array<float, N> t{}, x{}, z{}, y{}, yaw{}, speed{}, phase{}, timer{};
private:
  bool spawn(int i, RoadGraph &g, float px, float pz, Vector3 camF);
  Mesh torso[6]{}, legs[4]{}, arms[6]{};
  std::uint32_t graphVersion = 0, rng = 777;
  float spawnT = 0;
  float frand() { rng = rng * 1664525u + 1013904223u; return (rng >> 8) * (1.f / 16777216.f); }
};
