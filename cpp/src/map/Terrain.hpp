#pragma once
#include "map/Cava.hpp"
#include "map/Lagos.hpp"
#include "map/Projection.hpp"
#include "world/Emporio.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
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
  /** Em quantas partes dividir a placa de asfalto a→b (meia largura `meia`): 4 onde, reta, ela ficaria longe do chão; senão 1. Quem desenha e quem anda usam a mesma conta. */
  int dobras(float ax, float az, float bx, float bz, float meia) const {
    const float L = std::hypot(bx - ax, bz - az); if (L < 2.f) return 1;
    const float nx = -(bz - az) / L * meia, nz = (bx - ax) / L * meia;
    for (const float s : {-1.f, 1.f}) {
      const float h0a = height(ax + nx * s, az + nz * s), h1 = height(bx + nx * s, bz + nz * s);
      for (const float t : {0.25f, 0.5f, 0.75f}) if (std::fabs(height(ax + (bx - ax) * t + nx * s, az + (bz - az) * t + nz * s) - h0a - (h1 - h0a) * t) > 0.2f) return 4;
    }
    return 1;
  }
  /** Altitude (m acima do mar) da origem: altura + origem() = altitude. */
  float origem() const { return h0; }
  void setOrigin() { h0 = 0; h0 = height(0, 0); }
  /** Terraplenagem do Empório da Resenha: a área da loja e dos estacionamentos fica plana em `p.y` e o relevo em volta
   *  volta ao natural em 14 m. Chamar ANTES de montar os blocos de perto (os blocos leem a altura já nivelada). */
  void nivelar(const DomPose &p) { plano = p; planoOn.store(p.ok); }
  /** Pedreira fictícia: o miolo do terreno dela afunda (o volume de rocha de world/Rocha aparece no lugar). Antes de montar o bloco dali. */
  void cavar(const Cava &c) { cava = c; cavaOn.store(c.ok, std::memory_order_release); }
  /** Piso plano dentro de um prédio aberto do mapa (shopping): retângulo com origem (x, z), `e` ao longo da fachada e `i` para dentro. */
  struct Plato { float x = 0, z = 0, ex = 1, ez = 0, ix = 0, iz = 1, u0 = 0, u1 = 0, v0 = 0, v1 = 0, y = 0;
    bool dentro(float px, float pz, float folga = 0) const { const float dx = px - x, dz = pz - z, u = dx * ex + dz * ez, v = dx * ix + dz * iz; return u > u0 - folga && u < u1 + folga && v > v0 - folga && v < v1 + folga; } };
  /** Registra o piso `k` (0 e 1: os dois shoppings; 2 e 3: a sala de cinema deles; sempre o mesmo lugar para o mesmo prédio, então pode repetir quando o bloco volta). */
  void aplainar(int k, const Plato &p) { if (!(platos.load(std::memory_order_acquire) & (1 << k))) { plato[std::size_t(k)] = p; platos.fetch_or(1 << k, std::memory_order_release); } }
  /** Piso de prédio aberto já registrado (nulo = ainda não). */
  const Plato *piso(int k) const { return platos.load(std::memory_order_acquire) >> k & 1 ? &plato[std::size_t(k)] : nullptr; }
  /** Piso em rampa suave (pátio do shopping): grade de alturas sobre um retângulo; `v` do Plato cresce para dentro do prédio. */
  struct Rampa { Plato area; int nu = 0, nv = 0; std::vector<float> h;
    /** Altura em s, t = 0..1 ao longo de u e de v, pelos mesmos dois triângulos do desenho. */
    float em(float s, float t) const { const float gu = std::clamp(s * float(nu), 0.f, float(nu) - 1e-3f), gv = std::clamp(t * float(nv), 0.f, float(nv) - 1e-3f); const int i = int(gu), j = int(gv); const float a = gu - float(i), b = gv - float(j); const auto g = [&](int x, int y) { return h[std::size_t(y * (nu + 1) + x)]; };
      return a >= b ? g(i, j) + (g(i + 1, j) - g(i, j)) * a + (g(i + 1, j + 1) - g(i + 1, j)) * b : g(i, j) + (g(i, j + 1) - g(i, j)) * b + (g(i + 1, j + 1) - g(i, j + 1)) * a; } };
  /** Registra a rampa `k` (uma por shopping; a mesma volta sempre igual). */
  void pavimentar(int k, std::shared_ptr<const Rampa> r) { auto &q = rampa[std::size_t(k)]; if (!q.load(std::memory_order_acquire)) { rampaDona[std::size_t(k)] = std::move(r); q.store(rampaDona[std::size_t(k)].get(), std::memory_order_release); } }
  /** Altura sem os pisos de prédio aberto: é a do desenho e da colisão do relevo. */
  float heightRelevo(float x, float z) const;
  /** Cava já aberta (nula = nenhuma). */
  const Cava *cavado() const { return cavaOn.load(std::memory_order_acquire) ? &cava : nullptr; }
  /** Lagos lidos do mapa (map/Lagos): cada um num nível só, com a margem em rampa. ChunkBuilder::lerLagos junta os de cada bloco antes de montá-lo. */
  Lagos lagos;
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
  std::array<std::shared_ptr<const Rampa>, 2> rampaDona; std::array<std::atomic<const Rampa *>, 2> rampa{}; std::array<Plato, 8> plato{}; std::atomic<int> platos{0};
  std::atomic<const CityGenerator *> cidade{nullptr};
  bool loadTile(int x, int y);
};
