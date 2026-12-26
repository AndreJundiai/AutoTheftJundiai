#pragma once
#include "ai/RoadGraph.hpp"
#include "core/EventBus.hpp"
#include "game/CarModels.hpp"
#include "physics/Caixa2D.hpp"
#include "physics/Physics.hpp"
#include "raylib.h"
#include <array>
#include <cmath>

class Terrain;
class Multidao;
class Semaforos;

/** Procurado (estrelas 0–5). `add` só REGISTRA o crime: a estrela sobe quando a polícia vê ou uma testemunha liga (game/Policia). */
struct Wanted {
  int level = 0;
  float cercado = 0;    // s parado com viatura colada (3 s = preso)
  int pendente = 0; bool flagrante = false; // crime que a polícia ainda não sabe · foi contra ela (não precisa de testemunha)
  float ux = 0, uz = 0; // última posição conhecida do jogador
  void add(int n) { pendente = pendente + n > 5 ? 5 : pendente + n; }
  /** Estrelas direto, sem testemunha (missões e testes). */
  void impor(int n) { level = n > 5 ? 5 : n; pendente = 0; }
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
  float cautela = 1.f;      // multiplica a velocidade de cruzeiro (menos na chuva)
  float longe = 110.f;      // m do jogador a partir do qual a IA roda em passo reduzido
  int passoLonge = 4;       // quadros entre duas atualizações completas de um carro longe
  float dtMax = 0.25f;      // s: teto do dt acumulado (quadro travado não teleporta o carro)
  float raioCarro = 3.2f;   // m: esfera que envolve o carro (teste de visibilidade)
  float detalheAte = 26.f;  // m da câmera: até aqui, o modelo detalhado; depois, a versão simples
  float rodasAte = 70.f;    // m da câmera: mais longe que isso, as rodas não são desenhadas
  float rodasSombraAte = 30.f; // m da câmera: rodas na sombra só bem perto
  float suavePos = 0.35f;   // fração por quadro a 60 Hz: troca de faixa nas esquinas
  float suaveRumo = 0.25f;  // fração por quadro a 60 Hz: giro do carro
  float motoristaAte = 26.f, motoqueiroAte = 80.f; // m da câmera: gente ao volante; piloto da moto (moto sem piloto se nota)
  float folga = 1.3f;       // m entre para-choques parado
  float freada = 4.5f;      // m/s²: freada confortável (sinal, pedestre)
  float toque = 1.2f;       // m/s: encostão mais fraco que isto não tira o carro da faixa
  float atrito = 0.3f;      // do carro solto (com o do asfalto dá ~5 m/s²: pneu arrastando)
  float susto = 7.f, sustoPolicia = 1.5f; // s parado de pisca-alerta depois da batida
  float amassa = 2.2f, danoPorMs = 0.06f; // m/s de tranco para amassar; dano por m/s
  float nasceDe = 60.f, nasceAte = 170.f, somem = 150.f; // m do jogador: anel onde os carros nascem; além de `somem`, atrás da câmera, saem de cena
  float vemPara = 0.8f;     // chance de nascer andando para o lado do jogador
  float puxa = 0.7f, puxaDe = 80.f; // longe do jogador (m), as esquinas que trazem para cá valem mais
  float passagem = 0.9f, passagemDe = 45.f, meioDaRua = 1.5f; // sirene atrás ou vindo: m que os carros chegam para a direita, a partir de que distância; m que a viatura vai para o meio
  float impaciencia = 7.f;  // s travado atrás de outro carro sem motivo: dá um jeito de passar
};

/**
 * TRÂNSITO + POLÍCIA em estilo ECS: cada componente é um array indexado pelo carro (pool fixo de N).
 *  - carros civis andam na mão direita das ruas reais (RoadGraph), freiam atrás de quem está na frente e
 *    escolhem o caminho nos cruzamentos (preferem seguir reto);
 *  - nascem num anel em volta do jogador (fora da vista) e somem longe: só existe o que está perto;
 *  - viaturas (mesmo pool) perseguem o jogador com A* pela malha e, perto, vão direto;
 *  - cada carro é um corpo CINEMÁTICO no Jolt enquanto segue a faixa. Ao ser atingido vira corpo DINÂMICO com a massa dele
 *    (TrafficBatida.cpp): é empurrado, roda, amassa e empurra outros; depois liga o pisca-alerta e volta devagar para a faixa.
 * Nada aloca no laço (malhas, corpos e buffers são criados no início).
 */
class Traffic {
public:
  static constexpr float SALTO = 120.f, ENCHE = 4.f; // m num quadro só = mudou de lugar; s que a rua tem para encher de uma vez (vale também para ai/Peds)
  static constexpr int N_CORES = 11; // cores de carroceria (ai/Traffic.cpp, CORES)
  static constexpr int N = 38, MAX_POLICE = 4, PATH = 96;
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
  /** Motoristas e motoqueiros dos carros perto da câmera (entre os opacos). */
  void drawMotoristas(Multidao &md, const Camera3D &cam) const;
  /** Vidros transparentes dos carros de perto (entre ModelosCarro::comecarVidros e fimVidros). */
  void drawVidros(const Material &mat, const Camera3D &cam) const;
  const Semaforos *sinais = nullptr;          // semáforos (nulo = sem)
  /** Pedestres que os motoristas respeitam (arrays do Peds, sem cópia). */
  const float *pedX = nullptr, *pedZ = nullptr; const bool *pedAct = nullptr; int nPed = 0;
  // ---- pedidos da polícia (game/Policia) ----
  int viaturas = 1; bool alerta = false, polVisto = false, chamada = false; /* vai até (polX, polZ) sem perseguir ninguém */ float polX = 0, polZ = 0; // quantas · giroflex ligado e em perseguição · vendo o jogador · para onde vão
  std::array<bool, N> chegou{}; // a viatura está no ponto da rua mais perto de (polX, polZ): os policiais descem ali
  std::array<float, N> cede{};                // m para a direita da faixa: dando passagem (viatura: negativo, pelo meio da rua)
  std::array<float, N> re{}; int res = 0;     // s dando ré depois de ficar presa · quantas vezes (teste)
  float buzinando = 0;                        // s: algum motorista preso atrás do jogador está buzinando perto
  /** Vai passar por (px,pz) em menos de `seg` segundos? (pedestre decidindo se atravessa) */
  bool vemCarro(float px, float pz, float seg) const;
  AjusteTransito ajuste;
  /** Há prédio ou morro entre a câmera em (ax,az) e o ponto (bx,bz)? */
  bool escondido(const Physics &phys, const Terrain &ter, float ax, float az, float bx, float bz) const;
  /** Antes de cada passo da física: solta da faixa quem vai ser atingido por um veículo de `b` (ou por outro carro solto). */
  void antesDoPasso(Physics &phys, const Batedor *b, int n, float dt);
  /** Carros soltos agora, para quebrar as coisas da rua (world/Objetos). Devolve quantos pôs em `b`. */
  int batedores(const Physics &phys, Batedor *b, int cabe) const;
  enum Fisica : std::uint8_t { NA_FAIXA, SOLTO, AVARIADO, VOLTANDO };
  std::array<Fisica, N> fis{};
  std::array<std::array<float, 4>, N> dano{}; // amassado: frente, trás, esquerda, direita
  float bateuViatura = 0;  // s: o jogador acabou de bater numa viatura (HUD)
  int soltos = 0;          // quantos já foram tirados da faixa a pancada (teste)
  /** Carro em movimento que toca a pessoa em (px,pz)? Devolve o índice ou -1. */
  int atinge(float px, float pz, float raio, float vmin) const;
  int active() const { int n = 0; for (int i = 0; i < N; ++i) n += act[i]; return n; }
  int police() const { int n = 0; for (int i = 0; i < N; ++i) n += act[i] && cop[i]; return n; }
  /** Viatura mais perto do ponto (distância), ou 1e9. */
  float nearestPolice(float x, float z) const;
  /** Missões: põe um carro ALVO na rua perto de (x,z) fugindo até o nó `dest` (pelo A*). Devolve o índice ou -1. */
  int spawnAlvo(Physics &phys, RoadGraph &g, const Terrain &ter, float x, float z, int dest);
  void removeAlvo(Physics &phys, int i) { if (i >= 0 && i < N) { alvo[i] = false; despawn(phys, i); } }
  /** Carro civil mais perto de (x,z) até `raio` m (para roubar com E), ou -1. Viatura e alvo de missão não contam. */
  int civilPerto(float x, float z, float raio) const;
  /** Cor da pintura do carro i (o carro roubado fica com a mesma cor). */
  Color cor(int i) const;
  // ---- acontecimentos (notícias reais, live/Acontecimentos): carros encenados no trânsito de verdade ----
  /** Carro PARADO no ponto (x,z) da rua mais perto (acidente, viatura no local). `giro` (rad) torce o carro
   *  em relação à rua (batida); `lado` (m) desloca para o lado. Fica até `liberar`. Devolve o índice ou -1. */
  int spawnParado(Physics &phys, RoadGraph &g, const Terrain &ter, float x, float z, bool police, float giro, float lado, float frente);
  /** Carro em FUGA a partir de (x,z) até o nó `dest` (pelo A*), rápido. Devolve o índice ou -1. */
  int spawnFuga(Physics &phys, RoadGraph &g, const Terrain &ter, float x, float z, int dest, CarType tipo = CarType::ESPORTIVO);
  /** Viatura que nasce perto de (x,z) e persegue o carro `alvoCarro` (sirene ligada). Devolve o índice ou -1. */
  int spawnPerseguidor(Physics &phys, RoadGraph &g, const Terrain &ter, float x, float z, int alvoCarro);
  /** Tira do trânsito um carro encenado. */
  /** Tira o trânsito comum de uma vaga antes de pôr outro carro nela (dois no mesmo lugar se empurram para longe). */
  void limpar(Physics &phys, float px, float pz, float r) { for (int i = 0; i < N; ++i) if (act[i] && !cop[i] && !alvo[i] && !cena[i] && std::hypot(x[i] - px, z[i] - pz) < r) despawn(phys, i); }
  void liberar(Physics &phys, int i) { if (i >= 0 && i < N && act[i]) { cena[i] = false; persegue[i] = -1; despawn(phys, i); } }
  /** Zonas de lentidão (trânsito, alagamento, acidente): quem passa a até `raio` m anda no máximo a `vmax` m/s. */
  static constexpr int MAX_ZONAS = 8;
  void zona(int k, float x, float z, float raio, float vmax) { if (k >= 0 && k < MAX_ZONAS) { zx[k] = x; zz[k] = z; zr[k] = raio; zv[k] = vmax; } }
  void semZona(int k) { if (k >= 0 && k < MAX_ZONAS) zr[k] = 0; }
  /** Tira o carro i do trânsito (ele vira o carro do jogador). */
  void roubar(Physics &phys, int i) { if (i >= 0 && i < N && act[i]) despawn(phys, i); }
  // ---- componentes (arrays por carro) ----
  std::array<bool, N> act{}, cop{}, alvo{}, freio{}; // alvo: carro de missão · freio: a missão manda parar
  std::array<int, N> edge{}, dir{}, mesh{}, pathLen{}, pathPos{}, dest{};
  std::array<float, N> t{}, speed{}, x{}, z{}, y{}, yaw{}, pitch{}, wheelRot{}, repath{}, hitCD{};
  std::array<float, N> dtAcum{}; // dt desde a última atualização completa (LOD de longe)
  std::array<bool, N> cena{};      // encenado por um acontecimento: não some pela distância (quem criou libera)
  std::array<bool, N> parado{};    // encenado parado (acidente / viatura no local): não anda
  std::array<bool, N> fuga{};      // fugindo (persegue o destino pelo A*, rápido)
  std::array<int, N> persegue{};   // viatura atrás do carro de índice persegue[i] (-1 = ninguém)
  std::array<CarType, N> type{};
  std::array<bool, N> freando{};     // luz de freio
  std::array<int, N> seta{};         // -1 esquerda, 0, 1 direita
  std::array<float, N> pisoAlvo{}, inclF{}, inclL{}, inclAlvoF{}, inclAlvoL{}; // inclinação do asfalto além da do relevo (m/m): ao longo e de lado
  std::uint32_t quadroPiso = 0;
  std::array<float, N> piso{}; // m: altura do asfalto desenhado desta rua (as rodas não afundam nem flutuam)
  std::array<float, N> volante{}, travado{}; // giro do volante (-1..1); s parado atrás de alguém
  std::array<JPH::BodyID, N> body{};
  std::array<std::array<int, PATH>, N> path{};
private:
  int polE = -1; float polT = 0, polRel = 0; // aresta e ponto dela mais perto do alvo da polícia (refeito a cada 0,4 s)
  void soltarDaFaixa(Physics &phys, int i);
  /** Um quadro de quem está solto ou avariado. true = não roda a IA neste quadro. */
  bool updateSolto(Physics &phys, RoadGraph &g, const Terrain &ter, int i, float dt);
  Caixa2D caixa(int i) const { const CarSpec &s = carSpec(cop[std::size_t(i)] ? CarType::VIATURA : type[std::size_t(i)]); return {x[std::size_t(i)], z[std::size_t(i)], std::sin(yaw[std::size_t(i)]), std::cos(yaw[std::size_t(i)]), s.halfW, s.halfL}; }
  std::array<float, N> tFis{}, tQuieto{}, tocou{}, desvX{}, desvZ{}, desvY{}; // tocou: m/s com que o jogador bateu (0 = não)
  std::array<Quaternion, N> rotF{};
  std::array<Vector3, N> vAntes{};
  bool spawn(const Physics &phys, const Terrain &ter, int i, RoadGraph &g, float px, float pz, Vector3 camF, bool police, float rmin, float rmax, bool aVista = false);
  void pose(int i, const RoadGraph &g, const Terrain &ter, float dt, bool snap = false);
  void desenharCarro(int i, const Material &mat, bool longe, bool rodas, bool giroflex, bool flash) const;
  void despawn(Physics &phys, int i);
  int nextEdge(const RoadGraph &g, int i, float px, float pz) const;
  CarType sortearTipo();
  bool visivel(int i, const Camera3D &cam, float &d2) const; // carro dentro do cone da câmera
  Matrix matriz(int i) const;
  ModelosCarro::Pose poseDesenho(int i) const;
  void vestir(Physics &phys, int i);  // caixa de colisão do tamanho do modelo
  JPH::RefConst<JPH::Shape> caixas[N_TIPOS_CARRO];
  float relogio = 0;
  Mesh sirenR{}, sirenB{}, sirenOff{};
  std::uint32_t graphVersion = 0, rng = 12345;
  float spawnT = 0;
  // começo do jogo ou salto no mapa (táxi, missão): a rua enche de uma vez, também onde a câmera vê, até lotar ou acabar o tempo
  float enche = 0, antesX = 1e9f, antesZ = 1e9f;
  float zx[MAX_ZONAS]{}, zz[MAX_ZONAS]{}, zr[MAX_ZONAS]{}, zv[MAX_ZONAS]{};
  int vaga() const; // índice livre (ou um civil comum para reaproveitar), -1 se não houver
  std::uint32_t quadro = 0; // conta os quadros (escalona o LOD de atualização entre os carros)
  float frand() { rng = rng * 1664525u + 1013904223u; return (rng >> 8) * (1.f / 16777216.f); }
};
