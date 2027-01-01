#pragma once
#include "ai/RoadGraph.hpp"
#include "map/Sitios.hpp"
#include "raylib.h"
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyID.h>
#include <array>
#include <vector>
class Multidao;
class Physics;
class Streamer;

/**
 * A VIDA NAS ESTRADAS DE TERRA: gente de bicicleta, a cavalo, de trator e a pé passando por elas, e nos sítios (map/Sitios) os
 * moradores, as vacas, o cavalo solto e as galinhas.
 * Estado em arrays; cada vaga tem um tipo fixo. Os bichos dos sítios são uma conta do relógio (como em game/LagoVivo).
 * Ninguém se machuca aqui: quem vem na estrada encosta para o carro passar, e os bichos são corpos que não se ferem.
 * Nada aloca no laço: a malha das estradas só é refeita quando um bloco do mapa entra ou sai.
 */
class VidaRoca {
public:
  enum Tipo : int { BICICLETA, CAVALEIRO, TRATORISTA, A_PE };
  static constexpr int N = 10, SITIOS = 3, GADO = 4, GALINHAS = 6;
  static constexpr std::array<Tipo, N> TIPO = {BICICLETA, CAVALEIRO, A_PE, TRATORISTA, BICICLETA, CAVALEIRO, BICICLETA, A_PE, CAVALEIRO, BICICLETA};
  void iniciar(Physics &phys);
  void descarregar(Physics &phys);
  /** `vx, vz`: velocidade do jogador (m/s); `dirigindo`: está num veículo. */
  void update(float dt, float hora, float chuva, Vector3 jogador, float vx, float vz, bool dirigindo, const Streamer &mapa, Physics &phys);
  void draw(Multidao &md, const Material &mat, Vector3 cam);
  int passando() const { int n = 0; for (const bool a : act) n += a; return n; }
  int sitiosPerto() const { return nS; }
  const SitioInfo &sitio(int k) const { return perto[std::size_t(k)]; }
  const RoadGraph &estradas() const { return g; }
  std::array<bool, N> act{}; std::array<float, N> x{}, y{}, z{}, yaw{}, vel{};
  /** Onde está o bicho `k` (0 a GADO − 1) do sítio `s` agora; `come`: 1 = de cabeça baixa no capim. */
  Vector3 gado(int s, int k, float &rumo, float &anda, float &come) const;
private:
  bool nascer(int i, Vector3 j, float de, float ate, const Streamer &mapa);
  void sair(int i, Physics &phys);
  int seguinte(int i, std::uint32_t no);
  float frand() { rng = rng * 1664525u + 1013904223u; return float(rng >> 8) / 16777216.f; }
  struct Quadrupede { Mesh corpo{}, pernas[2]{}, cabeca{}; Vector3 pescoco{}; float baixa = 0; };
  enum Bicho : int { VACA, CAVALO, N_BICHOS };
  void bicho(int b, const Material &mat, const Matrix &m, float passo, float anda, float come) const;
  std::array<Quadrupede, N_BICHOS> forma{}; Mesh sela{}, galinha{}, enxada{};
  RoadGraph g; std::vector<const std::vector<RoadPiece> *> listas; std::uint32_t versao = ~0u; bool encher = true;
  std::array<int, N> aresta{}, sentido{}; std::array<float, N> t{}, lado{}, inclina{}, passo{};
  std::array<JPH::BodyID, N> corpo{}; std::array<JPH::BodyID, SITIOS * GADO> corpoGado{}; std::array<bool, SITIOS * GADO> gadoFora{};
  std::array<SitioInfo, SITIOS> perto{}; int nS = 0;
  const Streamer *mapa_ = nullptr; Vector3 jog{}; float relogio = 0, hora_ = 12, chuva_ = 0, espera = 0; unsigned rng = 4711;
};
