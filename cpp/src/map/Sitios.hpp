#pragma once
#include "map/Cenario.hpp"
#include <cstdint>
#include <functional>
class Terrain;
/**
 * SÍTIOS das estradas de terra: casa de varanda, cerca de arame, porteira aberta, caminho de terra, horta, galinheiro, caixa-d'água e cocho.
 * O lugar sai da estrada do mapa em tempo de execução (ChunkBuilder::sitios acha onde há terreno livre); aqui só há a maneira de erguer.
 * Lugares inventados: nenhum sítio de verdade é copiado. Os moradores e os bichos são de game/VidaRoca.
 */
struct SitioInfo {
  float x = 0, z = 0, ux = 1, uz = 0, nx = 0, nz = 1; std::uint32_t sem = 0; float piso = 0; // piso: altura do chão da casa e da varanda · ponto na estrada em frente, sentido da estrada e para dentro do terreno
  float px(float u, float d) const { return x + ux * u + nx * d; }
  float pz(float u, float d) const { return z + uz * u + nz * d; }
};
namespace Sitios {
constexpr float MEIA = 22.f, FRENTE = 3.9f, FUNDO = 43.f;          // m: meia frente do terreno; da estrada até a cerca da frente e até a do fundo
constexpr float PORTEIRA = -8.f, VAO = 4.4f;                       // m: meio e largura da entrada
constexpr float CASA_U = 9.f, CASA_D = 27.f, CASA_HU = 4.6f, CASA_HD = 3.4f, VARANDA = 2.3f; // meio da casa e meias medidas
/** Caixa de colisão em pé: centro no chão, eixo longo (ex, ez), meia largura, meio comprimento e altura. */
using Solido = std::function<void(float x, float y, float z, float ex, float ez, float hw, float hl, float h)>;
void erguer(Cenario::Dupla d, const Terrain &ter, const SitioInfo &s, const Solido &solido);
/** Altura do piso da casa e da varanda. */
float pisoDaCasa(const Terrain &ter, const SitioInfo &s);
}
