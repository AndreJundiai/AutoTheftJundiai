#pragma once
#include "core/Entrada.hpp"
#include "game/Ambientes.hpp"
#include "render/Hud.hpp"
#include "raylib.h"
#include <array>
#include <cmath>
#include <string>
class Streamer; class Multidao; struct ParqueInfo;
/**
 * LAZER AO AR LIVRE: pescar na beira dos lagos e bater pênaltis no gramado dos parques, dentro da cidade. O direcional e um botão (E) bastam.
 * O lago e o gramado saem do mapa carregado (Streamer::naAgua, ParqueInfo): nenhuma posição fica escrita aqui. Valores em data/economia.json.
 * Quem pesca devolve o peixe à água: o clube paga pelo peso, até um limite por dia. Nada aloca com o jogo rodando.
 */
class Lazer {
public:
  enum Jogo : int { NENHUM, PESCA, FUTEBOL }; enum Fase : int { /* pesca */ LANCA, ESPERA, FISGA, BRIGA, PEIXE, /* futebol */ LADO, ALTURA, VOA, LANCE, FIM };
  struct Especie { const char *nome; float de, ate; Color cor; }; static constexpr int ESPECIES = 5; static const Especie ESPECIE[ESPECIES];
  static constexpr int COBRANCAS = 5, PRECISA = 3; static constexpr float MEIO_GOL = 2.5f, ALTO_GOL = 2.2f, MARCA = 8.5f, R_BOLA = 0.11f;
  bool carregar(const std::string &economia); void criar(const Shader &mundo); void descarregar();
  /** Procura lago e gramado perto (em fatias) e anda o jogo. `livre`: a pé, na rua, sem outra coisa acontecendo. */
  void update(float dt, const FrameInput &in, Vivo &v, const Streamer &mapa, bool livre, float chuva);
  const char *dica() const { return jogo != NENHUM ? nullptr : temGol && pertoGol ? "bater pênaltis" : temAgua ? "pescar" : nullptr; }
  bool ocupado() const { return jogo != NENHUM; } bool aperta(Vivo &v, const Streamer &mapa); void parar(Vivo &v);
  void desenhar(Multidao &md, const Player &p, const Streamer &mapa, Vector3 cam); void hud(const Hud::Fontes &f, float W, float H, bool toque) const;
  /** Câmera de lado, para o corpo não tapar a bola nem a boia. */ void camera(Camera3D &cam, const Player &p, const Streamer &mapa) const;
  /** Direção do corpo enquanto joga. */ float rumo() const { return jogo == FUTEBOL ? std::atan2(-gdx, -gdz) : rumoAgua; }
  std::string salvo() const; void abrirSalvo(const std::string &s);
  /** O retângulo do gramado em (x,z), virado para (dx,dz), está livre? (parque, plano, sem pista, rua, água, árvore nem banco) `largo`: meia-largura; `atras` e `frente` em m. */
  static bool cabe(const Streamer &m, const ParqueInfo &p, float x, float z, float dx, float dz, float largo, float atras, float frente);
  /** Sorteio e chances, sem tela (o teste mede). */ static bool defende(float bolaX, float bolaY, float goleiroX);
  int jogo = NENHUM, fase = LANCA; bool chuta = false; /* o laço manda a perna */ bool temAgua = false, temGol = false, pertoGol = false; float golX = 0, golZ = 0, gdx = 0, gdz = 1; // gol e sentido do gol para a marca
  float tensao = 0, dist = 0, peso = 0; int especie = 0; std::array<std::int8_t, COBRANCAS> placar{}; int cobranca = 0, gols = 0; float mira = 0, alto = 0; unsigned rng = 9029;
  // guardado: pesca (peixes, maior em gramas, especie do maior, dia, pagos no dia) e futebol (disputas vencidas, melhor, dia do prêmio)
  int peixes = 0, maior = 0, maiorEsp = 0, diaPesca = -1, pagos = 0, vitorias = 0, melhor = 0, diaGol = -1; float reaisKg = 8, premio = 20; int peixesDia = 10;
  /** Onde a mira (a mesma desenhada na tela) estará daqui a `dt`: lado -1,14..1,14 e altura 0,08..1,13, em partes do gol. */
  float ladoEm(float dt) const { return std::sin((t + dt) * 2.1f) * 1.14f; } float alturaEm(float dt) const { return 0.08f + 1.05f * std::fabs(std::sin((t + dt) * 1.9f)); }
private:
  Material mat{}; Mesh trave{}, bola{}, peixe[ESPECIES]{}, boia{}; float t = 0, tAgua = 0, dura = 0, saindo = 0, tRecado = 0, frouxa = 0, rumoAgua = 0, agua = 0, bx = 0, by = 0, goleiro = 0, vai = 0, onda = 0; bool dentro = false, recorde = false; char recado[96] = "";
  float parqueX = 1e9f, parqueZ = 0; int busca = 0; // onde a procura do gramado está
  unsigned sorte() { rng = rng * 1664525u + 1013904223u; return rng >> 8; } float acaso() { return float(sorte() % 1000u) * 0.001f; }
  void ir(int f) { fase = f; t = 0; } void diz(const char *q, float s = 2.4f) { std::snprintf(recado, sizeof recado, "%s", q); tRecado = s; } void procurar(const Streamer &m, Vector3 p); void porNaMarca(Vivo &v, const Streamer &m) const;
};
