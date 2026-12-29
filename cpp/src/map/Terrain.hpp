#pragma once
#include "map/Cava.hpp"
#include "map/Projection.hpp"
#include "world/DomOlivio.hpp"
#include <algorithm>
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
class CityGenerator;
class Terrain {
public:
  /** `zoom` menor cobre mais longe com menos detalhe (world/Serra usa 11: ~70 m por ponto). */
  explicit Terrain(const Projection &p, int zoom = 13) : Z(zoom), proj(p) {}
  /** Garante os tiles que cobrem o retângulo (metros locais). Pode baixar: só em thread de carregamento. */
  bool ensure(float x0, float z0, float x1, float z1);
  /** Altura (m) em x,z; 0 onde o tile ainda não carregou. */
  float height(float x, float z) const;
  /** Altitude (m acima do mar) da origem: altura + origem() = altitude. */
  float origem() const { return h0; }
  void setOrigin() { h0 = 0; h0 = height(0, 0); }
  /** Terraplenagem do Dom Olívio: a área da loja e dos estacionamentos fica plana em `p.y` e o relevo em volta
   *  volta ao natural em 14 m. Chamar ANTES de montar os blocos de perto (os blocos leem a altura já nivelada). */
  void nivelar(const DomPose &p) { plano = p; planoOn.store(p.ok); }
  /** Pedreira fictícia: o miolo do terreno dela afunda (o volume de rocha de world/Rocha aparece no lugar). Antes de montar o bloco dali. */
  void cavar(const Cava &c) { cava = c; cavaOn.store(c.ok, std::memory_order_release); }
  /** Cava já aberta (nula = nenhuma). */
  const Cava *cavado() const { return cavaOn.load(std::memory_order_acquire) ? &cava : nullptr; }
  /** Cidade da viagem: dentro da região dela o relevo é o do gerador (nulo = mapa real em toda parte). */
  void setCidade(const CityGenerator *c) { cidade.store(c); }
  /** Altura natural (sem a terraplenagem). */
  float heightNatural(float x, float z) const;
private:
  const int Z;
  /** O relevo aberto mede a copa das árvores, não o chão: na serra o pico sai com 1.318 m e o oficial é 1.290,6 m. O desconto
   *  cresce com a altitude, de zero a 850 m (cidade) até 27 m no topo; é um ajuste pelo pico, não uma medida da mata. */
  static float semCopa(float h) { const float k = (h - 850.f) / 468.f; return h <= 850.f ? h : h - 27.4f * std::min(1.f, k) * (2.f - std::min(1.f, k)); }
  const Projection &proj;
  std::map<std::int64_t, std::shared_ptr<std::vector<float>>> tiles;
  mutable std::shared_mutex m;
  float h0 = 0;
  DomPose plano;
  std::atomic<bool> planoOn{false};
  Cava cava; std::atomic<bool> cavaOn{false};
  std::atomic<const CityGenerator *> cidade{nullptr};
  bool loadTile(int x, int y);
};
