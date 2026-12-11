#pragma once
/**
 * CENAS DAS NOTÍCIAS REAIS: o que aparece no mapa onde aconteceu cada notícia (live/Noticias).
 *  - Acidente: dois carros batidos, cones e giroflex vermelho/azul;
 *  - Ocorrência policial: viaturas (giroflex) e fita de isolamento;
 *  - Trânsito: fila de cones e placa piscando âmbar;
 *  - Alagamento: lâmina d'água na pista;
 *  - Incêndio: fogo tremulando e fumaça.
 * De longe, só um feixe de luz fino da cor do tipo. Perto, um cartão com a manchete e a fonte.
 * Só desenho imediato do raylib (primitivas), sem alocação no laço.
 */
#include "live/Noticias.hpp"
#include "raylib.h"
#include "render/Hud.hpp"
#include "ui/Minimapa.hpp"

namespace CenaReal {
/** Altura do chão em (x, z) (o mapa responde; nullptr = 0). */
using AlturaFn = float (*)(void *ud, float x, float z);

/** Cor do tipo (minimapa, feixe e cartão). */
Color cor(Live::TipoEvento t);
/** Desenha as cenas (dentro do BeginMode3D). */
void desenhar3D(const Live::Noticias &n, Vector3 camPos, float simT, AlturaFn altura, void *ud);
/** Cartão com a manchete da notícia mais perto do jogador (até 45 m), no espaço da interface. */
void desenharCartao(const Live::Noticias &n, float px, float pz, const Hud::Fontes &f, float W, float H);
/** Preenche os pontos do minimapa (até `cap`); devolve quantos. */
int pontos(const Live::Noticias &n, Minimapa::Ponto *out, int cap);
}
