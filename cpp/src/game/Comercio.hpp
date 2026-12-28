#pragma once
#include "game/Ambientes.hpp"
#include "game/Economia.hpp"
#include "game/Estilo.hpp"
class Vehicle;
/**
 * BALCÃO DA OFICINA (etapa 3): peças, pintura e o próprio negócio, no painel de escolha do jogo. Só conversa entre `Economia` (regra),
 * `Painel` (tela) e o veículo parado perto da porta. O carro amassado continua sendo arrumado direto no E, como antes.
 */
class Comercio {
public:
  enum Dono : int { P_OFICINA = 20, P_PINTURA, P_ESTILO, P_ITENS };
  enum Onde : int { ROUPAS, BARBEARIA, CASA }; // em CASA só aparece o que já é do jogador
  /** A missão que libera já foi concluída? Sem missão (ou missão que este jogo não tem) = liberado. */
  using Feita = bool (*)(void *, const char *id);
  void ligar(Economia &e, Estilo &s, Feita f, void *u) { eco = &e; est = &s; feita = f; quem = u; }
  bool tudoLiberado = false; // só os testes ligam: como se todas as missões já estivessem feitas
  /** Abre o balcão para o veículo `indice` do jogador. */
  void oficina(const Vivo &v, Vehicle &carro, int indice);
  /** Loja de roupas, barbearia ou guarda-roupa: primeiro o que trocar, depois a lista. */
  void estilo(const Vivo &v, Onde o);
  bool roupaNova = false; // trocou de roupa (o jogo lê e limpa: despista a polícia)
  /** Opção escolhida nos painéis daqui. */
  void escolha(int op, const Vivo &v);
  bool liberado(const std::string &missao) const { return tudoLiberado || missao.empty() || !feita || feita(quem, missao.c_str()); }
  /** A missão que ainda falta para este negócio; "" = liberado. */
  const std::string &falta(int negocio) const { static const std::string nada; const std::string &m = eco->negocios[std::size_t(negocio)].missao; return liberado(m) ? nada : m; }
  /** Compra o negócio ou recolhe o caixa dele, e escreve o recado. false = nada mudou. */
  bool negociar(int n, float &dinheiro, int dia, char *recado, std::size_t cap);
  /** Leva as peças compradas para a física do veículo. */
  static void montar(const Economia &e, Vehicle &carro, int indice, Physics &phys);
private:
  void itens(const Vivo &v, int g);
  Estilo *est = nullptr; Onde onde = ROUPAS; int grupo = 0;
  Economia *eco = nullptr; Feita feita = nullptr; void *quem = nullptr; Vehicle *carro = nullptr; int indice = -1;
};
