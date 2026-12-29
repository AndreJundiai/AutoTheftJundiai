#include "core/AllocCounter.hpp"
#include "platform/Plataforma.hpp"
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <mutex>
#include <new>
#if defined(__linux__) && !defined(__ANDROID__) // Android: sem execinfo (o rastreamento é só para os testes no PC)
#define ATJ_RASTRO 1
#include <execinfo.h>
#include <link.h>
#include <pthread.h>
#include <signal.h>
#include <unistd.h>
#endif
#include <Jolt/Jolt.h>
#include <Jolt/Core/Memory.h>

static std::atomic<std::uint64_t> gCount{0}, gPoolHits{0}, gDriver{0};
#if defined(_WIN32)
#include <malloc.h>
static void *alignedAlloc(std::size_t a, std::size_t n) { return _aligned_malloc(n, a); }
static void alignedFree(void *p) { _aligned_free(p); }
#else
// posix_memalign: existe em todo Android (aligned_alloc só a partir da API 28)
static void *alignedAlloc(std::size_t a, std::size_t n) { void *p = nullptr; return posix_memalign(&p, a, n ? n : 1) == 0 ? p : nullptr; }
static void alignedFree(void *p) { std::free(p); }
#endif
static std::atomic<int> gTrace{0};
// threads de carregamento (mapa, índice de lugares) não entram na conta: só o laço do jogo é medido
static thread_local bool tFundo = false;

static void traceOne() {
#if defined(ATJ_RASTRO)
  int left = gTrace.load();
  if (left <= 0 || !gTrace.compare_exchange_strong(left, left - 1)) return;
  void *fr[14]; const int n = backtrace(fr, 14);
  const char sep[] = "--- alocacao no sistema:\n"; (void)!write(2, sep, sizeof sep - 1);
  backtrace_symbols_fd(fr, n, 2);
#endif
}
// Diagnóstico automático (ATJ_RASTREAR=1): guarda a pilha das primeiras alocações de CADA quadro em buffers fixos;
// o laço chama quadroNovo() no começo e mostrarQuadro() só se aquele quadro contou alocação (o teste reprova).
static bool gGuardar = false;
#if defined(ATJ_RASTRO)
constexpr int NP = 12, NF = 16;
static void *gPilha[NP][NF]; static int gTam[NP]; static int gNum = 0;
static thread_local bool tDentro = false;
#endif
static void guardar() {
#if defined(ATJ_RASTRO)
  if (!gGuardar || tDentro || gNum >= NP) return;
  tDentro = true; // o backtrace pode alocar na 1ª chamada: não entra em si mesmo
  gTam[gNum] = backtrace(gPilha[gNum], NF); ++gNum;
  tDentro = false;
#endif
}
/**
 * A alocação veio de DENTRO do driver de vídeo por software dos testes (Mesa compila um desenho no primeiro uso com o
 * LLVM, que usa o nosso operator new)? Conta à parte: não é código do jogo. Só com vigiarDriver() ligado (testes).
 */
static bool gVigiar = false;
#if defined(ATJ_RASTRO)
// Onde o driver está na memória, lido uma vez: perguntar ao dladdr em cada alocação percorria a tabela de símbolos do LLVM
// inteira, e compilar UM desenho novo (sem o cache do Mesa, como no GitHub) passava de 30 s.
struct Faixa { std::uintptr_t de, ate; };
static Faixa gFaixas[16]; static int gNumFaixas = 0;
static int acharDriver(dl_phdr_info *i, std::size_t, void *) {
  if (!i->dlpi_name || !(std::strstr(i->dlpi_name, "libgallium") || std::strstr(i->dlpi_name, "libLLVM"))) return 0;
  for (int k = 0; k < i->dlpi_phnum && gNumFaixas < 16; ++k)
    if (const auto &h = i->dlpi_phdr[k]; h.p_type == PT_LOAD && (h.p_flags & PF_X)) gFaixas[gNumFaixas++] = {i->dlpi_addr + h.p_vaddr, i->dlpi_addr + h.p_vaddr + h.p_memsz};
  return 0;
}
#endif
static bool doDriver() {
#if defined(ATJ_RASTRO)
  if (!gVigiar || tDentro) return false;
  tDentro = true;
  void *fr[24]; const int n = backtrace(fr, 24); bool sim = false;
  for (int i = 0; i < n && !sim; ++i) for (int k = 0; k < gNumFaixas && !sim; ++k) sim = std::uintptr_t(fr[i]) >= gFaixas[k].de && std::uintptr_t(fr[i]) < gFaixas[k].ate;
  tDentro = false;
  return sim;
#else
  return false;
#endif
}
static void *sysAlloc(std::size_t n, std::size_t align = 16) {
  if (!tFundo && doDriver()) ++gDriver;
  else if (!tFundo) { ++gCount; traceOne(); guardar(); }
  return align <= 16 ? std::malloc(n ? n : 1) : alignedAlloc(align, n);
}

// ---------------- operator new global (contado) ----------------
static thread_local int tNoPool = 0; // dentro de um Alloc::NoPool: o new também sai da arena
static void *arenaNew(std::size_t n); static bool arenaFree(void *p);
void *operator new(std::size_t n) { if (tNoPool) if (void *p = arenaNew(n)) return p; if (void *p = sysAlloc(n)) return p; throw std::bad_alloc(); }
void *operator new[](std::size_t n) { if (tNoPool) if (void *p = arenaNew(n)) return p; if (void *p = sysAlloc(n)) return p; throw std::bad_alloc(); }
void operator delete(void *p) noexcept { if (!arenaFree(p)) std::free(p); }
void operator delete[](void *p) noexcept { if (!arenaFree(p)) std::free(p); }
void operator delete(void *p, std::size_t) noexcept { if (!arenaFree(p)) std::free(p); }
void operator delete[](void *p, std::size_t) noexcept { if (!arenaFree(p)) std::free(p); }

// ---------------- pool do Jolt (arena + listas livres por classe de tamanho) ----------------
namespace {
constexpr std::size_t HDR = 64;                    // cabeçalho: guarda a classe; mantém o bloco alinhado a 64
constexpr int MIN_SHIFT = 6, MAX_SHIFT = 20;       // classes 64 B … 1 MB
constexpr int NCLASS = MAX_SHIFT - MIN_SHIFT + 1;
constexpr std::size_t ARENA = 32u << 20;           // 32 MB reservados no início
constexpr std::uint32_t BIG = 0xFFFFFFFFu;         // marca de bloco grande (fora do pool)
struct Free { Free *next; };
struct Pool {
  unsigned char *arena = nullptr; std::size_t used = 0;
  Free *free[NCLASS] = {};
  std::mutex m; // o Jolt aloca das threads de física; travar um mutex não aloca
} gPool;
inline int classOf(std::size_t n) { int c = MIN_SHIFT; while ((std::size_t(1) << c) < n) ++c; return c - MIN_SHIFT; }

// um bloco da arena, ou nulo se for grande demais ou ela estiver cheia
void *daArena(std::size_t n) {
  const int c = classOf(n ? n : 1);
  // threads de carregamento (formas de colisão dos prédios etc.) vão direto ao sistema: não gastam a arena, que fica
  // só para o laço do jogo. Antes o mapa esgotava a arena e, depois, a física no laço caía no malloc (teste intermitente).
  if (c < NCLASS && !tFundo) {
    std::lock_guard<std::mutex> lk(gPool.m);
    unsigned char *blk = nullptr;
    if (Free *f = gPool.free[c]) { gPool.free[c] = f->next; blk = reinterpret_cast<unsigned char *>(f); }
    else { const std::size_t sz = HDR + (std::size_t(1) << (c + MIN_SHIFT)); if (gPool.used + sz <= ARENA) { blk = gPool.arena + gPool.used; gPool.used += sz; } }
    if (blk) { *reinterpret_cast<std::uint32_t *>(blk) = std::uint32_t(c); ++gPoolHits; return blk + HDR; }
  }
  return nullptr;
}
void *poolAlloc(std::size_t n) {
  if (void *p = daArena(n)) return p;
  // grande demais ou arena cheia: vai ao sistema (contado — não deve acontecer no laço)
  unsigned char *blk = static_cast<unsigned char *>(sysAlloc(HDR + n, HDR));
  *reinterpret_cast<std::uint32_t *>(blk) = BIG;
  *reinterpret_cast<std::size_t *>(blk + 8) = n;
  return blk + HDR;
}
void poolFree(void *p) {
  if (!p) return;
  unsigned char *blk = static_cast<unsigned char *>(p) - HDR;
  const std::uint32_t c = *reinterpret_cast<std::uint32_t *>(blk);
  if (c == BIG) { alignedFree(blk); return; }
  std::lock_guard<std::mutex> lk(gPool.m);
  Free *f = reinterpret_cast<Free *>(blk); f->next = gPool.free[c]; gPool.free[c] = f;
}
std::size_t poolSize(void *p) {
  unsigned char *blk = static_cast<unsigned char *>(p) - HDR;
  const std::uint32_t c = *reinterpret_cast<std::uint32_t *>(blk);
  return c == BIG ? *reinterpret_cast<std::size_t *>(blk + 8) : std::size_t(1) << (c + MIN_SHIFT);
}
void *joltAlloc(std::size_t n) { return poolAlloc(n); }
void joltFree(void *p) { poolFree(p); }
void *joltRealloc(void *b, std::size_t, std::size_t n) {
  void *q = poolAlloc(n);
  if (b) { std::memcpy(q, b, std::min(poolSize(b), n)); poolFree(b); }
  return q;
}
void *joltAlignedAlloc(std::size_t n, std::size_t a) { return a <= HDR ? poolAlloc(n) : sysAlloc(n, a); } // o pool já alinha a 64
void joltAlignedFree(void *p) { poolFree(p); }
}

static void *arenaNew(std::size_t n) { return gPool.arena ? daArena(n) : nullptr; }
static bool arenaFree(void *p) { auto *b = static_cast<unsigned char *>(p); if (!gPool.arena || b < gPool.arena || b >= gPool.arena + ARENA) return false; poolFree(p); return true; }

namespace Alloc {
NoPool::NoPool() { ++tNoPool; }
NoPool::~NoPool() { --tNoPool; }
void install() {
  if (!gPool.arena) gPool.arena = static_cast<unsigned char *>(alignedAlloc(HDR, ARENA)); // a ÚNICA reserva grande
  JPH::Allocate = joltAlloc; JPH::Reallocate = joltRealloc; JPH::Free = joltFree;
  JPH::AlignedAllocate = joltAlignedAlloc; JPH::AlignedFree = joltAlignedFree;
}
void threadDeFundo() { tFundo = true; Plataforma::prioridadeBaixa(); }
std::uint64_t count() { return gCount.load(std::memory_order_relaxed); }
std::uint64_t driver() { return gDriver.load(std::memory_order_relaxed); }
void vigiarDriver() {
#if defined(ATJ_RASTRO)
  if (!gNumFaixas) dl_iterate_phdr(acharDriver, nullptr);
#endif
  gVigiar = true;
}
std::uint64_t poolHits() { return gPoolHits.load(std::memory_order_relaxed); }
void arm(int n) { if (std::getenv("ATJ_RASTREAR")) gTrace = n; }
void quadroNovo() {
  static const bool ligado = std::getenv("ATJ_RASTREAR") != nullptr;
  gGuardar = ligado;
#if defined(ATJ_RASTRO)
  gNum = 0;
#endif
}
#if defined(ATJ_RASTRO)
static pthread_t gPrincipal;
static void pilhaAgora(int) { void *fr[40]; const int n = backtrace(fr, 40); const char t[] = "--- onde a linha principal parou:\n"; (void)!write(2, t, sizeof t - 1); backtrace_symbols_fd(fr, n, 2); }
#endif
void marcarPrincipal() {
#if defined(ATJ_RASTRO)
  gPrincipal = pthread_self(); void *fr[2]; backtrace(fr, 2); // a 1ª chamada carrega a libgcc: aqui, e não dentro do sinal
  struct sigaction a{}; a.sa_handler = pilhaAgora; a.sa_flags = SA_RESTART; sigaction(SIGUSR1, &a, nullptr);
#endif
}
void ondeParou() {
#if defined(ATJ_RASTRO)
  pthread_kill(gPrincipal, SIGUSR1);
#endif
}
void mostrarQuadro() {
#if defined(ATJ_RASTRO)
  for (int i = 0; i < gNum; ++i) {
    const char sep[] = "--- alocacao no quadro:\n"; (void)!write(2, sep, sizeof sep - 1);
    backtrace_symbols_fd(gPilha[i], gTam[i], 2);
  }
#endif
}
}
