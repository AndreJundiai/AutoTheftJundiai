#pragma once
#include "core/EventBus.hpp"
#include "map/Mobiliario.hpp"
#include "physics/Caixa2D.hpp"
#include "physics/Physics.hpp"
#include "raylib.h"
#include <Jolt/Physics/Collision/Shape/Shape.h>
#include <array>
#include <cstdint>
class Streamer;
class Semaforos;
class RoadGraph;
/**
 * COISAS DA RUA COM FÍSICA: poste, semáforo e árvore param o carro; placa, lixeira, banco, orelhão, hidrante, jardineira e
 * bicicletário se soltam quando a pancada passa do que o parafuso aguenta (Mobiliario::fixacao), voam, tombam e ficam caídos.
 * Só existe corpo para o que está perto do jogador (pool fixo). O desenho de quem está inteiro é o do bloco do mapa, sem custo
 * extra; ao quebrar, a peça some do bloco (Streamer::arrancar) e passa a ser desenhada na pose do corpo. Volta ao lugar quando
 * o bloco sai e entra de novo. Nada aloca no laço.
 */
class Objetos {
public:
  static constexpr int N = 64, PERTO = 42;
  struct Ajuste { float raio = 32.f, guarda = 110.f, intervalo = 0.2f; } ajuste; // m com corpo · m até esquecer a peça caída · s entre escolhas
  void init(Physics &p);
  /** Malhas das peças soltas (depois de Mobiliario::carregar, com a janela aberta). */
  void malhas();
  void descarregar();
  /** Escolhe o que precisa de corpo em volta de (x,z) e acompanha o que caiu. */
  void update(Physics &p, Streamer &mapa, const Semaforos &sinais, const RoadGraph &g, float dt, float x, float z);
  /** Antes de cada passo: solta o que vai ser atingido com força. */
  void antesDoPasso(Physics &p, Streamer &mapa, const Batedor *b, int n, float dt, EventBus<> &bus);
  void desenhar(const Material &mat) const;
  int quebrados = 0; // estatística
  int corpos() const { int n = 0; for (const Vaga &v : vaga) n += v.uso != LIVRE; return n; }
private:
  enum Uso : std::uint8_t { LIVRE, FIXO, PRESO, CAIDO };
  struct Vaga { JPH::BodyID id; Uso uso = LIVRE; std::uint8_t peca = 0; bool visto = false; float x = 0, z = 0, y = 0, fx = 0, fz = 1, piso = 0; Matrix pose{}; };
  struct Cand { float d2, x, z, y, fx, fz, r; int peca; };
  std::array<Vaga, N> vaga{};
  std::array<Cand, 512> cand{}; int nCand = 0;
  JPH::RefConst<JPH::Shape> tronco[2], forma[Mobiliario::N_PECAS];
  Mesh malha[Mobiliario::N_PECAS]{};
  float t = 0;
  void guardar(Physics &p, int k);
};
