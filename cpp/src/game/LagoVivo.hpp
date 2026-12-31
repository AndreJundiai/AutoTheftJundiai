#pragma once
#include "raylib.h"
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyID.h>
#include <array>
class Multidao;
class Physics;
class Streamer;
struct Terrain;

/**
 * A VIDA DO LAGO DO PARQUE DA CIDADE: pedalinhos, barcos a remo e a vela com gente dentro, píer com barcos amarrados e quiosque,
 * pescadores, bancos virados para a água, quem caminha e corre na margem e patos.
 * O contorno sai do próprio lago do mapa (map/Lagos) quando o jogador chega perto; depois a posição de tudo é uma conta do relógio
 * (como em game/ParqueVivo): nada aloca no laço.
 */
class LagoVivo {
public:
  void iniciar();
  void descarregar(Physics &phys);
  /** `lx, lz`: o parque no mapa (`tem` = existe nesta cidade). Monta ao chegar, desmonta ao ir embora. */
  void update(float dt, float hora, float chuva, Vector3 jogador, bool tem, float lx, float lz, const Streamer &mapa, const Terrain &ter, Physics &phys);
  void draw(Multidao &md, const Material &mat, Vector3 cam);
  bool pronto() const { return montado; }
  int barcos() const { return nNaAgua; }
  int gente() const { return nGente; } // desenhadas no último quadro
  Vector3 pier() const { return {pierX, nivel, pierZ}; } // começo do píer, na margem
  /** Teste: onde está o barco (0–10), o pescador (20+) ou o banco (30+). */
  bool pontoDeFoto(int k, Vector3 &p) const;
  float rumoPier() const { return pierYaw; }
private:
  static constexpr int ANG = 96, MAX_BARCOS = 11, MAX_BANCOS = 9, MAX_PESCA = 5, MAX_ANDA = 16, GRUPOS = 5, PATOS = 14, CORPOS = 24;
  enum Malha : int { CISNE, PEDALINHO, BOTE, VELEIRO, REMO, PIER, QUIOSQUE, BANCO, VARA, PATO, N_MALHAS };
  struct Barco { int tipo = 0, gente = 2; float fator = 1, v = 1, folga = 0; Color cor = WHITE; bool fora = false; };
  struct Lugar { float x = 0, y = 0, z = 0, yaw = 0; int n = 0; };
  void malhas();
  int quantosBarcos() const; // na água agora: de noite e na chuva eles ficam no píer
  bool montar(float lx, float lz, const Streamer &mapa, const Terrain &ter, Physics &phys);
  void desmontar(Physics &phys);
  /** Ponto `s` metros adiante na volta de fator `f` (1 = a mais aberta), com o rumo. */
  Vector2 naVolta(float s, float f, float &yaw) const;
  bool naMargem(float s, Vector3 &p, float &yaw) const; // `s` metros no caminho da margem
  Mesh malha[N_MALHAS]{};
  std::array<Barco, MAX_BARCOS> barco{};
  std::array<Vector2, ANG + 1> volta{}; std::array<float, ANG + 1> acum{};    // laço da água
  std::array<Vector3, ANG + 1> trilha{}; std::array<float, ANG + 1> anda{}; int nTrilha = 0; // caminho na margem (trecho contínuo mais longo)
  std::array<Lugar, MAX_BANCOS> banco{}; std::array<Lugar, MAX_PESCA> pesca{}; int nBanco = 0, nPesca = 0;
  std::array<JPH::BodyID, CORPOS> corpo{}; int nCorpos = 0;
  bool montado = false; float cx = 0, cz = 0, raio = 0, nivel = 0, t = 0, hora = 12, chuva = 0, espera = 0;
  float pierX = 0, pierZ = 0, pierYaw = 0, quiX = 0, quiY = 0, quiZ = 0, quiYaw = 0; int nNaAgua = 0, nGente = 0;
};
