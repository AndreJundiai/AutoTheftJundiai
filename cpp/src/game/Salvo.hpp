#pragma once
#include <cmath>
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
  float divida = 0; // o que ficou devendo (multa, hospital)
  int dia = 0; float hora = 0; // data do jogo (dia 0 = arquivo de antes: começa do dia 1)
  bool casa = false; float casaX = 0, casaZ = 0; // casa comprada e o centro das casas da cidade
  bool casaCentro = false; // apartamento do Centro comprado
  int estacao = 0, volume = 7; bool radio = true; // rádio do carro
  int voo = 0, passagem = -1; // licenças de voo (1 avião, 2 helicóptero) e passagem comprada
  float fome = 100; // barriga: 100 cheia, 0 vazia (game/Fome)
  float hospital = 0; // parte da dívida que é do hospital
  std::string veiculos; // "último;rrggbb:frente:trás:esq:dir;…" (amassados em %); vazio = arquivo de antes
  std::string viagem; // onde está, viagens feitas e passagem (viagem/TravelManager::salvo); vazio = arquivo de antes
  std::string visual;   // roupa, cabelo, barba e tatuagem (Estilo::salvo); vazio = original
  std::string shopping; // compras, brindes e expulsão (CentroCompras::salvo)
  std::string economia; // peças da oficina e negócios (Economia::salvo); vazio = arquivo de antes
  std::string imoveis;  // casas reais compradas ou alugadas (Imoveis::salvo); vazio = nenhuma
  std::string trabalhos; // serviços feitos, medalhas e recordes (Trabalhos::salvo)
  std::string evolucao; // fôlego, força, direção, moto, respeito e corpo (Evolucao::salvo)
  std::string passatempos; // vitórias, derrotas e dia do prêmio (Passatempos::salvo)
  std::string oficio;   // programador: pontos, projetos e vez (Programador::salvo)
  std::string quedas;   // prédios derrubados, prejuízo e sepultados (Quedas::salvo)
  std::string id; // missão pelo nome ("fim" = terminou); vazio = arquivo de antes das 12 missões
  bool operator==(const Dados &o) const { return std::fabs(fome - o.fome) < 0.51f && casaCentro == o.casaCentro && imoveis == o.imoveis && trabalhos == o.trabalhos && oficio == o.oficio && quedas == o.quedas && evolucao == o.evolucao && passatempos == o.passatempos && visual == o.visual && economia == o.economia && shopping == o.shopping && viagem == o.viagem && veiculos == o.veiculos && std::fabs(hospital - o.hospital) < 0.01f && missao == o.missao && visitados == o.visitados && id == o.id && decisoes == o.decisoes && std::fabs(divida - o.divida) < 0.01f && voo == o.voo && passagem == o.passagem && dia == o.dia && casa == o.casa && estacao == o.estacao && volume == o.volume && radio == o.radio && std::fabs(casaX - o.casaX) < 0.1f && std::fabs(casaZ - o.casaZ) < 0.1f && std::fabs(hora - o.hora) < 0.5f && dinheiro - o.dinheiro < 0.005f && o.dinheiro - dinheiro < 0.005f; }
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
