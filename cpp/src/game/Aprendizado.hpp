#pragma once
#include <array>
#include <cstddef>
#include <string>
/**
 * O QUE O CRAUDINHO APRENDE com as páginas que faz: nada aqui é escrito por quem fez o jogo. Ele conta o que cada tipo de cliente (ramo) pediu e o que os
 * visitantes procuraram e não acharam; quando a conta se repete, vira padrão. Também aprende palavras do jogador: a palavra que ele não entendeu e que,
 * na correção, veio junto do que faltava. Tudo em vetores fixos; nada aloca (só `salvo`, ao gravar o jogo).
 */
class Aprendizado {
public:
  static constexpr int RAMOS = 8, PALAVRAS = 64, NOVAS = 24, TAM = 16, CERTO_COM = 3, NOVA_COM = 2;
  static constexpr float CERTEZA = 0.6f;
  struct Nova { char t[TAM] = ""; int palavra = 0, vezes = 0; };
  std::array<int, RAMOS> feitos{}; std::array<std::array<int, PALAVRAS>, RAMOS> viu{}; std::array<Nova, NOVAS> novas{}; int nNovas = 0, visitantes = 0;
  /** Página entregue: o que o cliente queria (um bit por palavra) e o que os visitantes mais sentiram falta (-1 = nada). */
  void fez(int ramo, unsigned long long queria, int faltou);
  /** Quanta certeza ele tem de que esse ramo quer isso (0..1); começa desconfiado. */
  float certeza(int ramo, int palavra) const { return float(viu[std::size_t(ramo)][std::size_t(palavra)] + 1) / float(feitos[std::size_t(ramo)] + 2); }
  bool sabe(int ramo, int palavra) const { return feitos[std::size_t(ramo)] >= CERTO_COM && certeza(ramo, palavra) >= CERTEZA; }
  int padroes() const;
  /** Palavras já aprendidas do jogador. */ int vocabulario() const;
  /** A palavra `t` (sem acento) apareceu quando faltava `palavra`. */ void ouviu(const char *t, int palavra);
  /** O que `t` quer dizer, se já aprendeu; -1 se não sabe. */ int traduz(const char *t) const;
  std::string salvo() const; void abrir(const char *s);
};
