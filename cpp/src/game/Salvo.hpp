#pragma once
#include <string>
/**
 * JOGO SALVO: um arquivo de texto de uma linha (o mesmo formato desde a fase 5; arquivos antigos continuam abrindo).
 *  - grava primeiro ao lado (`.novo`) e só então troca de nome: se o jogo cair no meio, o salvo anterior continua inteiro;
 *  - se o arquivo principal estiver ilegível, tenta o `.novo`.
 * Quem decide QUANDO gravar é o `Relogio`: na hora quando pedem, e a cada ESPERA s se algo mudou.
 */
namespace Salvo {
struct Dados {
  int missao = 0; float dinheiro = 0; unsigned long long visitados = 0;
  std::string decisoes; // escolhas da história ("na_cola:2,..."); vazio = nenhuma ou arquivo de antes
  std::string id; // missão pelo nome ("fim" = terminou); vazio = arquivo de antes das 12 missões
  bool operator==(const Dados &o) const { return missao == o.missao && visitados == o.visitados && id == o.id && decisoes == o.decisoes && dinheiro - o.dinheiro < 0.005f && o.dinheiro - dinheiro < 0.005f; }
};
/** Lê `arquivo`; false se não há nada aproveitável. */
bool ler(const std::string &arquivo, Dados &d);
/** Grava em `arquivo` sem nunca deixá-lo pela metade; false se o disco recusou (o anterior fica como estava). */
bool gravar(const std::string &arquivo, const Dados &d);
/** Jogo novo: apaga o salvo. */
void apagar(const std::string &arquivo);
/** Conta o tempo entre gravações automáticas. */
class Relogio {
public:
  static constexpr float ESPERA = 15.f;
  void ja() { t_ = 0; }
  bool hora(float dt) { if ((t_ -= dt) > 0) return false; t_ = ESPERA; return true; }
private:
  float t_ = ESPERA;
};
}
