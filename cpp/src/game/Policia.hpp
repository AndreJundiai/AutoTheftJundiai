#pragma once
#include "ai/Traffic.hpp"
#include "core/EventBus.hpp"
#include "raylib.h"
#include <array>
class Peds; class Multidao; class VidaRua; class Terrain; class RoadGraph; class Physics;
/**
 * POLÍCIA. As estrelas (Wanted::level) só sobem quando alguém da polícia VÊ o crime ou uma TESTEMUNHA consegue ligar.
 * Estados: PATRULHA → INVESTIGAR (a ligação deu um endereço) → PERSEGUIR (está vendo) → CERCAR (3 estrelas ou mais) → PROCURAR (perdeu de vista) → desiste.
 * A polícia só sabe o que viu: carros, policiais e helicóptero vão à ÚLTIMA POSIÇÃO CONHECIDA (Wanted::ux, uz), nunca à posição real.
 *  1 estrela: aborda e manda parar · 2: persegue e prende · 3: bloqueios · 4: helicóptero · 5: equipe tática.
 * Viaturas são do trânsito (ai/Traffic): seguem as ruas, dão ré quando presas e nascem longe e fora da câmera. Estado em arrays; nada aloca no laço.
 */
struct AjustePolicia {
  float veCarro = 75.f, vePe = 55.f, veHeli = 95.f, veDisfarce = 16.f;   // m
  float ligacao = 5.f, testemunhaAte = 40.f, notar = 1.2f;                              // s para a testemunha terminar a ligação · m
  float busca[6] = {0, 14, 22, 30, 38, 46};                              // s sem ver até desistir
  float chegar = 35.f;                                                   // s a mais para a primeira viatura chegar ao endereço da ligação
  int viaturas[6] = {1, 1, 2, 3, 4, 4}, policiais[6] = {0, 1, 2, 4, 4, 6};
  float raioBusca = 55.f, raioPorEstrela = 14.f;                         // m: círculo no radar
  float foraDoCirculo = 1.6f, comDisfarce = 2.2f;                        // o tempo passa mais rápido
  float vCorre[6] = {0, 3.4f, 5.4f, 5.6f, 5.8f, 6.0f};                   // m/s a pé (o jogador dispara a 7)
  float danoTiro = 6.f, tiroCada = 1.1f, tiroAte = 34.f;
  int multa[6] = {0, 40, 120, 260, 450, 700};
  float descontoRendicao = 0.6f;
};
class Policia {
public:
  enum Estado : int { PATRULHA, INVESTIGAR, PERSEGUIR, CERCAR, PROCURAR };
  enum Fim : int { NENHUM, ADVERTIDO, PRESO, RENDEU, DESISTIU };
  enum Acao : std::uint8_t { INDO, ORDEM, COBERTURA, ATIRA, CAIDO, VOLTA, ALGEMA };
  static constexpr int N = 6, MAX_BLOQ = 2, MAX_TIRO = 6;
  struct Jogador { float x = 0, y = 0, z = 0, rumo = 0, vel = 0; bool aPe = true, dentro = false; const void *carro = nullptr; Vector3 camF{}, cam{}; };
  AjustePolicia ajuste;
  Estado estado = PATRULHA; int estrelas = 0;
  void criar(const Multidao *md, const Shader &mundo);
  void descarregar();
  void update(float dt, Wanted &w, const Jogador &j, Traffic &tr, Peds &pe, Physics &phys, RoadGraph &g, const Terrain &ter, VidaRua &rua, EventBus<> &bus);
  void draw(Multidao &md) const;
  void drawHeli() const;
  /** Trocou de roupa: quem não está vendo agora deixa de reconhecer. */
  void disfarcar() { disfarce = !visto; }
  /** O jogador se rende: só vale com a polícia perto. */
  bool podeRender(const Wanted &w, const Jogador &j) const;
  void render() { rendendo = true; }
  /** O jogador ligou: a viatura vem até (x,z), sem abordar ninguém. `atendeu` acende quando ela chega. */
  void chamar(Wanted &w, float px, float pz, float seg) { tCham = seg; atendeu = false; w.ux = px; w.uz = pz; }
  bool atendeu = false; bool vindo() const { return tCham > 0; } int quemLiga() const { return testemunha; }
  /** Golpe do jogador (Player::Golpe): acerta um policial? */
  bool golpear(float px, float pz, float rumo, int golpe, Wanted &w, EventBus<> &bus);
  Fim tirarFim() { const Fim f = fim; fim = NENHUM; return f; }
  int multa() const { return valor; }
  float tirarDano() { const float d = dano; dano = 0; return d; }
  /** Tudo volta ao começo (preso, internado, viagem). */
  void encerrar(Wanted &w, Traffic &tr, Physics &phys);
  bool vendo() const { return visto; } bool rendido() const { return rendendo; } bool mudou() const { return disfarce; }
  float falta() const { return busca; } float raio() const { return ajuste.raioBusca + ajuste.raioPorEstrela * float(estrelas); }
  /** Aviso curto para o HUD (nulo = nada). */
  const char *aviso() const;
  float helice(float px, float pz) const; // 0..1: barulho do helicóptero
  bool temHeli() const { return heli; } int aPe() const { int n = 0; for (const bool a : act) n += a; return n; }
  std::array<bool, N> act{}; std::array<float, N> x{}, y{}, z{}, yaw{}; std::array<Acao, N> acao{};
  Vector3 posHeli{}; int tiros = 0, bloqueios = 0, abordagens = 0, denuncias = 0, res = 0; // teste
private:
  std::array<float, N> passo{}, t{}, vel{}, desvio{}, proxTiro{}, alvoX{}, alvoZ{}; std::array<int, N> carro{}, modelo{};
  std::array<int, MAX_BLOQ> bloq{{-1, -1}}; float bloqT = 0;
  bool visto = false, heli = false, disfarce = false, rendendo = false; float tVisto = 0, busca = 0, tOrdem = 0, tAlgema = 0, tDesce = 0, tOlha = 0, hostil = 0, tParado = 0; int valor = 0; Fim fim = NENHUM; float dano = 0;
  int testemunha = -1, tentativas = 0; bool fugindo = false; float tCham = 0, tPend = 0, tLiga = 0, crimeX = 0, crimeZ = 0; const void *carroVisto = nullptr;
  float heliA = 0, giro = 0, fugaOrdem = 0;
  struct Tiro { Vector3 a{}, b{}; float t = 0; }; Tiro tiro[MAX_TIRO]; int iTiro = 0;
  int mPolM = -1, mPolF = -1, mTat = -1; Mesh corpoHeli{}, helices{}; Material mat{}; bool ok = false; unsigned rng = 991;
  float frand() { rng = rng * 1664525u + 1013904223u; return float(rng >> 8) / 16777216.f; }
  bool livre(const Physics &p, Vector3 a, Vector3 b) const;
public:
  class Percepcao *percepcao = nullptr; // quem viu o crime (nulo = qualquer um por perto)
private:
  bool olhar(const Jogador &j, const Traffic &tr, const Physics &phys, const Terrain &ter) const;
  void crime(float dt, Wanted &w, const Jogador &j, Peds &pe, VidaRua &rua);
  void descer(const Wanted &w, const Jogador &j, Traffic &tr, const Terrain &ter);
  bool andar(int k, float ax, float az, float v, float dt, const Physics &phys, const RoadGraph &g, const Terrain &ter, const Traffic &tr);
  void policial(int k, float dt, Wanted &w, const Jogador &j, Traffic &tr, const Physics &phys, const RoadGraph &g, const Terrain &ter, VidaRua &rua, EventBus<> &bus);
  void atirar(int k, const Jogador &j);
  void bloquear(float dt, const Wanted &w, const Jogador &j, Traffic &tr, Physics &phys, RoadGraph &g, const Terrain &ter);
  void voar(float dt, const Wanted &w, const Jogador &j, const Terrain &ter);
  void sair(int k, Traffic &tr);
};
