#pragma once
#include "map/Projection.hpp"
#include "raylib.h"
#include <atomic>
#include <string>
#include <thread>
#include <vector>
/**
 * SERRAS NO HORIZONTE: a silhueta real dos morros em volta de Jundiaí (a Serra do Japi fica a uns 12 km da partida),
 * vista de qualquer rua. O mapa da rua só vai até a névoa (centenas de metros); daqui para longe vale esta malha única
 * de 26 × 26 km, no relevo aberto que o jogo já usa (zoom 11, ~70 m por ponto), baixado e montado em segundo plano.
 *  - posição e forma são as reais e nenhum morro é inventado; a mais de 7 km a altura quase dobra (cidade estilizada), de perto é a real;
 *  - a cor vem da altitude (mata, mata de altitude e laje de pedra) e some no azul da distância; chuva e neblina tampam;
 *  - fora da câmera não é desenhado. Pouco detalhe de propósito: é paisagem de longe.
 */
class Serra {
public:
  ~Serra() { if (th.joinable()) th.join(); }
  /** Começa a baixar e montar numa thread. */
  void iniciar(const Projection &p);
  /** Por quadro: quando a thread termina, manda os pedaços para a placa (um por quadro). */
  void quadro();
  struct Luz { Vector3 horizonte, sol, solCor, ceu; float clarao, noite, nevoa, opaca; }; // nevoa: 0 = dia limpo, 1 = nada se vê
  /** Dentro de BeginMode3D, depois do céu. */
  void desenhar(const Camera3D &cam, float aspecto, const Luz &l) const;
  void descarregar();
  int triangulos() const { return tris; }
  /** Ponto mais alto da malha (m acima do mar) e onde fica: para o teste e o log. */
  float pico = 0, picoX = 0, picoZ = 0;
private:
  static constexpr float LADO = 13000.f;            // meia largura
  static constexpr int PED = 6, CEL = 24;            // PED×PED pedaços de CEL×CEL células (~180 m)
  struct Pedaco { Mesh m{}; Vector3 c{}; float r = 0; };
  std::vector<Pedaco> pedacos;
  std::thread th; std::atomic<bool> feito{false};
  std::size_t subidos = 0; int tris = 0;
  Material mat{}; int uCam = -1, uHoriz = -1, uSol = -1, uSolCor = -1, uCeu = -1, uPar = -1, uMar = -1, uIni = -1, uProf = -1; bool ok = false; float mar = 0;
  void montar(const Projection &p);
};
