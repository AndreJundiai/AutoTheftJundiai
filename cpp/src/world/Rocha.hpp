#pragma once
#include "map/Cava.hpp"
#include "raylib.h"
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Collision/Shape/Shape.h>
#include <array>
#include <cstdint>
#include <functional>
#include <vector>
/**
 * VOLUME DE ROCHA da pedreira: grade de 65 × 29 × 65 pontos, um byte cada (115 KB), com a distância até a superfície (positivo = rocha).
 * Dá para abrir buracos e túneis em qualquer direção. A malha ("surface nets") sai em 32 pedaços: só os que a escavação tocou são refeitos.
 * Aqui não há janela nem física ligada: tudo roda na thread de world/Pedreira. O formato, as camadas e as pedras vêm do FastNoise Lite,
 * pela semente do mundo.
 */
class Rocha {
public:
  static constexpr float V = 1.5f;                                   // m por quadradinho
  static constexpr int CX = 64, CY = 28, CZ = 64;                    // quadradinhos
  static constexpr int PX = 16, PY = 14, PZ = 16;                    // por pedaço
  static constexpr int NPX = CX / PX, NPY = CY / PY, NPZ = CZ / PZ, PEDACOS = NPX * NPY * NPZ, SOLTAS = PEDACOS; // SOLTAS: o "pedaço" das pedras espalhadas
  static constexpr int MAX_V = 1500, MAX_I = 9000;                  // teto por pedaço (o buffer da GPU tem esse tamanho)
  static constexpr int NX = CX + 1, NY = CY + 1, NZ = CZ + 1;
  /** Vértice como vai para a GPU: posição, normal 10-10-10-2, cor, uv e material em meio-float (o mesmo desenho de MeshData::upload). */
  struct Vert { float x, y, z; std::uint32_t n; std::uint8_t cor[4]; std::uint16_t uv[2], inf[2]; };
  static_assert(sizeof(Vert) == 28);
  struct Malha { int pedaco = -1; std::vector<Vert> v; std::vector<std::uint16_t> i; JPH::RefConst<JPH::Shape> forma; BoundingBox caixa{}; };
  /** Monta a pedreira. `natural(x, z)` = altura do relevo sem a cava. */
  void gerar(const Cava &c, std::uint32_t semente, const std::function<float(float, float)> &natural);
  bool pronta() const { return !d.empty(); }
  /** Tira uma bola de rocha de raio r. Devolve os pedaços tocados (um bit cada); 0 = não pegou nada. */
  std::uint32_t cavar(Vector3 p, float r);
  /** Rocha sem apoio cai: o que não se liga mais ao fundo some. Devolve os pedaços tocados e o meio do que caiu. */
  std::uint32_t desabar(Vector3 &meio, int &quantos);
  void malhar(int pedaco, Malha &sai) const;
  /** Altura da superfície mais alta em cada ponto da grade (NX × NZ). */
  void topos(float *sai) const;
  /** Há rocha neste ponto? (m para dentro da superfície; negativo = ar) */
  float densidade(Vector3 p) const;
  const Cava &onde() const { return cava; }
  /** Pedras espalhadas: f(x, z, raio em m). Não mudam depois de gerar(). */
  template <class F> void forEachSolta(F &&f) const { for (const Solta &s : soltas) f(s.x, s.z, 0.48f * s.t); }
  /** Pedra solta (0..2), de uns 60 cm: a mesma forma das espalhadas, para as que voam. */
  static void pedra(int qual, std::uint32_t semente, std::vector<Vector3> &v, std::vector<std::uint16_t> &i);
private:
  static constexpr float ESCALA = 32.f; // unidades por metro (cabe ±4 m num byte)
  std::size_t em(int i, int j, int k) const { return (std::size_t(j) * NZ + std::size_t(k)) * NX + std::size_t(i); }
  Vector3 no(int i, int j, int k) const { return {cava.x - Cava::MEIO + float(i) * V, cava.piso - Cava::FUNDO + float(j) * V, cava.z - Cava::MEIO + float(k) * V}; }
  bool fixo(int i, int j, int k) const { return j < 2 || std::min({i, k, CX - i, CZ - k}) * V < Cava::BEIRA; }
  static std::uint32_t bits(int i0, int j0, int k0, int i1, int j1, int k1);
  float ceu(Vector3 p, Vector3 n) const;
  void espalhar(Malha &sai) const;
  void fechar(Malha &m, bool colide) const;
  void cor(Vector3 p, Vector3 n, float luz, std::uint8_t *c) const;
  Cava cava; std::uint32_t semente = 1;
  std::vector<std::int8_t> d; std::vector<float> nat; // rocha; altura natural em cada coluna (o mato da beira)
  struct Solta { float x, z, t, giro; std::uint8_t qual; }; std::vector<Solta> soltas;
  std::vector<Vector3> pv[3]; std::vector<std::uint16_t> pi[3];
  mutable std::vector<std::uint8_t> visto; mutable std::vector<std::uint32_t> pilha;
};
