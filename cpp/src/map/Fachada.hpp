#pragma once
#include "map/Cenario.hpp"
#include <cstdint>
#include <vector>
/**
 * FACHADA: divide cada parede em módulos inteiros (uma janela, porta, garagem ou loja por módulo; nada cortado na quina)
 * e põe o relevo 3D que o shader não faz: peitoril, marquise, guarda-corpo, toldo, faixa entre andares, calha,
 * platibanda e beiral. O desenho plano da parede está em render/FogLeve e render/Fog (bloco FACHADAS) e usa os MESMOS
 * números daqui: `MODULO`, `estilo`, `hh`, `janela`. Mudou de um lado, mude do outro.
 */
namespace Fachada {
constexpr float MODULO = 3.2f, ANDAR = 3.2f; // unidades de u por módulo; metros por andar
/** Uma parede (aresta do contorno). `n` = 0: parede cega (curta demais para uma janela), com u negativo em metros. */
struct Trecho { float L, u0, escala, chao; int n; bool rua; // rua: dá para uma rua perto (só estas ganham relevo: num bloco há milhares de paredes)
  float u(float m) const { return u0 + m * escala; } };
/** Mesmo hash do shader (hh em FogLeve, hl em Fog). */
float hh(float x, float y);
/** 0..1: escolhe a esquadria pelo tom da parede. */
float estilo(Color parede);
struct Janela { float x0, x1, y0, y1; };
Janela janela(float est);
/** Trechos de um contorno. `cegas` = sem módulos (igreja); `porAresta` = o térreo de cada parede começa no chão dela (rua em ladeira). */
void dividir(const std::vector<Vector3> &pts, bool cegas, bool porAresta, float gmin, std::vector<Trecho> &out);
struct Porta { int aresta; float u, topo; }; // vão de um lugar explorável (-1 = nenhum)
/** Relevo das paredes. `loja` = térreo de comércio. Contorno horário (de fora, a → b vai para a direita… de quem olha de dentro). */
void relevo(Cenario::Dupla d, const std::vector<Vector3> &pts, const std::vector<Trecho> &tr, bool loja, int andares, float top, Color parede, Porta porta);
/** Mureta no topo da laje, com pingadeira. */
void platibanda(Cenario::Dupla d, const std::vector<Vector3> &pts, float mat, float top, Color parede);
/** Contorno afastado `dist` para fora (cantos em meia-esquadria). */
void afastar(const std::vector<Vector3> &pts, float dist, std::vector<Vector3> &out);
/** Forro e testeira do beiral de um telhado de barro: do contorno `pts` ao contorno `fora`, na altura y. */
void beiral(MeshData &m, const std::vector<Vector3> &pts, const std::vector<Vector3> &fora, float y);
}
