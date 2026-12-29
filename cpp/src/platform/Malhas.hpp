#pragma once
#include <cstddef>
#include <vector>
/**
 * MODELOS COMPACTADOS (meshoptimizer): no pacote do navegador os .glb vão no formato "ATJM", menor de baixar. Aqui eles voltam a ser um .glb
 * comum na memória, então quem lê modelo (raylib, Mobiliario, Acessorios) não sabe da diferença. Arquivo sem compactar passa direto.
 * Quem compacta é tools/malhas/compactar.cpp (roda na compilação). Só no carregamento, nunca no laço.
 *
 * Formato: "ATJM" · bytes do .glb · nº de trechos; cada trecho: tipo, itens, bytes por item, bytes gravados e os dados (alinhados em 4).
 */
namespace Malhas {
enum Trecho : unsigned { CRU = 0, VERTICES = 1, INDICES = 2, VERTICES_EXP = 3 /* decimais com menos casas (filtro exponencial) */ };
struct Cabeca { unsigned tipo, itens, passo, gravados; };
bool compactado(const unsigned char *d, std::size_t n);
/** Refaz o .glb. Falso se o arquivo estiver cortado ou estragado. */
bool expandir(const unsigned char *d, std::size_t n, unsigned char *saida, std::size_t cabe);
std::size_t tamanho(const unsigned char *d);
/** Passa a abrir os modelos compactados em todo LoadFileData/LoadModel (navegador e PC). */
void instalar();
}
