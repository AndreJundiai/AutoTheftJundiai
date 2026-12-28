#pragma once
#include "raylib.h"
#include <algorithm>
#include <array>
#include <cmath>
/**
 * CORTE DO QUE ESTÁ ATRÁS DOS PRÉDIOS (occlusion culling na CPU, sem esperar resposta da placa).
 * Um "horizonte" em volta da câmera: para cada uma das DIR direções guarda até que altura a parede mais alta de perto tapa a vista
 * (inclinação = subida ÷ distância) e a que distância ela está. Uma caixa some se, em TODAS as direções que ocupa, fica mais longe
 * que a parede e abaixo da linha que passa pelo topo dela.
 *  - Só contam paredes de prédio, de frente para a câmera, até ALCANCE metros: com a câmera dentro de um prédio nada é cortado.
 *  - As paredes vão até abaixo do chão, então a linha de visão que passa mais baixo que o topo bate nela ou no terreno.
 *  - Conservador: na dúvida, desenha. Nenhuma alocação: arrays fixos e um laço por parede.
 */
struct Horizonte {
  static constexpr int DIR = 4096;             // 0,09° cada: pouco mais de 1 pixel na tela
  static constexpr float ALCANCE = 160.f, PERTO = 1.f; // m
  struct Parede { float ax, az, bx, bz, topo; }; // de a para b com o lado de fora à esquerda (contorno horário dos prédios)

  void comecar(Vector3 olho) {
    if (!pronto) { for (int i = 0; i < DIR; ++i) { const float a = (float(i) + 0.5f) * PASSO; dx[std::size_t(i)] = std::sin(a); dz[std::size_t(i)] = std::cos(a); } pronto = true; }
    o = olho; paredes = 0; inc.fill(-1e9f); dist.fill(1e9f);
  }
  void tapar(const Parede &p) {
    const float ax = p.ax - o.x, az = p.az - o.z, bx = p.bx - o.x, bz = p.bz - o.z, ex = bx - ax, ez = bz - az, l2 = ex * ex + ez * ez;
    const float t = std::clamp(-(ax * ex + az * ez) / l2, 0.f, 1.f), qx = ax + ex * t, qz = az + ez * t, d2 = qx * qx + qz * qz;
    if (d2 > ALCANCE * ALCANCE || d2 < PERTO * PERTO) return;
    const float nx = -ez, nz = ex, k = ax * nx + az * nz; // k < 0: a câmera está do lado de fora desta parede
    if (k > -PERTO * std::sqrt(l2)) return;
    const float sobe = p.topo - o.y; float a0 = std::atan2(ax, az), a1 = std::atan2(bx, bz);
    float giro = a1 - a0; if (giro > PI) giro -= 2 * PI; if (giro < -PI) giro += 2 * PI;
    if (giro < 0) { a0 = a1; giro = -giro; }
    const int i0 = int(std::ceil(a0 / PASSO - 0.5f)), i1 = int(std::floor((a0 + giro) / PASSO - 0.5f)); // direções cujo meio cai na parede
    ++paredes;
    for (int i = i0; i <= i1; ++i) {
      const auto j = std::size_t(i & (DIR - 1)); const float d = k / (dx[j] * nx + dz[j] * nz); // onde a direção encontra a parede
      if (!(d > 0)) continue;
      const float s = sobe / d; if (s > inc[j]) { inc[j] = s; dist[j] = d; }
    }
  }
  /** A caixa está inteira atrás das paredes? */
  bool tapada(const BoundingBox &b) const {
    if (!paredes || (o.x > b.min.x && o.x < b.max.x && o.z > b.min.z && o.z < b.max.z)) return false;
    const float px = std::max({b.min.x - o.x, 0.f, o.x - b.max.x}), pz = std::max({b.min.z - o.z, 0.f, o.z - b.max.z}), perto = std::hypot(px, pz);
    const float lx = std::max(std::fabs(b.min.x - o.x), std::fabs(b.max.x - o.x)), lz = std::max(std::fabs(b.min.z - o.z), std::fabs(b.max.z - o.z));
    const float sobe = b.max.y - o.y, s = sobe / (sobe > 0 ? std::max(perto, 0.1f) : std::hypot(lx, lz));
    const float am = std::atan2((b.min.x + b.max.x) * 0.5f - o.x, (b.min.z + b.max.z) * 0.5f - o.z); float g0 = 0, g1 = 0;
    for (const float x : {b.min.x, b.max.x}) for (const float z : {b.min.z, b.max.z}) {
      float g = std::atan2(x - o.x, z - o.z) - am; if (g > PI) g -= 2 * PI; if (g < -PI) g += 2 * PI;
      g0 = std::min(g0, g); g1 = std::max(g1, g);
    }
    const int i0 = int(std::floor((am + g0) / PASSO)), i1 = int(std::ceil((am + g1) / PASSO));
    for (int i = i0; i <= i1; ++i) { const auto j = std::size_t(i & (DIR - 1)); if (inc[j] <= s || dist[j] >= perto) return false; }
    return true;
  }
  int paredes = 0; // quantas entraram neste quadro
private:
  static constexpr float PASSO = 2 * PI / float(DIR);
  Vector3 o{}; bool pronto = false;
  std::array<float, DIR> dx{}, dz{}, inc{}, dist{};
};
