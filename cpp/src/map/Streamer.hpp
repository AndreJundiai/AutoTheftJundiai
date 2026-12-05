#pragma once
#include "map/ChunkBuilder.hpp"
#include "physics/Physics.hpp"
#include "raylib.h"
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

/**
 * Mundo em blocos (streaming), como nos jogos de mundo aberto:
 *  - blocos de 800 m numa grade; os 3×3 em volta do jogador ficam carregados (a névoa esconde o resto);
 *  - 2 THREADS de carregamento baixam/decodificam os dados e montam malhas + formas de colisão;
 *  - a thread principal envia NO MÁXIMO 1 bloco por quadro à GPU e ao Jolt (sem soluço) e descarta os longe;
 *  - desenho só dos blocos na frente da câmera.
 * Os quadros em que um bloco entra/sai alocam (é carregamento, não o laço do jogo): `busy` avisa o teste.
 */
class Streamer {
public:
  Streamer(Physics &phys, const Projection &proj, Terrain &ter, int threads = 2);
  ~Streamer();
  /** Pede/solta blocos em volta de (px, pz) e envia até 1 bloco pronto. Chamar todo quadro. */
  void update(float px, float pz);
  void draw(const Camera3D &cam, const Shader &fog) const;
  /** Passada da sombra: só prédios e árvores perto de `foco` (raio r), com o shader de profundidade. */
  void drawCasters(Vector3 foco, float r, const Shader &depth) const;
  /** Placas de turismo (lugares do Guia) perto da câmera: poste + nome virado para a câmera. */
  void drawSigns(const Camera3D &cam, const Texture2D *signTex, int nTex) const;
  void setGuia(const Guia *g) { builder.setGuia(g); }
  /** Lugar do Dom Olívio (ver ChunkBuilder::acharDom): antes do 1º update. */
  DomPose acharDom(float sx, float sz) { return builder.acharDom(sx, sz); }
  /** Distâncias de desenho (centro do bloco à câmera): além de `longe` o bloco não é desenhado; além de `lod`, prédios sem
   *  janelas; árvores e postes só até `props`. PC: 1e9/650/900; celular: menos (modo leve). */
  void setDistancias(float longe, float lod, float props) { distLonge = longe; distLod = lod; distProps = props; }
  /** Todos os trechos de rua carregados (para a malha viária) — muda quando `version` muda. */
  void roadLists(std::vector<const std::vector<RoadPiece> *> &out) const { out.clear(); for (const Live &l : live) out.push_back(&l.pieces); }
  template <class F> void forEachPlace(F &&f) const { for (const Live &l : live) for (const PlaceInfo &p : l.places) f(p); }
  std::uint32_t version = 0; // muda quando um bloco entra/sai
  /** Espera o bloco de (px, pz) ficar pronto (tela de carregamento). */
  bool loadBlocking(float px, float pz, float timeoutS);
  /** Ponto de rua mais perto (para pôr o carro na rua). */
  bool nearestRoad(float x, float z, Vector3 &pos, float &heading) const;
  /** Nome da rua mais perto (até 25 m) ou nullptr. O texto vive enquanto o bloco estiver carregado. */
  const char *nomeRua(float x, float z) const;
  float height(float x, float z) const { return ter.height(x, z); }
  int chunks() const { return int(live.size()); }
  int buildings() const { int n = 0; for (const Live &l : live) n += l.nBuildings; return n; }
  int roads() const { int n = 0; for (const Live &l : live) n += l.nRoads; return n; }
  int pending() const { return inFlight.load(); }
  bool ready(float px, float pz) const { return isLive(int(std::floor(px / ChunkData::SIZE)), int(std::floor(pz / ChunkData::SIZE))); }
  bool busy = false; // este quadro enviou/descartou um bloco
private:
  struct Live {
    int cx, cz; Model terrain{}, roads{}, areas{}, buildings{}, buildingsFar{}, props{};
    std::vector<PlaceInfo> places;
    JPH::BodyID ground, build;
    std::vector<RoadPiece> pieces;
    std::vector<std::string> nomesRuas;
    int nBuildings = 0, nRoads = 0;
  };
  void worker();
  bool isLive(int cx, int cz) const;
  bool isRequested(int cx, int cz) const;
  void upload(ChunkData &c);
  void unload(std::size_t i);
  Physics &phys;
  Terrain &ter;
  ChunkBuilder builder;
  std::vector<Live> live;
  std::vector<std::pair<int, int>> requested; // pedidos ainda não enviados à GPU
  struct Falha { int cx, cz; double ate; };
  std::vector<Falha> falhas; // blocos que falharam (sem internet): só tenta de novo depois de 10 s
  std::deque<std::pair<int, int>> todo;        // fila para as threads
  std::deque<std::unique_ptr<ChunkData>> prontos; // prontos para enviar
  std::mutex m;
  std::condition_variable cv;
  std::vector<std::thread> threads;
  std::atomic<int> inFlight{0};
  bool stop = false;
  float distLonge = 1e9f, distLod = 650.f, distProps = 900.f;
  static constexpr int RADIUS = 1; // 3×3 blocos
};
