#pragma once
#include "map/Aerodromo.hpp"
#include "map/Streamer.hpp"
#include "physics/Physics.hpp"
#include "raylib.h"
#include <array>
/**
 * CAMPO DE POUSO: pista, faixas, pátios, hangar, torre, luzes, carrinhos de bagagem e os aviões que pousam, taxiam e decolam sozinhos.
 * A pista vem do mapa em tempo de execução (map/Aerodromo) e é desenhada por cima do relevo. Só existe com o jogador por perto; longe, é liberado.
 * Aviões são dados em arrays, no máximo MAX ativos, e a pista tem um dono por vez.
 */
struct AjusteCampo { float perto = 1500.f, longe = 1900.f, vTaxi = 11.f, vVoo = 45.f, rampa = 0.055f, meiaPista = 13.f; };
class Campo {
public:
  static constexpr int MAX = 3, CARROS = 2;
  enum Estado : int { FORA, APROXIMA, POUSA, VOLTA /* da pista à vaga */, PARADO, SAI /* da vaga à cabeceira */, DECOLA };
  enum Lugar : int { V_HANGAR = MAX, V_HELI, V_TORRE, N_VAGAS };
  struct Vaga { float x = 0, y = 0, z = 0, yaw = 0, u = 0; };
  AjusteCampo aj;
  void criar(const Shader &mundo); void descarregar(Physics &phys);
  /** O jogador foi para outra cidade: esquece esta pista; a de lá é procurada do zero. */
  void esquecer(Physics &phys) { soltar(phys); L = 0; sent = 1; conferir = soma = 0; }
  /** Uma vez por segundo: monta quando chega perto, solta quando vai longe. (tx, tz): o terminal, para escolher as vagas perto dele. */
  /** Terreno plano e vazio (72 x 24 m, sem prédio, mata, tronco nem poste) o mais perto possível de (x, z), até 640 m, nos blocos já carregados. */
  static bool faixaLivre(const Streamer &mapa, const Physics &phys, float x, float z, float &ox, float &oz, float &rumo);
  void procurar(float px, float pz, const Aerodromo *a, float tx, float tz, const Streamer &mapa, Physics &phys);
  bool carregou = false; // este quadro procurou vaga ou montou o pátio (carregamento: aloca); quem mede o laço apaga
  bool pronto() const { return L > 0 && malha.vertexCount > 0; }
  /** (px, py, pz): quem joga; `voando`: ele está numa aeronave (um avião a menos na conta). */
  void update(float dt, float px, float py, float pz, bool voando, const Streamer &mapa);
  void desenhar(const Camera3D &cam, const Font &fonte, float noite, float tempo) const;
  /** Coordenadas da pista: u ao longo (0..comprimento), t para o lado. */
  void naPista(float x, float z, float &u, float &t) const { const float dx = x - A.x, dz = z - A.y; u = dx * d.x + dz * d.y; t = dz * d.x - dx * d.y; }
  Vector2 ponto(float u, float t) const { return {A.x + d.x * u - d.y * t, A.y + d.y * u + d.x * t}; }
  bool emCima(float x, float z, float folga = 2.f) const { float u, t; naPista(x, z, u, t); return pronto() && std::fabs(t) < aj.meiaPista + folga && u > -20.f && u < L + 20.f; }
  float comprimento() const { return L; } float rumo() const { return std::atan2(d.x, d.y); }
  /** De onde se decola e para que lado (rumo). */
  Vector2 cabeceira(float &yaw) const { yaw = sent > 0 ? rumo() : rumo() + PI; return ponto(sent > 0 ? 45.f : L - 45.f, 0); }
  std::array<Vaga, N_VAGAS> vagas{};
  // aviões
  std::array<int, MAX> tipo{}, cor{}, est{}, passo{}; std::array<float, MAX> x{}, y{}, z{}, yaw{}, pitch{}, v{}, espera{}, giro{};
  int dono = -1, pousos = 0, decolagens = 0, arremetidas = 0; float som = 0, somGiro = 0; // volume do avião mais perto
  float batida = 0; // m/s: um avião rolando pegou o jogador neste quadro
  int ativos() const { int n = 0; for (int e : est) n += e != FORA; return n; }
  /** Teste: manda o avião i fazer já o que estava esperando. */
  void apressar(int i) { espera[std::size_t(i)] = 0; }
private:
  float L = 0, H = 0; int sent = 1; Vector2 A{}, d{0, 1}; Mesh malha{}, trator{}, reboque{}; Material mat{}; JPH::BodyID corpo; int tentativas = 0, esperas = 0; float conferir = 0, soma = 0;
  std::array<float, CARROS> cx{}, cz{}, cyaw{}, ck{}, cesp{}; std::array<int, CARROS> cdir{}; float tempo = 0; unsigned rng = 4177;
  float sorte() { rng = rng * 1664525u + 1013904223u; return float(rng >> 8) * (1.f / 16777216.f); }
  void soltar(Physics &phys); bool escolherVagas(const Aerodromo &a, float tx, float tz, const Streamer &mapa, const Physics &phys, bool vale); void montar(const Aerodromo &a, const Streamer &mapa, Physics &phys);
  bool rolar(int i, Vector2 alvo, float vmax, float dt, bool parar); float somaChao(const Streamer &mapa) const;
};
