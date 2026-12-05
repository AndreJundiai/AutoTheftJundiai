#pragma once
#include "map/Projection.hpp"
#include "world/DomOlivio.hpp"
#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <shared_mutex>
#include <vector>
/**
 * Relevo real (AWS Terrain Tiles / Terrarium, zoom 13, ~19 m por pixel em Jundiaí): altura = (R·256 + G + B/256) − 32768.
 * Mesmos dados do jogo web. Tiles baixados e guardados no cache em disco pelas threads de carregamento;
 * a consulta de altura é segura entre threads. Alturas relativas à origem (y = 0 no ponto inicial).
 */
class Terrain {
public:
  explicit Terrain(const Projection &p) : proj(p) {}
  /** Garante os tiles que cobrem o retângulo (metros locais). Pode baixar: só em thread de carregamento. */
  bool ensure(float x0, float z0, float x1, float z1);
  /** Altura (m) em x,z; 0 onde o tile ainda não carregou. */
  float height(float x, float z) const;
  void setOrigin() { h0 = 0; h0 = height(0, 0); }
  /** Terraplenagem do Dom Olívio: a área da loja e dos estacionamentos fica plana em `p.y` e o relevo em volta
   *  volta ao natural em 14 m. Chamar ANTES de montar os blocos de perto (os blocos leem a altura já nivelada). */
  void nivelar(const DomPose &p) { plano = p; planoOn.store(p.ok); }
  /** Altura natural (sem a terraplenagem). */
  float heightNatural(float x, float z) const;
private:
  static constexpr int Z = 13;
  const Projection &proj;
  std::map<std::int64_t, std::shared_ptr<std::vector<float>>> tiles;
  mutable std::shared_mutex m;
  float h0 = 0;
  DomPose plano;
  std::atomic<bool> planoOn{false};
  bool loadTile(int x, int y);
};
