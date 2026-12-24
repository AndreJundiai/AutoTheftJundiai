#pragma once
#include <array>
#include <cstdint>
/**
 * FOFOCA — a lógica do caso, sem desenho e sem relógio do sistema (testável sozinha: `atj --teste-fofoca`).
 *
 * Um dos 6 moradores inventou um boato. O boato só passa quando DOIS moradores se encontram no mapa (quem decide o
 * encontro é game/Moradores). Cada um reconta SEMPRE com a mesma mania (Mania), uma regra fixa:
 *     versão que ele diz = mania(versão que ele ouviu)
 * Logo dá para desfazer: `desfaz(mania, o que ele disse)` tem de ser igual ao que a pessoa que ele aponta diz.
 * Para todo inocente a conta fecha; para quem inventou, não (ninguém disse aquilo a ele). É a solução única.
 *
 * Garantia: `encontro` só deixa o boato passar se, depois disso, a conta continuar apontando UMA pessoa só.
 */
namespace Fofoca {
constexpr int N = 6, LUGARES = 5, DIAS = 7;
constexpr int ALGUEM = -1;  // nome escondido por quem conta ("uma pessoa aí")
constexpr int QUALQUER = -2; // ao desfazer: não dá para saber que nome era
enum class Mania : std::uint8_t { DOBRA, MAIS_CINCO, TROCA_LUGAR, CULPA_VIZINHO, ESCONDE_NOME, ADIANTA_DIA };
constexpr int MANIAS = 6;

/** Uma versão do boato: quem fez, quantas caixas, onde, em que dia. */
struct Versao {
  int quem = 0, numero = 0, lugar = 0, dia = 0;
  bool operator==(const Versao &o) const { return quem == o.quem && numero == o.numero && lugar == o.lugar && dia == o.dia; }
};
Versao distorce(Mania m, Versao v);
/** A versão antes da mania; false se é impossível (metade de número ímpar, por exemplo). */
bool desfaz(Mania m, const Versao &v, Versao &antes);
/** As duas podem ser a mesma frase? (QUALQUER combina com todos.) */
bool bate(const Versao &a, const Versao &b);

/** Valores de ajuste do caso. */
struct Ajuste {
  float confianca = 100, espalhou = 5, porMinuto = 1.5f, isca = 5, erroAcusar = 35, erroContra = 12, contraMim = 4, preveniu = 3;
  int reageCom = 3; // o impostor reage quando o jogador já ouviu tantas versões
};

enum class Fase : std::uint8_t { INVESTIGA, LIMPA, FINAL_BOM, FINAL_RUIM };
enum class Resultado : std::uint8_t { NADA, CERTO, ERRADO };

struct Morador {
  Mania mania{};
  bool sabe = false, prevenido = false, fora = false; // fora: acusado injustamente, não fala mais com você
  Versao ouviu, disse;     // o que chegou a ele e o que ele conta
  int fonte = -1;          // de quem ouviu de verdade (-1: inventou)
  int alega = -1;          // de quem DIZ que ouviu
  int lugar = -1;          // onde ouviu
  bool contraVoce = false, avisouContra = false; // ouviu que foi VOCÊ quem inventou
  int isca = -1;           // segredo que você contou a ele
  int retorno = -1;        // segredo de outra pessoa que chegou aos ouvidos dele
  // caderno: só o que o jogador já ouviu
  bool ouvi = false, ouviFato = false, ouviRetorno = false;
};

class Partida {
public:
  Ajuste aj;
  std::array<Morador, N> m{};
  Fase fase = Fase::INVESTIGA;
  float confianca = 100, tempo = 0;
  Versao fato, original, verdade; // fato: notícia do rádio (verdadeira); original: o boato inventado; verdade: a contar no fim
  int impostor = 0, transmissoes = 0, seguradas = 0, erros = 0;
  bool reagiu = false;

  /** Começa. `primeira`: manias de fábrica (ligadas à pessoa); depois elas são sorteadas a cada partida. */
  void nova(std::uint32_t semente, bool primeira);
  void passar(float seg);
  /** Dois moradores se encontraram em `lugar`. Devolve quem acabou de ouvir o boato (-1: ninguém). */
  int encontro(int a, int b, int lugar);

  // ---- conversas do jogador ----
  /** Está pronto para falar? (quem ouviu que foi você desconfia na primeira vez) */
  bool desconfia(int i);
  /** Pergunta do boato: false se ele ainda não ouviu nada. Anota no caderno. */
  bool perguntar(int i);
  /** Como ele reconta a notícia do rádio (mostra a mania). */
  Versao recontaFato(int i) { m[std::size_t(i)].ouviFato = true; return distorce(m[std::size_t(i)].mania, fato); }
  /** "Não acredite no que vão te contar": só funciona antes do boato chegar. */
  bool prevenir(int i);
  /** Conta um segredo só para ele (boato-isca): o impostor espalha, os outros guardam. */
  bool iscar(int i);
  Resultado acusar(int i);
  /** Contra-boato: diga `v` a `x`; ele conta ao confidente, que leva à banca. */
  int confidente(int x) const;
  Versao chegaNaBanca(int x, const Versao &v) const;
  Resultado contraBoato(int x, const Versao &v);

  // ---- a conta, só com o que dá para ouvir ----
  /** A história de i fecha com a de quem ele aponta? */
  bool fecha(int i) const;
  /** Único morador cuja história não fecha entre os que sabem o boato (-1: nenhum ou mais de um). `soCaderno`: usa apenas o que o jogador já ouviu. */
  int peloCalculo(bool soCaderno = false) const;
  /** Manias que explicam como i recontou a notícia (deve ser uma só). */
  int maniasPossiveis(int i, Mania *qual = nullptr) const;
  /** Existe contra-boato que chega certo com quem sobrou? */
  bool temContraBoato(int *x = nullptr, Versao *v = nullptr) const;

private:
  std::uint32_t rng = 1;
  std::uint32_t sorteia(std::uint32_t n) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng % n; }
  void perde(float quanto);
};
}
