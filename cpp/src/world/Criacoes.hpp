#pragma once
#include "physics/Physics.hpp"
#include "raylib.h"
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyID.h>
#include <array>
#include <string>
/**
 * COISAS CRIADAS PELO JOGADOR com o Cláudio Code (game/Programador): rampa, bloco, torre, bola, letreiro, robô, palco, disco voador, fogos, estátua e fonte.
 * Aparecem na rua com colisão de verdade (a bola rola), ficam no jogo salvo e os carros desviam. Até MAX; malhas feitas uma vez no carregamento.
 */
class Criacoes {
public:
  static constexpr int MAX = 10;
  struct Coisa { int tipo = -1; float x = 0, y = 0, z = 0, giro = 0, tam = 1, nasceu = 0; Color cor{}; char texto[20] = ""; JPH::BodyID corpo; Matrix pose{}; };
  void init(Physics &p) { fis = &p; }
  void malhas(); void descarregar();
  /** Põe uma coisa com a base em (x,y,z). Falso: já tem MAX (apague alguma). */
  bool por(int tipo, float x, float y, float z, float giro, float tam, Color cor, const char *texto);
  void limpar();
  void update(float dt);
  void desenhar(const Material &mat, const Camera3D &cam, const Font &fonte) const;
  /** Fogos e água, depois do que é opaco. */ void brilhos(const Camera3D &cam) const;
  /** Meia largura e meia profundidade no chão (o tamanho já conta); 0 = não ocupa a rua. */
  static Vector2 meia(int tipo, float tam);
  /** O que ocupa a rua: f(x, z, frenteX, frenteZ, meiaLargura, meioComprimento). */
  template <class F> void forEachNoChao(F &&f) const { for (const Coisa &c : coisa) if (c.tipo >= 0) if (const Vector2 m = meia(c.tipo, c.tam); m.x > 0) f(c.x, c.z, std::sin(c.giro), std::cos(c.giro), m.x, m.y); }
  int quantas() const { int n = 0; for (const Coisa &c : coisa) n += c.tipo >= 0; return n; }
  std::string salvo() const; void abrir(const std::string &s);
  std::array<Coisa, MAX> coisa{};
private:
  Physics *fis = nullptr; Mesh malha[12]{}, braco{}; float t = 0;
};
