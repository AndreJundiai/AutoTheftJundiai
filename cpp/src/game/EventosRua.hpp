#pragma once
#include "audio/Tocador.hpp"
#include "game/Ambientes.hpp"
#include "raylib.h"
#include "ui/Baloes.hpp"
#include <array>
#include <string>
#include <vector>
class Multidao; class RoadGraph; class Streamer; class Terrain; class Traffic;
/**
 * EVENTOS DE RUA: de tempos em tempos algo acontece perto do jogador — batida, assalto com fuga, blitz, feira (de manhã) e show (à noite).
 * Um por vez, em rua ou praça do mapa carregado; quem passa longe não vê nada. Usa o trânsito e a física de verdade (Traffic). Valores e falas em data/economia.json ("eventos").
 * Todos são adultos e ninguém se machuca. Nada aloca com o jogo rodando.
 */
class EventosRua {
public:
  enum Tipo : int { NENHUM, BATIDA, ASSALTO, BLITZ, FEIRA, SHOW, N_TIPOS }; static constexpr int GENTE = 16; static constexpr float SOME = 230.f; // m
  struct Quadro { Vector3 p{}, frente{0, 0, 1}; /* jogador e para onde a câmera olha */ float vel = 0; bool dirigindo = false, aPe = true, calmo = true; /* calmo: nada de missão correndo, polícia ou trabalho */ Vector3 carro{}; };
  bool carregar(const std::string &economia, const std::string &pastaSom); void criar(const Shader &mundo, Physics &phys); void descarregar(Physics &phys);
  void update(float dt, const Quadro &q, Vivo &v, Traffic &tr, RoadGraph &g, const Terrain &ter, const Streamer &mapa);
  /** Começa um agora (o teste e o sorteio usam). false = não há lugar por perto. */ bool comecar(int tipo, const Quadro &q, Vivo &v, Traffic &tr, RoadGraph &g, const Terrain &ter, const Streamer &mapa);
  void parar(Physics &phys, Traffic &tr); void desenhar(Multidao &md, Vector3 olho) const; const char *dica(float px, float pz) const; bool aperta(Vivo &v);
  int tipo = NENHUM, etapa = 0, feitos = 0; float x = 0, z = 0, rumo = 0, t = 0; int respeito = 0; /* ponto novo de respeito: o laço lê e zera */ std::array<int, 3> carros{-1, -1, -1}; Baloes baloes; Tocador som; // lidos pelo laço e pelo teste
  float premioFuga = 80, multa = 50, pastel = 8, gorjeta = 5, limite = 40, cada = 150; // s entre eventos
private:
  struct Pessoa { float x, y, z, yaw; int var, gesto, genero; }; std::array<Pessoa, GENTE> gente{}; int n = 0; std::string pasta; std::vector<std::string> falas[N_TIPOS];
  Material mat{}; Mesh barracas{}, palco{}, cones{}; JPH::BodyID corpo[2]; bool noMundo[2]{}, visto = false; float espera = 60, tFala = 0, y = 0; int busca = 0, vez = 0; float volume = 0; unsigned rng = 5521;
  unsigned sorte() { rng = rng * 1664525u + 1013904223u; return rng >> 8; } float acaso() { return float(sorte() % 1000u) * 0.001f; }
  void pessoa(float u, float w, float olhaU, float olhaW, int gesto, const Streamer &mapa, int genero = -1, float alto = 0); bool praca(int qual, const Quadro &q, const Streamer &mapa, float ate);
  void corpoEm(int k, Physics &phys); static float distancia(const Vector3 &p, float x, float z) { return std::hypot(p.x - x, p.z - z); }
};
