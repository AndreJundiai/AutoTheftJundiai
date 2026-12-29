#pragma once
#include "raylib.h"
#include "world/Salas.hpp"
#include <array>
#include <cmath>
/** PORTAS dos ambientes fechados: onde ficam na rua, para onde levam e o texto do botão. Array fixo; quem descobre o lugar é o jogo (mapa em tempo de execução). */
struct Portas {
  static constexpr int N = 16; static constexpr float ALCANCE = 2.6f;
  struct Porta { Planta::Tipo tipo = Planta::NENHUMA; float x = 0, y = 0, z = 0, yaw = 0; const char *texto = ""; int id = 0; bool ok = false; bool livre = false; }; // yaw: para fora; livre: entra-se andando, sem E
  std::array<Porta, N> p{};
  int perto(float x, float z) const { int b = -1; float bd = ALCANCE; for (int i = 0; i < N; ++i) if (const Porta &q = p[std::size_t(i)]; q.ok && !q.livre) if (const float d = std::hypot(q.x - x, q.z - z); d < bd) { bd = d; b = i; } return b; }
};
