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
class NavCalcadas;
class Semaforos;

/**
 * PEDESTRES em estilo ECS (arrays por pedestre, pool fixo): andam pela calçada das ruas reais (ao lado da faixa),
 * escolhem o caminho nas esquinas, FOGEM de carro rápido por perto e CAEM se forem atropelados (procurado +1).
 * Boneco leve (tronco/cabeça + pernas e braços que balançam), em 6×4 combinações de cor (malhas prontas).
 * Só existem perto do jogador; nada aloca no laço.
 * Com as CALÇADAS NAVEGÁVEIS prontas (ai/NavCalcadas, Recast & Detour), cada pedestre vira um agente do
 * DetourCrowd: a malha viária só escolhe o próximo destino (fim da quadra, às vezes do outro lado da rua) e o
 * Detour faz o caminho pela calçada, atravessa na esquina e desvia dos outros e do jogador a pé.
 */
class Peds {
public:
  static constexpr int N = 36;
  /** Quantas pessoas no máximo (celular: menos). */
  int limite = N;
  enum State : std::uint8_t { ANDANDO, FUGINDO, CAIDO, PARADO, NALOJA };
  /** Etapas da visita a uma loja (estado NALOJA): vai até a porta, entra, fica lá dentro (não é desenhado) e sai. */
  enum Visita : std::uint8_t { INDO, ENTRANDO, DENTRO, SAINDO };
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
  /** Calçadas navegáveis (Recast/Detour); nulo ou ainda montando = andam sobre a linha da calçada (jeito antigo). */
  NavCalcadas *nav = nullptr;
  /** Semáforos e trânsito: antes de pisar na rua, espera o sinal fechar para os carros ou a rua ficar livre. */
  const Semaforos *sinais = nullptr; const Traffic *transito = nullptr;
  /** Pessoa parada (passageiro do táxi, NPC com nome): mesmo boneco, cores pela variação. */
  void drawStatic(const Material &mat, float x, float y, float z, float yaw, int variant, float aceno = 0, bool real = true, int genero = -1) const;
  /** Para o pedestre i por `seg` segundos virado para `rumo`, com o gesto `clipe` (Multidao::Clipe); depois ele
   *  segue o caminho. Só para quem está andando (ou já parado: troca o gesto). */
  void parar(int i, int clipe, float seg, float rumo);
  /** Manda o pedestre i entrar na loja: `fora` = um passo antes da porta (na calçada), `porta` = o vão, `chaoY` = piso; fica `seg` s lá dentro.
   *  Só para quem está andando, com a calçada navegável pronta e sem rua no caminho. Devolve se aceitou. */
  bool visitar(int i, const RoadGraph &g, Vector2 fora, Vector2 porta, float chaoY, float seg);
  /** Está dentro de uma loja (não aparece nem reage)? */
  bool oculto(int i) const { return state[std::size_t(i)] == NALOJA && visita[std::size_t(i)] == DENTRO; }
  /** Assusta o pedestre i: sai correndo de (x,z) por `seg` segundos. */
  void assustar(int i, float deX, float deZ, float seg);
  /** Soco do jogador em (px,pz) virado para `rumo`: o 1º assusta (ou a pessoa encara), o 2º derruba; ela levanta e foge. Devolve se acertou. */
  bool golpear(float px, float pz, float rumo, Wanted &w);
  /** Pedestre de pé mais perto de (px,pz), a menos de `raio` (ou -1). */
  int perto(float px, float pz, float raio) const;
  /** Modelo do pedestre i (o mesmo desenhado). */
  int variante(int i) const { return shirt[std::size_t(i)] * 4 + pants[std::size_t(i)] + i * 7; }
  int active() const { int n = 0; for (int i = 0; i < N; ++i) n += act[i]; return n; }
  std::array<bool, N> act{};
  std::array<State, N> state{};
  std::array<int, N> edge{}, dir{}, side{}, shirt{}, pants{};
  std::array<float, N> t{}, x{}, z{}, y{}, yaw{}, speed{}, phase{}, timer{};
  std::array<int, N> gesto{};    // Multidao::Clipe enquanto PARADO
  std::array<float, N> rumo{};   // para onde olha enquanto PARADO
  std::array<bool, N> corredor{}; // quem está fazendo caminhada/corrida (tênis no pé, sem parar para conversar)
private:
  std::array<bool, N> levanta{};        // CAIDO que vai se levantar (timer negativo = já levantando)
  std::array<std::uint8_t, N> golpes{}; // socos levados
  void cair(int i, bool vaiLevantar, float deX, float deZ);
  void updateCaido(int i, const RoadGraph &g, float dt, float dist);
  std::array<bool, N> lento{}; // de pé esperando passagem (não marcha no lugar)
  /** Avança a passada: 2π por ciclo, no comprimento medido do clipe (o pé não desliza). */
  void passo(int i, float dt, float v);
  int clipeAndando(int i) const;
  bool spawn(int i, RoadGraph &g, float px, float pz, Vector3 camF);
  /** Põe o pedestre i na multidão do Detour (no ponto mais perto da calçada) e manda ir ao fim da quadra. */
  bool entrarNaMalha(int i, const RoadGraph &g);
  /** Destino: ponta da calçada no fim da aresta atual (lado `side`). */
  void mirar(int i, const RoadGraph &g);
  /** Chegou ao fim da aresta: escolhe a próxima na esquina (às vezes troca de calçada = atravessa). */
  void proximaAresta(int i, const RoadGraph &g);
  void sairDaMalha(int i);
  /** Vai pisar na rua agora e não pode? (sinal aberto para os carros ou carro chegando) */
  bool esperaParaAtravessar(int i, const RoadGraph &g, float vx, float vz) const;
  void updateNav(RoadGraph &g, const Terrain &ter, Wanted &w, EventBus<> &bus, float dt, float px, float pz, float cx, float cz, float cv);
  std::array<int, N> ag{};          // índice do agente no dtCrowd (-1 = nenhum)
  std::array<float, N> alvoX{}, alvoZ{}, fogeX{}, fogeZ{};
  std::array<Visita, N> visita{};
  std::array<float, N> foraX{}, foraZ{}, portaX{}, portaZ{}, lojaY{}, lojaT{};
  /** Um passo da visita (etapas fora da malha de calçadas). */
  void updateVisita(int i, const RoadGraph &g, const Terrain &ter, float dt);
  std::array<float, N> piso{}, pisoAlvo{}; // altura da calçada/rua sobre o relevo (suavizada)
  std::uint32_t navVer = 0, quadro = 0;
  int agJogador = -1;               // o jogador a pé também é agente (os outros desviam dele)
  Mesh torso[6]{}, legs[4]{}, arms[6]{};
  std::uint32_t graphVersion = 0, rng = 777;
  float spawnT = 0;
  float frand() { rng = rng * 1664525u + 1013904223u; return (rng >> 8) * (1.f / 16777216.f); }
};
