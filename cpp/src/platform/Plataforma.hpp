#pragma once
#include <string>
/**
 * Diferenças entre PC e celular num lugar só (o resto do jogo não testa __ANDROID__):
 *  - onde gravar (cache do mapa e jogo salvo): no Android a pasta interna do app; no PC ao lado do executável;
 *  - onde ler os dados (fontes, roteiro Lua, Guia, modelo do Nathan): no Android dentro do APK (assets/),
 *    lidos pelo fopen do raylib, que abre os assets; no PC em assets/ ao lado do executável ou no repositório.
 */
namespace Plataforma {
/** true no celular (Android). */
constexpr bool celular() {
#if defined(__ANDROID__)
  return true;
#else
  return false;
#endif
}
/** Pasta gravável, terminada em '/'. */
const std::string &pastaGravavel();
/** Caminho de um arquivo de dados (ver acima). `pastaRepo` é a pasta no repositório (só PC, jogo não empacotado). */
std::string arquivoDados(const char *nome, const char *pastaRepo);
}
