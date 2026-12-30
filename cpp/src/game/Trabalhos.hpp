#pragma once
#include "ai/RoadGraph.hpp"
#include "core/EventBus.hpp"
#include "game/CarModels.hpp"
#include "raylib.h"
#include <array>
#include <string>
#include <vector>
class PlacesIndex; class Guia; class Terrain; class Peds; class Streamer;
/**
 * TRABALHOS do celular (data/trabalhos.json): entregador, guincho, corrida contra o relógio na Serra, ronda da trilha a pé, linha de ônibus e ambulância. O táxi é game/Taxi.
 * Uma máquina de estados só; os lugares saem do mapa carregado. O jogo chama `update` por quadro (só números, nada aloca) e soma o dinheiro que volta.
 * O carro guinchado segue o engate da picape como um reboque de um eixo: é desenhado, mas não bate em nada.
 */
class Trabalhos {
public:
  enum Tipo : int { ENTREGA, GUINCHO, CORRIDA, TRILHA, ONIBUS, AMBULANCIA };
  enum Etapa : int { PARADO, PROCURA /* escolhendo o próximo serviço */, BUSCAR, LEVAR, IR /* até a largada */, MONTAR /* o percurso */, LARGADA, PROVA };
  static constexpr int MAX_PONTOS = 32;
  struct Dados {
    std::string id, nome, texto, missao, lugar; int tipo = ENTREGA, pontos = 0; float base = 0, porKm = 0, bonus = 0, vel = 8, folga = 30, passo = 90, raio = 12, ate = 700, repete = 1, porPessoa = 0;
    std::array<float, 3> kmh{}, premio{}; // bronze, prata e ouro
    int feitos = 0, medalha = 0; float recorde = 0; // recorde: km/h de média na corrida, segundos na trilha (0 = nenhum)
  };
  struct Quadro { float x = 0, z = 0, vel = 0; bool aPe = true, dirigindo = false; CarType carro = CarType::SEDAN; Vector3 carroPos{}, frente{0, 0, 1}; int procurado = 0; };
  std::vector<Dados> lista;
  bool carregar(const std::string &arquivo);
  void comecar(int i); void parar(const char *porque = "");
  /** Devolve o dinheiro ganho neste quadro. */
  float update(float dt, const Quadro &q, RoadGraph &g, const Terrain &ter, const Streamer &mapa, const PlacesIndex &pi, const Guia &guia, EventBus<> &bus);
  void batida(float forca) { if (forca > 4.f && (etapa == LEVAR || (etapa == PROVA && atual >= 0 && lista[std::size_t(atual)].tipo == ONIBUS))) { ++batidas; } }
  /** Veículo que o trabalho exige (COUNT = qualquer um). */ static CarType pede(int tipo) { return tipo == GUINCHO ? CarType::PICAPE : tipo == ONIBUS ? CarType::ONIBUS : tipo == AMBULANCIA ? CarType::AMBULANCIA : CarType::COUNT; }
  /** Paciente a bordo ou esperando: sirene ligada. */ bool sirene() const { return atual >= 0 && lista[std::size_t(atual)].tipo == AMBULANCIA && (etapa == BUSCAR || etapa == LEVAR); }
  bool marcador(float &x, float &z) const;
  const char *linha() const { return atual >= 0 ? buf : ""; }
  /** Recado novo para mostrar ao jogador, ou nullptr. */ const char *tirarAviso() { if (!temAviso) return nullptr; temAviso = false; return aviso; }
  /** Lixo da vez na trilha. */ bool lixo(float &x, float &z) const { if (atual < 0 || etapa != PROVA || lista[std::size_t(atual)].tipo != TRILHA || ponto >= nPontos) return false; x = pts[std::size_t(ponto)].x; z = pts[std::size_t(ponto)].y; return true; }
  /** Cliente que espera e carro guinchado. `sombra`: só o carro. */
  void desenhar(const Peds &peds, const Material &mat, float simT, bool sombra) const;
  std::string salvo() const; void abrir(const std::string &s);
  int atual = -1, etapa = PARADO, ponto = 0, nPontos = 0; float comprimento = 0, tempo = 0, prazo = 0; bool engatado = false; int aBordo = 0, levados = 0, esperando = 0; // lidos pelo teste e pelo HUD
  std::array<Vector2, MAX_PONTOS> pts{}; float reboqueX = 0, reboqueY = 0, reboqueZ = 0, reboqueYaw = 0;
private:
  float ax = 0, az = 0, ay = 0, ayaw = 0, bx = 0, bz = 0, espera = 0, metros = 0; std::uint32_t versao = 0; int batidas = 0, modelo = 0, tentativa = 0, melhorNo = -1, partida = -1; const char *destino = "";
  char buf[170] = "", aviso[170] = ""; bool temAviso = false; unsigned rng = 4021;
  float frand() { rng = rng * 1664525u + 1013904223u; return float(rng >> 8) * (1.f / 16777216.f); }
  template <class... A> void avisar(const char *f, A... a) { std::snprintf(aviso, sizeof aviso, f, a...); temAviso = true; }
  float linhaDeOnibus(float dt, const Quadro &q, Dados &d, const RoadGraph &g, const Terrain &ter, EventBus<> &bus);
  /** Gente no ponto da vez, na calçada. */ void chamarPonto(const RoadGraph &g, const Terrain &ter);
  void puxar(const Quadro &q, const RoadGraph &g, const Terrain &ter);
  /** Caminho de rua de `partida` a `no` com largura de carro: metros, ou 0. Com `grava`, espalha os pontos. */
  float caminho(RoadGraph &g, int no, bool grava, float passo);
  float pagar(Dados &d, float base, EventBus<> &bus);
};
