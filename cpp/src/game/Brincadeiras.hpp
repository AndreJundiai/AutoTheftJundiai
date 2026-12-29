#pragma once
#include "core/Entrada.hpp"
#include "game/Ambientes.hpp"
#include "render/Hud.hpp"
#include "world/DadosShopping.hpp"
#include "world/PlantaShopping.hpp"
#include "raylib.h"
#include <array>
#include <string>
/**
 * BRINCADEIRAS DOS SHOPPINGS: boliche (Míni), basquete e máquina de pelúcia (Quentura Park, JundiAQUI). Um botão (E) e o direcional bastam:
 * vale para teclado, controle e toque. A física é própria, em passo fixo, com o estado em arrays: nada aloca enquanto se joga.
 * As medidas dos aparelhos estão em PlantaShopping::Jogos; preços, brindes e recados, em data/shoppings.json. Quem chama é game/CentroCompras.
 */
class Brincadeiras {
public:
  enum Jogo : int { NENHUM, BOLICHE, BASQUETE, GARRA };
  enum Fase : int { MIRA, DIRECAO, FORCA, ROLA, MOSTRA, FIM, DESCE, SOBE, LEVA, SOLTA }; // boliche usa até FIM; o basquete, MIRA e FIM; a garra, MIRA, DESCE em diante e FIM
  static constexpr int RODADAS = 5, LANCES = RODADAS * 2 + 1, PINOS = 10, BOLAS = 5, PELUCIAS = 11;
  struct Lugar { bool ok = false; Moldura f{}; float y = 0; };
  int jogo = NENHUM, fase = MIRA; bool jogando() const { return jogo != NENHUM; }
  // guardado no jogo salvo
  int fichas = 0, partidas = 0, recordeBoliche = 0, recordeBasquete = 0, pelucias = 0; int presentes = 0 /* o shopping lê e limpa */;

  void criar(const Shader &mundo); void descarregar();
  /** E diante do aparelho. false = falta pagar (avisa). */
  bool comecar(int qual, const Lugar &l, const DadosShopping &d, Vivo &v); void parar(Vivo &v);
  void aperta() { apertou = true; }
  void update(float dt, const FrameInput &in, Vivo &v);
  /** `perto`: a câmera está perto da loja do canto deste andar. */
  void desenhar(const Lugar &l, bool boliche) const;
  void camera(Camera3D &cam) const; bool primeiraPessoa() const { return jogo == BASQUETE || jogo == GARRA; }
  void hud(const Hud::Fontes &f, float W, float H, bool toque) const;
  std::string salvo() const; void abrir(const std::string &t);

  // boliche
  std::array<int, LANCES> lance{}; int nLances = 0;
  /** Pontos do boliche de verdade em `rodadas` rodadas, com o bônus de strike e spare. */
  static int pontos(const int *l, int n, int rodadas = RODADAS);
  /** Em que rodada (0..) e em que bola dela está quem já jogou `n` lances; rodada == `rodadas` quando acabou. */
  static void vez(const int *l, int n, int &rodada, int &bola, int rodadas = RODADAS);
  int total() const { return pontos(lance.data(), nLances); } int emPe() const; void arrumar(bool todos); void rolar(float lado, float rumo, float velocidade); void passoBoliche(float dt, float efeito); bool bolaParou() const;
  struct Bola { float a = 0, b = 0, va = 0, vb = 0, gira = 0; bool calha = false, foi = false; } bola;
  std::array<float, PINOS> pa{}, pb{}, pva{}, pvb{}, tomba{}, rumoT{}; std::array<bool, PINOS> caiu{}, fora{};
  // basquete: posições em relação ao meio do aro (x para o lado, y para cima, z para o fundo)
  int cestas = 0, placar = 0; float resta = 0, aroX = 0; std::array<Vector3, BOLAS> bp{}, bv{}; std::array<float, BOLAS> bt{}; std::array<bool, BOLAS> voando{}, contou{};
  void arremessar(float lado, float forca); void passoBasquete(float dt); static constexpr float FORCA_BOA = 5.72f; // m/s que cai no meio
  // garra
  std::array<float, PELUCIAS> gx{}, gz{}, gr{}; std::array<int, PELUCIAS> gt{}; std::array<bool, PELUCIAS> gha{}; float cx = 0, cz = 0, cy = 0, abre = 1; int pega = -1; float escapa = 0; bool ganhou = false;
  void encher(); int alcance() const; static constexpr float PEGA = 0.17f; // m do meio da pelúcia
  // para mirar: valores de 0 a 1 ou −1 a 1 que vão e voltam
  float lado = 0, seta = 0, barra = 0;
private:
  static constexpr float PASSO = 1.f / 240.f; const DadosShopping *dados = nullptr; Lugar onde; float t = 0, sobra = 0, saindo = 0, tRecado = 0, camA = 0; bool apertou = false, novoRecorde = false; char recado[96] = ""; int derrubou = 0, vezes = 0;
  Material mat{}; Mesh pino{}, bolaB{}, bolaC{}, aro{}, garra{}, dedo{}, cabo{}, setaM{}; std::array<Mesh, 3> bicho{};
  unsigned rng = 40503; unsigned sorte() { rng = rng * 1664525u + 1013904223u; return rng >> 8; } float acaso() { return float(sorte() % 1000u) * 0.001f; }
  void diz(const std::vector<std::string> &l, float s = 2.2f); void diz(const char *q, float s = 2.2f); void ir(int f) { fase = f; t = 0; }
  void boliche(float dt, const FrameInput &in, Vivo &v); void basquete(float dt, const FrameInput &in, Vivo &v); void maquina(float dt, const FrameInput &in, Vivo &v); void por(Vivo &v) const;
  static Matrix em(const Lugar &l, float u, float v, float y, float du = 1, float dv = 0); // no Piso 2, com o x da peça virado para (du, dv)
};
