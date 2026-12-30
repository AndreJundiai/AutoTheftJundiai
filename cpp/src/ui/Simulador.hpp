#pragma once
#include "raylib.h"
#include <array>
/**
 * SIMULADOR DO CRAUDINHO CÓDI: a janela do notebook onde o projeto livre (game/Programador) roda. Uma cena 3D pequena, desenhada numa textura, com o que o
 * jogador pediu: rampa com carrinho, bloco, torre, bola, letreiro, robô, palco, disco voador, fogos, estátua, fonte, chuva e sol. Nada disso existe na cidade:
 * é só a simulação na tela. Até MAX coisas; malhas e textura feitas na primeira vez que o notebook abre.
 */
class Simulador {
public:
  static constexpr int MAX = 10, LARG = 800, ALT = 450;
  struct Coisa { int tipo = -1; float x = 0, z = 0, giro = 0, tam = 1, nasceu = 0; Color cor{}; char texto[20] = ""; Matrix pose{}; };
  void carregar(); void descarregar();
  /** Põe `quantos` na cena; devolve quantos couberam. */
  int por(int tipo, int quantos, float tam, Color cor, const char *texto);
  void limpar() { coisa.fill(Coisa{}); chuva = 0; }
  /** Avança e desenha a cena na textura: fora de qualquer outro alvo de desenho. */
  void quadro(float dt, const Font &fonte);
  void desenhar(Rectangle r) const;
  bool vazio() const { return quantas() == 0 && chuva == 0; }
  int quantas() const { int n = 0; for (const Coisa &c : coisa) n += c.tipo >= 0; return n; }
  std::array<Coisa, MAX> coisa{}; float chuva = 0; // −1 sol forte · 1 chuva
private:
  Mesh malha[12]{}, braco{}, carrinho{}; Shader sh{}; Material mat{}; RenderTexture2D tela{}; float t = 0, longe = 12;
  void cena(const Font &fonte) const; void brilhos() const;
};
