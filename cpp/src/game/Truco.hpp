#pragma once
#include <array>
/**
 * TRUCO PAULISTA de dois, no bar: 40 cartas, vira, manilhas, três vazas, truco, seis, nove, doze e mão de onze. Primeiro a 12 pontos.
 * Só as regras e o adversário (que blefa às vezes); a tela é de ui/Passatempos. Ele só olha as próprias cartas e o que está na mesa.
 */
class Truco {
public:
  static constexpr int ALVO = 12;
  enum Fase : int { JOGAR /* sua vez */, ELE /* vez dele */, RESPONDER /* ele pediu truco */, ESPERA /* você pediu */, ONZE /* sua mão de onze */, FIM_VAZA, FIM_MAO, ACABOU };
  /** Carta: valor 0..9 (4 5 6 7 Q J K A 2 3) × 4 + naipe 0..3 (ouros, espadas, copas, paus); −1 = nenhuma. */
  static int valor(int c) { return c / 4; } static int naipe(int c) { return c % 4; } static const char *letra(int c) { static constexpr const char *L[] = {"4", "5", "6", "7", "Q", "J", "K", "A", "2", "3"}; return c < 0 ? "" : L[c / 4]; }
  void comecar(unsigned semente);
  void update(float dt);
  bool jogar(int qual); bool pedir(); void responder(int r /* 0 corre, 1 aceita, 2 aumenta */); void onze(bool joga);
  int forca(int carta) const { return valor(carta) == manilha() ? 10 + naipe(carta) : valor(carta); } int manilha() const { return (valor(vira) + 1) % 10; }
  bool podePedir(int quem) const { return vale < 12 && donoPedido != quem && pontos[0] < 11 && pontos[1] < 11; } static int proximo(int v) { return v == 1 ? 3 : v + 3; } static const char *nome(int v) { return v == 3 ? "truco" : v == 6 ? "seis" : v == 9 ? "nove" : "doze"; }
  /** Quem ganha a mão com estas vazas (0, 1, 2 = empate; −1 = não jogada): −1 = continua, 2 = ninguém. */ static int resultado(const std::array<int, 3> &v);
  std::array<std::array<int, 3>, 2> mao{}; std::array<int, 2> mesa{}, pontos{}; std::array<int, 3> vaza{}; int vira = 0, fase = JOGAR, vale = 1, nVaza = 0, comeca = 0, primeiro = 0, venceu = -1, pedido = 0; char recado[96] = "";
private:
  void dar(); void fecharVaza(); void fecharMao(int quem, bool correu); void vezDe(int quem) { fase = quem ? ELE : JOGAR; t = 0; } void pensar(); float mede() const; bool aumentar(int quem);
  template <class... A> void diz(const char *f, A... a); int donoPedido = -1, volta = 0; float t = 0; unsigned rng = 1; float acaso() { rng = rng * 1664525u + 1013904223u; return float(rng >> 8) * (1.f / 16777216.f); }
};
