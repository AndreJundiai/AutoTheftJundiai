#pragma once
#include "map/Terrain.hpp"
#include "raylib.h"
#include "render/MeshData.hpp"
#include "world/Moldura.hpp"
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>
/**
 * PÁTIO DE ESTACIONAMENTO DO SHOPPING (céu aberto): escolhe na hora um retângulo livre de rua e de prédio na frente da fachada e monta ali o asfalto,
 * as vagas pintadas, o muro baixo, as duas cancelas, a guarita, o totem de pagamento, o lava-rápido e os postes. Nada de lugar gravado: só as medidas.
 * Medidas do pátio: `a` ao longo da fachada (0 = ponta da entrada) e `w` da ruazinha para fora. Quem conduz é game/Estacionamento.
 */
struct Patio {
  static constexpr float FUNDO = 22.f, FAIXA = 7.f /* faixas das pontas */, FILA = 5.f /* comprimento da vaga */, VAGA = 2.6f, MOTO_L = 1.3f, CANCELA = 4.5f /* w do braço */, VAO = 1.8f /* meia largura da passagem */;
  enum Tipo : std::uint8_t { COMUM, IDOSO, PCD, ELETRICA, MOTO, N_TIPOS };
  struct Vaga { float a = 0, w = 0, x = 0, y = 0, z = 0, yaw = 0; Tipo tipo = COMUM; char nome[8] = ""; };
  struct Ponto { float x = 0, y = 0, z = 0; };
  Moldura f{}; float u0 = 0, w0 = 0, L = 0, fundo = FUNDO, cancela = CANCELA, porta = 0 /* w em que se considera dentro */; std::array<float, 2> meio{}; /* a das cancelas: 0 entrada, 1 saída */ bool coberto = false; // garagem embaixo do prédio: as duas pistas são retas
  std::vector<Vaga> vagas; static constexpr float LONGE = 1e8f; /* não há */ Ponto totem, totem2{LONGE, 0, LONGE}, guarita, guarda, taxi{LONGE, 0, LONGE}, lava{LONGE, 0, LONGE}, elevador{LONGE, 0, LONGE}, manobrista{LONGE, 0, LONGE}, entrega; std::vector<Ponto> lampadas;
  struct Placa { float a, w, y; bool praFora; char nome[20]; float alto; }; std::vector<Placa> placas; // letreiros: quem os põe no mapa é o ChunkBuilder
  std::vector<Terrain::Plato> cortes; // o relevo e a grama saem daqui: o piso é o do pátio
  MeshData solo, obra; std::vector<float> cv; std::vector<std::uint32_t> ci; // só na montagem
  float centroCancela(int k) const { return meio[std::size_t(k)]; } // 0 entrada, 1 saída
  Vector3 p(float a, float w, float y = 0) const { return f.p(u0 + a, -(w0 + w), y); }
  void local(float x, float z, float &a, float &w) const { const float dx = x - f.ox, dz = z - f.oz; a = dx * f.ex + dz * f.ez - u0; w = -(dx * f.ix + dz * f.iz) - w0; }
  bool dentro(float x, float z, float folga = 0) const { float a, w; local(x, z, a, w); return a > -folga && a < L + folga && w > porta - folga && w < fundo + folga; }
  /** Direção do mundo para (da, dw) do pátio. */
  float rumo(float da, float dw) const { return f.yaw(da, -dw); }
  /** Altura do piso, na mesma grade do desenho e da colisão. */
  float alto(float a, float w) const { return piso ? piso->em(a / L, w / fundo) : 0.f; }
  std::shared_ptr<const Terrain::Rampa> piso;
};
namespace PatioShopping {
/** Este ponto está livre (sem rua, calçada ou prédio)? */
using Livre = std::function<bool(float, float)>; using Rua = std::function<bool(float, float)>; using Altura = std::function<float(float, float)>;
/** Acha o lugar na frente da moldura `f` e monta tudo. false = não cabe (o shopping fica sem pátio). */
bool montar(const Moldura &f, const Livre &livre, const Rua &rua, const Altura &altura, Patio &p);
}
