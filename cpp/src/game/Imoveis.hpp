#pragma once
#include "game/Parede.hpp"
#include "game/PlacesIndex.hpp"
#include "game/Portas.hpp"
#include <string>
#include <vector>
/**
 * IMÓVEIS DE VERDADE: casas anunciadas em Jundiaí (data/imoveis.json: rua, bairro, metragem e preço pedido, com a data da consulta). O ponto da rua vem do
 * índice de lugares do mapa, em tempo de execução; a porta vai para uma parede naquela rua, conferida pelo nome dela. Só a mais perto do jogador fica montada
 * (uma vaga em Portas); entrar, comprar e alugar é com game/Ambientes. A porta e o interior são imaginários: o anúncio não diz o número.
 */
class Imoveis {
public:
  static constexpr int VAGA = 10; static constexpr float ALCANCE = 150.f, TROCA = 32.f; // m: até onde procura a parede; longe disso da porta atual, outra mais perto pode tomar o lugar
  struct Imovel {
    std::string rua, bairro, norma /* Guia::chaveRua */; int m2 = 0, quartos = 0; float venda = 0, aluguel = 0;
    float x = 0, z = 0; bool ponto = false; Parede::Lugar l; int tentativas = 0; // onde a rua passa e a porta
    bool comprado = false; int ate = 0; // aluguel pago até este dia (0 = não alugado)
  };
  std::vector<Imovel> lista; std::string data; int diasAluguel = 30, hoje = 1;
  bool carregar(const std::string &arquivo);
  /** Avisa o índice de lugares quais ruas procurar (antes de ele começar). */
  void procurarRuas(PlacesIndex &idx) const;
  /** Uma vez por segundo, na rua. */
  void procurar(float px, float pz, const PlacesIndex &idx, const Streamer &mapa, const RoadGraph &g, const Physics &phys, const Portas &portas);
  int perto = -1; // o imóvel com a porta na rua agora
  const Imovel *atual() const { return perto >= 0 ? &lista[std::size_t(perto)] : nullptr; }
  bool meu(int i) const { return i >= 0 && (lista[std::size_t(i)].comprado || lista[std::size_t(i)].ate > hoje); }
  void comprar() { if (perto >= 0) lista[std::size_t(perto)].comprado = true; }
  void alugar() { if (perto >= 0) { Imovel &q = lista[std::size_t(perto)]; q.ate = std::max(q.ate, hoje) + diasAluguel; } }
  /** Aluguel que venceu desde a última olhada, ou nullptr. */
  const Imovel *venceu();
  /** Os `n` anúncios mais perto de (x, z), os do jogador primeiro. Devolve quantos. */
  int maisPerto(float x, float z, int *out, int n) const;
  /** "R$ 1.250.000" */ static const char *reais(float v, char *b, std::size_t n);
  /** Só o que é do jogador: "código da rua:comprado:dia;" (o código não depende da ordem da lista). */ std::string salvo() const; void abrir(const std::string &s);
private:
  static unsigned codigo(const std::string &n) { unsigned h = 2166136261u; for (const char c : n) h = (h ^ (unsigned char)c) * 16777619u; return h & 0xffffffu; }
  bool naRua(const Streamer &mapa, float x, float z, const std::string &norma) const;
};
