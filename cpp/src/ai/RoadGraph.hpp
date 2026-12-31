#pragma once
#include "map/ChunkBuilder.hpp"
#include <cstdint>
#include <vector>

/**
 * Malha viária das ruas REAIS carregadas (trechos de RoadPiece dos blocos do mapa): nós nas pontas dos trechos
 * (pontas iguais = mesmo nó, então os cruzamentos se ligam sozinhos) e arestas com a largura da via.
 * Refeita só quando um bloco entra/sai (quadro de carregamento). Consultas e A* usam buffers PRÉ-ALOCADOS no
 * rebuild: no laço do jogo nada aloca.
 */
class Terrain;
class RoadGraph {
public:
  struct Node { float x, z; std::uint32_t first, count; }; // arestas em adj[first .. first+count)
  struct Edge { std::uint32_t a, b; float len, w, piso; bool unica = false; }; // unica: mão única, de a para b · piso: altura do asfalto desenhado acima do relevo
  std::vector<Node> nodes;
  std::vector<Edge> edges;
  std::vector<std::uint8_t> beco; // por aresta: faz parte de uma rua sem saída (até BECO m do fundo)
  static constexpr float BECO = 260.f, CONTRAMAO = 8.f;
  std::vector<std::uint32_t> adj; // índices de aresta por nó

  /** Reconstrói a partir de trechos (pode alocar: chamar só em quadro de carregamento). */
  void build(const std::vector<const std::vector<RoadPiece> *> &pieces);
  bool empty() const { return edges.empty(); }
  /** Aresta mais perto de (x,z) e o ponto nela (t em metros desde o nó a). -1 se vazio. */
  int nearestEdge(float x, float z, float &t, float maxDist = 1e9f) const;
  static constexpr float PISO_RUA = 0.15f; // m: asfalto desenhado acima do relevo quando não se sabe a rua (ChunkBuilder: 0,10 a 0,23 conforme a rua)
  /** `elevacao` devolveu leito de rua? (terreno = 0; calçada = 0,26) */
  static constexpr bool leito(float elev) { return elev > 0.05f && elev < 0.25f; }
  /** Quanto o piso desenhado fica acima do relevo em (x,z): calçada (com meio-fio), leito da rua ou terreno (0). */
  float elevacao(float x, float z) const;
  /** Como `elevacao`, mas exata para rodas: o asfalto é desenhado em placas retas de até 8 m (ChunkBuilder) e o relevo por baixo é ondulado. */
  float elevacaoRodas(const Terrain &ter, float x, float z) const;
  /** Ponto na CALÇADA mais perto de (x,z), longe das esquinas, e o rumo de quem olha para a rua. false = sem rua perto. */
  bool naCalcada(float x, float z, float maxDist, float &ox, float &oz, float &rumo) const;
  /** Beira do caminho mais perto de (x,z), de qualquer largura (trilha, viela): onde se espera quando não há calçada. false = nada perto. */
  bool naBeira(float x, float z, float maxDist, float &ox, float &oz, float &rumo) const;
  /** Nó mais perto (grade espacial). */
  int nearestNode(float x, float z) const;
  /**
   * A* de `from` até `to` (nós), no máximo `maxIt` iterações. Escreve o caminho (nós) em `out` (capacidade fixa,
   * do fim para o começo) e devolve o tamanho; 0 se não achou. Sem alocação.
   * `carro`: respeita a mão única (na contramão só se não houver outro jeito: o trecho conta CONTRAMAO vezes).
   */
  int astar(int from, int to, int *out, int outCap, int maxIt = 6000, bool carro = false);
  std::uint32_t version = 0; // muda a cada rebuild (quem guarda índices sabe que precisa reencaixar)
private:
  // grade espacial: células de 50 m → lista de nós
  static constexpr float CELL = 50.f;
  int gx0 = 0, gz0 = 0, gw = 0, gh = 0;
  std::vector<std::uint32_t> cellStart, cellNodes;
  // buffers do A* (do tamanho de nodes, alocados no build)
  std::vector<float> gScore;
  std::vector<int> cameFrom;
  std::vector<std::uint32_t> stamp;
  struct Aberto { float f; std::uint32_t no; }; // prioridade guardada na entrada: mudar o custo é só pôr outra entrada
  std::vector<Aberto> heap;                     // capacidade p/ toda aresta nos dois sentidos + a partida (nunca aloca no A*)
  // ponta → nó durante o build: tabela de endereçamento aberto, reaproveitada entre builds
  struct Casa { std::uint64_t chave; std::uint32_t no; };
  std::vector<Casa> tabela;
  std::uint32_t curStamp = 1;
};
