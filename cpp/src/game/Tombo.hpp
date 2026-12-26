#pragma once
#include "ai/Corpos.hpp"
#include "game/Player.hpp"
#include "render/Multidao.hpp"
#include "raymath.h"
#include <cmath>
/**
 * TOMBO DO JOGADOR: atropelado, caído de alto ou jogado da moto. O corpo solto (ai/Corpos) leva o personagem até parar; depois ele
 * levanta sozinho, a partir da pose em que ficou. Enquanto isso o controle não responde (menos de 5 s no pior caso).
 */
class Tombo {
public:
  bool ativo() const { return fase != NADA; }
  /** Acabou de levantar: por 2,5 s nenhum carro o derruba de novo (dá tempo de sair da rua). */
  bool protegido() const { return ativo() || folga > 0; }
  int tombos = 0;
  /** Derruba com a velocidade `vel` (m/s). Sem corpo livre na física, só cai e levanta no lugar. */
  void derrubar(Player &pl, Corpos &corpos, const Multidao &md, Vector3 vel) {
    if (ativo()) return;
    ++tombos; t = 0; fase = SOLTO; pl.visible = true; pl.clipeForcado = -1; pl.pararGolpes();
    const Vector3 p = pl.position(); Quaternion q[Corpos::OSSOS];
    k = corpos.lancar({p.x, p.y + 0.96f, p.z}, vel, md.poseNaTela(Multidao::ID_JOGADOR, pl.heading, q) ? q : nullptr, pl.heading);
    if (k < 0) comecarALevantar(pl);
  }
  void update(Player &pl, Corpos &corpos, const Multidao &md, float dt) {
    if (fase == NADA) { folga = folga > dt ? folga - dt : 0.f; return; }
    t += dt;
    if (fase == SOLTO) {
      float v; const Vector3 p = corpos.ler(k, v);
      corpos.pose(k, pl.osso, pl.quadril); pl.solto = true;
      float x = p.x, z = p.z; md.deitado(pl.tipoModelo(), pl.osso, pl.quadril, x, z, pl.heading);
      pl.teleport(JPH::RVec3(x, p.y + 0.02f, z)); pl.speed = 0; quieto = v < 0.4f ? quieto + dt : 0.f;
      if ((quieto > 0.35f && t > 0.7f) || t > 5.f) { corpos.soltar(k); k = -1; pl.solto = false; comecarALevantar(pl); }
      return;
    }
    const float u = t / Multidao::duracao(Multidao::LEVANTAR);
    pl.clipeForcado = Multidao::LEVANTAR; pl.faseForcada = u < 1.f ? u : 1.f;
    if (u >= 1.f) { fase = NADA; folga = 2.5f; pl.clipeForcado = -1; }
  }
  /** Levado para outro lugar no meio do tombo (delegacia, hospital): fica de pé na hora. */
  void cancelar(Player &pl, Corpos &corpos) { if (k >= 0) corpos.soltar(k); k = -1; if (fase != NADA) { pl.solto = false; pl.clipeForcado = -1; } fase = NADA; folga = 2.5f; }
private:
  enum Fase { NADA, SOLTO, LEVANTANDO } fase = NADA;
  void comecarALevantar(Player &pl) { fase = LEVANTANDO; t = quieto = 0; pl.clipeForcado = Multidao::LEVANTAR; pl.faseForcada = 0; }
  float t = 0, quieto = 0, folga = 0; int k = -1;
};
