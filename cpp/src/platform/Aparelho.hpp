#pragma once
/**
 * QUALIDADE INICIAL AUTOMÁTICA: o que dá para saber do aparelho antes de jogar (memória, núcleos, nome da placa de vídeo)
 * vira um nível de partida. É um palpite prudente: na dúvida o celular (também no navegador) começa no BAIXO, o navegador do
 * computador no MÉDIO e o PC no ALTO. Quem acerta de verdade é o Ritmo, medindo os quadros durante o jogo.
 */
namespace Aparelho {
enum class Tipo { PC, CELULAR, NAVEGADOR };
struct Ficha {
  Tipo tipo = Tipo::PC;
  float memoriaGB = 0;   // 0 = desconhecida (iPhone e Firefox não contam ao navegador)
  int nucleos = 0;       // 0 = desconhecido
  const char *placa = ""; // GL_RENDERER; no navegador, o nome verdadeiro quando ele conta
  bool toque = false;     // navegador de celular ou tablet
};
/** Lê o aparelho. Chamar depois de abrir a janela (o nome da placa vem do OpenGL). */
Ficha ler();
/** O processador desenha tudo (driver de vídeo por software)? Função pura. */
bool semPlaca(const Ficha &f);
/** 0 baixo · 1 médio · 2 alto. Função pura (testada em --teste-dados). */
int qualidadeInicial(const Ficha &f);
}
