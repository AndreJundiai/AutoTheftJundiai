#pragma once
#include "raylib.h"
#include <cstdint>
#include <vector>
/**
 * PINTOR: rasterizador por software (RGBA 8 bits) para desenhar os ladrilhos do mapa da tela de partida numa
 * thread de fundo — a thread principal só envia a imagem pronta para a GPU. Duas primitivas, com borda suave:
 *  - polígono com furos (regra par-ímpar), 4 sub-linhas por linha de pixel e cobertura horizontal exata;
 *  - polilinha grossa com pontas e juntas redondas (cobertura = distância ao segmento; o máximo por polilinha,
 *    então as juntas não escurecem).
 * Os buffers de trabalho são do próprio pintor (reaproveitados entre ladrilhos).
 */
class Pintor {
public:
  explicit Pintor(int lado);
  int lado() const { return n; }
  void limpar(Color c);
  /** Polígono: `xy` = pontos (x, y em pixels) de todos os anéis; `inicio` = índice (em pontos) onde cada anel começa. */
  void poligono(const float *xy, const int *inicio, int nAneis, int nPontos, Color c);
  /** Polilinha de `nPts` pontos (x, y em pixels) com largura `w` pixels. */
  void linha(const float *xy, int nPts, float w, Color c);
  /** Pixels RGBA (lado × lado × 4). */
  const std::uint8_t *dados() const { return px.data(); }

private:
  void misturar(int i, Color c, float a);
  int n;
  std::vector<std::uint8_t> px;
  std::vector<float> cob;  // cobertura (uma linha no polígono; o quadro inteiro na polilinha)
  struct Aresta { float x0, y0, x1, y1; };
  std::vector<Aresta> arestas;
  std::vector<float> xs;
};
