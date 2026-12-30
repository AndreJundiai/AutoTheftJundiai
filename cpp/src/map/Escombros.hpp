#pragma once
#include "render/MeshData.hpp"
#include "map/Triangulate.hpp"
#include <cstdint>
#include <vector>
/** ESCOMBROS de um prédio que caiu: tocos de parede, laje quebrada e entulho dentro do contorno, com colisão. Sempre igual para a mesma semente. */
namespace Escombros {
/** `pts`: contorno (paredes para fora em sentido horário) com y no chão. `cv`/`ci`: colisão do bloco. */
void montar(MeshData &M, std::vector<float> &cv, std::vector<std::uint32_t> &ci, const std::vector<Vector3> &pts, const std::vector<Tri::P> &poly, float altura, int andares, Color parede, std::uint64_t semente);
/** Um ponto de dentro do contorno (o centro, ou o meio do maior triângulo se o centro cai fora). */
Vector2 pontoDentro(const std::vector<Tri::P> &poly);
bool dentro(const std::vector<Tri::P> &poly, float x, float z);
}
