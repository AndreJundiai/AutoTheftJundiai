// TESTE DA FOFOCA (`atj --teste-fofoca`): lógica do caso, sem janela. 1000 partidas com encontros sorteados: a conta
// que o jogador pode fazer aponta uma pessoa só, e é quem inventou. Um "jogador" que só usa o caderno vence.
#include "game/Fofoca.hpp"
#include <cstdio>
#include <random>
using namespace Fofoca;

int testeFofoca() {
  int falhas = 0;
  const auto conf = [&](const char *n, bool ok, long v) { std::printf("%s  %-58s %ld\n", ok ? "PASSOU" : "FALHOU", n, v); falhas += !ok; };
  { // toda mania desfeita volta ao começo
    long ruins = 0;
    for (int k = 0; k < MANIAS; ++k) for (int q = 0; q < N; ++q) for (int n = 1; n < 60; ++n) for (int l = 0; l < LUGARES; ++l) for (int d = 0; d < DIAS; ++d) {
      const Versao v{q, n, l, d}; Versao a;
      if (!desfaz(Mania(k), distorce(Mania(k), v), a) || !bate(a, v)) ++ruins;
    }
    conf("mania desfeita volta à versão ouvida", ruins == 0, ruins);
  }
  constexpr int PARTIDAS = 1000;
  std::mt19937 r(20261224);
  long unicas = 0, mania = 0, venceu = 0, contra = 0, isca = 0, completas = 0, ambiguo = 0, contraErrado = 0; long porImpostor[N]{};
  for (int p = 0; p < PARTIDAS; ++p) {
    Partida g; g.nova(std::uint32_t(p + 1), p % 3 == 0);
    ++porImpostor[g.impostor];
    const int iscado = int(r() % N);
    g.iscar(iscado);
    if (p % 4 == 1) { const int k = int(r() % N); g.prevenir(k); } // às vezes o jogador chega antes da fofoca
    bool sempre = true;
    for (int e = 0; e < 60; ++e) {
      const int a = int(r() % N), b = int(r() % N);
      g.encontro(a, b, int(r() % LUGARES));
      for (int i = 0; i < N; ++i) if (i != g.impostor && g.m[std::size_t(i)].sabe && !g.fecha(i)) sempre = false;
    }
    ambiguo += !sempre;
    int sabem = 0; for (const Morador &k : g.m) sabem += k.sabe;
    completas += sabem >= N - 1;
    bool umaSo = true;
    for (int i = 0; i < N; ++i) { Mania q{}; if (g.maniasPossiveis(i, &q) != 1 || q != g.m[std::size_t(i)].mania) umaSo = false; g.recontaFato(i); g.perguntar(i); }
    mania += umaSo;
    const int achei = g.peloCalculo(true); // só o caderno
    unicas += achei == g.impostor;
    bool voltou = false; for (const Morador &k : g.m) voltou |= k.ouviRetorno && k.retorno == iscado;
    isca += voltou == (iscado == g.impostor);
    for (int erro = 0; erro < p % 3 && erro < 2; ++erro) { int k = int(r() % N); while (k == g.impostor || g.m[std::size_t(k)].fora) k = (k + 1) % N; g.acusar(k); } // o final com 0, 1 e 2 injustiças
    if (g.fase == Fase::FINAL_RUIM) { ++contra; ++venceu; ++contraErrado; continue; }
    if (g.acusar(achei < 0 ? 0 : achei) != Resultado::CERTO) continue;
    int x; Versao v;
    if (!g.temContraBoato(&x, &v)) continue;
    ++contra;
    Partida h = g; Versao w = v; w.lugar = (w.lugar + 1) % LUGARES; contraErrado += h.contraBoato(x, w) == Resultado::ERRADO;
    venceu += g.contraBoato(x, v) == Resultado::CERTO && g.fase == Fase::FINAL_BOM;
  }
  conf("partidas com solução única pela conta (de 1000)", unicas == PARTIDAS, unicas);
  conf("todo inocente fecha em qualquer momento", ambiguo == 0, ambiguo);
  conf("a notícia do rádio revela a mania de cada um", mania == PARTIDAS, mania);
  conf("o boato chega a pelo menos 5 dos 6", completas > PARTIDAS * 95 / 100, completas);
  conf("isca só volta quando foi contada ao impostor", isca == PARTIDAS, isca);
  conf("sempre existe contra-boato que chega certo", contra == PARTIDAS, contra);
  conf("contra-boato errado não limpa ninguém", contraErrado == PARTIDAS, contraErrado);
  conf("jogador que só usa o caderno chega ao fim", venceu == PARTIDAS, venceu);
  long menor = PARTIDAS; for (long k : porImpostor) menor = k < menor ? k : menor;
  conf("impostor varia (o menos sorteado)", menor > PARTIDAS / 12, menor);
  { // final ruim: três injustiças
    Partida g; g.nova(7, true); int n = 0;
    for (int i = 0; i < N; ++i) if (i != g.impostor && g.fase == Fase::INVESTIGA) { g.acusar(i); ++n; }
    conf("acusar inocentes acaba com a confiança", g.fase == Fase::FINAL_RUIM, n);
  }
  std::printf("%s\n", falhas ? "REPROVADO" : "APROVADO");
  return falhas ? 1 : 0;
}
