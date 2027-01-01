#pragma once
#include "raylib.h"
#include <array>
class Acessorios; class RoadGraph; class Terrain; class Traffic;
/** Carro que os animais enxergam (o do jogador). */
struct CarroPerto { float x = 0, z = 0, yaw = 0, vel = 0, meioC = 2, meiaL = 1; bool existe = false; };
/**
 * GATOS, CACHORROS E PÁSSAROS DA CIDADE. NÃO TÊM VIDA NEM DANO: nada no jogo consegue machucá-los. Fogem de briga, batida e correria e saem da
 * frente de qualquer carro (se ainda assim um carro chegasse em cima, `desviar` põe o animal ao lado dele no mesmo quadro).
 * O jogador pode fazer carinho e dar comida; quem comeu acompanha o jogador por um tempo.
 * Estado em arrays; formas feitas em código (o cachorro é o modelo de render/Acessorios).
 */
class Pets {
public:
  static constexpr int N = 14, GATO0 = 3, AVE0 = 6; // 0-2 cachorros, 3-5 gatos, 6-13 pombos (um bando)
  enum Tipo : int { CACHORRO, GATO, AVE };
  static constexpr Tipo tipo(int i) { return i < GATO0 ? CACHORRO : i < AVE0 ? GATO : AVE; }
  int limite = N; // celular simples: menos pombos
  void criar(const Shader &mundo);
  void descarregar();
  void update(float dt, float px, float pz, float velJog, bool aPe, Vector3 camF, const RoadGraph &g, const Terrain &ter, const Traffic &tr, const CarroPerto &carro);
  /** focal: distância focal da imagem em pixels (o pombo voando não fica mais fino que um pixel). */
  void desenhar(const Camera3D &cam, Acessorios *ac, float focal = 900.f) const;
  /** Barulho, briga ou batida em (x,z): quem está perto foge. */
  void susto(float x, float z, float raio);
  /** Animal ao alcance da mão, ou -1. */
  int perto(float px, float pz) const;
  /** O que o botão E faz agora com o animal i (texto da dica). */
  const char *dica(int i) const;
  /** Carinho ou comida (alterna). Devolve o preço da comida (0 = foi carinho); `dinheiro` menor que o preço = só carinho. */
  int interagir(int i, float dinheiro);
  /** O que o animal "diz" depois do carinho ou da comida. */
  const char *voz(int i) const;
  int ativos() const { int n = 0; for (const bool a : act) n += a; return n; }
  std::array<bool, N> act{}; std::array<float, N> x{}, y{}, z{}, rumo{}, vel{}, alt{}, foge{}, feliz{}, segue{};
  /** Teste (foto): o bando voando em volta de `c`, cada um virado para um lado. */
  void revoada(Vector3 c, float t);
  int desvios = 0, carinhos = 0, comidas = 0; // teste
private:
  std::array<float, N> relogio{}, fase{}, alvoX{}, alvoZ{}; std::array<bool, N> querComida{}, anda{};
  float espera = 0; unsigned rng = 4711;
  float frand() { rng = rng * 1664525u + 1013904223u; return float(rng >> 8) / 16777216.f; }
  bool nascer(int i, float px, float pz, Vector3 camF, const RoadGraph &g);
  /** Ponto na calçada da rua mais perto de (cx,cz), a `passo` m dali ao longo dela, do mesmo lado. */
  bool calcada(float cx, float cz, float passo, const RoadGraph &g, float &ox, float &oz) const;
  void fugir(int i, float dex, float dez, const RoadGraph *g);
  bool desviar(int i, float dt, const CarroPerto &c);
  struct Forma { Mesh corpo{}, rabo{}, pernas[2]{}; };
  Forma gato[3]{}, ave{}; Material mat{}; bool ok = false;
};
