#pragma once
#include "ai/Traffic.hpp"
#include "game/Vehicle.hpp"
#include "map/Streamer.hpp"
#include "raymath.h"
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
/**
 * TESTE DAS BATIDAS (ATJ_BATIDAS=1 com --teste-mapa): lança o carro a 50 km/h contra o que existe na rua (parede, poste,
 * árvore, carro do trânsito, placa, lixeira, banco, orelhão) e raspa numa parede. Mede o tranco (mudança de velocidade), quanto passou do obstáculo e o amassado.
 * Fotos: batida-<passo>.png. Os pontos vêm do mapa carregado (nenhuma coordenada aqui).
 */
struct RoteiroBatidas {
  enum Caso { PAREDE, RASPAO, POSTE, ARVORE, TRANSITO, PLACA, LIXEIRA, BANCO, ORELHAO, N_CASOS };
  static constexpr const char *NOME[N_CASOS] = {"parede", "raspao", "poste", "arvore", "carro do transito", "placa", "lixeira", "banco", "orelhao"};
  static constexpr float V = 14.f;
  bool ligado = false, fim = false, pronta = false; char foto[40] = ""; Vector3 camAlvo{}, camOlho{};
  int batidas = 0; // Ev::Batida recebidas (main soma)
  bool raio(Physics &p, Vector3 a, Vector3 b, float &f, Vector3 *n = nullptr) const {
    JPH::RRayCast r{JPH::RVec3(a.x, a.y, a.z), JPH::Vec3(b.x - a.x, b.y - a.y, b.z - a.z)}; JPH::RayCastResult h;
    if (!p.sys.GetNarrowPhaseQuery().CastRay(r, h, {}, JPH::SpecifiedObjectLayerFilter(Layer::STATIC))) return false;
    f = h.mFraction;
    if (n) { JPH::BodyLockRead l(p.sys.GetBodyLockInterface(), h.mBodyID); if (l.Succeeded()) { const JPH::Vec3 q = l.GetBody().GetWorldSpaceSurfaceNormal(h.mSubShapeID2, r.GetPointOnRay(h.mFraction)); *n = {q.GetX(), q.GetY(), q.GetZ()}; } }
    return true;
  }
  /** Caminho plano e livre de `d` metros até (x,z), chegando por `a`? */
  bool livre(Physics &p, const Streamer &m, float x, float z, float a, float d) const {
    const float sx = x - std::sin(a) * d, sz = z - std::cos(a) * d, h = m.height(x, z), hs = m.height(sx, sz); float f;
    if (std::fabs(h - hs) > 0.7f) return false;
    for (float l : {-0.9f, 0.f, 0.9f}) { const float ox = std::cos(a) * l, oz = -std::sin(a) * l; if (raio(p, {sx + ox, hs + 0.8f, sz + oz}, {x + ox, h + 0.8f, z + oz}, f)) return false; }
    return true;
  }
  bool acharParede(Physics &p, const Streamer &m, Vector3 c) {
    bool ok = false; int pula = 0;
    for (int volta = 0; volta < 3 && !ok; ++volta) m.forEachRua([&](const RoadPiece &r) { // uma rua em cada três; as outras só se não achar. Da rua para o lote: a primeira parede em pé e plana
      const float dx = r.bx - r.ax, dz = r.bz - r.az, l = std::hypot(dx, dz), mx = (r.ax + r.bx) * 0.5f, mz = (r.az + r.bz) * 0.5f;
      if (ok || l < 12.f || std::hypot(mx - c.x, mz - c.z) > 250.f || ++pula % 3 != volta) return;
      const float px = -dz / l, pz = dx / l, y = m.height(mx, mz) + 1.f; float f; Vector3 n{};
      if (!raio(p, {mx, y, mz}, {mx + px * 14, y, mz + pz * 14}, f, &n) || f * 14.f < 7.5f || std::fabs(n.y) > 0.1f || std::fabs(n.x * px + n.z * pz) < 0.95f) return;
      const float qx = mx + px * f * 14, qz = mz + pz * f * 14, a = std::atan2(px, pz);
      for (float s : {-3.f, 3.f}) { float g2; if (!raio(p, {mx + dx / l * s, y, mz + dz / l * s}, {mx + dx / l * s + px * 14, y, mz + dz / l * s + pz * 14}, g2) || std::fabs(g2 - f) * 14 > 0.4f) return; }
      if (std::fabs(m.height(qx, qz) - y + 1.f) > 0.5f) return;
      ax = qx; az = qz; rumo = a; ok = true;
      if (caso == RASPAO) { rumo = a + 75 * DEG2RAD; ax -= std::sin(a) * 0.6f; az -= std::cos(a) * 0.6f; }
    }), pula = 0;
    return ok;
  }
  bool achar(Physics &p, const Streamer &m, Traffic &tr, RoadGraph &g, const Terrain &ter, Vector3 c) {
    bool ok = false;
    if (caso == POSTE || caso == ARVORE) m.forEachTronco([&](const Vector3 &q) {
      if (ok || (q.y > 0.25f) != (caso == ARVORE) || std::hypot(q.x - c.x, q.z - c.z) > 250.f) return;
      for (int k = 0; k < 12 && !ok; ++k) if (livre(p, m, q.x, q.z, float(k) * PI / 6, 9.f)) { ax = q.x; az = q.z; rumo = float(k) * PI / 6; ok = true; }
    });
    else if (caso > TRANSITO) { float perto = 400.f; m.forEachSolto([&](const Solto &q) { // a mais perto: a ordem dos blocos carregados muda a cada execução
      const float dq = std::hypot(q.x - c.x, q.z - c.z);
      const bool placa = q.peca >= Mobiliario::PARE && q.peca <= Mobiliario::PLACA_PEDESTRE;
      if (dq > perto || q.arrancado || (caso == PLACA ? !placa : q.peca != (caso == LIXEIRA ? Mobiliario::LIXEIRA : caso == BANCO ? Mobiliario::BANCO : Mobiliario::ORELHAO))) return;
      float alX = q.x, alZ = q.z; // a lixeira fica a 0,8 m do poste: mira meio metro para fora
      if (caso == LIXEIRA) m.forEachTronco([&](const Vector3 &p2) { const float ex = q.x - p2.x, ez = q.z - p2.z, d = std::hypot(ex, ez); if (d < 1.1f && d > 0.1f) { alX = q.x + ex / d * 0.55f; alZ = q.z + ez / d * 0.55f; } });
      for (int k = 0; k < 12; ++k) { const float a = float(k) * PI / 6; bool so = true; // sem poste nem árvore no caminho
        m.forEachTronco([&](const Vector3 &p2) { const float ex = p2.x - alX, ez = p2.z - alZ, ao = ex * std::sin(a) + ez * std::cos(a); so = so && !(ao > -9.f && ao < 11.f && std::fabs(ex * std::cos(a) - ez * std::sin(a)) < 1.2f); });
        if (so && livre(p, m, alX, alZ, a, 9.f) && livre(p, m, alX + std::sin(a) * 9.f, alZ + std::cos(a) * 9.f, a, 8.f)) { ax = alX; az = alZ; rumo = a; ok = true; perto = dq; break; } }
    }); }
    else if (caso == TRANSITO) { Vector3 r; float h; if (m.nearestRoad(c.x + 30.f, c.z, r, h)) { iCarro = tr.spawnParado(p, g, ter, r.x, r.z, false, 0, 0, 0); if (iCarro >= 0) { const auto k = std::size_t(iCarro); ax = tr.x[k]; az = tr.z[k]; rumo = tr.yaw[k]; ok = true; } } }
    else ok = acharParede(p, m, c);
    return ok;
  }
  void quadro(float dt, float simT, Traffic &tr, RoadGraph &g, const Terrain &ter, Vehicle &carro, Physics &p, const Streamer &m) {
    pronta = false; if (simT < 3.f || fim) return;
    if (t < 0) {
      while (caso < N_CASOS && !achar(p, m, tr, g, ter, carro.position(p))) { std::printf("batida %-18s SEM LUGAR\n", NOME[caso]); ++caso; }
      if (caso >= N_CASOS) { fim = true; return; }
      const float d = caso == RASPAO ? 5.f : 8.f, x = ax - std::sin(rumo) * d, z = az - std::cos(rumo) * d;
      carro.consertar(); carro.teleport(p, x, m.height(x, z) + 0.75f, z, rumo); espera = 0.35f; ix = x; iz = z;
      vA = V; tranco = passou = 0; t = 0; batidas = 0; vFim = V;
      camAlvo = {ax, m.height(ax, az) + 0.8f, az}; camOlho = {ax - std::cos(rumo) * 6 - std::sin(rumo) * 5, camAlvo.y + 2.f, az + std::sin(rumo) * 6 - std::cos(rumo) * 5};
      return;
    }
    if (espera > 0) { // o corpo das coisas de perto entra (5 vezes por segundo) e só então o carro é lançado
      if ((espera -= dt) > 0) return;
      for (int i = 0; i < Traffic::N; ++i) if (const auto k = std::size_t(i); i != iCarro && tr.act[k] && std::hypot(tr.x[k] - ax, tr.z[k] - az) < 35.f) tr.liberar(p, i); // só o obstáculo medido na frente: carro cruzando estraga a medida
      carro.teleport(p, ix, m.height(ix, iz) + 0.75f, iz, rumo); p.bodies().SetLinearVelocity(carro.body, JPH::Vec3(std::sin(rumo) * V, 0, std::cos(rumo) * V));
      return;
    }
    const JPH::Vec3 v = p.bodies().GetLinearVelocity(carro.body); const float s = std::hypot(v.GetX(), v.GetZ());
    if (t > 0.05f) tranco = std::max(tranco, vA - s);
    vA = s; t += dt;
    const Vector3 q = carro.position(p); passou = std::max(passou, (q.x - ax) * std::sin(rumo) + (q.z - az) * std::cos(rumo)); if (t < 0.9f) vFim = s;
    if (t >= 0.9f && t - dt < 0.9f) { std::snprintf(foto, sizeof foto, "batida-%d.png", caso); pronta = true; }
    if (t > 1.4f) {
      const float d = carro.dano[0] + carro.dano[1] + carro.dano[2] + carro.dano[3];
      std::printf("batida %-18s tranco %4.1f m/s · centro do carro passou %5.1f m do alvo · %2.0f%% da velocidade depois · amassado %.2f · avisos %d\n", NOME[caso], double(tranco), double(passou), double(100 * vFim / V), double(d), batidas); std::fflush(stdout);
      if (iCarro >= 0) { tr.liberar(p, iCarro); iCarro = -1; }
      medida[caso] = {tranco, passou, vFim / V, d, batidas}; ++caso; t = -1;
    }
  }
  /** Uma parede lisa perto de `c`, com rua na frente: ponto e o rumo que bate de frente nela. */
  bool parede(Physics &p, const Streamer &m, Vector3 c, float &x, float &z, float &r) { caso = PAREDE; if (!acharParede(p, m, c)) return false; x = ax; z = az; r = rumo; return true; }
  /** Cada coisa reage como deve: o que é preso no chão para o carro, o que é leve voa sem parar o carro, e batida forte avisa o jogo. */
  int resumo() const {
    bool bom = fim; const auto ok = [&](Caso c, bool b) { if (!b) std::printf("FALHA na batida: %s\n", NOME[c]); bom &= b; };
    ok(PAREDE, medida[PAREDE].avisos > 0 && medida[PAREDE].dano > 0.2f); ok(RASPAO, medida[RASPAO].resta > 0.5f);
    for (Caso c : {POSTE, ARVORE}) ok(c, medida[c].passou < 0.5f && medida[c].avisos > 0 && medida[c].dano > 0.2f);
    ok(TRANSITO, medida[TRANSITO].tranco > 3.f && medida[TRANSITO].resta > 0.1f && medida[TRANSITO].avisos > 0);
    for (Caso c : {PLACA, LIXEIRA}) ok(c, medida[c].resta > 0.6f && medida[c].passou > 1.f);
    for (Caso c : {BANCO, ORELHAO}) ok(c, medida[c].passou > 0.f);
    std::printf("%s\n", bom ? "APROVADO" : "REPROVADO"); return bom ? 0 : 1;
  }
private:
  struct Medida { float tranco = 0, passou = 0, resta = 0, dano = 0; int avisos = 0; } medida[N_CASOS];
  int caso = 0, iCarro = -1; float t = -1, espera = 0, ix = 0, iz = 0, ax = 0, az = 0, rumo = 0, vA = 0, tranco = 0, passou = 0, vFim = 0;
};
