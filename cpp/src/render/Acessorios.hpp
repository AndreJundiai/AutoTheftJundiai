#pragma once
#include "raylib.h"
#include "render/Fog.hpp"
#include <array>
#include <cstdint>
#include <string>
class Multidao;
class Terrain;
/**
 * O QUE AS PESSOAS DA RUA CARREGAM (vassoura, mochila, bengala, violão, carrinho de pipoca…) e o CACHORRO do passeio.
 * Modelos de tools/blender/objetos.py, uma malha por peça compartilhada por todos. Quem desenha a pessoa chama `vestir` logo depois; as peças
 * entram numa fila e saem juntas em `desenhar` (sem ficar ligando e desligando o esqueleto na GPU).
 * O cachorro e o carrinho têm estado próprio por pessoa (arrays): o cachorro anda ao lado do dono, na guia; o carrinho fica onde foi largado.
 */
class Acessorios {
public:
  enum Objeto : int { NENHUM, VASSOURA, BENGALA, SACOLA, MALETA, MOCHILA, MOCHILA_ENTREGA, BOLSA, CAPACETE_OBRA, VIOLAO, CARRINHO, CACHORRO, PATA, RABO, BONE, OCULOS, COROA /* de papel: feita aqui, sem arquivo */, N_OBJETOS };
  static constexpr int MAX = 50; // pessoas (ai/Peds::N)
  static Objeto porNome(const char *nome);
  /** Jeito de segurar cada objeto (Multidao::Pega). */
  static int pega(int objeto);
  bool carregar(const std::string &pasta, const Fog::State &fog);
  void unload();
  /** A pessoa `id` acabou de ser desenhada em (x,y,z): põe nela o objeto. `emPe`: anda ou está parada; `noChao`: caída (larga o que tem na mão). */
  void vestir(const Multidao &md, int objeto, int id, float x, float y, float z, float yaw, bool emPe, bool noChao);
  /** Põe na fila um cachorro em `p` (também os da rua, sem dono: world/Pets). `cor`: qual pelagem. Devolve a matriz do corpo. */
  Matrix corpoCachorro(Vector3 p, float yaw, float fase, float vel, float d2, int cor, bool alegre = false);
  /** Desenha a fila (depois de Multidao::fim). */
  void desenhar();
  /** Boné ou óculos na cabeça da última pessoa que `md` desenhou; desenha na hora. */
  void naCabeca(const Multidao &md, Objeto o, Color cor);
  /** Uma vez por quadro: relógio, câmera e relevo. */
  void quadro(float dt, Vector3 olho, const Terrain *ter) { dtQuadro = dt; relogio += dt; cam = olho; terreno = ter; nFila = 0; }
  /** A vaga `id` mudou de pessoa: o cachorro e o carrinho novos nascem ao lado dela. */
  void esquecer(int id) { tem[std::size_t(id)] = false; }
  bool pronto() const { return ok; }
  int vestidos = 0;        // quantos na fila do quadro (teste)
  float maiorGuia = 0;     // m: maior distância entre cachorro e dono já vista (teste)
private:
  struct Item { Matrix m; std::uint8_t obj; bool perto; Color cor; };
  void por(int objeto, const Matrix &m, float d2, Color cor = WHITE) { if (nFila < int(fila.size())) fila[std::size_t(nFila++)] = {m, std::uint8_t(objeto), d2 < PERTO * PERTO, cor}; }
  void cachorro(const Multidao &md, int id, float x, float y, float z, float yaw, bool emPe, float d2);
  static constexpr float PERTO = 11.f, LONGE = 75.f, PATAS_ATE = 18.f; // m da câmera: malha detalhada; nada além; patas
  std::array<Item, MAX * 8> fila{}; int nFila = 0;
  // cachorro ou carrinho da pessoa `id`
  std::array<bool, MAX> tem{};
  std::array<float, MAX> bx{}, bz{}, by{}, byaw{}, bfase{}, bvel{};
  Mesh malha[N_OBJETOS][2]{}; Mesh guia{};
  Material mat{}; bool ok = false;
  float dtQuadro = 0, relogio = 0; Vector3 cam{}; const Terrain *terreno = nullptr;
};
