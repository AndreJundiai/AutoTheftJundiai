// atj --teste-peoes: quem trabalha na pedreira, sem janela. Num pátio com barranco, buraco e objetos caídos, cinco pessoas andam por 3 minutos:
// ninguém entra em buraco nem em objeto, ninguém fica preso, e quem é pego dentro de um buraco novo consegue sair.
#include "ai/Peoes.hpp"
#include "core/AllocCounter.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

namespace {
int falhas = 0;
void confere(bool certo, const char *o) { std::printf("%s %s\n", certo ? "  ok  " : "FALHOU", o); falhas += !certo; }
constexpr int NX = Peoes::NX; constexpr float V = Peoes::V, DT = 1.f / 30.f;
std::array<float, Peoes::N2> chao;
void buraco(float x, float z, float r, float fundo) { for (int k = 0; k < NX; ++k) for (int i = 0; i < NX; ++i) { const float d = std::hypot(float(i) * V - x, float(k) * V - z); if (d < r) chao[std::size_t(k * NX + i)] -= fundo * std::min(1.f, 1.6f * (1.f - d / r)); } }
}
int testePeoes() {
  static Peoes p; struct Obj { float x, z, r; }; std::array<Obj, 9> obj{}; int nObj = 0;
  for (int k = 0; k < NX; ++k) for (int i = 0; i < NX; ++i) chao[std::size_t(k * NX + i)] = k > 48 ? 5.6f : 0.1f * std::sin(float(i) * 0.4f); // bancada de 5,6 m no fundo
  std::uint32_t ver = 1; p.chao(chao.data(), ver, 0, 0);
  std::array<float, Peoes::MAX> x{}, z{}, parado{}; for (std::size_t k = 0; k < x.size(); ++k) p.lugar(x[k], z[k]);
  float dentroBuraco = 0, dentroObj = 0, maiorParada = 0, maxMs = 0, soma = 0; int chegou = 0, saltos = 0; std::array<bool, Peoes::MAX> escapando{}; std::uint64_t al0 = 0;
  for (int q = 0; q < int(180.f / DT); ++q) {
    if (q == 30) al0 = Alloc::count();
    if (q == 600) { buraco(45, 40, 6.f, 2.4f); p.chao(chao.data(), ++ver, 0, 0); }
    if (q == 1500) { buraco(x[0], z[0], 5.f, 2.3f); p.chao(chao.data(), ++ver, 0, 0); escapando[0] = true; } // explode debaixo de alguém
    if (q == 600 || q == 1500) for (std::size_t k = 0; k < x.size(); ++k) escapando[k] = escapando[k] || p.noBuraco(x[k], z[k]); // quem estava em cima
    if (q % 400 == 200 && nObj < int(obj.size())) { const auto w = std::size_t(nObj % Peoes::MAX); obj[std::size_t(nObj++)] = {x[w] + 1.4f, z[w] + 0.4f, 0.5f}; } // cai do lado de quem passa
    p.limparCoisas(); for (int n = 0; n < nObj; ++n) p.coisa(obj[std::size_t(n)].x, obj[std::size_t(n)].z, obj[std::size_t(n)].r);
    p.update(DT);
    for (int k = 0; k < Peoes::MAX; ++k) {
      const auto K = std::size_t(k); const float ax = x[K], az = z[K];
      if (!p.andando(k)) { const auto a = std::chrono::steady_clock::now(); p.destino(k, x[K], z[K]); const float ms = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - a).count(); maxMs = std::max(maxMs, ms); }
      else chegou += p.andar(k, x[K], z[K], DT, 1.3f);
      const float d = std::hypot(x[K] - ax, z[K] - az); soma += d; saltos += d > 0.3f; parado[K] = d < 1e-4f ? parado[K] + DT : 0.f; maiorParada = std::max(maiorParada, parado[K]);
      if (p.noBuraco(x[K], z[K])) { if (!escapando[K]) dentroBuraco += DT; } else escapando[K] = false;
      for (int n = 0; n < nObj; ++n) if (std::hypot(x[K] - obj[std::size_t(n)].x, z[K] - obj[std::size_t(n)].z) < obj[std::size_t(n)].r) dentroObj += DT;
    }
  }
  std::printf("andaram %.0f m, chegaram %d vezes, %d caminhos (pior %.2f ms), %d destinos trocados · maior parada %.1f s · %.1f s em buraco, %.1f s em objeto\n", double(soma), chegou, p.refeitos, double(maxMs), p.desistiu, double(maiorParada), double(dentroBuraco), double(dentroObj));
  confere(soma > 700.f && chegou > 25, "andam e chegam"); confere(dentroBuraco < 0.5f, "ninguem entra em buraco"); confere(dentroObj <= 0.f, "ninguem entra em objeto");
  confere(maiorParada < 4.f, "ninguem fica preso"); confere(!escapando[0], "quem caiu no buraco sai dele"); confere(saltos == 0, "ninguem salta de lugar");
  bool alto = false; for (std::size_t k = 0; k < x.size(); ++k) alto |= std::isnan(x[k]); confere(!alto && Alloc::count() == al0, "nenhuma alocacao");
  float fx = x[1], fz = z[1]; p.update(DT); p.largar(1); const bool foi = p.destino(1, fx, fz, true, fx + 1, fz); for (int q = 0; q < 240 && foi; ++q) { p.update(DT); p.andar(1, fx, fz, DT, 4.f); }
  std::printf("fuga: %d, %.1f m\n", foi, double(std::hypot(fx - x[1], fz - z[1])));  confere(foi && std::hypot(fx - x[1], fz - z[1]) > 8.f, "foge da explosao");
  std::printf(falhas ? "FALHOU\n" : "peoes: tudo certo\n"); return falhas ? 1 : 0;
}
