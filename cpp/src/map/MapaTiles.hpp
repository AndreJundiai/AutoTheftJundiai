#pragma once
#include "map/PMTiles.hpp"
#include "map/MVT.hpp"
#include "raylib.h"
#include <atomic>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
/**
 * LADRILHOS DO MAPA DA TELA DE PARTIDA (ui/MapaInicio): desenha, numa thread de fundo, ladrilhos Web Mercator
 * (nível L, x, y) com os MESMOS dados do jogo — Overture Maps: ruas (transportation), água e parques (base) e
 * prédios (buildings), lidos dos mesmos PMTiles e do mesmo cache em disco do mapa 3D. O desenho é por software
 * (render/Pintor), então a thread principal só copia a imagem pronta para uma textura já criada.
 * A thread principal diz quais ladrilhos quer (desejar) e recolhe os prontos (pegar), sem esperar.
 */
namespace MapaEstilo {
enum Cat : std::uint8_t { PEDESTRE, TRILHO, RUA, AVENIDA, PRINCIPAL, RODOVIA, PARQUE, MATA, NENHUMA = 255 };
}
/** Estilo do mapa (cpp/data/mapa.json): cores, larguras e classes do Overture → categoria. */
struct EstiloMapa {
  Color fundo{242, 239, 233, 255}, parque{198, 232, 194, 255}, mata{185, 220, 176, 255}, agua{162, 203, 246, 255}, aguaBorda{138, 184, 234, 255};
  Color predio{226, 221, 213, 255}, predioBorda{211, 204, 193, 255};
  Color fill[6]{}, borda[6]{}; // por categoria de via (PEDESTRE..RODOVIA)
  float largura[6]{1.6f, 1.6f, 5.f, 7.f, 8.f, 9.5f}, bordaLarg = 1.1f;
  Color textoRua{95, 99, 104, 255}, pino{234, 67, 53, 255}, azul{26, 115, 232, 255};
  float zoomMin = 11, zoomMax = 18, zoomInicial = 15.5f;
  double oeste = -47.05, sul = -23.33, leste = -46.8, norte = -23.07;
  std::string geocodificar, sufixoBusca = ", Jundiaí, SP";
  float raioEndereco = 60.f;
  std::unordered_map<std::string, std::uint8_t> classe; // "primary" → PRINCIPAL ...
  bool carregar(const std::string &arquivo);
  std::uint8_t categoria(const char *cls) const;
};

/** Web Mercator normalizado (0..1 no mundo inteiro; y para baixo). */
namespace Merc {
double x(double lon);
double y(double lat);
double lon(double mx);
double lat(double my);
}

class MapaTiles {
public:
  static constexpr int LADO = 512;     // pixels de cada ladrilho desenhado (256 pontos de tela × 2, nítido no celular)
  static constexpr int MAX_ROTULOS = 48;
  struct Chave { int L, x, y; bool operator==(const Chave &o) const { return L == o.L && x == o.x && y == o.y; } };
  /** Nome de rua para escrever por cima do ladrilho (coordenadas em pixels do ladrilho). */
  struct Rotulo { char nome[56]; float x, y, ang, comp; std::uint8_t cat; };
  struct Pronto {
    Chave k{};
    std::vector<std::uint8_t> rgba;
    Rotulo rot[MAX_ROTULOS]; int nRot = 0;
  };
  explicit MapaTiles(const EstiloMapa &e);
  ~MapaTiles();
  void iniciar();
  void parar();
  /** Manda a thread parar e volta na hora; `parou()` diz quando acabou (aí `parar()` não espera). No Safari, um download da thread só termina
   *  com a página livre: esperar por ela na thread principal trava o jogo para sempre. */
  void mandarParar() { fim = true; }
  bool parou() const { return acabou; }
  /** Lista dos ladrilhos que faltam, em ordem de prioridade (substitui a anterior). */
  void desejar(const Chave *ks, int n);
  /** Um ladrilho pronto (move para `out`); false se nenhum. */
  bool pegar(Pronto &out);

private:
  using TileP = std::shared_ptr<MVT::Tile>;
  TileP fonte(PMTiles &pm, int tema, int z, int x, int y);
  void laco();
  void desenhar(const Chave &k, Pronto &out);
  const EstiloMapa &est;
  PMTiles pmTrans, pmBase, pmBuild;
  std::map<std::uint64_t, TileP> cacheFonte; std::deque<std::uint64_t> ordemFonte;
  std::mutex m;
  std::vector<Chave> quero;
  std::deque<Pronto> prontos;
  Chave fazendo{-1, 0, 0};
  std::thread th;
  std::atomic<bool> fim{false}, acabou{true};
};
