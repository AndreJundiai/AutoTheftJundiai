#pragma once
#include "game/Ambientes.hpp"
#include "raylib.h"
#include <array>
#include <string>
#include <vector>
class Streamer; class RoadGraph; class PlacesIndex; class Guia;
/**
 * COLEÇÃO: 50 cachos de uva dourados espalhados por pontos conhecidos de Jundiaí. Pega-se a pé, encostando.
 * A lista de lugares e os prêmios ficam em data/economia.json ("colecao"); a posição sai do mapa carregado (calçada ou beira de caminho perto do lugar), nunca escrita aqui.
 * A ordem dos lugares é a do jogo salvo: lugar novo entra no fim. Nada aloca com o jogo rodando.
 */
class Colecao {
public:
  static constexpr int N = 50; static constexpr float PEGA = 1.3f, PERTO = 260.f, LONGE = 420.f;
  struct Local { int guia = -1, primeiro = 0, quantos = 0; std::string id; };
  bool carregar(const std::string &economia, const Guia &g); void criar(const Shader &mundo); void descarregar();
  /** Acha o chão dos cachos perto (um por quadro) e entrega o que o jogador encostou. Devolve o índice pego ou -1. */
  int update(float dt, Vivo &v, const Streamer &mapa, const RoadGraph &ruas, const PlacesIndex &onde, bool livre);
  void desenhar(Vector3 cam) const;
  bool tem(int i) const { return pego[std::size_t(i)]; } int total() const { int n = 0; for (const bool p : pego) n += p; return n; } int faltam(const Local &l) const { int n = 0; for (int k = 0; k < l.quantos; ++k) n += !pego[std::size_t(l.primeiro + k)]; return n; }
  /** Posição do cacho, se já achada. */ bool lugar(int i, Vector3 &p) const { p = pos[std::size_t(i)]; return ok[std::size_t(i)]; }
  std::string salvo() const; void abrir(const std::string &s);
  std::vector<Local> locais; float premio = 15, premioFinal = 1500;
private:
  std::array<bool, N> pego{}, ok{}; std::array<Vector3, N> pos{}; std::array<std::uint8_t, N> tent{}; std::array<int, N> dono{}; int vez = 0; float t = 0; Material mat{}; Mesh cacho{};
};
