#pragma once
#include "ai/NpcConfig.hpp"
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
  static constexpr float FOLGA_V = 6.f, GIRO_MAX = 6.f, PULA = 3.f; // m/s acima da velocidade do carro e rad/s: o máximo que o corpo mostra à física · m: acima disto ele muda de lugar
  static constexpr float SALTO = 120.f, ENCHE = 4.f; // m num quadro só = mudou de lugar; s que a rua tem para encher de uma vez (vale também para ai/Peds)
  static constexpr int N_CORES = 11; // cores de carroceria (ai/Traffic.cpp, CORES)
  static constexpr int N = 38, MAX_POLICE = 4, PATH = 96;
  /** Quantos carros civis no máximo (celular: menos; a polícia e o alvo de missão não contam). */
  std::array<int, N> porque{}; // quem segura cada carro (o `quem` da última conta): −2 jogador, −3 pedestre, −4 obstáculo, k carro — só para a medida
  mutable int esbarrou = -1; // em quem o último `encostou` bateu: carro k, 1000 + obstáculo, 2000 + pedestre (medida)
  std::array<int, N> noQue{};
  int limite = N;
  const float *frotaAqui = nullptr; // por CarType: quanto cada um aparece mais ou menos nesta região (world/Regioes)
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
  /** Modelo de quem está ao volante do carro i (o mesmo desenhado). */
  int motorista(int i) const { return i * 5 + mesh[std::size_t(i)] * 3; }
  /** Modelo de quem vai no banco da frente ao lado do motorista, ou -1: 4 em cada 10 carros de passeio (fixo por carro, sem estado). */
  int carona(int i) const {
    const auto k = std::size_t(i); if (cop[k] || type[k] > CarType::FURGAO || i == comJogador) return -1;
    return (i * 7 + mesh[k] * 3) % 10 < 4 ? motorista(i) + 11 : -1;
  }
  /** Vidros transparentes dos carros de perto (entre ModelosCarro::comecarVidros e fimVidros). */
  void drawVidros(const Material &mat, const Camera3D &cam) const;
  const Semaforos *sinais = nullptr;          // semáforos (nulo = sem)
  /** Pedestres que os motoristas respeitam (arrays do Peds, sem cópia). */
  /** Rota da viatura, ambulância ou alvo (A*): pontos no chão (modo de depuração). */
  int rota(const RoadGraph &g, int i, Vector3 *pontos, int max) const;
  /** Rumo da lataria que aparece na tela: em manobra ou batida é o do carro; na faixa, só vira conforme ele anda (AjusteTransito::giroPorMetro). */
  float rumoVisto(int i) const { const auto k = std::size_t(i); return (fis[k] != NA_FAIXA && fis[k] != VOLTANDO) || manobra[k] ? yaw[k] : yaw[k] + atraso[k]; }
  std::array<float, N> atraso{}; // rad: o que falta para a lataria chegar ao rumo do motorista
  Caixa2D caixa(int i) const { const CarSpec &s = carSpec(cop[std::size_t(i)] ? CarType::VIATURA : type[std::size_t(i)]); return {x[std::size_t(i)], z[std::size_t(i)], std::sin(yaw[std::size_t(i)]), std::cos(yaw[std::size_t(i)]), s.halfW, s.halfL}; }
  class Peds *gente = nullptr;
  /** O que está parado na rua e não é do trânsito (carros do jogador estacionados): os motoristas desviam. */
  const Caixa2D *obst = nullptr; int nObst = 0, nPesados = 0; // os `nPesados` primeiros são carros; o resto são objetos caídos, que dá para empurrar
  std::array<float, N> empurra{};             // s em que o motorista, cansado de esperar, empurra devagar o que é leve
  int empurroes = 0;                          // estatística (teste)
  int obstaculos(int i) const { return empurra[std::size_t(i)] > 0 ? nPesados : nObst; }
  std::array<bool, N> fila{};    // esperando o sinal ou gente atravessar, direto ou atrás de quem espera (não é carro preso)
  std::array<bool, N> direto{};  // viatura fora da faixa, indo até o jogador
  std::array<std::int8_t, N> naFrente{}; // o carro da fila logo à frente (−1: nenhum)
  std::array<std::int8_t, N> naFila{}; // quantos carros até quem espera de verdade (corta a roda de carros esperando uns pelos outros)
  std::array<float, N> esperaGente{}, imovel{}, passa{}, insiste{}; std::array<bool, N> vermelho{}; // (insiste: s avançando devagar entre pessoas) · s esperando a mesma pessoa · s sem sair do lugar fora do sinal · parado por causa do sinal
  std::array<std::uint8_t, N> apertou{}; // vezes seguidas no último recurso sem conseguir andar
  std::array<bool, N> barrado{};  // o último passo encostaria em alguém e foi desfeito
  std::array<bool, N> cruzando{}; // dando a vez na esquina sem sinal
  void semente(std::uint32_t s) { rng = s; } // testes
  int recuos = 0, retornos = 0, fantasmas = 0, fantasmasVistos = 0;             // último recurso usado: passou encostando (teste)
  // ---- pedidos da polícia (game/Policia) ----
  int viaturas = 1; bool alerta = false, polVisto = false, chamada = false; /* vai até (polX, polZ) sem perseguir ninguém */ float polX = 0, polZ = 0; // quantas · giroflex ligado e em perseguição · vendo o jogador · para onde vão
  std::array<bool, N> chegou{}; // a viatura está no ponto da rua mais perto de (polX, polZ): os policiais descem ali
  std::array<float, N> pista{};               // m a somar à faixa da direita: 0 ou a faixa da esquerda da rodovia de mão única
  std::array<float, N> cede{};                // m para a direita da faixa: dando passagem (viatura: negativo, pelo meio da rua)
  std::array<float, N> re{}; int res = 0;     // s dando ré depois de ficar presa · quantas vezes (teste)
  float buzinando = 0;                        // s: algum motorista preso atrás do jogador está buzinando perto
  /** Vai passar por (px,pz) em menos de `seg` segundos? (pedestre decidindo se atravessa) */
  bool vemCarro(float px, float pz, float seg) const;
  AjusteTransito &ajuste = NPC_CONFIG.transito;
  /** Velocidade de cruzeiro (m/s) numa pista de `w` m de largura. */
  float cruzeiro(float w) const { return w >= ajuste.viaRodovia ? ajuste.rodovia : w >= ajuste.viaExpressa ? ajuste.expressa : w >= 10 ? 13.f : w >= 8 ? 11.f : 8.5f; }
  /** Há prédio ou morro entre a câmera em (ax,az) e o ponto (bx,bz)? */
  bool escondido(const Physics &phys, const Terrain &ter, float ax, float az, float bx, float bz) const;
  /** Antes de cada passo da física: solta da faixa quem vai ser atingido por um veículo de `b` (ou por outro carro solto). */
  void antesDoPasso(Physics &phys, const Batedor *b, int n, float dt);
  /** Carros soltos agora, para quebrar as coisas da rua (world/Objetos). Devolve quantos pôs em `b`. */
  int batedores(const Physics &phys, Batedor *b, int cabe) const;
  enum Fisica : std::uint8_t { NA_FAIXA, SOLTO, AVARIADO, VOLTANDO };
  static constexpr float LIFT = 0.55f; // m: altura do centro do carro acima do chão
  std::array<Fisica, N> fis{};
  /** Meia-volta em curso (ai/TrafficManobra): 0 = não · 1 = para a frente · -1 = de ré. */
  std::array<std::int8_t, N> manobra{}; std::array<float, N> manYaw{}, manT{}, manParada{}, manPausa{}, manDescansa{}; // s: desde o começo · sem sair do lugar · troca de marcha · relógio em que pode tentar de novo
  void comecarManobra(int i);
  std::array<std::array<float, 4>, N> dano{}; // amassado: frente, trás, esquerda, direita
  float bateuViatura = 0;  // s: o jogador acabou de bater numa viatura (HUD)
  int soltos = 0;          // quantos já foram tirados da faixa a pancada (teste)
  /** Carro em movimento que toca a pessoa em (px,pz)? Devolve o índice ou -1. */
  int atinge(float px, float pz, float raio, float vmin) const;
  /** O ponto está dentro da lataria de um veículo do trânsito? Devolve em `fora` o lado mais perto que não tem parede. */
  bool prende(const Physics &phys, Vector3 p, Vector3 &fora) const;
  int active() const { int n = 0; for (int i = 0; i < N; ++i) n += act[i]; return n; }
  int police() const { int n = 0; for (int i = 0; i < N; ++i) n += act[i] && cop[i]; return n; }
  /** Viatura mais perto do ponto (distância), ou 1e9. */
  float nearestPolice(float x, float z) const;
  /** Missões: põe um carro de roteiro na rua perto de (x,z), indo até o nó `dest` (pelo A*) a `v` m/s, já virado para lá.
   *  `educado`: freia para o jogador (comboio); os outros não param. Quem cuida dele é game/Frota. Devolve o índice ou -1. */
  int spawnAlvo(Physics &phys, RoadGraph &g, const Terrain &ter, float x, float z, int dest, CarType tipo = CarType::ESPORTIVO, int cor = 0, float v = 14.f, bool educado = false);
  /** Corrida por aplicativo: leva o carro i até a rua mais perto de (x,z), dirigindo como os outros (sinal, vez, pedestre). `para`: o ponto da rua onde parar.
   *  Chamar de novo quando a malha muda (o caminho é refeito com as ruas que existem agora). */
  bool guiar(RoadGraph &g, int i, float x, float z, Vector2 &para);
  /** Volta a ser um carro comum do trânsito. */
  void soltar(int i);
  int passageiro = -1; // modelo do jogador (Multidao), para sentá-lo no banco da frente do carro `comJogador`
  int comJogador = -1; // carro em que o jogador vai de passageiro: não freia para ele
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
  static constexpr int MAX_ZONAS = 9, ZONA_EVENTO = 8; // as 8 primeiras são das notícias; a última, dos eventos de rua
  void zona(int k, float x, float z, float raio, float vmax) { if (k >= 0 && k < MAX_ZONAS) { zx[k] = x; zz[k] = z; zr[k] = raio; zv[k] = vmax; } }
  void semZona(int k) { if (k >= 0 && k < MAX_ZONAS) zr[k] = 0; }
  /** Tira o carro i do trânsito (ele vira o carro do jogador). */
  void roubar(Physics &phys, int i) { if (i >= 0 && i < N && act[i]) despawn(phys, i); }
  // ---- componentes (arrays por carro) ----
  std::array<bool, N> act{}, cop{}, alvo{}, freio{}, educado{}; // alvo: carro de missão · freio: a missão manda parar · educado: carro de missão que freia para o jogador
  std::array<bool, N> guiado{}; // alvo que segue o trânsito como todo mundo até `dest`
  std::array<int, N> ruaFim{}; // rua do ponto de parada do guiado, -1 = nenhuma
  std::array<float, N> guiaX{}, guiaZ{}; std::array<Vector2, N> guiaPara{}; // último lugar pedido a guiar() e onde o carro para
  std::array<float, N> vAlvo{}; // m/s do carro de missão
  std::array<int, N> edge{}, dir{}, mesh{}, pathLen{}, pathPos{}, dest{};
  std::array<std::uint8_t, N> enganchado{}; // conferidas seguidas (a cada 16 quadros) dentro de outro carro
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
  std::array<float, N> vCede{};  // m/s de lado: a frente aponta para onde ele desvia
  /** Encaixa na rua mais perto de onde está; a diferença some aos poucos (VOLTANDO). false = sem rua perto. */
  void manobrar(Physics &phys, RoadGraph &g, const Terrain &ter, int i, float dt, float px, float pz);
  std::array<float, N> recuo{}, esperaVez{}; // m que faltam da ré para destrancar a esquina · s parado depois dela, para o outro passar (negativo: s até poder tentar a ré de novo)
  void recuar(Physics &phys, RoadGraph &g, const Terrain &ter, int i, float dt, float px, float pz);
  bool voltarParaFaixa(RoadGraph &g, const Terrain &ter, int i, float dt);
  /** O carro saiu de `antes` e ficou como está: a carroceria entrou (mais) em outro carro, obstáculo ou pessoa? */
  bool encostou(int i, const Caixa2D &antes, bool soGente = false) const;
  bool dentroDeAlguem(int i) const;
  /** Dentro de outro que também passa espremido, no mesmo sentido e à frente de i. */
  bool juntoComOutro(int i) const;
  /** k vai no mesmo sentido e não está encostado em i (fila normal: espera-se por ele, nunca se passa por dentro). */
  bool naMinhaFrente(int i, int k) const;
  /** A rua para onde ele vai, logo depois da esquina, está cheia? (não entra no cruzamento para ficar parado nele) */
  bool saidaCheia(const RoadGraph &g, int i, int proxima, std::uint32_t no) const;
  /** Lugar para onde o carro sairia está livre? (ré e saída da faixa) */
  bool vagaLivre(int i, float px, float pz, float fx, float fz) const;
  /** Esquina sem sinal: alguém que cruza o caminho passa primeiro? */
  bool daAVez(const RoadGraph &g, int i, float falta) const;
  /** Coisas paradas na faixa: quanto sair para o lado (m, direita positiva). false = nada parado; `espera` = a outra mão está ocupada. */
  bool contornar(int i, float largura, float comp, bool forcando, float &lado, bool &espera) const;
  int polE = -1; float polT = 0, polRel = 0; // aresta e ponto dela mais perto do alvo da polícia (refeito a cada 0,4 s)
  void soltarDaFaixa(Physics &phys, int i);
public:
  /** Onda de choque: joga os carros de perto (quem é da missão fica no roteiro). Devolve quantos. */
  int abalar(Physics &phys, Vector3 c, float raio, float forca);
private:
  /** Um quadro de quem está solto ou avariado. true = não roda a IA neste quadro. */
  bool updateSolto(Physics &phys, RoadGraph &g, const Terrain &ter, int i, float dt);
  std::array<float, N> tFis{}, tQuieto{}, tocou{}, desvX{}, desvZ{}, desvY{}; // tocou: m/s com que o jogador bateu (0 = não)
  std::array<Quaternion, N> rotF{};
  std::array<Vector3, N> vAntes{};
  bool spawn(const Physics &phys, const Terrain &ter, int i, RoadGraph &g, float px, float pz, Vector3 camF, bool police, float rmin, float rmax, bool aVista = false);
  std::array<float, N> aperto{}, apertoAlvo{}; // m que a parede invade a faixa: anda mais perto do eixo
  void medirAperto(const Physics &phys, const RoadGraph &g, const Terrain &ter, int i);
  void pose(int i, const RoadGraph &g, const Terrain &ter, float dt, bool snap = false);
  void desenharCarro(int i, const Material &mat, int detalhe /* ModelosCarro::Detalhe */, bool rodas, bool giroflex, bool flash) const;
  void despawn(Physics &phys, int i);
  int nextEdge(const RoadGraph &g, int i, float px, float pz) const;
public:
  /** Tipo de carro de quem nasce agora, pela frota da região (frotaAqui). */ CarType sortearTipo();
private:
  bool visivel(int i, const Camera3D &cam, float &d2) const; // carro dentro do cone da câmera
  Matrix matriz(int i) const;
  ModelosCarro::Pose poseDesenho(int i) const;
  void vestir(Physics &phys, int i);  // caixa de colisão do tamanho do modelo
  /** Leva o corpo do carro até x, y, z, yaw e pitch neste quadro, sem dar à física uma velocidade que o carro não tem. */
  void levar(Physics &phys, int i, float dt);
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
