#pragma once
#include <cstdint>
#include <string>
#include <vector>
/**
 * Decodificador de Mapbox Vector Tile (protobuf, especificação v2) escrito à mão, sem biblioteca externa.
 * Usado nas threads de carregamento: lê as camadas do Overture ("building", "segment", "place", "land_use", "water").
 */
namespace MVT {
struct Value { enum Kind : std::uint8_t { STR, NUM, BOOL, NONE } kind = NONE; std::string s; double d = 0; bool b = false; };
struct Feature { std::uint64_t id = 0; int type = 0; std::vector<std::uint32_t> tags, geom; }; // type: 1 ponto, 2 linha, 3 polígono
struct Point { int x, y; };
using Ring = std::vector<Point>;
struct Layer {
  std::string name; std::uint32_t extent = 4096;
  std::vector<std::string> keys; std::vector<Value> values; std::vector<Feature> features;
  /** Propriedade `key` da feature (nullptr se não tiver). */
  const Value *prop(const Feature &f, const char *key) const;
};
struct Tile { std::vector<Layer> layers; const Layer *layer(const char *name) const; };

bool decode(const std::vector<std::uint8_t> &data, Tile &out);
/** Geometria em coordenadas do tile (0..extent, y para baixo). Linhas: cada parte é um anel aberto. */
void geometry(const Feature &f, std::vector<Ring> &out);
/** Área com sinal (fórmula do agrimensor): > 0 = anel externo de polígono (no sistema do tile). */
double ringArea(const Ring &r);
}
