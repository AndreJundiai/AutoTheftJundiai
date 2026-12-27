#pragma once
#include "raylib.h"
#include <cstdint>
#include <string>
#include <vector>
/**
 * RECEITA DE UMA CIDADE (sistema de viagem): o objeto de dados pequeno de onde a cidade inteira é construída por viagem/CityGenerator.
 * Vem de data/cidades/<id>.json. Posições em metros do jogo a partir do centro da cidade (x = leste, z = sul), já comprimidas pela `escala`:
 * direção e proporção são as reais, o tamanho não. Mesma receita + mesma semente = mesma cidade.
 */
struct CityRecipe {
  struct Bairro {
    enum Tipo : std::uint8_t { CASA, SOBRADO, MISTO, PREDIO, TORRE, GALPAO } tipo = MISTO;
    std::string nome; float x = 0, z = 0, raio = 300, angulo = 0 /* rad */, quadraU = 110, quadraV = 80, densidade = 0.9f, comercio = 0.4f; int andMin = 1, andMax = 4;
  };
  struct Via { std::string nome, classe; std::vector<Vector2> p; };
  struct Area { std::string nome; std::vector<Vector2> p; };
  struct Morro { float x, z, alt, raio; };
  /** `confirmado` = false: nome ou lugar sem certeza; o jogo avisa. */
  struct Aeroporto { std::string nome, codigo, municipio, regiao, tipo, porte; float direcao = 0, distanciaKm = 0; bool confirmado = false; std::vector<std::string> acessos;
    float tx = 0, tz = 0, tl = 100, tp = 40, ta = 12, giro = 0 /* rad: para onde o terminal está virado */; std::vector<Vector2> pista, taxi, patio, area; };
  /** Volume de um ponto marcante: caixa (l × p), cilindro (r) ou anel (rExt/rInt), em metros a partir do ponto. */
  struct Parte { float x = 0, z = 0, l = 0, p = 0, r = 0, rExt = 0, rInt = 0, alt = 6; std::string classe; };
  struct Marco { std::string nome, tipo; float x = 0, z = 0, giro = 0; std::vector<Parte> partes; };
  struct Servico { std::string nome, categoria; float x = 0, z = 0, l = 20, p = 16; int andares = 2; };
  struct Comercio { std::string categoria; int peso = 1; std::vector<std::string> nomes; };

  std::string id, nome, estado, pais, idioma, sotaque, clima, maoDeDirecao, policia, simbolo = "R$"; int versao = 1; std::uint32_t seed = 1; float porReal = 1, precos = 1, fuso = 0, escala = 0.4f, distanciaKm = 500 /* de Jundiaí, em linha reta */;
  std::vector<std::string> ruas; // nomes das ruas dos bairros, no idioma do lugar (vazio = os do gerador)
  std::vector<Color> cores; float arvoresRua = 1, florida = 0; Color flor{143, 107, 179, 255};
  float base = 3, margem = 250; std::vector<Morro> morros;
  std::vector<Area> agua, parques; std::vector<Via> avenidas; std::vector<Bairro> bairros; std::vector<Aeroporto> aeroportos; std::vector<Marco> marcos; std::vector<Servico> servicos; std::vector<Comercio> comercios;

  /** Lê o arquivo; falso (e a causa em `erro`) se faltar o essencial. */
  bool carregar(const std::string &arquivo, std::string *erro = nullptr);
};
