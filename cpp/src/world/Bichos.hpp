#pragma once
#include "raylib.h"
#include "render/Frustum.hpp"
#include <array>
class Streamer;
/**
 * BICHOS DA SERRA: só dentro da mata e perto do jogador. Espécies que constam das listas de fauna da Serra do Japi:
 * quati (bando no chão, de rabo em pé), serelepe (esquilo pequeno, corre aos arrancos) e bugio (sentado na copa).
 * São tímidos: fogem de quem chega perto e somem na mata. Ninguém ataca, ninguém pode ser caçado.
 * Estado em arrays; formas feitas em código (nenhum arquivo de fora).
 */
class Bichos {
public:
  static constexpr int N = 8;
  enum Tipo : int { QUATI, SERELEPE, BUGIO };
  void criar(const Shader &mundo);
  void update(float dt, float px, float pz, float velJog, bool dirigindo, bool noite, const Streamer &mapa);
  void desenhar(const Camera3D &cam) const;
  void descarregar();
  int ativos() const { int n = 0; for (const bool a : act) n += a; return n; }
  std::array<bool, N> act{}; std::array<int, N> tipo{}; std::array<float, N> x{}, y{}, z{};
private:
  std::array<float, N> rumo{}, vel{}, relogio{}, fase{}, foge{};
  float espera = 0; unsigned rng = 77;
  float frand() { rng = rng * 1664525u + 1013904223u; return float(rng >> 8) / 16777216.f; }
  struct Forma { Mesh corpo{}, rabo{}, pernas[2]{}; Vector3 raizRabo{}; };
  std::array<Forma, 3> formas{}; Material mat{}; bool ok = false;
};
