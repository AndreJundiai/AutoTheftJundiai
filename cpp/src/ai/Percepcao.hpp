#pragma once
#include "ai/NpcConfig.hpp"
#include "ai/Peds.hpp"
#include "raylib.h"
#include <array>
#include <cstdint>
class Physics;
/** O que chegou aos sentidos de uma pessoa, já com o tempo de reação cumprido. */
struct Percebido { Est tipo = Est::SIRENE; float x = 0, z = 0; int vit = -1; bool viu = false, jogador = false; float grav = 0; std::uint32_t id = 0; };
/**
 * PERCEPÇÃO: o que acontece na rua vira um ESTÍMULO com lugar, raio e gravidade; cada pessoa só fica sabendo do que viu (ângulo, distância e
 * parede) ou ouviu (volume, abafado por parede), e só reage depois de 0,2 a 0,8 s. Quem decide o que fazer é game/VidaRua.
 * Vetores fixos por pessoa e por estímulo; os testes de parede têm limite por quadro. Nada aloca.
 */
class Percepcao {
public:
  static constexpr int MAX = 14;
  struct Estimulo { Est tipo = Est::SIRENE; Vector3 p{}; int vit = -1; bool jogador = false, ativo = false; float idade = 0; std::uint32_t id = 0; };
  /** Aconteceu em `p`. `vit`: pedestre envolvido (não reage pelo próprio estímulo); `jogador`: foi ele quem fez. */
  void emitir(Est t, Vector3 p, int vit = -1, bool jogador = false);
  /** Depois de Peds::update. */
  void update(float dt, const Peds &p, const Physics &phys);
  /** Tira o que a pessoa i acabou de perceber; false = nada. */
  bool tirar(int i, Percebido &e);
  /** Viu o jogador fazer algo errado há pouco (pode ser testemunha)? */
  bool viuCrime(int i) const { return tCrime[std::size_t(i)] < NPC_CONFIG.lembraCrime; }
  /** s desde o último estímulo causado pelo jogador. */
  float desdeCrime() const { return tJogador; }
  /** Nada fixo entre os dois pontos? */
  static bool livre(const Physics &phys, Vector3 a, Vector3 b);
  int emitidos = 0, vistos = 0, ouvidos = 0; float menor = 9.f, maior = 0; // estatística (teste): tempos de reação
private:
  static constexpr std::size_t N = std::size_t(Peds::N);
  std::array<Estimulo, MAX> est{};
  std::array<std::uint32_t, N> viuM{}, ouviuM{}; // um bit por estímulo
  std::array<Percebido, N> pend{}; std::array<bool, N> tem{};
  std::array<float, N> espera{}, prox{}; std::array<int, N> sabeDe = [] { std::array<int, N> v{}; v.fill(-1); return v; }();
  std::array<float, N> tCrime = [] { std::array<float, N> v{}; v.fill(1e9f); return v; }();
  std::array<bool, N> temCorpo{};
  float tJogador = 1e9f, tCorpos = 0; std::uint32_t seq = 0, quadro = 0, rng = 4242; int comeca = 0;
  float frand() { rng = rng * 1664525u + 1013904223u; return float(rng >> 8) * (1.f / 16777216.f); }
};
