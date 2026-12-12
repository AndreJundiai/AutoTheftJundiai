#include "core/Log.hpp"
#include "raylib.h"
#include "platform/Plataforma.hpp"
#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>
#if defined(__ANDROID__)
#include <android/log.h>
#include <unistd.h>
#elif defined(__linux__)
#include <execinfo.h>
#include <unistd.h>
#elif defined(_WIN32)
#include <io.h>
#else
#include <unistd.h> // navegador (Emscripten) e outros POSIX
#endif

namespace {
FILE *gArq = nullptr;
char gCaminho[512] = "";
char gLinha[2048];          // formatação (fixa: nada aloca no laço)
char gBufArq[16384];        // buffer do arquivo (setvbuf)
int gAvisos = 0, gErros = 0, gTravadas = 0;
float gPiorQuadro = 0;
double gUltTravada = -1e9;
float gMedia = 0;           // média móvel do tempo de quadro (s)
double gUltResumo = 0; int gQuadros = 0; double gSomaDt = 0; float gPiorJanela = 0;
int gFd = -1;               // descritor do arquivo para o pegador de falhas (só funções seguras em sinal)
bool gDentro = false;      // proteção contra reentrada (um erro dentro do próprio log)
// tela de diagnóstico: placa de vídeo (fixas) + anel das últimas linhas importantes
constexpr int DIAG_GL = 6, DIAG_ANEL = 16, DIAG_COL = 150;
char gDiagGl[DIAG_GL][DIAG_COL]; int gNGl = 0;
char gDiagAnel[DIAG_ANEL][DIAG_COL]; int gNAnel = 0, gIniAnel = 0;
const auto gInicio = std::chrono::steady_clock::now(); // relógio próprio: o GetTime do raylib não vale antes do InitWindow nem depois do CloseWindow

const char *nomeNivel(int n) {
  switch (n) {
  case LOG_TRACE: return "TRACE"; case LOG_DEBUG: return "DEBUG"; case LOG_INFO: return "INFO ";
  case LOG_WARNING: return "AVISO"; case LOG_ERROR: return "ERRO "; case LOG_FATAL: return "FATAL"; default: return "?    ";
  }
}

/** Escreve uma linha já formatada: arquivo + console (stderr no PC, logcat no Android). */
void gravar(int nivel, const char *msg) {
  if (gDentro) return;
  gDentro = true;
  if (nivel >= LOG_WARNING) { if (nivel == LOG_WARNING) ++gAvisos; else ++gErros; }
  // guarda para a tela de diagnóstico (cópia em memória fixa)
  if (std::strncmp(msg, "    > ", 6) == 0) { // raylib: "    > Vendor: / Renderer: / Version: / GLSL:" (placa de vídeo)
    if (gNGl < DIAG_GL && (std::strstr(msg, "Vendor") || std::strstr(msg, "Renderer") || std::strstr(msg, "Version") || std::strstr(msg, "GLSL")))
      std::snprintf(gDiagGl[gNGl++], DIAG_COL, "%s", msg + 6);
  } else if (std::strstr(msg, "possible loss of data")) { // aviso inofensivo do raylib (índices u32→u16 do Nathan)
  } else if (nivel >= LOG_WARNING || std::strncmp(msg, "ATJ:", 4) == 0 || std::strncmp(msg, "DISPLAY:", 8) == 0) {
    const int k = (gIniAnel + gNAnel) % DIAG_ANEL;
    std::snprintf(gDiagAnel[k], DIAG_COL, "%s%s", nivel >= LOG_ERROR ? "ERRO " : nivel == LOG_WARNING ? "AVISO " : "", msg);
    if (gNAnel < DIAG_ANEL) ++gNAnel; else gIniAnel = (gIniAnel + 1) % DIAG_ANEL;
  }
  const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - gInicio).count(); // s desde o início
  if (gArq) {
    std::fprintf(gArq, "[%8.2f] %s %s\n", t, nomeNivel(nivel), msg);
    if (nivel >= LOG_WARNING) std::fflush(gArq); // avisos/erros vão para o disco na hora (se o jogo cair, ficam)
  }
#if defined(__ANDROID__)
  __android_log_print(nivel >= LOG_ERROR ? ANDROID_LOG_ERROR : nivel == LOG_WARNING ? ANDROID_LOG_WARN : ANDROID_LOG_INFO, "ATJ", "%s", msg);
#else
  std::fprintf(stderr, "%s: %s\n", nomeNivel(nivel), msg);
#endif
  gDentro = false;
}

void callbackRaylib(int nivel, const char *fmt, va_list ap) {
  if (gDentro) return;
  std::vsnprintf(gLinha, sizeof gLinha, fmt, ap);
  gravar(nivel, gLinha);
}

/** Falha grave (acesso inválido, abort...): grava o sinal e, no Linux, a pilha de chamadas; depois deixa cair. */
void pegaFalha(int sinal) {
  if (gFd >= 0) {
    const char *nome = sinal == SIGSEGV ? "SIGSEGV (acesso invalido a memoria)" : sinal == SIGABRT ? "SIGABRT (abort)"
                     : sinal == SIGFPE ? "SIGFPE (conta invalida)" : sinal == SIGILL ? "SIGILL (instrucao invalida)" : "sinal";
    char b[160];
    const int n = std::snprintf(b, sizeof b, "\n*** TRAVAMENTO: %s ***\n", nome);
#if defined(_WIN32)
    _write(gFd, b, unsigned(n));
#else
    (void)!write(gFd, b, std::size_t(n));
#endif
#if defined(__linux__) && !defined(__ANDROID__)
    void *pilha[48];
    const int k = backtrace(pilha, 48);
    backtrace_symbols_fd(pilha, k, gFd);
#endif
  }
  std::signal(sinal, SIG_DFL);
  std::raise(sinal);
}

/** Pasta dos logs: PC ao lado do executável; Android na pasta externa do app (visível pelo USB). */
std::string pastaLogs() {
#if defined(__ANDROID__)
  return Plataforma::pastaExterna() + "logs/";
#else
  return Plataforma::pastaGravavel() + "logs/";
#endif
}
} // namespace

namespace Log {
void iniciar(const char *versao) {
  const std::string pasta = pastaLogs();
  std::error_code ec;
  std::filesystem::create_directories(pasta, ec);
  // só os 10 mais novos ficam (o nome tem a data, então a ordem alfabética é a cronológica)
  std::vector<std::string> velhos;
  for (const auto &e : std::filesystem::directory_iterator(pasta, ec))
    if (e.path().extension() == ".log" && e.path().filename().string().rfind("atj-", 0) == 0) velhos.push_back(e.path().string());
  std::sort(velhos.begin(), velhos.end());
  for (std::size_t i = 0; i + 9 < velhos.size(); ++i) std::filesystem::remove(velhos[i], ec);

  const std::time_t agora = std::time(nullptr);
  std::tm tm{};
#if defined(_WIN32)
  localtime_s(&tm, &agora);
#else
  localtime_r(&agora, &tm);
#endif
  char nome[64];
  std::strftime(nome, sizeof nome, "atj-%Y%m%d-%H%M%S.log", &tm);
  std::snprintf(gCaminho, sizeof gCaminho, "%s%s", pasta.c_str(), nome);
  gArq = std::fopen(gCaminho, "w");
  if (gArq) {
    std::setvbuf(gArq, gBufArq, _IOLBF, sizeof gBufArq); // por linha: se o jogo cair, nada se perde
#if defined(_WIN32)
    gFd = _fileno(gArq);
#else
    gFd = fileno(gArq);
#endif
    char quando[32];
    std::strftime(quando, sizeof quando, "%Y-%m-%d %H:%M:%S", &tm);
    std::fprintf(gArq, "Auto Theft Jundiai (C++) %s — %s — %s\n", versao, quando, Plataforma::celular() ? "celular" : "PC");
  } else gCaminho[0] = 0;
  SetTraceLogCallback(callbackRaylib);
  std::signal(SIGSEGV, pegaFalha); std::signal(SIGABRT, pegaFalha); std::signal(SIGFPE, pegaFalha); std::signal(SIGILL, pegaFalha);
  if (gArq) TraceLog(LOG_INFO, "ATJ: log em %s", gCaminho);
}

void encerrar() {
  if (!gArq) return;
  std::fprintf(gArq, "--- fim: %d aviso(s), %d erro(s), %d travada(s) (pior quadro %.0f ms)\n", gAvisos, gErros, gTravadas, double(gPiorQuadro * 1000));
  std::fclose(gArq);
  gArq = nullptr; gFd = -1;
  SetTraceLogCallback(nullptr);
}

void info(const char *fmt, ...) { va_list ap; va_start(ap, fmt); std::vsnprintf(gLinha, sizeof gLinha, fmt, ap); va_end(ap); gravar(LOG_INFO, gLinha); }
void aviso(const char *fmt, ...) { va_list ap; va_start(ap, fmt); std::vsnprintf(gLinha, sizeof gLinha, fmt, ap); va_end(ap); gravar(LOG_WARNING, gLinha); }
void erro(const char *fmt, ...) { va_list ap; va_start(ap, fmt); std::vsnprintf(gLinha, sizeof gLinha, fmt, ap); va_end(ap); gravar(LOG_ERROR, gLinha); }

void quadro(float dt, double agora, const char *onde) {
  gPiorQuadro = std::max(gPiorQuadro, dt);
  gPiorJanela = std::max(gPiorJanela, dt);
  ++gQuadros; gSomaDt += dt;
  // resumo de desempenho a cada 60 s (FPS médio e pior quadro): mostra se o aparelho aguenta a qualidade escolhida
  if (agora - gUltResumo >= 60 && gQuadros > 0) {
    std::snprintf(gLinha, sizeof gLinha, "ATJ: desempenho: %.0f fps medio, pior quadro %.0f ms (%s)", gQuadros / std::max(1e-3, gSomaDt), double(gPiorJanela * 1000), onde ? onde : "");
    gravar(LOG_INFO, gLinha);
    gUltResumo = agora; gQuadros = 0; gSomaDt = 0; gPiorJanela = 0;
  }
  // travada = quadro > 100 ms E bem acima do normal deste aparelho (aparelho lento de forma constante não é travada)
  const bool travou = dt > 0.1f && gMedia > 0 && dt > 2.5f * gMedia;
  gMedia = gMedia > 0 ? gMedia * 0.95f + dt * 0.05f : dt;
  if (!travou) return;
  ++gTravadas;
  if (agora - gUltTravada < 5) return; // não inunda o arquivo
  gUltTravada = agora;
  std::snprintf(gLinha, sizeof gLinha, "ATJ: quadro travou %.0f ms (normal %.0f ms, %s)", double(dt * 1000), double(gMedia * 1000), onde ? onde : "");
  gravar(LOG_WARNING, gLinha);
}

const char *arquivo() { return gCaminho; }
int avisos() { return gAvisos; }
int erros() { return gErros; }
int nDiag() { return gNGl + gNAnel; }
const char *diag(int i) {
  if (i < 0) return "";
  if (i < gNGl) return gDiagGl[i];
  i -= gNGl;
  return i < gNAnel ? gDiagAnel[(gIniAnel + i) % DIAG_ANEL] : "";
}
}
