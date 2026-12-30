#include "game/Voo.hpp"
#include "map/Streamer.hpp"
#include "raymath.h"
#include "render/Aeronaves.hpp"
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <algorithm>
#include <cmath>

namespace { float leva(float de, float ate, float passo) { return de + std::clamp(ate - de, -passo, passo); } }

void Voo::comecar(int t, int c, Vector3 onde, float rumo) { ativo = true; auto_ = false; tipo = t; cor = c; p = onde; chao = onde.y; yaw = rumo; pitch = roll = vel = vy = lado = motor = 0; noChao = true; altura = teto = tempoNoAr = 0; camPosta = false; }
void Voo::cena(int t, int c, Vector3 onde, float rumo, float v, bool ch, float curva) { comecar(t, c, onde, rumo); auto_ = true; vel = v; motor = 1; noChao = ch; curvaAuto = curva; if (!ch) altura = 200.f; }

bool Voo::bateu(Vector3 de, Vector3 para, const Physics &phys, Vector3 *onde) const {
  const Vector3 d = Vector3Subtract(para, de); if (Vector3LengthSqr(d) < 1e-6f) return false;
  JPH::RayCastResult r; const bool sim = phys.sys.GetNarrowPhaseQuery().CastRay(JPH::RRayCast(JPH::RVec3(de.x, de.y, de.z), JPH::Vec3(d.x, d.y, d.z)), r, JPH::SpecifiedBroadPhaseLayerFilter(JPH::BroadPhaseLayer(0)), JPH::SpecifiedObjectLayerFilter(Layer::STATIC));
  if (sim && onde) *onde = Vector3Add(de, Vector3Scale(d, r.mFraction)); return sim;
}

Voo::Fim Voo::update(float dt, const FrameInput &in, bool acelera, bool freia, const Streamer *mapa, const Physics &phys) {
  if (!ativo) return NADA;
  dt = std::min(dt, 0.05f); if (!mapa || mapa->ready(p.x, p.z)) chao = mapa ? mapa->height(p.x, p.z) : 0.f; // bloco ainda chegando: vale o último chão
  const bool heli = tipo == Aeronaves::HELICOPTERO; float sobe = std::clamp(in.fwd, -1.f, 1.f), vira = std::clamp(in.side, -1.f, 1.f);
  if (auto_) { acelera = !heli || altura < 180.f; freia = false; sobe = noChao && vel < aj.decola + 6.f ? 0.f : altura > 230.f ? 0.f : 0.55f; vira = altura > 60.f ? curvaAuto : 0.f; }
  const Vector3 antes = p; const float longe = std::hypot(p.x - centro.x, p.z - centro.y); float vx, vz;
  if (heli) {
    motor = leva(motor, 1.f, dt * 0.6f); const bool pronto = motor > 0.85f; const float quer = !pronto ? 0.f : acelera ? aj.heliSobe : freia ? -aj.heliSobe * (altura < 6.f ? 0.35f : 0.8f) : noChao ? -0.5f : 0.f; vy = leva(vy, quer, 9.f * dt);
    if (!noChao) { vel = leva(vel, sobe * (sobe > 0 ? aj.heliMax : aj.heliMax * 0.4f), aj.heliForca * dt); yaw -= vira * aj.heliGiro * dt; } else vel = leva(vel, 0, 12.f * dt);
    pitch = leva(pitch, noChao ? 0.f : -vel / aj.heliMax * 0.22f, 0.7f * dt); roll = leva(roll, noChao ? 0.f : vira * 0.22f * std::min(1.f, std::fabs(vel) / 12.f + 0.25f), 0.9f * dt); vx = std::sin(yaw) * vel; vz = std::cos(yaw) * vel;
  } else {
    motor = leva(motor, acelera ? 1.f : freia ? 0.f : noChao ? 0.f : 0.62f, dt * 0.9f); // no ar, soltar o botão mantém o voo de cruzeiro
    vel += (motor * aj.forca - aj.forca * (vel / aj.maxima) * (vel / aj.maxima) - (noChao ? 0.f : std::sin(pitch) * 5.5f)) * dt; if (noChao) vel = leva(vel, 0, (freia ? aj.freio : acelera ? 0.f : 1.2f) * dt); else if (freia) vel = leva(vel, aj.estol + 2.f, 2.6f * dt); vel = std::clamp(vel, 0.f, aj.maxima * 1.12f);
    if (noChao) { yaw -= vira * dt * 0.95f * std::min(1.f, vel / 6.f) * (vel > 18.f ? 0.35f : 1.f); pitch = leva(pitch, vel > aj.decola * 0.85f && sobe > 0.1f ? 0.16f : 0.f, 0.6f * dt); roll = leva(roll, 0, 1.5f * dt); vy = 0; if (vel > aj.decola && sobe > 0.1f) { noChao = false; ++decolagens; tempoNoAr = 0; vy = 1.2f; } }
    else {
      const float falta = std::clamp((aj.estol - vel) / 6.f, 0.f, 1.f); // perdeu velocidade: o bico cai
      pitch = leva(pitch, sobe * aj.bico * (1.f - falta) - falta * 0.25f, 0.75f * dt); roll = leva(roll, vira * aj.asa, 1.5f * dt); yaw -= 9.81f * std::tan(roll) / std::max(vel, 22.f) * aj.giro * dt; vy = leva(vy, std::sin(pitch) * vel - falta * 7.f, 14.f * dt);
    }
    const float h = std::cos(noChao ? 0.f : pitch) * vel; vx = std::sin(yaw) * h; vz = std::cos(yaw) * h;
  }
  if (altura > aj.teto && vy > 0) vy = 0; if (longe > limite && (p.x - centro.x) * vx + (p.z - centro.y) * vz > 0) { yaw += dt * 0.9f; } // beira do mapa: volta sozinho
  p.x += vx * dt; p.z += vz * dt; if (!noChao || heli) p.y += vy * dt;
  const float novo = !mapa ? 0.f : mapa->ready(p.x, p.z) ? mapa->height(p.x, p.z) : chao; giro += dt * (heli ? 6.f + 26.f * motor : vel > 0.5f || motor > 0.02f ? 9.f + 34.f * motor : 0.f); if (giro > 2000.f * PI) giro -= 2000.f * PI;
  // prédios: nariz, meio e pontas das asas
  const Aeronaves::Medida m = Aeronaves::medida(tipo); const Vector3 f{std::sin(yaw), 0, std::cos(yaw)}, r{-f.z, 0, f.x}; const float vTotal = std::hypot(vel, vy);
  if (!auto_ && !protegido) for (const float s : {0.f, -0.42f, 0.42f}) {
    const Vector3 o = Vector3Add(Vector3Add(antes, Vector3Scale(r, s * m.largura)), {0, m.altura + (s != 0 && tipo == Aeronaves::MONOMOTOR ? 0.7f : 0.f), 0}), d = Vector3Add(Vector3Add(Vector3Subtract(p, antes), Vector3Scale(f, (vel < 0 ? -1.f : 1.f) * (s == 0 ? m.comprimento * 0.45f : 1.2f))), o);
    if (Vector3 q; bateu(o, d, phys, &q)) { if (vTotal > aj.batida) { p = antes; choque = q; parede = true; descida = std::max(0.f, -vy); return CAIU; } p = antes; vel = heli ? -vel * 0.3f : 0; break; }
  }
  if (protegido) { const float piso = novo + 90.f; if (p.y < piso) p.y = std::min(piso, p.y + 25.f * dt); if (p.y < novo + 20.f) p.y = novo + 20.f; }
  if (heli && vy < 0 && !protegido) { JPH::RayCastResult hr; if (const Vector3 o{p.x, p.y + 1.2f, p.z}; bateu(o, {p.x, p.y - 0.15f, p.z}, phys) && p.y > novo + 0.6f) { p.y = antes.y; if (vy < -aj.pousoForte) { choque = p; parede = true; descida = -vy; return CAIU; } vy = 0; noChao = true; altura = 0; if (tempoNoAr > 2.f) ++pousos; tempoNoAr = 0; return NADA; } } // pousou num telhado
  if (noChao && !heli) p.y = novo;
  else if (p.y <= novo) {
    descida = -vy; const bool torto = std::fabs(roll) > 0.5f; p.y = novo; if (!noChao) { if (-vy > aj.pousoForte + (heli ? 1.f : 0.f) || torto) { choque = p; parede = false; return CAIU; } if (tempoNoAr > 2.f) ++pousos; tempoNoAr = 0; } noChao = true; vy = 0;
  } else if (heli && p.y > novo + 0.15f) { if (noChao && vy > 0.3f) { ++decolagens; tempoNoAr = 0; } if (vy > 0.3f || !noChao) noChao = false; }
  altura = p.y - novo; if (!noChao) { tempoNoAr += dt; teto = std::max(teto, altura); }
  return !auto_ && podeSair() && in.pressE ? SAIU : NADA;
}

Matrix Voo::matriz() const { return MatrixMultiply(MatrixMultiply(MatrixMultiply(MatrixRotateZ(roll), MatrixRotateX(-pitch)), MatrixRotateY(yaw)), MatrixTranslate(p.x, p.y + 0.12f, p.z)); }

void Voo::camera(Camera3D &cam, float dt, float oy, float op) {
  const float L = Aeronaves::medida(tipo).comprimento, a = yaw + oy; const Vector3 alvo{p.x, p.y + Aeronaves::medida(tipo).altura + 0.6f, p.z}, quer{p.x - std::sin(a) * L * 1.75f, p.y + L * 0.42f + 1.5f - pitch * 5.f + op * L, p.z - std::cos(a) * L * 1.75f};
  if (!camPosta) { camP = quer; camPosta = true; } const float k = 1.f - std::exp(-dt * (4.f + vel * 0.12f)); camP = Vector3Lerp(camP, quer, k); camP.y = std::max(camP.y, chao + 1.2f);
  cam.position = camP; cam.target = Vector3Add(alvo, Vector3Scale({std::sin(yaw), 0, std::cos(yaw)}, 6.f)); cam.up = {0, 1, 0}; cam.fovy = 58.f + std::min(12.f, vel * 0.15f);
}
void Voo::desenhar(float luz, float tempo) const { if (ativo) Aeronaves::desenhar(tipo, cor, matriz(), giro, luz, tempo); }
