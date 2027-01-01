#include "ai/Percepcao.hpp"
// Batidas no trânsito: o carro sai da faixa como corpo dinâmico, amassa, para de pisca-alerta e volta (ver ai/Traffic.hpp).
#include "ai/Traffic.hpp"
#include "map/Terrain.hpp"
#include "raymath.h"
#include <Jolt/Physics/Body/BodyLock.h>
#include <algorithm>
#include <cmath>

void Traffic::soltarDaFaixa(Physics &phys, int k) {
  const auto i = std::size_t(k); auto &bi = phys.bodies();
  bi.SetMotionType(body[i], JPH::EMotionType::Dynamic, JPH::EActivation::Activate);
  { JPH::BodyLockWrite l(phys.sys.GetBodyLockInterface(), body[i]);
    if (l.Succeeded()) { JPH::MassProperties m = l.GetBody().GetShape()->GetMassProperties(); m.ScaleToMass(carSpec(cop[i] ? CarType::VIATURA : type[i]).massKg); l.GetBody().GetMotionProperties()->SetMassProperties(JPH::EAllowedDOFs::All, m); l.GetBody().SetFriction(ajuste.atrito); } }
  const float v = parado[i] || fis[i] == AVARIADO ? 0.f : speed[i];
  bi.SetLinearAndAngularVelocity(body[i], JPH::Vec3(std::sin(yaw[i]) * v, 0, std::cos(yaw[i]) * v), JPH::Vec3::sZero());
  vAntes[i] = {std::sin(yaw[i]) * v, 0, std::cos(yaw[i]) * v};
  const JPH::Quat q = bi.GetRotation(body[i]); rotF[i] = {q.GetX(), q.GetY(), q.GetZ(), q.GetW()};
  fis[i] = SOLTO; tFis[i] = tQuieto[i] = 0; freando[i] = true; seta[i] = 0; ++soltos;
}

int Traffic::abalar(Physics &phys, Vector3 c, float raio, float forca) {
  int n = 0;
  for (int k = 0; k < N; ++k) {
    const auto i = std::size_t(k); if (!act[i] || alvo[i] || fuga[i] || persegue[i] >= 0 || (cena[i] && !parado[i])) continue;
    const float dx = x[i] - c.x, dz = z[i] - c.z, d = std::hypot(dx, dz); if (d > raio || std::fabs(y[i] - c.y) > 4.f) continue;
    if (fis[i] != SOLTO) soltarDaFaixa(phys, k);
    const float m = carSpec(cop[i] ? CarType::VIATURA : type[i]).massKg, dv = forca * (1.f - d / raio) * std::min(1.4f, 1200.f / m), q = dv * m / std::max(d, 0.4f);
    phys.bodies().AddImpulse(body[i], JPH::Vec3(dx * q, dv * m * 0.45f, dz * q), phys.bodies().GetCenterOfMassPosition(body[i]) + JPH::Vec3(-dx * 0.25f, -0.35f, -dz * 0.25f)); ++n;
  }
  return n;
}

int Traffic::batedores(const Physics &phys, Batedor *b, int cabe) const {
  int n = 0; const auto &bi = phys.sys.GetBodyInterfaceNoLock();
  for (std::size_t i = 0; i < std::size_t(N) && n < cabe; ++i) if (act[i] && fis[i] == SOLTO) { const JPH::Vec3 v = bi.GetLinearVelocity(body[i]); b[n++] = {caixa(int(i)), v.GetX(), v.GetZ(), false}; }
  return n;
}

void Traffic::antesDoPasso(Physics &phys, const Batedor *b, int n, float dt) {
  for (std::size_t i = 0; i < std::size_t(N); ++i) {
    if (!act[i] || fis[i] == SOLTO || alvo[i] || fuga[i] || persegue[i] >= 0 || (cena[i] && !parado[i])) continue; // missão e ambulância seguem o roteiro
    const float s = parado[i] || fis[i] == AVARIADO ? 0.f : speed[i], ux = std::sin(yaw[i]) * s, uz = std::cos(yaw[i]) * s;
    for (int q = 0; q < n; ++q) {
      const float dx = x[i] - b[q].c.x, dz = z[i] - b[q].c.z, d = std::hypot(dx, dz) + 1e-3f; if (d > 12.f) continue;
      const float rx = b[q].vx - ux, rz = b[q].vz - uz, junta = (rx * dx + rz * dz) / d; // m/s com que se aproximam
      if (junta < ajuste.toque || Caixa2D::folga(b[q].c, caixa(int(i))) > std::hypot(rx, rz) * dt * 1.6f + 0.05f) continue;
      if (b[q].jogador) tocou[i] = std::hypot(rx, rz);
      soltarDaFaixa(phys, int(i));
      break;
    }
  }
}

bool Traffic::updateSolto(Physics &phys, RoadGraph &g, const Terrain &ter, int k, float dt) {
  const auto i = std::size_t(k); auto &bi = phys.bodies();
  if (fis[i] == VOLTANDO) { // de volta à IA: o desvio some conforme ele anda
    const float f = std::exp(-dt * std::min(1.2f, speed[i] * 0.35f));
    desvX[i] *= f; desvZ[i] *= f; desvY[i] *= f;
    if (std::fabs(desvX[i]) + std::fabs(desvZ[i]) + std::fabs(desvY[i]) < 0.05f) { desvX[i] = desvZ[i] = desvY[i] = 0; fis[i] = NA_FAIXA; }
    return false;
  }
  if (fis[i] == AVARIADO) {
    if ((tFis[i] -= dt) > 0 || parado[i] || Vector3RotateByQuaternion({0, 1, 0}, rotF[i]).y < 0.85f) return true; // tombado fica
    if (!voltarParaFaixa(g, ter, k, dt)) return true;
    speed[i] = 0; travado[i] = 0;
    return false;
  }
  JPH::RVec3 p; JPH::Quat q; bi.GetPositionAndRotation(body[i], p, q);
  const JPH::Vec3 v = bi.GetLinearVelocity(body[i]);
  x[i] = float(p.GetX()); y[i] = float(p.GetY()); z[i] = float(p.GetZ()); rotF[i] = {q.GetX(), q.GetY(), q.GetZ(), q.GetW()};
  const JPH::Vec3 f = q.RotateAxisZ(); yaw[i] = std::atan2(f.GetX(), f.GetZ()); pitch[i] = 0;
  const JPH::Vec3 d = q.Conjugated() * (v - JPH::Vec3(vAntes[i].x, vAntes[i].y, vAntes[i].z)); vAntes[i] = {v.GetX(), v.GetY(), v.GetZ()};
  const float tx = d.GetX(), tz = d.GetZ(), tranco = std::sqrt(tx * tx + tz * tz) - 14.f * dt;
  if (tranco > ajuste.amassa) { // empurrado para a frente = bateram atrás
    const std::size_t lado = std::fabs(tz) > std::fabs(tx) ? (tz < 0 ? 0 : 1) : (tx < 0 ? 2 : 3);
    dano[i][lado] = std::min(1.f, dano[i][lado] + (tranco - ajuste.amassa) * ajuste.danoPorMs + 0.08f);
  }
  speed[i] = std::hypot(v.GetX(), v.GetZ()); wheelRot[i] += speed[i] * 0.2f * dt / carSpec(type[i]).wheelR; tFis[i] += dt;
  piso[i] += (g.elevacaoRodas(ter, x[i], z[i]) - piso[i]) * std::min(1.f, dt * 8.f);
  if (p.GetY() < ter.height(x[i], z[i]) - 3.f && !cena[i]) { despawn(phys, k); return true; } // o bloco do mapa saiu de baixo
  tQuieto[i] = speed[i] < 0.3f ? tQuieto[i] + dt : 0.f;
  if (tQuieto[i] > 0.6f || tFis[i] > 9.f) {
    bi.SetLinearAndAngularVelocity(body[i], JPH::Vec3::sZero(), JPH::Vec3::sZero());
    bi.SetMotionType(body[i], JPH::EMotionType::Kinematic, JPH::EActivation::DontActivate);
    fis[i] = AVARIADO; speed[i] = 0; tFis[i] = cop[i] ? ajuste.sustoPolicia : ajuste.susto + float(k % 5);
  }
  return true;
}

bool Traffic::voltarParaFaixa(RoadGraph &g, const Terrain &ter, int k, float dt) {
  const auto i = std::size_t(k); float tt; const int e = g.nearestEdge(x[i], z[i], tt, 12.f); if (e < 0) return false;
  const RoadGraph::Edge &E = g.edges[std::size_t(e)]; const RoadGraph::Node &A = g.nodes[E.a], &B = g.nodes[E.b];
  edge[i] = e; dir[i] = (B.x - A.x) * std::sin(yaw[i]) + (B.z - A.z) * std::cos(yaw[i]) >= 0 ? 1 : -1; t[i] = dir[i] > 0 ? tt : E.len - tt; pathLen[i] = 0; repath[i] = 0;
  const float vx = x[i], vz = z[i], vy = yaw[i]; desvX[i] = desvZ[i] = desvY[i] = 0;
  pose(k, g, ter, dt, true);
  desvX[i] = vx - x[i]; desvZ[i] = vz - z[i]; desvY[i] = std::remainder(vy - yaw[i], 2 * PI); x[i] = vx; z[i] = vz; yaw[i] = vy;
  fis[i] = VOLTANDO; atraso[i] = 0; // daqui em diante a lataria endireita conforme anda, como na faixa
  return true;
}

bool Traffic::prende(const Physics &phys, Vector3 p, Vector3 &fora) const {
  for (std::size_t i = 0; i < std::size_t(N); ++i) {
    if (!act[i] || duasRodas(type[i]) || std::fabs(x[i] - p.x) + std::fabs(z[i] - p.z) > 9.f) continue;
    const CarSpec &e = carSpec(type[i]); const float fx = std::sin(yaw[i]), fz = std::cos(yaw[i]), dx = p.x - x[i], dz = p.z - z[i], f = dx * fx + dz * fz, l = dx * fz - dz * fx;
    if (std::fabs(f) > e.halfL - 0.1f || std::fabs(l) > e.halfW - 0.1f || p.y > y[i] + (f > e.cabRearBot && f < e.cabFrontBot ? e.roof - 0.25f : e.belt - 0.05f) || p.y < y[i] - 2.f) continue; // em cima do teto ou do capô não está preso
    const float lado = l >= 0 ? 1.f : -1.f, sai = e.halfW + 0.5f;
    for (const float s : {lado, -lado}) { const Vector3 de{x[i] + fx * f, p.y + 1.f, z[i] + fz * f}; fora = {de.x + fz * sai * s, p.y, de.z - fx * sai * s}; if (Percepcao::livre(phys, de, {fora.x + fz * 0.35f * s, de.y, fora.z - fx * 0.35f * s})) return true; }
    fora = {x[i] - fx * (e.halfL + 0.6f), p.y, z[i] - fz * (e.halfL + 0.6f)}; return true; // parede dos dois lados: por trás
  }
  return false;
}

int Traffic::atinge(float px, float pz, float raio, float vmin) const {
  const Caixa2D c{px, pz, 0, 1, raio, raio};
  for (std::size_t i = 0; i < std::size_t(N); ++i)
    if (act[i] && speed[i] > vmin && fis[i] != AVARIADO && !parado[i] && std::fabs(x[i] - px) + std::fabs(z[i] - pz) < 12.f && Caixa2D::folga(caixa(int(i)), c) < 0 &&
        ((px - x[i]) * std::sin(yaw[i]) + (pz - z[i]) * std::cos(yaw[i])) > 0) return int(i);
  return -1;
}
