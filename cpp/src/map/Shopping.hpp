#pragma once
#include "map/Cenario.hpp"
#include "map/ChunkBuilder.hpp"
#include "map/Fachada.hpp"
#include <functional>
#include <string>
#include <vector>
class Terrain;
/**
 * OS DOIS SHOPPINGS por fora: painel claro, pano de vidro, pórtico da entrada, letreiro grande no alto e faixa de luz à noite.
 * O contorno e o lugar vêm do mapa em tempo de execução; a entrada fica na parede larga mais perto da rua. Aqui só há a maneira de erguer.
 */
namespace Shopping {
enum Qual : int { NENHUM = -1, AQUI /* JundiAQUI, o chique */, MINI /* Míni, o popular */, TOTAL };
constexpr float AREA_MIN = 1500.f;                       // m²: banca e guarita com o mesmo nome no mapa ficam de fora
constexpr float ALTURA[TOTAL] = {17.5f, 11.5f};          // m acima do ponto mais alto do terreno
constexpr Color PAREDE[TOTAL] = {{226, 220, 208, 255}, {206, 204, 200, 255}};
/** Pelo id do Guia; NENHUM se não for um dos dois. */
int qual(const std::string &id);
/** Distância da parede até a rua e o ponto mais perto dela. */
using Rua = std::function<float(float, float, float &, float &)>;
/** A parede da entrada e o vão nela. `dentro`: o shopping abre de verdade (o vão é vazado e a planta fica atrás dele). */
struct Entrada { int frente = -1; float L = 0, meio = 0, meia = 0, chao = 0, alto = 0, terraco = 0 /* m do chão ao piso do terraço, vão de verdade por cima da porta (0 = não há) */; bool dentro = false; };
/** Escolhe a parede: larga e virada para a rua. frente = -1: não há (bloco menor, ou contorno sem parede larga). */
Entrada entrada(const std::vector<Vector3> &pts, const std::vector<Fachada::Trecho> &tr, const Rua &rua, Terrain &ter, bool ala);
/** Veste o contorno `pts` (horário) já levantado até `top` e registra a entrada e o letreiro em `c`. Sem parede de entrada (`e.frente` < 0) é um bloco menor do mesmo shopping: sem porta nem letreiro. */
void fachada(Cenario::Dupla d, std::vector<float> &cv, std::vector<std::uint32_t> &ci, const std::vector<Vector3> &pts, const std::vector<Fachada::Trecho> &tr, int qual, const Rua &rua, Terrain &ter, float top, const Entrada &e, ChunkData &c);
}
