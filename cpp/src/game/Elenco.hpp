#pragma once
#include "game/Missions.hpp"
#include "raylib.h"
#include <array>
#include <cmath>

class Multidao;
struct CameraRig;
class Physics;

/**
 * ELENCO DA HISTÓRIA EM 3D: põe no mundo o que as missões (game/Missions) descrevem em dados.
 *  - personagens esperando na calçada: olham para o jogador, acenam quando ele chega e gesticulam enquanto falam;
 *  - acompanhante: anda atrás do jogador a pé (pela trilha dele, então não atravessa parede), entra e sai do carro junto;
 *  - objetos da história: maleta, sacola, caixa de uva e envelope, na mão do André ou no chão para pegar;
 *  - o avião em fuga e a mesa do café, quando a etapa pede;
 *  - câmera de cinema durante as conversas (plano e contraplano, sempre do mesmo lado do eixo).
 * A missão não sabe nada daqui: esta classe só LÊ o estado dela. Vetores fixos, nada aloca no laço.
 */
class Elenco {
public:
  static constexpr int N = 10, TRILHA = 96, NA_CENA = 7; // pessoas ao mesmo tempo · pontos da trilha · presentes num encontro
  /** `altura`: piso (relevo + calçada) em (x,z). */
  using Altura = float (*)(void *ud, float x, float z);
  /** Tronco ou poste entre dois pontos (o mapa responde): a câmera das conversas foge deles. */
  bool (*tapado)(void *ud, Vector3 a, Vector3 b) = nullptr; void *tapadoUd = nullptr;
  void init();
  void unload();
  /** Depois de Missions::load e Multidao::load: liga cada personagem ao seu modelo. */
  void ligar(const Missions &m, Multidao *md);
  void update(float dt, const Missions &m, Vector3 jogador, float yawJog, bool dirigindo, float vel, const Physics &phys, Altura altura, void *ud);
  void draw(const Missions &m, const Material &mat, Vector3 jogador, float yawJog, bool aPe, Altura altura, void *ud) const;
  /** Um objeto da história largado no chão, fora das missões (o lixo da ronda na trilha). */
  void largado(Missions::Objeto o, const Material &mat, float x, float y, float z, float giro) const;
  /** Enquadra a conversa (chamar depois de CameraRig::update). Devolve false se não há cena. */
  bool camera(const Missions &m, CameraRig &rig, const Physics &phys, Vector3 jogador, Altura altura, void *ud) const;
  /** Rumo do jogador na conversa: de frente para quem está falando com ele. */
  float rumoDoJogador(Vector3 jogador, float atual) const { return focoOk ? std::atan2(focoX - jogador.x, focoZ - jogador.z) : atual; }
  int ativos() const { int n = 0; for (bool b : act) n += b; return n; }

private:
  int achar(int quem) const { for (int i = 0; i < N; ++i) if (act[std::size_t(i)] && quemE[std::size_t(i)] == quem) return i; return -1; }
  int vaga(Vector3 jogador) const;
  void virar(std::size_t k, float rumo, float dt);
  Multidao *md = nullptr;
  std::array<int, 32> modelo{}; // personagem → modelo da Multidao
  // atores
  std::array<bool, N> act{}, noCarro{};
  std::array<int, N> quemE{}, clipe{};
  std::array<float, N> x{}, y{}, z{}, yaw{}, fase{}, vel{};
  // trilha do jogador (o acompanhante pisa onde ele pisou)
  std::array<Vector2, TRILHA> trilha{};
  int nTrilha = 0, iniTrilha = 0;
  bool focoOk = false, focoSentado = false;
  float focoX = 0, focoZ = 0, rua = 0, t = 0;
  Mesh objetos[Missions::N_OBJETOS]{}, anel{}, mesa{}, cadeira{};
  std::array<bool, N> sentado{}; float mX = 0, mZ = 0, mR = 0; bool posta = false; // a mesa do café e quem está sentado nela
  float avY = 0; bool avVisto = false;                                          // altura suavizada do avião em fuga
};
