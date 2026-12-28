#pragma once
#include "game/Estilo.hpp"
#include "raylib.h"
#include <string>
/**
 * PINTURA DO ANDRÉ: refaz a textura dele com a roupa, o cabelo, a barba e a tatuagem do `Estilo`. Lê a foto original de dentro do .glb e o mapa
 * das partes (andre_mapa.png, feito por tools/blender/mascara_andre.py), então a dobra do tecido e o fio do cabelo continuam. Só roda na troca de
 * roupa e ao abrir o jogo salvo, nunca no laço; a memória das imagens é solta em seguida.
 */
namespace Pintura {
/** Troca `t` por uma textura nova do mesmo tamanho. Falso = não deu, e `t` continua como estava. */
bool vestir(Texture2D &t, const std::string &glb, const std::string &mapa, const Estilo &e);
/** A conta sozinha (testes): pinta `im` (RGBA) com o mapa. */
void pintar(Image &im, const Image &mapa, const Estilo &e);
}
