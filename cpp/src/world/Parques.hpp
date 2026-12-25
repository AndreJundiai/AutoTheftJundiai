#pragma once
#include "render/MeshData.hpp"
#include "raylib.h"
#include <cstdint>
#include <string>
#include <algorithm>
#include <functional>
#include <vector>

class Terrain;

/**
 * PARQUES VIVOS perto do Empório Dom Olívio (porte de dados: `src/map/parques.json`).
 *
 * A área verde REAL do mapa (Overture land_use) ganha, na thread de carregamento do bloco: pista de caminhada que
 * contorna o parque por dentro, bancos virados para a pista, postes (acendem à noite), dois quiosques e, nos
 * especiais (o Parque da Uva), o pavilhão da Festa da Uva e um monumento de cacho de uva na praça central.
 * Sai um `ParqueInfo` (pista, bancos, praça) que o game/ParqueVivo usa para pôr gente: tudo calculado pela hora,
 * sem estado por pessoa e sem alocação no laço.
 */

/** Um parque especial (achado pelo nome da área ou por um lugar do Guia dentro dela). */
struct ParqueEspecial {
  std::string nome, lugar;          // nome no HUD; id do lugar no Guia (LugaresJundiai.json)
  std::vector<std::string> palavras; // casam com o nome da área (sem acento, minúsculo)
  bool monumentoUva = false, pavilhao = false, estufa = false; // estufa: de vidro, com canteiros de flores em volta da praça
  float raio = 0;                   // 0 = o do catálogo
  int pessoasDia = 0;
};

/** Catálogo lido de parques.json (uma vez; depois só leitura, inclusive pelas threads). */
struct CatalogoParques {
  float raioMax() const { float r = raio; for (const ParqueEspecial &e : especiais) r = std::max(r, e.raio); return r; }
  bool carregar(const std::string &caminho);
  float raio = 1600.f, areaMin = 5000.f, recuo = 9.f, bancoCada = 16.f;
  Color pista{176, 96, 78, 255};
  int pessoasDia = 22, pessoasNoite = 6;
  std::vector<ParqueEspecial> especiais;
};

/** Pontos de jogo de um parque montado (coordenadas do mundo). */
struct ParqueInfo {
  bool temEstufa = false; float estufaX = 0, estufaZ = 0; // as árvores sorteadas não caem em cima dela nem dos canteiros
  static constexpr int MAX_PISTA = 64, MAX_BANCOS = 24;
  struct Banco { float x, z, yaw; };
  std::string nome;                  // "Parque da Uva" ou o nome da área (pode ser vazio)
  Vector2 pista[MAX_PISTA]{};        // laço fechado da pista de caminhada
  float acum[MAX_PISTA + 1]{};       // comprimento acumulado (m) até cada ponto; acum[n] = volta inteira
  int nPista = 0;
  Banco bancos[MAX_BANCOS]{};
  int nBancos = 0;
  float pracaX = 0, pracaZ = 0;      // praça central (monumento/quiosques)
  float cx = 0, cz = 0, raio = 0;    // círculo que cobre o parque
  std::vector<Vector2> contorno;     // contorno da área (dentro/fora)
  int pessoasDia = 22, pessoasNoite = 6;
  bool especial = false;
  /** Ponto da pista a `s` metros do início (dá a volta) e o rumo (yaw) naquele trecho. */
  Vector2 naPista(float s, float &yaw) const;
  bool dentro(float x, float z) const;
};

namespace ParqueGeo {
/**
 * Monta pista, bancos, postes, quiosques (e, se especial, pavilhão e monumento) do parque de contorno `pts`
 * (y ignorado). Malha em `m` (iluminada pelo sol), colisão em cv/ci. False (nada escrito) se não cabe a pista.
 */
bool montar(const CatalogoParques &cat, const Terrain &ter, const std::vector<Vector3> &pts, int especial, std::uint32_t semente, const std::function<bool(float, float)> &livre,
            MeshData &m, std::vector<float> &cv, std::vector<std::uint32_t> &ci, ParqueInfo &info);
}
