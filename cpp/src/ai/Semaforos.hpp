#pragma once
#include "ai/RoadGraph.hpp"
#include "raylib.h"
#include <array>
#include <cstdint>
#include <vector>

/**
 * SEMÁFOROS nos cruzamentos de ruas largas da malha real (o mapa não traz os sinais: são escolhidos pela largura das
 * ruas que se cruzam, sempre os mesmos). Estado = função do relógio: nada guarda memória e nada aloca no laço.
 * Cada cruzamento tem dois grupos de sentido (a rua principal e a que cruza); enquanto um está verde o outro está vermelho.
 */
class Semaforos {
public:
  enum Luz : std::uint8_t { VERDE, AMARELO, VERMELHO };
  static constexpr int MAX = 96, MAX_POSTES = 400;
  static constexpr float VERDE_A = 13.f, VERDE_B = 10.f, AMARELO_S = 3.f, LIMPA = 1.5f, CICLO = VERDE_A + VERDE_B + 2 * (AMARELO_S + LIMPA); // s
  /** Refaz a lista quando a malha muda (quadro de carregamento). `altura`: chão. */
  void refazer(const RoadGraph &g, float (*altura)(void *, float, float), void *ud);
  void quadro(float t) { relogio = t; }
  /** Sinal do nó da malha, ou -1. */
  int noNo(std::uint32_t no) const { return no < doNo.size() ? doNo[no] : -1; }
  /** Sinal a até `raio` m de (x,z), ou -1. */
  int perto(float x, float z, float raio) const;
  /** Luz para quem anda no rumo (dx,dz) no cruzamento k. */
  Luz luz(int k, float dx, float dz) const { return luzGrupo(k, grupo(k, dx, dz)); }
  /** Recuo da linha de retenção: distância do centro do cruzamento. */
  float recuo(int k) const { return s[std::size_t(k)].recuo; }
  float x(int k) const { return s[std::size_t(k)].x; }
  float z(int k) const { return s[std::size_t(k)].z; }
  /** Sentido da rua principal (unitário). */
  Vector2 sentido(int k) const { return {s[std::size_t(k)].dx, s[std::size_t(k)].dz}; }
  int total() const { return n; }
  /** Postes dos sinais: x, raio, z. */
  template <class F> void forEachPoste(F &&f) const { for (int i = 0; i < np; ++i) f(Vector3{postes[std::size_t(i)].x, 0.2f, postes[std::size_t(i)].z}); }

  /** Modelo do Blender (tools/blender/mobiliario.py): poste com braço e as três lentes. */
  bool carregar(const char *arquivo);
  void descarregar();
  void desenhar(const Material &mat, const Camera3D &cam, float alcance) const;
private:
  struct Sinal { float x, z, dx, dz, recuo, fase; };
  struct Poste { float x, y, z, yaw; std::int16_t k; std::uint8_t g; };
  int grupo(int k, float dx, float dz) const { const Sinal &q = s[std::size_t(k)]; const float c = q.dx * dx + q.dz * dz; return c * c * 2 > dx * dx + dz * dz ? 0 : 1; }
  Luz luzGrupo(int k, int g) const;
  std::array<Sinal, MAX> s{};
  std::array<Poste, MAX_POSTES> postes{};
  std::vector<std::int16_t> doNo;
  int n = 0, np = 0;
  float relogio = 0;
  Mesh poste{}, posteLonge{}, lente[3]{};
};
