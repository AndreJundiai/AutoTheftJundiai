#pragma once
struct Model; struct Mesh; struct Texture;
/**
 * MEMÓRIA CURTA (navegador do celular): o iPhone congela ou fecha a página que passa de um limite que ele não informa.
 *  - `economia()`: 0 = normal; 1 = navegador de celular; 2 = a página caiu na última vez (a página conta: Module.atjEconomia).
 *    ATJ_ECONOMIA=1 ou 2 imita no PC.
 *  - `etapa()`: anota no registro quanto o jogo usa e, no navegador, guarda a etapa: se a página cair, a próxima abertura diz onde parou.
 * Só a thread principal chama.
 */
namespace Memoria {
int economia();
void etapa(const char *nome);
/** Depois de enviado à GPU: solta a cópia dos vértices (a animação é na GPU). As malhas continuam desenháveis; não dá mais para ler nem atualizar. */
void soltarCopia(Mesh &m);
/** Troca a textura (quadrada, já com mipmaps) pela versão reduzida `vezes` à metade, copiada na própria GPU. Se não der, fica a original. */
void reduzir(Texture &t, int vezes);
}
