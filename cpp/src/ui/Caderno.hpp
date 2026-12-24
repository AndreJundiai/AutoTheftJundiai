#pragma once
#include "game/Fofoca.hpp"
#include "raylib.h"
#include "render/Hud.hpp"
#include <array>
class Moradores;
/**
 * CADERNO DA FOFOCA: as telas do caso, por toque, mouse, números do teclado ou controle.
 *  - CONVERSA: o que dá para perguntar ou contar ao morador que está na sua frente;
 *  - NOTAS: o que cada um disse, a mania que você marcou e a versão com a mania desfeita ao lado de quem ele aponta;
 *  - CONTRA: montar a frase que precisa chegar certa à banca depois de duas manias;
 *  - FIM: quem inventou, por onde o boato andou e o resultado.
 * O caderno só mostra o que você já ouviu e faz a conta com a mania que VOCÊ escolheu: quem conclui é o jogador.
 */
class Caderno {
public:
  enum Tela : std::uint8_t { FECHADO, CONVERSA, NOTAS, CONTRA, FIM };
  enum Acao : std::uint8_t { NENHUMA, NOVO_CASO };
  Tela tela = FECHADO;
  int sel = 0, com = -1, marcado = -1;            // pessoa aberta nas notas; com quem fala; quem o GPS segue
  std::array<int, Fofoca::N> palpite{};           // mania marcada pelo jogador (-1: nenhuma)
  Caderno() { palpite.fill(-1); }
  void reiniciar() { palpite.fill(-1); tela = FECHADO; com = marcado = -1; sel = 0; confirma = false; viuFim = false; resposta[0] = 0; }
  bool aberto() const { return tela != FECHADO; }
  void conversar(int i, Moradores &m);
  void notas() { tela = NOTAS; foco = -1; }
  void fechar(Moradores &m);
  /** Lê a entrada do quadro (toque/mouse em coordenadas lógicas, números, setas do controle: passo e ok). */
  Acao entrada(Moradores &m, Vector2 mouse, bool clicou, int passo, bool ok, bool voltar);
  void desenhar(const Moradores &m, const Hud::Fontes &f, float W, float H, bool celular);
  /** Cartão pequeno na tela de jogo: confiança da cidade e o próximo passo. */
  void cartao(const Moradores &m, const Hud::Fontes &f, float px, float pz, float x, float y, float w);
  /** Nome em cima da cabeça dos conhecidos. */
  void nomes(const Moradores &m, const Hud::Fontes &f, const Camera3D &cam, float escala, float W, float H) const;
  /** Aperta um botão pelo número interno (também usado pelo teste automático). */
  Acao apertar(int id, Moradores &m);
  enum Botao : int { B_BOATO = 1, B_RADIO, B_SEGREDO, B_AVISAR, B_ACUSAR, B_CADERNO, B_FECHAR, B_VERDADE, B_PESSOA = 10, B_MANIA_ANT = 20, B_MANIA_PROX, B_GPS, B_CAMPO = 30, B_ENVIAR = 38, B_NOVO = 40 };
  Fofoca::Versao rascunho{};
private:
  struct Bt { Rectangle r; int id; };
  Bt bt[24]{}; int nBt = 0, foco = -1;
  bool confirma = false, viuFim = false, teclas = false;
  char resposta[256]{};
  bool botao(const Font &f, Rectangle r, const char *txt, int id, float tam, Color fundo, bool ativo = true);
  /** O próximo passo, em uma frase; `quem` recebe a pessoa para o GPS (-1: nenhuma). */
  const char *dica(const Moradores &m, float px, float pz, int &quem) const;
};
