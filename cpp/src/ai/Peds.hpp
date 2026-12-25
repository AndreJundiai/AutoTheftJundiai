#pragma once
#include "render/Fog.hpp"
#include "ai/RoadGraph.hpp"
#include "ai/TiposRua.hpp"
#include "ai/Traffic.hpp"
#include "core/EventBus.hpp"
#include "raylib.h"
#include <array>
#include <cmath>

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
  static constexpr int N = 40;
  /** Quantas pessoas no máximo (celular: menos). */
  int limite = N;
  enum State : std::uint8_t { ANDANDO, FUGINDO, CAIDO, PARADO, NALOJA, INDO_A }; // INDO_A: vai a um ponto e lá faz um gesto (irAte)
  /** Etapas da visita a uma loja (estado NALOJA): vai até a porta, entra, fica lá dentro (não é desenhado) e sai. */
  enum Visita : std::uint8_t { INDO, ENTRANDO, DENTRO, SAINDO };
  /** Atropelamento e esquiva: a reação depende da velocidade do carro (m/s). */
  struct Ajuste {
    float tropeca = 1.2f;    // 4 km/h: tropeça e sai do caminho
    float derruba = 4.5f;    // 16 km/h: cai e levanta sozinho
    float arremessa = 10.f;  // 36 km/h: é jogado (física) e precisa da ambulância
    float aviso = 0.95f;     // s antes do choque em que a pessoa percebe o carro
    float chancePular = 0.8f, chanceDistraido = 0.3f; // pular para o lado: atento / no celular ou conversando
    float tPulo = 0.55f;     // s do pulo (a distância é a que falta para sair da frente)
    float nasceDe = 22.f, nasceAte = 85.f, somem = 80.f; // m do jogador: onde nascem; além de `somem`, atrás da câmera, saem de cena
  } ajuste;
  /** Física dos arremessados (nulo = cai no lugar). */
  class Corpos *corpos = nullptr;
  const class Physics *fisica = nullptr; // para nascer atrás de um prédio, fora da vista
  float carroL = 2.1f, carroW = 0.9f; // meio comprimento e meia largura do veículo do jogador
  void init();
  void unload();
  /** (cx,cz,cv): carro do jogador (cv < 0 = a pé). */
  void update(RoadGraph &g, const Terrain &ter, Wanted &w, EventBus<> &bus, float dt, float px, float pz, float cx, float cz, float cv, Vector3 camF);
  void draw(const Material &mat) const;
  void desenharUm(int i, int modelo, int id) const; // no clipe do que está fazendo
  /** Gente de verdade (Nathan) para os mais perto da câmera; nulo = só bonecos. `alcance` em metros. */
  Gente *gente = nullptr; const Fog::State *fog = nullptr; float alcance = 35.f;
  /** Pessoas variadas com esqueleto na GPU (render/Multidao): quando existe, desenha TODOS os pedestres (no lugar
   *  do Nathan e dos bonecos). Nulo = jeito antigo. */
  Multidao *multidao = nullptr;
  /** Calçadas navegáveis (Recast/Detour); nulo ou ainda montando = andam sobre a linha da calçada (jeito antigo). */
  NavCalcadas *nav = nullptr;
  /** Tipos de pessoa (gari, carteiro…) e o que carregam; nulos = só gente comum. */
  const TiposRua *tipos = nullptr; class Acessorios *acessorios = nullptr;
  float hora = 12; // cada tipo tem o seu horário
  std::array<int, N> tipo = [] { std::array<int, N> v{}; v.fill(-1); return v; }(); // -1 = pessoa comum
  const TipoRua *tipoDe(int i) const { return tipos && tipo[std::size_t(i)] >= 0 ? &(*tipos)[tipo[std::size_t(i)]] : nullptr; }
  /** Mãos cheias (vassoura, carrinho, guia…): não mexe no celular nem entra em loja. */
  /** Em cima da calçada (e não atravessando): só aí alguém para, senão o trânsito trava. */
  bool naCalcada(int i) const { return pisoAlvo[std::size_t(i)] > 0.25f; }
  bool ocupado(int i) const { const TipoRua *q = tipoDe(i); return q && q->ocupado; }
  /** Semáforos e trânsito: antes de pisar na rua, espera o sinal fechar para os carros ou a rua ficar livre. */
  const Semaforos *sinais = nullptr; const Traffic *transito = nullptr;
  /** Pessoa parada (passageiro do táxi, NPC com nome): mesmo boneco, cores pela variação. */
  void drawStatic(const Material &mat, float x, float y, float z, float yaw, int variant, float aceno = 0, bool real = true, int genero = -1) const;
  /** Para o pedestre i por `seg` segundos virado para `rumo`, com o gesto `clipe` (Multidao::Clipe); depois ele
   *  segue o caminho. Só para quem está andando (ou já parado: troca o gesto). */
  void parar(int i, int clipe, float seg, float rumo, bool quemGuia = false);
  /** Manda o pedestre i entrar no lugar: anda até um lugar livre do balcão, fica `seg` s sendo atendido e volta.
   *  Só para quem está andando, com a calçada navegável pronta e sem rua no caminho. Devolve se aceitou. */
  bool visitar(int i, const RoadGraph &g, const struct InteriorInfo &in, float seg);
  /** Sendo atendido no balcão agora? */
  bool noBalcao(int i) const { return act[std::size_t(i)] && state[std::size_t(i)] == NALOJA && visita[std::size_t(i)] == DENTRO && nCam[std::size_t(i)] > 0 && passoCam[std::size_t(i)] == nCam[std::size_t(i)]; }
  std::uint32_t lojaDe(int i) const { return lojaSem[std::size_t(i)]; }
  /** Quantos estão dentro (ou a caminho) do interior de semente `sem`. */
  int naLoja(std::uint32_t sem) const { int n = 0; for (std::size_t i = 0; i < std::size_t(N); ++i) n += act[i] && state[i] == NALOJA && lojaSem[i] == sem; return n; }
  /** Está dentro de uma loja (não aparece nem reage)? */
  bool oculto(int i) const { return state[std::size_t(i)] == NALOJA && visita[std::size_t(i)] == DENTRO && nCam[std::size_t(i)] == 0; }
  /** GUIADOS (game/Moradores): pessoa com destino próprio. Anda, desvia, foge e cai como qualquer uma, mas a rua não puxa conversa
   *  com ela nem a manda para lojas. `var`: variante do modelo; devolve o pedestre ou -1 (sem vaga ou sem calçada). */
  int nascerGuiado(RoadGraph &g, float px, float pz, int var, float vel);
  void guiar(int i, const RoadGraph &g, float px, float pz);
  bool chegou(int i) const { return chegouGuia[std::size_t(i)]; }
  void largarGuiado(int i) { sairDaMalha(i); act[std::size_t(i)] = guiado[std::size_t(i)] = false; varFixa[std::size_t(i)] = -1; }
  std::array<bool, N> guiado{};
  /** Assusta o pedestre i: sai correndo de (x,z) por `seg` segundos. */
  void assustar(int i, float deX, float deZ, float seg);
  /** Vai (correndo) até perto de (px,pz) pela calçada e lá fica `seg` s com o gesto, virado para o ponto. Devolve se aceitou. */
  bool irAte(int i, float px, float pz, int clipe, float seg);
  /** Arremessado e ainda no chão (só a ambulância resolve)? */
  bool grave(int i) const { return act[std::size_t(i)] && state[std::size_t(i)] == CAIDO && !levanta[std::size_t(i)]; }
  /** O socorro cuida do pedestre i: ele não some mais sozinho. `levar` põe na maca; `recolher` tira da rua. */
  std::array<bool, N> socorrido{}, fora{}; // fora: pulou para o asfalto e ainda não voltou
  void levar(int i, float px, float py, float pz, float yw) { const auto k = std::size_t(i); x[k] = px; y[k] = py; z[k] = pz; yaw[k] = yw; naMaca[k] = true; }
  void recolher(int i) { sairDaMalha(i); act[std::size_t(i)] = false; socorrido[std::size_t(i)] = naMaca[std::size_t(i)] = false; }
  bool pulo_(int i) const { return pulo[std::size_t(i)] > 0; } // pulando para o lado agora
  bool tropecou(int i) const { return tropeco[std::size_t(i)] > 0; }
  int pulos = 0, tropecos = 0, quedas = 0, arremessos = 0; // estatísticas (teste)
  float voo(int i) const { return distVoo[std::size_t(i)]; } // m que o corpo andou depois da batida
  /** Soco do jogador em (px,pz) virado para `rumo`: o 1º assusta (ou a pessoa encara), o 2º derruba; ela levanta e foge. Devolve se acertou. */
  bool golpear(float px, float pz, float rumo, Wanted &w);
  /** Jogador em disparada tromba no pedestre i: vai ao chão e levanta sozinho. */
  /** Jogador correndo esbarra no pedestre i: cambaleia. */
  void esbarrar(int i);
  void atropelarAPe(int i, const Terrain &ter, float px, float pz, float vx, float vz);
  /** Pedestre de pé mais perto de (px,pz), a menos de `raio` (ou -1). */
  int perto(float px, float pz, float raio) const;
  /** Modelo do pedestre i (o mesmo desenhado). */
  int variante(int i) const { return varFixa[std::size_t(i)] >= 0 ? varFixa[std::size_t(i)] : shirt[std::size_t(i)] * 4 + pants[std::size_t(i)] + i * 7; }
  int active() const { int n = 0; for (int i = 0; i < N; ++i) n += act[i]; return n; }
  std::array<bool, N> act{};
  std::array<State, N> state{};
  std::array<int, N> edge{}, dir{}, side{}, shirt{}, pants{};
  std::array<float, N> t{}, x{}, z{}, y{}, yaw{}, speed{}, phase{}, timer{};
  std::array<int, N> gesto{};    // Multidao::Clipe enquanto PARADO
  std::array<float, N> rumo{};   // para onde olha enquanto PARADO
  std::array<bool, N> corredor{}; // quem está fazendo caminhada/corrida (tênis no pé, sem parar para conversar)
private:
  std::array<bool, N> chegouGuia{}; std::array<float, N> guiaX{}, guiaZ{}; std::array<int, N> varFixa = [] { std::array<int, N> v{}; v.fill(-1); return v; }();
  std::array<bool, N> levanta{};        // CAIDO que vai se levantar (timer negativo = já levantando)
  std::array<std::uint8_t, N> golpes{}; // socos levados
  void cair(int i, bool vaiLevantar, float deX, float deZ);
  void updateCaido(int i, const RoadGraph &g, const Terrain &ter, float dt, float dist);
  /** Carro do jogador encostando: tropeça, cai ou é arremessado conforme a velocidade. true = foi ao chão. */
  bool contato(int i, float cx, float cz, float cv, const Terrain &ter, Wanted &w, EventBus<> &bus);
  /** Carro vindo em cima: pula para o lado, se perceber a tempo. */
  void esquivar(int i, const RoadGraph &g, float cx, float cz, float cv);
  /** Fora da malha das calçadas (pulou para o asfalto): termina o pulo, recupera o fôlego e volta andando. */
  void updateFora(int i, const RoadGraph &g, const Terrain &ter, float dt);
  std::array<int, N> corpo{};             // corpo da física (-1 = nenhum)
  std::array<bool, N> frio{};             // ficou caído na pose em que o corpo parou (até a maca)
  std::array<std::array<Quaternion, 19>, N> osso{}; std::array<Vector3, N> quadril{};
  void lancarCorpo(int i, const Terrain &ter, Vector3 vel);
  std::array<bool, N> naMaca{};
  std::array<float, N> pulo{}, tropeco{}, esquivaCD{}, lado_{}, vPulo_{}, dirPX{}, dirPZ{}, distVoo{}, batX{}, batZ{}, destSeg{}; std::array<int, N> destClipe{};
  float ultCX = 1e9f, ultCZ = 0, dirX = 0, dirZ = 1; // por onde o carro anda
  void rumoDoCarro(float cx, float cz) { const float dx = cx - ultCX, dz = cz - ultCZ, l = std::sqrt(dx * dx + dz * dz); if (l > 0.02f && l < 6.f) { dirX = dx / l; dirZ = dz / l; } ultCX = cx; ultCZ = cz; }
  std::array<bool, N> lento{}; // de pé esperando passagem (não marcha no lugar)
  /** Avança a passada: 2π por ciclo, no comprimento medido do clipe (o pé não desliza). */
  void passo(int i, float dt, float v);
  int clipeAndando(int i) const;
  bool spawn(int i, RoadGraph &g, const Terrain &ter, float px, float pz, Vector3 camF, bool aVista = false);
  /** Põe o pedestre i na multidão do Detour (no ponto mais perto da calçada) e manda ir ao fim da quadra. */
  bool entrarNaMalha(int i, const RoadGraph &g);
  /** Destino: ponta da calçada no fim da aresta atual (lado `side`). */
  void mirar(int i, const RoadGraph &g);
  /** Chegou ao fim da aresta: escolhe a próxima na esquina (às vezes troca de calçada = atravessa). */
  void proximaAresta(int i, const RoadGraph &g);
  void sairDaMalha(int i);
  /** Vai pisar na rua agora e não pode? (sinal aberto para os carros ou carro chegando) */
  bool esperaParaAtravessar(int i, const RoadGraph &g, float vx, float vz) const;
  void updateNav(RoadGraph &g, const Terrain &ter, Wanted &w, EventBus<> &bus, float dt, float px, float pz, float cx, float cz, float cv, Vector3 camF);
  std::array<float, N> refX{}, refZ{}, semSair{}; // há quanto tempo não sai do lugar (calçada interrompida)
  std::array<int, N> ag{};          // índice do agente no dtCrowd (-1 = nenhum)
  std::array<float, N> alvoX{}, alvoZ{}, fogeX{}, fogeZ{};
  std::array<Visita, N> visita{};
  std::array<std::array<Vector2, 4>, N> cam{}; std::array<int, N> nCam{}, passoCam{}, lugarBalcao{}; std::array<std::uint32_t, N> lojaSem{}; std::array<float, N> balcaoYaw{};
  std::array<float, N> lojaY{}, lojaT{};
  /** Da calçada ao vão, fora da malha: calçada → pé da rampa → patamar (rampa encostada na fachada) → vão da porta. */
  struct Entrada { Vector2 p[4]{}; int n = 0; float px = 0, pz = 0, nx = 0, nz = 0, alcance = 1, patamar = 0; };
  std::array<Entrada, N> entrada{};
  /** Um passo da visita (etapas fora da malha de calçadas). */
  void updateVisita(int i, const RoadGraph &g, const Terrain &ter, float dt);
  std::array<float, N> piso{}, pisoAlvo{}; // altura da calçada/rua sobre o relevo (suavizada)
  std::uint32_t navVer = 0, quadro = 0;
  int agJogador = -1;               // o jogador a pé também é agente (os outros desviam dele)
  Mesh torso[6]{}, legs[4]{}, arms[6]{};
  std::uint32_t graphVersion = 0, rng = 777;
  float spawnT = 0;
  // começo do jogo ou salto no mapa (táxi, missão): a rua enche de uma vez, também onde a câmera vê, até lotar ou acabar o tempo
  float enche = 0, antesX = 1e9f, antesZ = 1e9f;
  float frand() { rng = rng * 1664525u + 1013904223u; return (rng >> 8) * (1.f / 16777216.f); }
};
