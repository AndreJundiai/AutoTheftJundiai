#pragma once
#include "game/Programador.hpp"
#include "render/Hud.hpp"
/** Desenhos do Craudinho no notebook: a Jundiaí simulada vista de cima, as medidas dela, o que ele aprendeu e a tela da singularidade. Não aloca. */
namespace Mundos {
/** A cidade do mundo aberto: quarteirões, árvores, chuva, festa e cada morador indo e voltando do jeito que escolheu naquele dia. */
void cidade(const Multiverso &mv, int qual, const Hud::Fontes &f, Rectangle r, float t);
/** As cinco medidas, em barras. Devolve a altura usada. */ float medidas(const Multiverso &mv, int qual, const Hud::Fontes &f, float x, float y, float w, float e);
/** Padrões descobertos, do mais certo ao menos certo, e as conclusões dos mundos. */ void aprendeu(const Programador &p, const Hud::Fontes &f, Rectangle r, float e);
/** Fases, com a atual em destaque e o que falta para a próxima. */ void fases(const Programador &p, const Hud::Fontes &f, Rectangle r, float e);
void singularidade(const Programador &p, const Hud::Fontes &f, float W, float H, float t);
}
