#pragma once
#include <string>
/**
 * Diferenças entre PC e celular num lugar só (o resto do jogo não testa __ANDROID__):
 *  - onde gravar (cache do mapa e jogo salvo): no Android a pasta interna do app; no PC ao lado do executável;
 *  - onde ler os dados (fontes, roteiro Lua, Guia, modelo do Nathan): no Android dentro do APK (assets/),
 *    lidos pelo fopen do raylib, que abre os assets; no PC em assets/ ao lado do executável ou no repositório.
 */
namespace Plataforma {
/** true no celular (Android) — ou no PC com ATJ_CELULAR=1, que imita a tela do celular (para comparar capturas). */
bool celular();
/** Navegador: conta à página quanto do mapa já chegou (com o celular em pé ela cobre o jogo). Nos outros, nada. */
void progresso(int porcento, const char *texto);
/** Pasta gravável, terminada em '/'. */
const std::string &pastaGravavel();
/** Pasta que o dono do celular enxerga pelo USB (Android/data/<pacote>/files/), terminada em '/'; no PC = pastaGravavel. */
const std::string &pastaExterna();
/** Caminho de um arquivo de dados (ver acima). `pastaRepo` é a pasta no repositório (só PC, jogo não empacotado). */
/** O arquivo existe? No Android vale também para o que está dentro do APK (o FileExists do raylib não enxerga lá). */
bool existe(const char *caminho);
/** Navegador: oferece o arquivo para baixar. Nos outros, ele já está na pasta do jogo (false). */
bool baixar(const char *arquivo, const char *nome);
std::string arquivoDados(const char *nome, const char *pastaRepo);
/** Baixa a prioridade da thread que chama (carregamento em segundo plano): num celular com poucos núcleos livres, montar
 *  um bloco do mapa não rouba tempo do quadro. No navegador não existe prioridade de Worker: não faz nada. */
void prioridadeBaixa();
}
