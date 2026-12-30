#pragma once
#include "game/CarModels.hpp"
#include "ai/TiposRua.hpp"
#include <array>
#include <string>
#include <vector>
class Guia; class PlacesIndex;
/**
 * REGIÕES de Jundiaí: Centro, terminais, comércio, parques, zona rural e serra têm movimento, carros, pessoas e som próprios; o resto é "bairro", como sempre foi.
 * Só dados (chave "regioes" de src/npcs/profissoes.json): cada região é um raio em volta de lugares do Guia, achados no mapa em tempo de execução.
 * Os números multiplicam as chances de ai/Traffic e ai/TiposRua; a quantidade nunca passa do limite da qualidade escolhida.
 */
class Regioes {
public:
  struct Perto { int guia = -1; float raio = 0; };
  struct Regiao { std::string id, nome; std::vector<Perto> onde; float gente = 1, carros = 1, mata = 0 /* pássaros e vento, 0..1 */; std::array<float, std::size_t(CarType::COUNT)> frota{}; std::array<float, TiposRua::MAX> tipos{}; };
  /** false = sem regiões: a cidade toda é "bairro". */ bool carregar(const std::string &arquivo, const Guia &g, const TiposRua &t);
  /** Região de (x,z); confere uma vez por segundo. true = mudou. */ bool update(float dt, float x, float z, const PlacesIndex &onde, bool fora);
  /** -1 = bairro comum. */ int atual = -1; int qual(float x, float z, const PlacesIndex &onde) const; const Regiao *aqui() const { return atual < 0 ? nullptr : &lista[std::size_t(atual)]; }
  float gente = 1, carros = 1, mata = 0; // já suavizados
  std::vector<Regiao> lista;
private:
  float t = 0;
};
