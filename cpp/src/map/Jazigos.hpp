#pragma once
#include "map/Triangulate.hpp"
#include "render/MeshData.hpp"
#include <cstdint>
#include <functional>
#include <vector>
/** Quadra reservada num cemitério do mapa para os sepultamentos do jogo (game/Cemiterio): COLUNAS × linhas de covas. */
struct CampoSanto {
  static constexpr int COLUNAS = 8, LINHAS = 5; static constexpr float LADO = 2.6f, FUNDO = 4.2f; // m entre uma cova e a do lado, e entre as fileiras
  float x = 0, z = 0, yaw = 0; int linhas = LINHAS; // centro da quadra e para onde as lápides olham
  /** Pé da lápide da cova `i`. */
  void cova(int i, float &px, float &pz) const;
};
/**
 * JAZIGOS: túmulos simples em fileiras dentro da área de um cemitério do mapa, com ruas de passagem, e a quadra livre no meio. Sem nomes nem fotos
 * nas lápides (o cemitério é real, os sepultados não). Tudo sai do contorno que veio do mapa.
 */
namespace Jazigos {
/** `livre(x, z)`: não é prédio nem rua. `chao`: altura do relevo. Devolve false se não couber nenhuma quadra (os túmulos podem ter sido postos). */
bool montar(const std::vector<Tri::P> &poly, const std::function<bool(float, float)> &livre, const std::function<float(float, float)> &chao, MeshData &M, std::vector<float> &cv, std::vector<std::uint32_t> &ci, CampoSanto &campo);
}
