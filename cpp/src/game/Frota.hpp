#pragma once
#include "ai/RoadGraph.hpp"
#include "game/Missions.hpp"
#include "raylib.h"
#include <array>

class Physics;
class Terrain;
class Traffic;

/**
 * FROTA DA MISSÃO: os carros que o roteiro põe na rua (fujão, rivais da corrida, caminhões do comboio, carros que perseguem).
 * As missões (game/Missions) decidem o quê e quando; aqui os pedidos viram carros do trânsito e as posições voltam para elas.
 * O destino é guardado em metros: o número do nó da malha muda quando um bloco do mapa entra ou sai.
 */
class Frota {
public:
  static constexpr int N = MissionCtx::FROTA;
  Frota() { esquecer(); }
  /** Antes de Missions::update: onde está cada carro. */
  void preencher(MissionCtx &c, const Traffic &t) const;
  /** Depois de Missions::update: cria, tira, freia e dá rumo. (px,pz) e (fx,fz): jogador e para onde ele anda. */
  void aplicar(const MissionCmd &cmd, Physics &phys, Traffic &t, RoadGraph &g, const Terrain &ter, float dt, float px, float pz, float fx, float fz);
  /** Esquece os carros sem tocar no trânsito (troca de cidade: ele já foi esvaziado). */
  void esquecer() { idx.fill(-1); }
  /** Carro do trânsito na vaga k, ou -1. */
  int carro(int k, const Traffic &t) const;
  /** Cor da seta em cima do carro: laranja = alvo ou rival, azul = proteger, vermelho = ataca. */
  Color cor(int k) const;
private:
  bool pontoLigado(RoadGraph &g, int no, float vx, float vz, float &x, float &z);
  std::array<int, 96> caminho{}; // rascunho do A*
  int noAlvo(int k, const Traffic &t, const RoadGraph &g, float px, float pz, float fx, float fz) const;
  std::array<int, N> idx{}, segue{};
  std::array<PapelCarro, N> papel{};
  std::array<float, N> dX{}, dZ{}, noX{}, noZ{}, relogio{}; // destino pedido e o nó da malha mais perto dele
  std::array<bool, N> noDestino{}; // o nó escolhido é o do destino, e não só a borda do mapa já carregado
  std::uint32_t versao = 0;
};
