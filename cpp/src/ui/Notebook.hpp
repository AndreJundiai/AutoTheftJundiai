#pragma once
#include "game/Programador.hpp"
#include "render/Hud.hpp"
#include "ui/Simulador.hpp"
/**
 * NOTEBOOK DO PROGRAMADOR: a conversa com o Craudinho Códi à esquerda e as palavras para montar o prompt à direita (toque ou mouse). Dá para digitar no
 * teclado do computador ou no teclado da tela. Só tela e entrada: as regras são de game/Programador. Nada aloca com o jogo rodando.
 */
class Notebook {
public:
  /** Lê a entrada do quadro (coordenadas lógicas). Verdadeiro: o jogador fechou. */
  bool entrada(Programador &p, Vector2 m, bool clicou, int passo, bool ok, bool voltar, bool teclado);
  void desenhar(const Programador &p, const Hud::Fontes &f, float W, float H, float t);
  /** O projeto livre roda no simulador (chuva, sol e apagar também). */ void simular(Programador &p);
  Simulador sim;
private:
  /** Janela com o programa do cliente funcionando: só o que o prompt pediu aparece. */ void previa(const Programador &p, const Hud::Fontes &f, Rectangle r, float t) const;
  enum Botao : int { B_NADA, B_FECHAR, B_ENCOMENDA, B_CRIAR, B_ENVIAR, B_APAGA, B_LIMPA, B_TECLADO, B_ENTREGAR, B_CORRIGIR, B_OUTRA, B_INICIO, B_MAIS, B_CONVERSA, B_MUNDOS, B_APRENDI, B_TESTAR, B_PALAVRA = 100, B_LETRA = 200, B_PERGUNTA = 400, B_MUNDO = 440, B_REGRA = 450 };
  struct Bt { Rectangle r; int id; }; Bt bt[72]{}; int n = 0, foco = -1, pagina = 0, telaAntes = 0; bool letras = false;
  void mundos(const Programador &p, const Hud::Fontes &f, Rectangle con, Rectangle lad, float e, float t, float W);
  void apertar(Programador &p, int id, bool &fechou);
  void botao(const Hud::Fontes &f, Rectangle r, const char *t, int id, Color c, float tam = 14, bool ativo = true);
};
