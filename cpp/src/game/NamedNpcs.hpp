#pragma once
#include "ai/RoadGraph.hpp"
#include "map/Streamer.hpp"
#include "raylib.h"
#include <array>

class Peds;
class Terrain;
/**
 * NPCs com NOME (porte do NpcGenerator.js): cada lugar real com nome por perto ganha um funcionário — nome
 * brasileiro, profissão pelo tipo do lugar (padaria → padeiro, posto → frentista, farmácia, bar...) e falas
 * próprias. Ficam na calçada em frente ao lugar; E perto (a pé) conversa. No máximo 6 por vez, os mais perto;
 * sempre o mesmo NPC no mesmo lugar (semente pelo nome). Textos montados ao nascer (quadro de troca), não por quadro.
 */
class NamedNpcs {
public:
  static constexpr int N = 6;
  /** A cada ~0,5 s escolhe os lugares com nome mais perto e põe/tira NPCs. Retorna true se mudou alguém. */
  bool update(float dt, float px, float pz, const Streamer &mapa, RoadGraph &g, const Terrain &ter);
  /** NPC a menos de 2,6 m (ou -1). */
  int perto(float px, float pz) const;
  /** Próxima fala do NPC i (troca a cada conversa). */
  const char *falar(int i);
  const char *quem(int i) const { return nome[i]; }
  void draw(const Peds &peds, const Material &mat) const;
  std::array<bool, N> act{};
  std::array<float, N> x{}, y{}, z{}, yaw{};
  std::array<int, N> variante{}, vez{}, prof{};
  std::array<bool, N> mulher{}; // o modelo realista (Nathan) é de homem: mulheres ficam no boneco, como no jogo JS
  char nome[N][160]{};  // texto fixo (sem alocação ao nascer)
  char chave[N][96]{};  // nome do lugar (quem já está no mapa)
private:
  float t = 0;
};
