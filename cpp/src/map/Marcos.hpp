#pragma once
#include "map/Cenario.hpp"
#include "map/Triangulate.hpp"
#include <cstdint>
#include <vector>
/**
 * MARCOS DE JUNDIAÍ: construções e paisagens que não são prédio e que dão a cara da cidade. A forma e o lugar vêm do
 * mapa em tempo de execução (contorno do objeto, ponto do Guia); aqui só há a maneira de erguer.
 */
namespace Marcos {
/** Ponte Torta: arco de tijolo aparente sobre o próprio contorno do mapa (torto como ele é). `chao` = pé da ponte.
 *  Junta a colisão em cv/ci: dá para passar por baixo do arco e não pelos encontros. */
void ponteTorta(Cenario::Dupla d, std::vector<float> &cv, std::vector<std::uint32_t> &ci, const std::vector<Tri::P> &contorno, float chao);
/** Uma fileira de parreira em espaldeira de a até b (pés no chão): mourões, arames, folhas e cachos. */
void fileiraDeUva(Cenario::Dupla d, Vector3 a, Vector3 b, std::uint32_t semente);
}
