#pragma once
#include "game/Ambientes.hpp"
#include "raylib.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>
class Streamer; class RoadGraph; class Explosoes; class CityGenerator;
/** Como a aeronave caiu (game/Aeroporto escreve, o laço do jogo entrega aqui). */
struct Choque { Vector3 onde{}; float rumo = 0, vel = 0, descida = 0; bool heli = false, parede = false /* bateu em algo de pé */, forte = false, dele = false /* a aeronave era do jogador */; };
/**
 * QUEDAS DE AERONAVE: o que cada uma destruiu e quanto custou, para sempre. O prédio atingido vira escombro (map/Ruinas), o prejuízo sai do dinheiro
 * e o que falta vira dívida, e quem estava lá é sepultado no cemitério da cidade (game/Cemiterio). O jogador sempre escapa com vida.
 * Não cai: igreja, escola, hospital, shopping, aeroporto, lugar de missão, a casa do jogador e o que abre por dentro (PredioAlvo::firme).
 * Dados em data/quedas.json; o estado vai para o jogo salvo como texto.
 */
class Quedas {
public:
  static constexpr int MAX = 60, PREDIOS = 3, VITIMAS = 40;
  struct Queda { int dia = 0, cidade = 0 /* 0 = Jundiaí */, vitimas = 0, nPredios = 0; bool heli = false; float x = 0, z = 0, prejuizo = 0; std::array<Vector2, PREDIOS> predio{}; };
  struct Vitima { int quem = 0, dia = 0 /* da queda */, flores = -1 /* dia em que o jogador deixou flores */; };
  struct Pessoa { std::string nome, frase; int idade = 0; };
  struct Resultado { int predios = 0, vitimas = 0; float prejuizo = 0, pago = 0, divida = 0; bool aguentou = false; };
  bool carregar(const std::string &json);
  /** Lugares que não caem além dos do mapa (a casa do jogador): escrito pelo jogo antes de `cair`. */
  std::array<Vector2, 6> poupa{}; int nPoupa = 0;
  /** A queda aconteceu: derruba, cobra, anota a notícia e põe o jogador a salvo no chão. */
  Resultado cair(const Choque &c, Vivo &v, float &divida, Streamer &mapa, const RoadGraph &ruas);
  /** Pouso duro: só o conserto. Devolve quanto custou. */
  float conserto(Vivo &v, float &divida) const;
  /** Todo quadro: fogo e poeira enquanto o prédio vem abaixo. `raspa`: tremor da câmera a somar. */
  float update(float dt, Vector3 jogador, const Streamer &mapa, Explosoes &efeito);
  /** Prédios caídos de Jundiaí e da cidade ligada, para o mapa. */
  std::vector<Vector2> ruinas(const std::string &cidade) const;
  static int codigo(const std::string &cidade); // "" = 0
  /** O jogador está ao lado de um prédio que ele derrubou? O dia da queda, ou -1. */
  int aoLado(float x, float z) const;
  int total() const { return n; } int predios() const { int q = 0; for (int i = 0; i < n; ++i) q += q_[std::size_t(i)].nPredios; return q; } float prejuizo() const { return soma; }
  const Queda &queda(int i) const { return q_[std::size_t(i)]; }
  int mortos() const { return nV; } const Vitima &vitima(int i) const { return vit[std::size_t(i)]; } const Pessoa &pessoa(const Vitima &v) const { return gente[std::size_t(v.quem) % gente.size()]; }
  void florir(int i, int dia) { vit[std::size_t(i)].flores = dia; }
  const std::vector<std::string> &nomesCemiterio() const { return cemit; }
  std::string salvo() const; void abrir(const std::string &s); void zerar() { n = nV = 0; soma = 0; tFogo = 0; }
  float precoFlores = 12, precoAviao = 2500, precoHeli = 3800; std::string cidadeAgora; // nome da cidade ligada; vazio em Jundiaí
  bool ardendo() const { return tFogo > 0; }
private:
  std::vector<Pessoa> gente; std::vector<std::string> cemit; std::array<Queda, MAX> q_{}; std::array<Vitima, VITIMAS> vit{}; int n = 0, nV = 0; float soma = 0;
  float porM2 = 4, minimo = 500, maximo = 8000, custoConserto = 300, vidaDepois = 8;
  float tFogo = 0, tPo = 0; int nFoco = 0, estouros = 0; std::array<Vector3, PREDIOS + 1> foco{};
};
