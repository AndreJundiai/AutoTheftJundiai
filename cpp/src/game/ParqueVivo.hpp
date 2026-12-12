#pragma once
#include "world/Parques.hpp"
#include "raylib.h"

class Streamer;
class Peds;

/**
 * Gente nos PARQUES VIVOS (a pista, os bancos e a praça vêm prontos do mapa: world/Parques).
 * No parque mais perto do jogador: caminhantes e corredores na pista (nos dois sentidos), gente sentada nos
 * bancos e parada ou acenando na praça. Quantidade pela hora (mais de dia). Posições calculadas da hora do jogo
 * a cada quadro — sem estado por pessoa, nada aloca.
 */
class ParqueVivo {
public:
  bool carregar(const std::string &caminho) { return cat.carregar(caminho); }
  const CatalogoParques &catalogo() const { return cat; }
  /** Escolhe o parque mais perto (até 250 m da borda) e em qual o jogador está. `hora` em horas (0..24). */
  void update(float dt, float px, float pz, float hora, const Streamer &mapa);
  void draw(const Peds &peds, const Material &mat, const Streamer &mapa, Vector3 cam) const;
  /** Nome do parque em que o jogador está (ou nullptr). */
  const char *dentroDe() const { return dentro && !dentro->nome.empty() ? dentro->nome.c_str() : nullptr; }
  /** Quantas pessoas há agora no parque ativo. */
  int pessoas() const;
private:
  CatalogoParques cat;
  const ParqueInfo *atual = nullptr, *dentro = nullptr;
  float t = 0, hora = 12;
};
