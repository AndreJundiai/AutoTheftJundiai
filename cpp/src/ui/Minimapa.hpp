#pragma once
#include "raylib.h"
#include "render/Hud.hpp"
class RoadGraph;
class Traffic;
/**
 * MINIMAPA REDONDO (como o do jogo JS): ruas reais carregadas girando com a câmera (frente = para cima), jogador no
 * centro, viaturas piscando vermelho/azul, alvo laranja e destino amarelo (preso na borda se longe). Só desenho: sem alocação.
 * (cx, cy) centro e R raio no espaço lógico da interface; (px, pz) jogador; yaw da câmera; heading do jogador.
 */
namespace Minimapa {
/** Ponto extra no minimapa (ex.: notícia real): posição no mundo e cor; fica preso na borda se estiver longe. */
enum Icone : unsigned char { LOSANGO, AVIAO };
struct Ponto { float x, z; Color c; Icone icone = LOSANGO; };
/** Avião visto de cima num disco (o aeroporto), raio `r`: o mesmo no minimapa, no celular e no mapa de partida. */
void aviao(Vector2 p, float r, Color fundo);
/** Procura da polícia: círculo na última posição conhecida e policiais a pé. */
struct Busca { float x = 0, z = 0, r = 0; bool ativa = false; const float *px = nullptr, *pz = nullptr; const bool *act = nullptr; int n = 0; };
void desenhar(const RoadGraph &g, const Traffic &tr, float px, float pz, float yaw, float heading, bool temMarc, float mx, float mz, float simT,
              float cx, float cy, float R, const Ponto *pontos = nullptr, int nPontos = 0, const Busca *busca = nullptr, const Hud::Fontes *fontes = nullptr /* com ela, o aeroporto mostra a distância */);
}
