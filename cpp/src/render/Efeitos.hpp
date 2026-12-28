#pragma once
#include <array>
#include <cstdlib>
/**
 * EFEITOS VISUAIS que dá para ligar e desligar com o jogo aberto (menu de pausa → COMPARAR EFEITOS) para ver a diferença e o custo.
 * `ligado` = escolha do jogador na comparação (não é salva); `nivel` = quanto a qualidade atual usa de cada um (0 = não usa).
 * ATJ_EFEITOS=máscara (testes): bit i desligado apaga o efeito i.
 */
namespace Efeitos {
enum Efeito { LUZ_CEU, MATERIAIS, REFLEXO, FEIXE, AGUA, TECIDO, SOMBRA, BLOOM, OCLUSAO, RAIOS, N };
inline constexpr const char *NOME[N] = {"LUZ DO CÉU", "MATERIAIS", "REFLEXO NA RUA", "FEIXE DO FAROL", "ÁGUA DOS PNEUS", "DOBRAS DA ROUPA", "SOMBRA MACIA", "BRILHO (BLOOM)", "OCLUSÃO DOS CANTOS", "RAIOS DE SOL"};
/** Linhas: Baixo, Médio, Alto, Ultra. 1 = versão leve, 2 = completa. No celular o Alto usa a coluna do Médio nos que leem a imagem pronta. */
inline constexpr int NIVEL[4][N] = {
    {1, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {1, 0, 0, 0, 1, 0, 0, 0, 0, 0},
    {1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
    {2, 2, 2, 2, 2, 2, 2, 2, 2, 2}};
struct Estado {
  std::array<bool, N> ligado; int qualidade = 2; bool celular = false;
  Estado() { const char *e = std::getenv("ATJ_EFEITOS"); const int m = e ? std::atoi(e) : -1; for (int i = 0; i < N; ++i) ligado[std::size_t(i)] = (m >> i) & 1; }
  /** Usado nesta qualidade, neste aparelho (sem olhar a escolha da comparação). */
  int previsto(int i) const {
    const bool deTela = i == REFLEXO || i == BLOOM || i == OCLUSAO || i == RAIOS; // precisam das reduções ou da profundidade da cena
    if (deTela && celular && (qualidade < 3 || i != OCLUSAO)) return 0;
    return NIVEL[qualidade < 0 ? 0 : qualidade > 3 ? 3 : qualidade][i];
  }
  int nivel(int i) const { return ligado[std::size_t(i)] ? previsto(i) : 0; }
};
}
