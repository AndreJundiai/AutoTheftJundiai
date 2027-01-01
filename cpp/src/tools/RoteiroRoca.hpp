#pragma once
#include "game/Player.hpp"
#include "game/VidaRoca.hpp"
#include "map/Streamer.hpp"
#include "raymath.h"
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <cmath>
#include <cstdio>
/**
 * TESTE DAS ESTRADAS DE TERRA (ATJ_ROCA=1 com --teste-mapa): vai à zona rural, confere que há sítios, que nenhum invade a estrada, que dá para entrar pela
 * porteira, que passa gente e que ninguém sai da estrada, atravessa outro ou salta de lugar. Fotos: roca-*.png.
 */
struct RoteiroRoca {
  const VidaRoca *roca = nullptr; bool ligado = false, fim = false, pronta = false, olha = false; char foto[32] = ""; Vector3 camP{}, camA{};
  void quadro(float dt, float simT, FrameInput &in, Player &pl, const Physics &phys, const Streamer &m) {
    if (simT < 2.f || fim || pronta) return; in = FrameInput{}; t += dt; const auto vai = [&] { ++passo; t = 0; };
    const auto ok = [&](bool v, const char *n) { std::printf("roca: %-60s %s\n", n, v ? "ok" : "FALHOU"); std::fflush(stdout); falhas += !v; };
    const auto por = [&](float x, float z) { pl.teleport(JPH::RVec3(x, m.height(x, z) + 0.3f, z)); };
    const auto fotoDe = [&](const char *n) { std::snprintf(foto, sizeof foto, "roca-%s.png", n); pronta = true; };
    const auto mira = [&](const SitioInfo &s, float u, float d, float alto, float u2, float d2, float alto2) { const float x = s.px(u, d), z = s.pz(u, d), x2 = s.px(u2, d2), z2 = s.pz(u2, d2); camP = {x, m.height(x, z) + alto, z}; camA = {x2, m.height(x2, z2) + alto2, z2}; olha = true; };
    switch (passo) {
    case 0: if (volta >= 8) { ok(false, "há sítios na beira das estradas de terra"); fim = true; break; } { // sai da cidade para um lado de cada vez até achar a roça
      const Vector3 o = volta ? origem : pl.position(); origem = o; const float a = PI + PI * 0.25f * float(volta++); lx = o.x + std::cos(a) * 4400.f; lz = o.z + std::sin(a) * 4400.f; por(lx, lz); vai(); } break;
    case 1: { por(lx, lz); if (t < 2.f || m.pending() > 0 || !m.ready(lx, lz)) { if (t > 100.f) { ok(false, "o mapa da zona rural chegou"); fim = true; } break; }
      float bd = 1e9f; int n = 0; bool rua = true; m.forEachSitio([&](const SitioInfo &q) { ++n; if (const float d = std::hypot(q.x - lx, q.z - lz); d < bd) { bd = d; s = q; }
        Vector3 r; float h, w = 6; for (const float u : {-22.f, 0.f, 22.f}) for (const float d : {5.f, 24.f, 43.f}) if (m.nearestRoad(q.px(u, d), q.pz(u, d), r, h, &w)) rua &= std::hypot(r.x - q.px(u, d), r.z - q.pz(u, d)) > w * 0.5f; });
      std::printf("  %d sítios em volta, o mais perto a %.0f m\n", n, double(bd)); if (!n) { passo = 0; break; } ok(true, "há sítios na beira das estradas de terra"); ok(rua, "nenhum sítio invade o asfalto");
      por(s.px(Sitios::PORTEIRA, -0.6f), s.pz(Sitios::PORTEIRA, -0.6f)); vai(); } break;
    case 2: if (t < 2.f || m.pending() > 0) break; { // da estrada até a frente da casa, à altura do peito, sem bater em nada
      const Vector3 a{s.px(Sitios::PORTEIRA, 0), 0, s.pz(Sitios::PORTEIRA, 0)}, b{s.px(Sitios::PORTEIRA, 16.f), 0, s.pz(Sitios::PORTEIRA, 16.f)}; bool livre = true;
      for (int k = 0; k < 8; ++k) { const float u = float(k) / 8.f, v = float(k + 1) / 8.f, x0 = a.x + (b.x - a.x) * u, z0 = a.z + (b.z - a.z) * u, x1 = a.x + (b.x - a.x) * v, z1 = a.z + (b.z - a.z) * v; const float y0 = m.height(x0, z0) + 1.f, y1 = m.height(x1, z1) + 1.f; JPH::RRayCast r{JPH::RVec3(x0, y0, z0), JPH::Vec3(x1 - x0, y1 - y0, z1 - z0)}; JPH::RayCastResult h; livre &= !phys.sys.GetNarrowPhaseQuery().CastRay(r, h, JPH::SpecifiedBroadPhaseLayerFilter(JPH::BroadPhaseLayer(0)), JPH::SpecifiedObjectLayerFilter(Layer::STATIC)); }
      ok(livre, "a porteira está aberta e o caminho, livre"); const float x = s.px(0, Sitios::FRENTE), z = s.pz(0, Sitios::FRENTE), y = m.height(x, z) + 0.7f; JPH::RRayCast r{JPH::RVec3(x - s.nx * 1.5f, y, z - s.nz * 1.5f), JPH::Vec3(s.nx * 3.f, 0, s.nz * 3.f)}; JPH::RayCastResult h; ok(phys.sys.GetNarrowPhaseQuery().CastRay(r, h), "a cerca segura quem encosta");
      mira(s, -15.f, -9.f, 5.5f, 1.f, 20.f, 1.5f); vai(); } break;
    case 3: if (t > 1.5f) { fotoDe("sitio"); vai(); } break;
    case 4: mira(s, -13.f, 9.5f, 1.9f, -17.f, 15.f, 0.9f); if (t > 1.5f) { fotoDe("gado"); vai(); } break;
    case 5: mira(s, 2.5f, 15.5f, 2.2f, 10.f, 25.f, 1.9f); if (t > 1.5f) { fotoDe("casa"); vai(); } break;
    case 6: mira(s, -20.5f, 30.5f, 1.8f, -16.5f, 33.4f, 0.9f); if (t > 1.5f) { fotoDe("horta"); vai(); } break;
    case 7: mira(s, -3.f, 10.5f, 1.9f, -7.2f, 5.f, 1.3f); if (t > 1.5f) { fotoDe("porteira"); olha = false; vai(); } break;
    default: { // 60 s olhando quem passa
      mais = std::max(mais, roca->passando()); for (int i = 0; i < VidaRoca::N; ++i) { const auto k = std::size_t(i); if (!roca->act[k]) { era[k] = false; continue; } ++amostras;
        float u; const int e = roca->estradas().nearestEdge(roca->x[k], roca->z[k], u, 30.f); if (e < 0) { ++longe; continue; } const RoadGraph::Edge &E = roca->estradas().edges[std::size_t(e)]; const RoadGraph::Node &A = roca->estradas().nodes[E.a], &B = roca->estradas().nodes[E.b]; const float q = std::hypot(A.x + (B.x - A.x) * u / E.len - roca->x[k], A.z + (B.z - A.z) * u / E.len - roca->z[k]); if (q > 3.2f) ++longe;
        if (era[k]) { const float a = std::hypot(roca->x[k] - ax[k], roca->z[k] - az[k]); salto = std::max(salto, a / std::max(dt, 1e-3f)); andou += a; } era[k] = true; ax[k] = roca->x[k]; az[k] = roca->z[k];
        for (int j = 0; j < i; ++j) if (const auto o = std::size_t(j); roca->act[o] && std::hypot(roca->x[k] - roca->x[o], roca->z[k] - roca->z[o]) < 0.6f) ++juntos;
        if (alvo < 0 && VidaRoca::TIPO[k] != VidaRoca::A_PE && tipoVisto[VidaRoca::TIPO[k]] == 0) { tipoVisto[VidaRoca::TIPO[k]] = 1; const float f = 3.6f, c = std::cos(roca->yaw[k]), n = std::sin(roca->yaw[k]); alvo = i; camP = {roca->x[k] + n * f + c * 2.6f, roca->y[k] + 1.9f, roca->z[k] + c * f - n * 2.6f}; camA = {roca->x[k], roca->y[k] + 1.15f, roca->z[k]}; olha = true; tFoto = t; } }
      if (alvo >= 0 && olha && t > tFoto + 0.3f) { static const char *const F[3] = {"bicicleta", "cavalo", "trator"}; const auto k = std::size_t(alvo); const float c = std::cos(roca->yaw[k]), n = std::sin(roca->yaw[k]); camP = {roca->x[k] + n * 3.6f + c * 2.6f, roca->y[k] + 1.9f, roca->z[k] + c * 3.6f - n * 2.6f}; camA = {roca->x[k], roca->y[k] + 1.15f, roca->z[k]}; if (t > tFoto + 0.4f) { fotoDe(F[VidaRoca::TIPO[k]]); alvo = -1; } }
      if (t < 60.f) break;
      std::printf("  até %d passando, %.0f m andados, mais depressa %.1f m/s, %d de %d amostras fora da estrada, %d encostões\n", mais, double(andou), double(salto), longe, amostras, juntos);
      ok(mais >= 3, "passa gente na estrada"); ok(andou > 100.f, "e eles andam"); ok(longe * 50 <= amostras, "ninguém sai da estrada"); ok(salto < 9.f, "ninguém salta de lugar"); ok(juntos == 0, "ninguém atravessa o outro"); fim = true; }
    }
  }
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  Vector3 origem{}; int volta = 0, passo = 0, falhas = 0, mais = 0, longe = 0, amostras = 0, juntos = 0, alvo = -1; float t = 0, lx = 0, lz = 0, salto = 0, andou = 0, tFoto = 0; SitioInfo s{};
  std::array<bool, VidaRoca::N> era{}; std::array<float, VidaRoca::N> ax{}, az{}; std::array<int, 4> tipoVisto{};
};
