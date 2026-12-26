#pragma once
#include "ai/RoadGraph.hpp"
#include "map/Streamer.hpp"
#include "physics/Physics.hpp"
#include "raylib.h"
/** ACHA PAREDE: onde pendurar uma porta na cidade carregada (casas, igreja, aeroporto): raios da calçada até um prédio de verdade. */
namespace Parede {
struct Lugar { float x = 0, y = 0, z = 0, yaw = 0, calcada = 0; bool ok = false; }; // yaw: para a rua; calcada: metros da parede até a beira
/** Parede de pé na direção (dx, dz): ponto e normal. */
bool raio(const Physics &p, Vector3 de, float dx, float dz, float ate, Vector3 &em, Vector3 &n);
/** Uma tentativa perto de (x, z); `n` cresce a cada chamada e afasta a busca. `meia`: meia largura que precisa ser lisa. */
Lugar tentar(float x, float z, int n, float meia, const Streamer &mapa, const RoadGraph &g, const Physics &phys);
/** Insiste até achar: parede larga, depois estreita e, por fim, a beira da calçada (o lugar sempre existe). Uma tentativa por chamada. */
Lugar insistir(float x, float z, int &tentativas, float meia, const Streamer &mapa, const RoadGraph &g, const Physics &phys);
}
