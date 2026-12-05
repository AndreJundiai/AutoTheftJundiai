#pragma once
class RoadGraph;
class Traffic;
/**
 * MINIMAPA REDONDO (como o do jogo JS): ruas reais carregadas girando com a câmera (frente = para cima), jogador no
 * centro, viaturas piscando vermelho/azul, alvo laranja e destino amarelo (preso na borda se longe). Só desenho: sem alocação.
 * (cx, cy) centro e R raio no espaço lógico da interface; (px, pz) jogador; yaw da câmera; heading do jogador.
 */
namespace Minimapa {
void desenhar(const RoadGraph &g, const Traffic &tr, float px, float pz, float yaw, float heading, bool temMarc, float mx, float mz, float simT,
              float cx, float cy, float R);
}
