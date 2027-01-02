#pragma once
#include <atomic>
#include "map/Sitios.hpp"
#include "render/Horizonte.hpp"
#include "map/Fachada.hpp"
#include "map/MVT.hpp"
#include "map/Nomes.hpp"
#include "map/PMTiles.hpp"
#include "map/Projection.hpp"
#include "map/Jazigos.hpp"
#include "map/Ruinas.hpp"
#include "map/Terrain.hpp"
#include "map/Mobiliario.hpp"
#include "render/MeshData.hpp"
#include "world/Emporio.hpp"
#include "world/Interiores.hpp"
#include "world/Parques.hpp"
#include "world/GaragemShopping.hpp"
#include "world/PatioShopping.hpp"
#include "world/PlantaShopping.hpp"
#include <array>
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Collision/Shape/Shape.h>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>

/** Trecho de rua de carro (malha viária do trânsito e posição dos carros). */
struct RoadPiece { float ax, az, bx, bz, w; int nome = -1; float piso = 0.15f; bool unica = false; }; // unica: mão única, no sentido a → b (vem do mapa) · piso: m do asfalto desenhado acima do relevo · nome: índice em ChunkData::nomesRuas
/** Lugar com nome do mapa (Overture places): Guia, táxi, NPCs e missões. `lugar` = índice no Guia ou -1. */
struct PlaceInfo { float x, z; int lugar; std::string nome, categoria; bool interior = false; std::string real; bool naPorta = false; }; // naPorta: placa do Guia levada para a porta do prédio aberto; // nome: o da placa (fictício, map/Nomes); real: o do mapa, sem acento, só para saber o que é o lugar · interior: o prédio dele é explorável (world/Interiores)
class Guia;
/** Nome de uma loja na fachada (render/Letreiros desenha os mais perto): centro, normal da parede e meia largura. */
struct LetreiroInfo { float x = 0, y = 0, z = 0, nx = 0, nz = 0, meia = 1; std::uint8_t cor = 0; bool placa = true; char nome[34]{}; float alto = 0.46f; /* m da letra: acima de 1, é letreiro de shopping e se lê de longe */ };
/** Peça da rua que pode ser arrancada (world/Objetos): onde está e que índices ocupa nas malhas do bloco (perto e longe, até 2 pedaços cada). */
struct Solto {
  float x, y, z, fx, fz; std::uint8_t peca; bool arrancado = false; float alto = 0; // alto: m acima do piso (caixa em cima de outra)
  std::uint32_t v0[2]{}, v1[2]{}; // vértices em props e propsLonge (só na montagem)
  struct Faixa { int peca = -1; std::uint32_t ini = 0, n = 0; } faixa[4];
};
/** Entrada principal de um shopping (map/Shopping): `yaw` aponta para a rua. */
struct ShoppingInfo { float x, y, z, yaw; int qual; float larg, topo; std::shared_ptr<const Planta> planta; Moldura f; std::shared_ptr<const Patio> patio{}; }; // planta: o que há dentro, já no lugar (nula = só a fachada); f: a moldura dela
/** Ponto de ônibus: gente espera nele (ai/VidaRua). */
struct PontoOnibus { float x, z, yaw; bool banco = false; }; // banco: só um banco de rua (até duas pessoas sentadas)

/** Tipo de um pedaço de malha do bloco (ordem de desenho: chão, depois prédios, depois árvores/postes). */
namespace Peca { constexpr std::uint8_t SOLO = 0, PREDIOS = 1, PROPS = 2, INTERIOR = 3, PROPS_LONGE = 4, RAMOS = 5, TIPOS = 6; } // INTERIOR: um por prédio aberto, só de perto; PROPS_LONGE: as mesmas árvores e postes com ~1/4 dos triângulos (a célula desenha uma versão OU a outra)
/**
 * Pedaço de malha de UMA célula do bloco (grade CELULAS×CELULAS de 200 m), montado na thread de carregamento:
 * a caixa (AABB) serve para o recorte pela câmera, pela névoa e pela sombra — só se desenha o que aparece.
 */
struct PecaMalha { std::uint8_t tipo = Peca::SOLO; BoundingBox caixa{}; MeshData malha; BoundingBox celula{}; }; // celula: quadrado da grade; perto/longe trocam por ele (igual nas duas versões)

/**
 * Tudo de um bloco de mapa (quadrado de SIZE metros), montado numa THREAD DE CARREGAMENTO:
 * malhas na memória (com a luz do sol já nas cores) e formas de colisão do Jolt. A thread principal
 * só envia as malhas à GPU e cria os corpos (barato) — ver map/Streamer.
 */
/** O que um shopping aberto tira do mapa em volta: o bloco ao lado usa os mesmos cortes. */
struct CorteDeBloco { std::vector<Terrain::Plato> platos; std::vector<Vector3> vazios; std::vector<Vector4> entradas; };
struct ChunkData {
  static constexpr float SIZE = 800.f;
  static constexpr int GRID = 128; // amostras do terreno por lado (malha e colisão iguais)
  static constexpr int CELULAS = 4; // células de desenho por lado (4×4 de 200 m): recorte fino sem muitos desenhos
  static constexpr int CELULAS_PROPS = 8; // árvores, postes e detalhes: células de 100 m (a versão de perto é ~15× mais pesada)
  static constexpr int MAX_VERTS = 65535; // vértices por pedaço (múltiplo de 3; cabe no índice de 16 bits de MeshData::indexar)
  int cx = 0, cz = 0; bool soPlano = false; std::shared_ptr<const CorteDeBloco> cortes; // soPlano: só ruas e prédios, para saber os cortes
 
  float x0 = 0, z0 = 0;
  MeshData terrain, roads, areas, buildings;
  MeshData ramos; // folhas recortadas das árvores de perto (render/Ramos)
  MeshData relevo; // relevo das fachadas (map/Fachada): vira pedaços PROPS logo depois dos prédios, para não somar no pico de memória
  MeshData props, propsLonge; // árvores e postes (geometria mesclada): versão de perto e versão simples de longe
  // malhas acima já divididas por célula (ChunkBuilder::build as esvazia depois): é isso que vai para a GPU
  std::vector<PecaMalha> pecas;
  std::uint32_t mundo = 1; // com que semente foi montado (map/Semente)
  float msMontagem = 0; // tempo da montagem na thread (log)
  std::vector<PlaceInfo> places;
  std::vector<LetreiroInfo> letreiros;
  std::vector<std::vector<Vector2>> lagos; // contorno dos lagos que tocam o bloco (sem piscina nem fonte): beira de pescar
  std::vector<Vector3> troncos;         // árvores e postes: x, raio (m), z (a câmera das conversas desvia)
  std::vector<Vector3> arvoresMata;     // árvores da serra (x, raio, z): fora de `troncos` porque são milhares e nenhuma calçada passa por elas
  std::vector<Vector4> barreiras;       // paredes, bancos, muros e abrigos em cima das calçadas: segmento x,z → x,z na altura da cintura (ai/NavCalcadas desvia)
  std::vector<std::array<float, 6>> macicos; // chão dos prédios que tocam uma calçada, em triângulos (x,z)×3: ninguém nasce nem anda ali
  std::vector<Horizonte::Parede> paredes; // paredes compridas e altas: tapam o que está atrás (render/Horizonte)
  std::vector<Solto> soltos;            // placas, lixeiras, bancos...: o que um carro arranca
  std::vector<Vector3> luzes;           // lâmpadas dos postes (render/Luzes acende as mais perto)
  std::vector<PontoOnibus> pontosOnibus;
  std::vector<ShoppingInfo> shoppings;
  std::vector<ParqueInfo> parques;      // parques vivos do bloco (pista, bancos, praça)
  std::vector<InteriorInfo> interiores; // prédios abertos do bloco (pontos de jogo; a malha vai em `pecas`)
  JPH::RefConst<JPH::Shape> groundShape, buildShape;
  std::vector<RoadPiece> roadPieces;
  std::vector<RoadPiece> terras; // estradas de terra (sem trânsito de carro: game/VidaRoca anda nelas)
  std::vector<SitioInfo> sitios; // sítios na beira delas
  std::vector<std::string> nomesRuas;
  static constexpr int MATA = 64;       // lado da grade da mata (12,5 m por quadradinho)
  enum : std::uint8_t { SEM_MATA, FLORESTA, LAJEDO };
  std::vector<Vector3> casas;           // candidatas a casa do jogador (x, distância, z); `casasFeitas`: 1 = casa, 2 = e a garagem
  int casasFeitas = 0;
  std::vector<std::uint8_t> mata;       // só nos blocos da serra (acima de 820 m): o que cobre cada quadradinho; vazio = nada
  std::vector<PredioAlvo> alvos; std::vector<Vector2> contornos; // prédios do bloco e os contornos deles, em sequência (queda de aeronave)
  std::vector<CampoSanto> campos; // quadras livres dos cemitérios deste bloco
  std::vector<Vector2> ruinas; std::uint32_t versaoRuinas = 0;     // prédios caídos deste bloco quando ele foi montado (map/Ruinas)
  int nBuildings = 0, nRoads = 0, nPostos = 0;
  bool ok = false;
};

/** Monta blocos a partir do Overture (prédios, ruas, parques/água) e do relevo. Seguro para várias threads. */
class CityGenerator;
class ChunkBuilder {
public:
  ChunkBuilder(const Projection &p, Terrain &t);
  /** Testes sem foto: monta chão, colisão, calçadas e lugares, mas não as malhas de desenho. O jogo nunca liga. */
  static inline bool semMalhas = false;
  void setGuia(const Guia *g) { guia = g; }
  /** Nomes fictícios das placas (só leitura depois de carregado). */
  void setNomes(const Nomes *n) { nomes = n; }
  /** Tipos de interior (só leitura depois de carregado): prédios de lugares perto do Empório viram exploráveis. */
  void setInteriores(const CatalogoInteriores *c) { interiores = c; }
  /** Shoppings que abrem por dentro (só leitura depois de carregado). */
  void setShoppings(const DadosShopping *d) { shoppings = d; }
  /** Parques vivos (só leitura depois de carregado): áreas verdes grandes perto do Empório ganham pista, bancos e gente. */
  void setParques(const CatalogoParques *c) { parques = c; }
  /** Cidade da viagem (viagem/CityGenerator): os blocos dentro da região dela vêm do gerador, não do mapa real. Nulo desliga. */
  void setCidade(const CityGenerator *c) { cidade.store(c); }
  /** Número do mundo (map/Semente) dos blocos montados daqui em diante. */
  void setMundo(std::uint32_t n) { mundo = n; }
  std::uint32_t numeroMundo() const { return mundo; }
  Ruinas ruinas; // prédios derrubados (escritos pelo jogo, lidos na montagem)
  bool build(ChunkData &c);
  /** Acha o lugar do Empório da Resenha pelas ruas em volta de (sx,sz) (baixa o tile de ruas se preciso), nivela o relevo
   *  dali e passa a tirar os prédios genéricos da área. Chamar UMA vez, antes dos blocos de perto (bloqueia: thread). */
  DomPose acharDom(float sx, float sz);
  /** Terreno da pedreira fictícia: campo vazio e quase plano, dentro de um bloco só, longe de casa, rua, água, parque e serra, com uma rua por
   *  perto. Anda do ponto inicial para fora, bloco a bloco, e fica com o primeiro que serve. Thread de fundo. */
  bool acharPedreira(Cava &c);
  /** Camadas de `prebaixar`: 0 relevo, 1 lugares, 2 prédios, 3 ruas, 4 áreas (uma tarefa por camada). */
  static constexpr int CAMADAS = 5;
  /** Só BAIXA (para o cache em disco) os tiles de uma camada que cobrem o retângulo — enquanto o acharDom roda,
   *  os blocos de perto já vão chegando da rede. Thread de carregamento. */
  void prebaixar(float x0, float z0, float x1, float z1, int camada);
private:
  std::atomic<std::uint32_t> mundo{1};
  /** Chama fn(tx, ty) para cada tile do zoom z que cobre o retângulo (metros locais). */
  template <class F> void paraCadaTile(float x0, float z0, float x1, float z1, int z, F &&fn) const {
    double lonA, latA, lonB, latB;
    proj.toLonLat(x0, z1, lonA, latA); proj.toLonLat(x1, z0, lonB, latB); // canto sudoeste e nordeste
    const int tx0 = int(TileMath::lon2x(lonA, z)), tx1 = int(TileMath::lon2x(lonB, z));
    const int ty0 = int(TileMath::lat2y(latB, z)), ty1 = int(TileMath::lat2y(latA, z));
    for (int tx = tx0; tx <= tx1; ++tx) for (int ty = ty0; ty <= ty1; ++ty) fn(tx, ty);
  }
  using TileP = std::shared_ptr<const MVT::Tile>;
  TileP tile(PMTiles &pm, const std::string &key, int z, int x, int y);
  struct Obra; // dados temporários da montagem de um bloco (contornos de prédio, calçadas e árvores a pôr)
  struct Vizinhos; // prédios em volta de um lugar que vai abrir
  /** Casa e garagem do jogador: casas comuns perto do Empório, de frente para a rua (candidatas em ordem de distância). */
  void candidatasCasa(ChunkData &c, const MVT::Layer &L, int z, int tx, int ty);
  /** Terminais de ônibus: o mapa só tem o nome e o ponto; a plataforma coberta vai no vão livre mais perto. */
  void terminais(ChunkData &c, Obra &o, const std::function<bool(float, float, float)> &naPista);
  /** Parreirais em volta das vinícolas e adegas do mapa, onde há terreno livre (map/Marcos). */
  void vinhedos(ChunkData &c, Obra &o);
  /** Sítios na beira das estradas de terra, onde há terreno livre (map/Sitios). */
  void sitios(ChunkData &c, Obra &o);
  /** Mata, lajedos e córregos da serra (world/Serra cuida do horizonte): polígonos de cobertura do Overture. */
  void lerMata(ChunkData &c);
  void buildCorregos(ChunkData &c, const MVT::Layer &L, int z, int tx, int ty);
  /** Lê os lagos do mapa em volta do retângulo (uma vez por ladrilho) e nivela o relevo deles. Antes de qualquer altura do bloco. */
  void lerLagos(float x0, float z0, float x1, float z1); std::mutex lagosM; std::set<std::int64_t> lagosLidos;
  void buildTerrain(ChunkData &c, Obra &o);
  void cortesDoVizinho(ChunkData &c, Obra &o); std::mutex cortesM; std::vector<std::pair<std::array<int, 2>, std::shared_ptr<const CorteDeBloco>>> cortes;
  void patioDoShopping(ChunkData &c, Obra &o);  void instalarPatio(ChunkData &c, Obra &o, Patio &p, int qual, MeshData &dentro); // estacionamento na frente do shopping que abre
  void calcadaEstreita(ChunkData &c, const Obra &o, std::size_t trecho, int lado, float t0, float t1);
  void buildSidewalksAndTrees(ChunkData &c, Obra &o);
  void buildBuildings(ChunkData &c, const MVT::Layer &L, int z, int tx, int ty, Obra &o);
  void buildRoads(ChunkData &c, const MVT::Layer &L, int z, int tx, int ty, Obra &o);
  void limparAerodromo(const ChunkData &c, const MVT::Layer &L, int z, int tx, int ty, Obra &o);
  void buildAreas(ChunkData &c, const MVT::Layer &L, int z, int tx, int ty, bool water, Obra &o);
  /** Toldo, letreiro e rampa da porta de um prédio explorável (malha dos prédios + colisão). */
  void fachadaAberta(MeshData &M, Obra &o, const TipoInterior &t, Vector3 a, Vector3 b, float portaU, float chaoY, float top, float ateRua, InteriorInfo &info,
                     const std::vector<Vector3> &pts, const Vizinhos &viz);
  struct PredioBox { float x0, z0, x1, z1; };
  void letreiros(ChunkData &c, const PredioBox &bp, const std::vector<Vector3> &pts, const std::vector<Fachada::Trecho> &trechos, int portaAresta, float portaU, float chaoY);
  struct Vao { int aresta; float u, topo; }; // porta de um lugar explorável: aresta do contorno (-1 = nenhuma), onde nela e até que altura
  void detalhes(ChunkData &c, MeshData &M, const std::vector<Vector3> &pts, const std::vector<Fachada::Trecho> &trechos, bool morada, bool telhado, int floors, float gmin, float top, Color wall, std::uint64_t seed, Vector3 centro, float area, Vao porta);
  void urbanizar(ChunkData &c, const Obra &o);
  /** Põe uma peça que pode ser arrancada (ou, sem fixação, uma comum). */
  void colocarSolto(ChunkData &c, Mobiliario::Peca p, float x, float y, float z, float fx, float fz, bool longe, float alto = 0);
  void mobiliar(ChunkData &c, Obra &o, Mobiliario::Peca p, float x, float y, float z, float fx, float fz);
  void mobiliarNaPista(ChunkData &c, Obra &o, std::size_t trecho, const std::function<bool(float, float, float)> &naPista);
  void posto(ChunkData &c, Obra &o, const std::vector<Vector3> &pts, bool comTotem);
  void coberturas(ChunkData &c, const MVT::Layer &L, const MVT::Feature &f, int z, int tx, int ty, Obra &o);
  static void solido(Obra &o, float x, float y, float z, float ex, float ez, float hw, float hl, float h);
  void buildPlaces(ChunkData &c, const MVT::Layer &L, int z, int tx, int ty);
  void toLocal(const MVT::Ring &r, std::uint32_t extent, int z, int tx, int ty, std::vector<Vector3> &out) const;
  const Projection &proj;
  Terrain &ter;
  PMTiles pmBuild, pmTrans, pmBase, pmPlaces;
  const Guia *guia = nullptr;
  const Nomes *nomes = nullptr;
  const DadosShopping *shoppings = nullptr;
  const CatalogoInteriores *interiores = nullptr;
  const CatalogoParques *parques = nullptr;
  std::map<std::string, TileP> cache; // tiles decodificados (os blocos vizinhos usam os mesmos)
  std::vector<std::string> cacheOrder;
  std::mutex cacheM;
  std::atomic<const CityGenerator *> cidade{nullptr};
  const CityGenerator *daCidade(const ChunkData &c) const; // o gerador, se o bloco é dele
  void margemDaAgua(ChunkData &c, const CityGenerator &g, Obra &o);
  float cxJ = 0, czJ = 0; // Centro de Jundiaí (altura dos prédios)
  DomPose dom;            // área do Empório da Resenha (sem prédios genéricos, árvores nem postes)
};
