#pragma once
#include <cstdint>
/**
 * Memória do jogo:
 *  - conta TODA alocação no sistema (operator new do C++ + alocador do Jolt que caiu no malloc);
 *  - dá ao Jolt um ALOCADOR DE POOL: arena de 32 MB reservada no início, com listas livres por tamanho
 *    (64 B … 1 MB). O Jolt aloca a cada passo ao reorganizar a árvore de colisão (BroadPhase); com o pool,
 *    esses pedidos reaproveitam blocos da arena e nada vem do sistema dentro do laço.
 * Diretriz do projeto: proibido new/malloc em Update/Render → use pools e arenas.
 */
namespace Alloc {
void install();                // liga o pool e o contador no Jolt (depois de criar o mundo físico)
std::uint64_t count();         // alocações no SISTEMA (malloc/new) até agora — no laço deve ficar parado
std::uint64_t driver();        // alocações do driver de vídeo por software (só contadas à parte depois de vigiarDriver)
/** Enquanto existir, o `new` desta linha também sai da arena (biblioteca que pede memória a cada uso: world/Explosoes). O delete reconhece de onde veio. */
struct NoPool { NoPool(); ~NoPool(); };
void vigiarDriver();           // testes: ligar depois do aquecimento (olha a pilha de cada alocação — caro)
std::uint64_t poolHits();      // pedidos do Jolt atendidos pela arena (reaproveitamento, sem malloc)
void threadDeFundo();          // chamar no início de uma thread de carregamento: as alocações dela ficam fora da conta do laço
                               // e ela roda com prioridade baixa (Plataforma::prioridadeBaixa): o jogo vem primeiro
void arm(int n);               // diagnóstico: com ATJ_RASTREAR=1, imprime a pilha das próximas n alocações no sistema
void quadroNovo();             // ATJ_RASTREAR=1: começa a guardar as pilhas das alocações deste quadro (buffers fixos)
void marcarPrincipal();       // testes: guarda qual é a linha principal, para ondeParou()
void ondeParou();              // testes: a pilha da linha principal AGORA (chamado pelo vigia, de outra thread, quando ela não avança)
void mostrarQuadro();          // imprime as pilhas guardadas (chamar só quando o quadro contou alocação)
}
