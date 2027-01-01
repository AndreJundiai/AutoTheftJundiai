#pragma once
#include "game/CarModels.hpp"
#include "raylib.h"
#include "world/Emporio.hpp"
#include <array>
#include <vector>
class Acessorios;
class Multidao;
class Physics;

/**
 * A VIDA DO EMPÓRIO DA RESENHA (o prédio é de world/Emporio): carros de clientes nas vagas, gente na pracinha e nas mesas da frente,
 * clientes que estacionam, pegam cesta, escolhem nas prateleiras, passam no caixa e voltam com a sacola, operadores de caixa e padeiro.
 * Cada cliente segue um ROTEIRO de pontos (dados) e a posição sai do relógio: só o relógio muda, nada aloca no laço.
 */
class EmporioVivo {
public:
  /** Monta roteiros, malhas da cesta e da sacola e os carros parados. `vagaBoa(ud, x, z)`: a rua do mapa não corta a vaga. */
  void iniciar(const Emporio &dom, Physics &phys, bool (*vagaBoa)(void *, float, float), void *ud);
  void descarregar(Physics &phys);
  /** Há carro de cliente nesta vaga? (as do jogador ficam nas livres) */
  bool ocupada(int vaga) const { return cheia[std::size_t(vaga)]; }
  void update(float dt, float hora, Vector3 jogador);
  /** `jogadorPagando`: o caixa 1 atende o jogador. */
  void draw(Multidao &md, Acessorios *ac, const Material &mat, Vector3 cam, bool jogadorPagando) const;
  /** Pão, cesta ou sacola na mão de quem acabou de ser desenhado. */
  void naMao(const Multidao &md, const Material &mat, int oQue, float yaw) const;
  int clientes() const { return nCli; }
  int carros() const { return nCarros; }
  /** f(x, y, z, giro, tipo, número) para cada carro de cliente parado. */
  template <class F> void forEachCarro(F &&f) const { for (int i = 0; i < nCarros; ++i) { const Carro &c = carro[std::size_t(i)]; f(c.x, c.y, c.z, c.yaw, c.tipo, i); } }
  enum Objeto : int { NADA, CESTA, SACOLA, PAO, AVENTAL, N_OBJ };
private:
  static constexpr int MAX_CARROS = 26, MAX_CLI = 16, PONTOS = 15, FIXOS = 18, CAIXAS = Emporio::CAIXAS_ABERTOS;
  /** Parada do roteiro: chega em (x,z) e faz `gesto` por `t` segundos virado para `rumo` (local). */
  struct Parada { float x, z, t = 0, rumo = 0; int gesto = 0; };
  struct Cliente { std::array<Parada, PONTOS> p{}; std::array<float, PONTOS + 1> quando{}; int n = 0, tipo = 0, pegaCesta = 0, paga = 0; float v = 1.2f, folga = 0; };
  struct Fixo { float x, z, rumo; int clipe, tipo; float folga; bool noite; };
  struct Carro { float x, y, z, yaw; CarType tipo; Color cor; JPH::BodyID corpo; };
  std::array<Cliente, MAX_CLI> cli{}; std::array<Fixo, FIXOS> fixo{}; std::array<Carro, MAX_CARROS> carro{};
  std::array<bool, Emporio::VAGAS> cheia{};
  int nCli = 0, nFixo = 0, nCarros = 0; float relogio = 0, hora = 12; bool perto = false;
  mutable std::array<float, MAX_CLI> giro{}; // rumo do corpo na tela
  DomPose pose; Mesh malha[N_OBJ]{};
};
