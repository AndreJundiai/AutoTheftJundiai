#pragma once
#include "game/Sinuca.hpp"
#include "game/Truco.hpp"
#include "render/Hud.hpp"
#include <array>
#include <string>
/**
 * PASSATEMPOS DO BAR: escolha, tela e controle da sinuca e do truco (as regras são de game/Sinuca e game/Truco). Toque, mouse, teclado e controle.
 * Preço da ficha e prêmio em data/economia.json; quem chama soma `dinheiro` e salva quando `mudou`. Nada aloca com o jogo rodando.
 */
class Passatempos {
public:
  enum Tela : int { FECHADO, MENU, SINUCA, TRUCO }; enum Qual : int { J_SINUCA, J_TRUCO, JOGOS };
  struct Entrada { Vector2 m{}; bool clicou = false, segura = false; int passo = 0; bool ok = false, voltar = false; float gira = 0; /* setas: −1 a 1 */ };
  struct Placar { int vitorias = 0, derrotas = 0, dia = -1; /* último dia em que ganhou o prêmio */ };
  bool carregar(const std::string &economia);
  bool aberto() const { return tela != FECHADO; } void abrir(int hoje); void fechar() { tela = FECHADO; }
  void entrada(const Entrada &e, float dt, float &dinheiro); void desenhar(const Hud::Fontes &f, float W, float H, float dinheiro, bool toque);
  /** Começa uma partida (cobra a ficha). */ bool comecar(int qual, float &dinheiro);
  std::string salvo() const; void abrirSalvo(const std::string &s);
  unsigned fixa = 0; // teste: a mesma partida sempre (0 = sorteada pelo relógio)
  int tela = FECHADO; Sinuca sinuca; Truco truco; std::array<Placar, JOGOS> placar{}; float ficha = 4, premio = 20; bool mudou = false; float ganhou = 0; float ang = 0, forca = 0; // ang e forca: mira da sinuca
private:
  enum Botao : int { B_NADA, B_FECHAR, B_SINUCA, B_TRUCO, B_DE_NOVO, B_MENU, B_TACAR, B_MENOS, B_MAIS, B_PEDIR, B_CORRE, B_ACEITA, B_AUMENTA, B_JOGA_ONZE, B_CORRE_ONZE, B_CARTA /* +0..2 */ };
  struct Bt { Rectangle r; int id; }; Bt bt[16]{}; int n = 0, foco = -1, telaAntes = 0, hoje = 0; Rectangle mesa{}, barra{}; bool contou = false, puxando = false, oscila = false; float fase = 0; unsigned semente = 77;
  void botao(const Hud::Fontes &f, Rectangle r, const char *t, int id, Color c, float tam, bool ativo = true); void apertar(int id, float &dinheiro); void fim(int qual, bool venci, float &dinheiro);
  void desenharSinuca(const Hud::Fontes &f, Rectangle r, float e, bool toque); void desenharTruco(const Hud::Fontes &f, Rectangle r, float e);
  float escala() const { return mesa.width / Sinuca::C; }
};
