#pragma once
/**
 * REGISTRO DO JOGO (logs): tudo o que o raylib e o jogo escrevem com TraceLog vai para um arquivo na pasta `logs/`.
 *
 *  - PC: `logs/` ao lado do executável. Android: `Android/data/<pacote>/files/logs/` (dá para copiar pelo
 *    gerenciador de arquivos ou pelo cabo USB e mandar para análise).
 *  - Um arquivo por partida (`resenha-AAAAMMDD-HHMMSS.log`); ficam os 10 mais novos.
 *  - Avisos e erros também são contados; quadros travados (> 100 ms) e travamentos (sinal de falha) são registrados.
 *  - Sem alocação depois de `iniciar`: a formatação usa um buffer fixo e o arquivo tem buffer estático.
 *
 * Uso: `Log::iniciar()` logo no começo do main (antes do InitWindow, para pegar o log do raylib);
 * no jogo, `TraceLog(LOG_WARNING, "RJ: ...")` ou os atalhos `Log::aviso`/`Log::erro`; `Log::encerrar()` no fim.
 */
namespace Log {
/** Abre o arquivo da partida, instala o callback do TraceLog e o pegador de falhas. */
void iniciar(const char *versao);
/** Grava o resumo (avisos, erros, travadas) e fecha o arquivo. */
void encerrar();
/** Atalhos (formato printf). */
void info(const char *fmt, ...);
void aviso(const char *fmt, ...);
void erro(const char *fmt, ...);
/** Chamado uma vez por quadro com o tempo do quadro (s): registra travadas, no máximo uma linha a cada 5 s. */
void quadro(float dt, double agora, const char *onde);
/** Caminho do arquivo desta partida ("" se não abriu). */
const char *arquivo();
int avisos();
int erros();
/**
 * Linhas para a tela de DIAGNÓSTICO no jogo (o arquivo de log fica numa pasta escondida no Android 11+):
 * as linhas da placa de vídeo (GL:) e as últimas linhas importantes (avisos, erros, desempenho, perfil, ATJ).
 * Memória fixa; ler não aloca.
 */
int nDiag();
const char *diag(int i);
}
