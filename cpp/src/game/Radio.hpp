#pragma once
#include "audio/Tocador.hpp"
#include "game/Noticiario.hpp"
#include "render/Hud.hpp"
#include <string>
#include <vector>
/**
 * RÁDIO DO CARRO. As estações vêm de data/radio/estacoes.json (lista para editar: ver LEIA-ME.md de lá). Cada uma é uma grade que se repete:
 * vinheta com o locutor → música → fala → música → …; a de notícias intercala o que o jogador fez, a cidade e a previsão do tempo.
 * O relógio é um só e nunca para: trocar de estação ou desligar não recomeça nada, como numa rádio de verdade.
 */
class Radio {
public:
  static constexpr float NOTICIA = 11.f; static constexpr int BOTOES = 5; // anterior, próxima, menos, mais, liga/desliga
  enum Botao : int { NADA, ANTERIOR, PROXIMA, MENOS, MAIS, LIGA };
  struct Parte { std::string titulo, artista, arquivo; float dur = 0; int noticia = 0; }; // noticia: 0 arquivo · 1 manchete · 2 tempo
  struct Estacao { std::string id, nome, freq, genero, link; std::vector<Parte> grade; float total = 0, comeca = 0; };
  int atual = 0; float vol = 0.7f; bool ligada = true; // guardados no jogo salvo
  bool carregar(const std::string &pasta);
  void descarregar();
  int estacoes() const { return int(est.size()); }
  const Estacao &de(int i) const { return est[std::size_t(i)]; }
  void apertar(int botao);
  /** `dentro`: dirigindo; `dist`: metros até o carro de onde o jogador saiu (som abafado que some); `chove`: previsão. */
  void update(float dt, bool dentro, float dist, const Noticiario &nt, bool chove);
  /** O que está tocando agora (para a tela e o teste). */
  const Parte *tocando() const { return est.empty() || parte < 0 ? nullptr : &est[std::size_t(atual)].grade[std::size_t(parte)]; }
  float relogio() const { return float(rel); } float noPonto() const { return pos; }
  const Tocador &som() const { return toc; }
  static void botoes(Rectangle *r, float W); static constexpr float ALTO = 46.f, LINHA = 28.f; // LINHA: a segunda linha da barra na tela estreita
  void desenhar(const Hud::Fontes &f, float W, int apertado, bool toque) const;
private:
  void achar(int &p, float &onde) const; void link(const char *url, float v);
  std::string pasta; std::vector<Estacao> est; Tocador toc; double rel = 0; int parte = -1, naEstacao = -1, seq = 0; float pos = 0, tMostra = 0; std::string linkAtual; float volLink = -1; std::string manchete;
};
