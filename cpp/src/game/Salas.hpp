#pragma once
#include "physics/Physics.hpp"
#include "render/Acessorios.hpp"
#include "render/Multidao.hpp"
#include "ui/Baloes.hpp"
#include "world/Salas.hpp"
#include "raylib.h"
#include <array>
#include <cstdint>
/**
 * AMBIENTES FECHADOS: um de cada vez, montado ao entrar (tela preta) e liberado ao sair: malha, colisão e gente. Fica embaixo do lugar da porta,
 * longe do mapa; enquanto o jogador está dentro, a cidade não é simulada nem desenhada.
 * As pessoas são dados em arrays: cada uma tem um papel (world/Salas), anda por um grafo pequeno de pontos e nada aloca por quadro.
 */
class Salas {
public:
  static constexpr int N = 56, MAX_NOS = 64; static constexpr float FUNDO = 45.f; // m abaixo do chão da rua
  void criar(Multidao *m, const Shader &mundo);
  void descarregar(Physics &phys) { fechar(phys); }
  bool ativa() const { return planta.tipo != Planta::NENHUMA; }
  Planta::Tipo tipo() const { return planta.tipo; }
  const Planta &de() const { return planta; }
  /** Monta o ambiente embaixo de (x, y, z). Só com a tela preta. `limite`: quantas pessoas no máximo (aparelho fraco). */
  void abrir(Planta::Tipo t, float x, float y, float z, Physics &phys, int limite = N, bool comMorador = true);
  void fechar(Physics &phys);
  void update(float dt, float px, float pz);
  void desenhar(const Camera3D &cam, const Font &fonte, const Texture2D *tela = nullptr) const;
  /** Ação ao alcance do jogador (AcaoSala) ou 0; `texto`: a dica. */
  void renomear(const char *n) { planta.nome = n; }
  int acao(float px, float pz, const char **texto = nullptr) const;
  /** Lugar com este papel (o primeiro), ou nulo. */
  const Planta::Posto *lugar(std::uint8_t papel) const;
  const Planta::Posto *lugarPerto(std::uint8_t papel, float px, float pz) const;
  /** Morador assustado: 0 sem ninguém, 1 viu o jogador, 2 ligando, 3 a polícia já sabe. */
  int susto = 0; float tSusto = 0;
  Acessorios *acessorios = nullptr; // violões e malas
  Baloes baloes; int tosses = 0; float tosseEm = 0; // tosses: total (o jogo toca o som quando muda)
  // pessoas
  enum Fase : std::uint8_t { FICA, ANDA, CHEGA };
  std::array<bool, N> act{}, manca{}, mala{}, pressa{}; std::array<float, N> x{}, z{}, y{}, yaw{}, espera{}, fase{}; std::array<std::uint8_t, N> papel{}, estado{}, gesto{}; std::array<std::int16_t, N> modelo{}, posto{}, no{}, fim{};
  int vivos() const { int n = 0; for (bool a : act) n += a; return n; }
  /** Para quem conduz a cena (game/Culto, game/Aeroporto): põe alguém num lugar, manda andar até outro, tira de cena. */
  int nascer(int postoI, std::uint8_t pap, int mod, bool mancando = false);
  void mandar(int i, int postoI); void tirar(int i) { const auto k = std::size_t(i); act[k] = false; if (posto[k] >= 0) ocupado[std::size_t(posto[k])] = false; }
  bool livre(int postoI) const { return !ocupado[std::size_t(postoI)]; } int limite() const { return cabem; }
  /** Uma pessoa com o gesto pedido (o jogador usa a mesma tabela). `y`: sobe ou desce o corpo (joelhos). */
  static Multidao::Clipe pose(int gesto, Multidao &md, int i, float t, float &fase, float &y);
private:
  int cabem = N; bool andar(int i, float dt, float vel, float px, float pz); int sortearVisita(int i); void ambulancia(float dt); bool morador(int i, float dt, float px, float pz);
  unsigned sorte() { rng = rng * 1664525u + 1013904223u; return rng >> 8; }
  Planta planta; Mesh malha{}; JPH::BodyID corpo; Material mat{}; Multidao *md = nullptr; std::array<std::uint8_t, MAX_NOS * MAX_NOS> prox{};
  std::array<bool, 128> ocupado{}; // posto reservado
  float tAmb = 0; int amb = 0, ambP = -1, ambE = -1; unsigned rng = 77231; float tempo = 0;
};
