#pragma once
#include "game/Ambientes.hpp"
#include "game/Economia.hpp"
class Vehicle;
/**
 * BALCÃO DA OFICINA (etapa 3): peças, pintura e o próprio negócio, no painel de escolha do jogo. Só conversa entre `Economia` (regra),
 * `Painel` (tela) e o veículo parado perto da porta. O carro amassado continua sendo arrumado direto no E, como antes.
 */
class Comercio {
public:
  enum Dono : int { P_OFICINA = 20, P_PINTURA };
  /** A missão que libera já foi concluída? Sem missão (ou missão que este jogo não tem) = liberado. */
  using Feita = bool (*)(void *, const char *id);
  void ligar(Economia &e, Feita f, void *u) { eco = &e; feita = f; quem = u; }
  bool tudoLiberado = false; // só os testes ligam: como se todas as missões já estivessem feitas
  /** Abre o balcão para o veículo `indice` do jogador. */
  void oficina(const Vivo &v, Vehicle &carro, int indice);
  /** Opção escolhida nos painéis daqui. */
  void escolha(int op, const Vivo &v);
  /** A missão que ainda falta para este negócio; "" = liberado. */
  const std::string &falta(int negocio) const { static const std::string nada; const std::string &m = eco->negocios[std::size_t(negocio)].missao; return liberado(m) ? nada : m; }
  /** Compra o negócio ou recolhe o caixa dele, e escreve o recado. false = nada mudou. */
  bool negociar(int n, float &dinheiro, int dia, char *recado, std::size_t cap);
  /** Leva as peças compradas para a física do veículo. */
  static void montar(const Economia &e, Vehicle &carro, int indice, Physics &phys);
private:
  bool liberado(const std::string &missao) const { return tudoLiberado || missao.empty() || !feita || feita(quem, missao.c_str()); }
  Economia *eco = nullptr; Feita feita = nullptr; void *quem = nullptr; Vehicle *carro = nullptr; int indice = -1;
};
