#pragma once
#include "core/EventBus.hpp"
#include "map/Mobiliario.hpp"
#include "physics/Caixa2D.hpp"
#include "physics/Physics.hpp"
#include "raylib.h"
#include "raymath.h"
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
 * Caixote, tambor, cone e lixeira também cedem ao corpo do jogador e aos golpes; caixote e lixeira se despedaçam (pool de pedaços) e o
 * tambor vermelho pega fogo ou explode (world/Explosoes pergunta por tirarEstouro).
 */
class Objetos {
public:
  static constexpr int N = 96, PERTO = 56, CACOS = 24;
  struct Ajuste { float raio = 32.f, guarda = 110.f, intervalo = 0.2f, vidaCaco = 9.f, pavio = 2.6f; } ajuste; // m com corpo · m até esquecer a peça caída · s entre escolhas · s dos pedaços na rua · s que o tambor queima antes de explodir
  void init(Physics &p);
  /** Malhas das peças soltas (depois de Mobiliario::carregar, com a janela aberta). */
  void malhas();
  void descarregar();
  /** Escolhe o que precisa de corpo em volta de (x,z) e acompanha o que caiu. */
  void update(Physics &p, Streamer &mapa, const Semaforos &sinais, const RoadGraph &g, float dt, float x, float z, EventBus<> &bus);
  /** Antes de cada passo: solta o que vai ser atingido com força. */
  void antesDoPasso(Physics &p, Streamer &mapa, const Batedor *b, int n, float dt, EventBus<> &bus);
  void desenhar(const Material &mat) const;
  /** Jogador a pé andando contra uma coisa leve: ela se solta e o corpo dele a empurra. */
  void encostar(Physics &p, Streamer &mapa, Vector3 pe, float vx, float vz, EventBus<> &bus);
  /** Soco, chute ou empurrão (Player::Golpe) na coisa leve logo à frente. true = pegou. */
  bool golpear(Physics &p, Streamer &mapa, Vector3 pe, float rumo, int golpe, EventBus<> &bus);
  /** Onda de choque: solta, empurra e despedaça o que está a menos de `raio` m; tambor vermelho pega fogo. */
  void abalar(Physics &p, Streamer &mapa, Vector3 c, float raio, float forca, EventBus<> &bus, bool jogador);
  /** Um tambor acabou de estourar? Devolve onde e se a culpa é do jogador (um por chamada). */
  bool tirarEstouro(Physics &p, Vector3 &onde, bool &jogador);
  /** Tambores queimando: f(número, posição do topo). */
  template <class F> void forEachFogo(F &&f) const { for (int k = 0; k < N; ++k) if (const Vaga &v = vaga[std::size_t(k)]; v.uso == CAIDO && v.pavio > 0) f(k, Vector3Transform({0, 0.9f, 0}, v.pose)); }
  /** Teste e missão: acende o pavio do tambor vermelho k. */
  void acender(int k, bool jogador, float pavio = 0) { Vaga &v = vaga[std::size_t(k)]; if (v.uso == CAIDO && v.pavio <= 0) { v.pavio = pavio > 0 ? pavio : ajuste.pavio; v.doJogador = jogador; } }
  /** O que está caído e parado: f(x, z, raio em m) — quem anda desvia (ai/Peds, ai/Traffic). */
  template <class F> void forEachCaido(F &&f) const { for (const Vaga &v : vaga) if (v.uso == CAIDO) f(v.x, v.z, v.raio); }
  /** Põe uma peça solta em (x, y, z), já caindo (missão, pedreira e testes). −1: sem vaga. */
  int por(Physics &p, Streamer &mapa, Mobiliario::Peca peca, Vector3 onde, float rumo, EventBus<> &bus);
  /** Joga até n lascas de pedra a partir de c (pedreira); usa a mesma reserva dos pedaços. */
  void lascar(Physics &p, Vector3 c, int n, float forca);
  Vector3 posicao(Physics &p, int k) const { const JPH::RVec3 q = p.bodies().GetPosition(vaga[std::size_t(k)].id); return {float(q.GetX()), float(q.GetY()), float(q.GetZ())}; }
  bool solto(int k) const { return k >= 0 && vaga[std::size_t(k)].uso == CAIDO; }
  int quebrados = 0, despedacados = 0; // estatística: soltos do chão · viraram pedaços
  int cacosVivos() const { int n = 0; for (const Caco &c : caco) n += c.vida > 0; return n; }
  int corpos() const { int n = 0; for (const Vaga &v : vaga) n += v.uso != LIVRE; return n; }
private:
  enum Uso : std::uint8_t { LIVRE, FIXO, PRESO, CAIDO };
  struct Vaga { JPH::BodyID id; Uso uso = LIVRE; std::uint8_t peca = 0; bool visto = false; float x = 0, z = 0, y = 0, fx = 0, fz = 1, piso = 0, vida = 100, pavio = 0, raio = 0.4f; bool estoura = false, doJogador = false; Vector3 vel{}; Matrix pose{}; };
  struct Caco { JPH::BodyID id; std::uint8_t peca = 0; float vida = 0, piso = 0; Matrix pose{}; };
  struct Cand { float d2, x, z, y, fx, fz, r; int peca; float alto; };
  std::array<Vaga, N> vaga{};
  std::array<Cand, 512> cand{}; int nCand = 0;
  JPH::RefConst<JPH::Shape> tronco[2], forma[Mobiliario::N_PECAS];
  static constexpr int PEDRA = Mobiliario::N_PECAS; // caco de pedra: a malha é gerada (world/Rocha), não vem de arquivo
  Mesh malha[Mobiliario::N_PECAS + 1]{};
  float t = 0;
  std::array<Caco, CACOS> caco{}; int proxCaco = 0; std::uint32_t rng = 31;
  JPH::RefConst<JPH::Shape> formaCaco[3];
  void guardar(Physics &p, int k);
  /** Sai do chão (e leva junto o que estava apoiado em cima). */
  void soltar(Physics &p, Streamer &mapa, int k, float vel, EventBus<> &bus);
  void machucar(Physics &p, int k, float dano, EventBus<> &bus);
  /** Vira pedaços que voam com a velocidade que ela tinha; o tambor vermelho estoura. */
  void despedacar(Physics &p, int k, EventBus<> &bus);
  float frand() { rng = rng * 1664525u + 1013904223u; return float(rng >> 8) * (1.f / 16777216.f); }
};
