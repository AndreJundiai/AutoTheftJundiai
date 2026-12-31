#include "game/Socorro.hpp"
#include "ai/Peds.hpp"
#include "ai/Traffic.hpp"
#include "game/VidaRua.hpp"
#include "map/Terrain.hpp"
#include "render/Multidao.hpp"
#include "rlgl.h"
#include <algorithm>
#include <cmath>

namespace { constexpr float MEIA_MACA = 1.15f; /* m do meio da maca até quem segura */ }

void Socorro::evento(const Event &e, const Peds &p) {
  if (e.type != Ev::Atropelou && e.type != Ev::AtropeloRua && e.type != Ev::Derrubou) return;
  const int i = int(e.b);
  if (i < 0 || i >= Peds::N || !p.grave(i) || p.obra[std::size_t(i)] >= 0) return; // a ambulância não desce na pedreira; quem levanta sozinho não precisa
  for (int &f : fila) if (f == i) return;
  for (int &f : fila) if (f < 0) { f = i; return; }
}

int Socorro::proxima(const Peds &p, float x, float z, float raio) {
  int m = -1; float bd = raio;
  for (int &f : fila) {
    if (f < 0) continue;
    if (!p.grave(f)) { f = -1; continue; }
    const float d = std::hypot(p.x[std::size_t(f)] - x, p.z[std::size_t(f)] - z);
    if (d < bd) { bd = d; m = f; }
  }
  return m;
}

void Socorro::encerrar(Traffic &tr, Physics &phys) { if (carro >= 0) tr.liberar(phys, carro); carro = -1; vit = -1; fase = NADA; t = 0; jogador = false; }

bool Socorro::ir(int k, float ax, float az, float v, float dt, const Terrain &ter, const RoadGraph &g) {
  const float dx = ax - sx[k], dz = az - sz[k], d = std::sqrt(dx * dx + dz * dz), q = std::min(1.f, v * dt / (d + 1e-4f));
  sx[k] += dx * q; sz[k] += dz * q; passo[k] += std::min(v * dt, d);
  if (d > 0.05f) syaw[k] += std::remainder(std::atan2(dx, dz) - syaw[k], 2 * PI) * std::min(1.f, dt * 8.f);
  const float alvo = ter.height(sx[k], sz[k]) + g.elevacaoRodas(ter, sx[k], sz[k]);
  sy[k] = std::fabs(alvo - sy[k]) > 2.f ? alvo : sy[k] + (alvo - sy[k]) * std::min(1.f, dt * 10.f);
  return d < 0.15f;
}

float Socorro::sirene(const Traffic &tr, float x, float z) const {
  if (carro < 0 || (fase != VINDO && fase != PARTINDO)) return -1.f;
  return std::hypot(tr.x[std::size_t(carro)] - x, tr.z[std::size_t(carro)] - z);
}

void Socorro::update(float dt, Peds &p, Traffic &tr, Physics &phys, RoadGraph &g, const Terrain &ter, VidaRua &rua, EventBus<> &bus, Vector3 foco, Vector3 camF) {
  if (carro >= 0 && !tr.act[std::size_t(carro)]) carro = -1; // a malha das ruas mudou e o carro saiu
  if (fase == NADA) {
    vit = proxima(p, foco.x, foco.z, 200.f);
    if (vit < 0) return;
    p.socorrido[std::size_t(vit)] = true; fase = LIGANDO; t = total = 0; tentativa = 0;
    return;
  }
  t += dt; total += dt;
  if (fase != PARTINDO && !jogador && (vit < 0 || !p.grave(vit))) { vit = -1; if (carro < 0) { encerrar(tr, phys); return; } fase = PARTINDO; t = 0; }
  const float vx = vit >= 0 ? p.x[std::size_t(vit)] : foco.x, vz = vit >= 0 ? p.z[std::size_t(vit)] : foco.z;
  if (vit >= 0 && fase < LEVANDO && std::hypot(vx - foco.x, vz - foco.z) > 220.f) { // o jogador foi embora: o resto acontece longe da vista
    p.recolher(vit); bus.push({Ev::Internado, 0, float(vit)}); ++atendidos; encerrar(tr, phys); return;
  }
  // traseira da ambulância: onde a maca entra
  const std::size_t c = std::size_t(std::max(0, carro));
  const float cfx = std::sin(tr.yaw[c]), cfz = std::cos(tr.yaw[c]), tras = carSpec(CarType::AMBULANCIA).halfL + 0.7f, tx = tr.x[c] - cfx * tras, tz = tr.z[c] - cfz * tras;
  switch (fase) {
  case LIGANDO: {
    if (!jogador && t - dt < 1.2f && t >= 1.2f) { // quem está perto corre para ajudar: um liga, o outro fica junto
      int foram = 0; float ate = 30.f;
      for (int r = 0; r < 2; ++r) {
        int m = -1; float bd = ate;
        for (int i = 0; i < Peds::N; ++i) {
          const std::size_t k = std::size_t(i);
          if (!p.act[k] || p.guiado[k] || i == vit || p.socorrido[k] || (p.state[k] != Peds::ANDANDO && p.state[k] != Peds::PARADO && p.state[k] != Peds::FUGINDO)) continue;
          if (const float d = std::hypot(p.x[k] - vx, p.z[k] - vz); d < bd) { bd = d; m = i; }
        }
        if (m < 0) break;
        if (p.state[std::size_t(m)] == Peds::FUGINDO) p.state[std::size_t(m)] = Peds::ANDANDO; // o susto passou
        if (p.irAte(m, vx, vz, foram == 0 ? Multidao::LIGACAO : Multidao::AGACHAR, 22.f)) { rua.pedirSocorro(m, p); ++foram; }
      }
    }
    if (t < ajuste.ligacao) return;
    if (std::fmod(t, 1.f) > dt) return; // tenta uma vez por segundo
    // nasce na rua, longe e fora da frente da câmera; depois de muita demora, na esquina mais perto
    const bool demorou = tentativa > 0;
    if (demorou) { // a rua de antes não anda: nasce no trecho mais perto da vítima, fora da vista (atrás da câmera ou a mais de 60 m)
      float melhor = 1e9f, mx = 0, mz = 0; const float cl = std::hypot(camF.x, camF.z) + 1e-4f;
      for (int k = 0; k < 40; ++k) {
        const float a = float(k) * 0.785398f + float(tentativa) * 0.4f, r = 26.f + 16.f * float(k / 8); float tt; const int e = g.nearestEdge(vx + std::sin(a) * r, vz + std::cos(a) * r, tt, 30.f);
        if (e < 0) continue;
        const float nx = vx + std::sin(a) * r, nz = vz + std::cos(a) * r, dx = nx - foco.x, dz = nz - foco.z, dj = std::hypot(dx, dz);
        if (dj < 24.f || (dj < 60.f && (dx * camF.x + dz * camF.z) / cl > -0.1f * dj)) continue;
        bool livre = true; for (int j = 0; j < Traffic::N && livre; ++j) livre = !tr.act[std::size_t(j)] || std::hypot(tr.x[std::size_t(j)] - nx, tr.z[std::size_t(j)] - nz) > 12.f; // não em cima da fila
        if (const float nota = r + (livre ? 0.f : 40.f); nota < melhor) { melhor = nota; mx = nx; mz = nz; }
      }
      if (melhor < 1e8f) carro = tr.spawnFuga(phys, g, ter, mx, mz, g.nearestNode(vx, vz), CarType::AMBULANCIA);
    }
    for (int k = 0; k < 12 && carro < 0; ++k) {
      const float a = std::atan2(-camF.x, -camF.z) + (float(k) - 5.5f) * 0.22f, r = demorou ? 45.f : ajuste.nasceDe + (ajuste.nasceAte - ajuste.nasceDe) * float((k * 5) % 12) / 11.f;
      const float nx = foco.x + std::sin(a) * r, nz = foco.z + std::cos(a) * r;
      carro = tr.spawnFuga(phys, g, ter, nx, nz, g.nearestNode(vx, vz), CarType::AMBULANCIA);
    }
    if (carro >= 0) { fase = VINDO; t = parada = 0; maisPerto = 1e9f; }
    return;
  }
  case VINDO: {
    if (carro < 0) { fase = LIGANDO; t = ajuste.ligacao; return; }
    tr.dest[c] = g.nearestNode(vx, vz);
    const float d = std::hypot(tr.x[c] - vx, tr.z[c] - vz), dj = std::hypot(tr.x[c] - foco.x, tr.z[c] - foco.z);
    maisPerto = std::min(maisPerto, d); parada = tr.speed[c] < 1.f ? parada + dt : std::max(0.f, parada - dt);
    const bool chegou = d < ajuste.paraA || (d < 45.f && d > maisPerto + 1.5f) || (d < 45.f && dj < 9.f) || (d < 45.f && tr.speed[c] < 0.5f && t > 4.f) || (tentativa > 0 && d < 80.f && (parada > 4.f || t > 20.f)) || (tentativa > 1 && d < 130.f && parada > 6.f); // na fila que não anda, a equipe desce e vai correndo
    if (chegou) {
      tr.parado[c] = true; tr.speed[c] = 0; tr.freando[c] = true; fase = INDO; t = 0;
      for (int k = 0; k < 2; ++k) { // descem pelos lados da cabine
        const float s = k ? 1.25f : -1.25f; sx[k] = tr.x[c] + cfz * s + cfx * 0.8f; sz[k] = tr.z[c] - cfx * s + cfz * 0.8f; sy[k] = ter.height(sx[k], sz[k]); syaw[k] = tr.yaw[c]; passo[k] = 0;
      }
      bus.push({Ev::SocorroChegou});
      return;
    }
    if (total > ajuste.desiste || (parada > ajuste.presa && tentativa < 2)) { tr.liberar(phys, carro); carro = -1; fase = LIGANDO; t = ajuste.ligacao; total = 0; ++tentativa; } // presa no trânsito: outra vem de mais perto
    return;
  }
  case INDO: { // um para a cabeça, outro para os pés
    const float yw = vit < 0 ? 0.f : p.yaw[std::size_t(vit)], hx = std::sin(yw), hz = std::cos(yw);
    const auto pressa = [&](int k) { return std::hypot(vx - sx[k], vz - sz[k]) > 12.f ? ajuste.vCorre : ajuste.vPasso; };
    const bool a = ir(0, vx - hx * 0.9f + hz * 0.7f, vz - hz * 0.9f - hx * 0.7f, pressa(0), dt, ter, g), b = ir(1, vx + hx * 0.5f + hz * 0.7f, vz + hz * 0.5f - hx * 0.7f, pressa(1), dt, ter, g);
    andando = true;
    if (jogador && t > 45.f) { fase = PARTINDO; t = 0; andando = false; return; } // foi embora sem esperar
    if ((a && b) || t > 40.f) { fase = ATENDENDO; t = 0; andando = false; rua.falarSocorrista(dono, {sx[0], sy[0], sz[0]}); for (int k = 0; k < 2; ++k) syaw[k] = std::atan2(vx - sx[k], vz - sz[k]); }
    return;
  }
  case ATENDENDO:
    if (jogador) { if (std::hypot(vx - sx[0], vz - sz[0]) > 3.5f) { fase = INDO; t = 0; } else if (t >= ajuste.atende) { curou = true; ++atendidos; jogador = false; fase = PARTINDO; t = 0; if (carro >= 0) tr.dest[c] = hospX < 1e8f ? g.nearestNode(hospX, hospZ) : tr.dest[c]; } return; }
    if (t >= ajuste.atende) { fase = LEVANDO; t = 0; andando = true; }
    return;
  case LEVANDO: { // o da frente puxa em direção à traseira; o de trás segue a maca
    const float vm = std::hypot(tx - sx[0], tz - sz[0]) > 18.f ? ajuste.vPasso * 1.15f : ajuste.vMaca; // longe da ambulância: passo apertado
    const bool dentro = ir(0, tx, tz, vm, dt, ter, g);
    const float dx = sx[0] - sx[1], dz = sz[0] - sz[1], d = std::sqrt(dx * dx + dz * dz) + 1e-3f;
    ir(1, sx[0] - dx / d * 2.f * MEIA_MACA, sz[0] - dz / d * 2.f * MEIA_MACA, vm * 1.8f, dt, ter, g);
    p.levar(vit, (sx[0] + sx[1]) * 0.5f, (sy[0] + sy[1]) * 0.5f + 0.78f, (sz[0] + sz[1]) * 0.5f, std::atan2(-dx, -dz));
    if (dentro || t > 60.f) {
      p.recolher(vit); bus.push({Ev::Internado, 0, float(vit)}); ++atendidos;
      vit = proxima(p, tr.x[c], tr.z[c], 35.f); t = 0;
      if (vit >= 0) { p.socorrido[std::size_t(vit)] = true; fase = INDO; return; }
      fase = PARTINDO;
      if (carro >= 0) { tr.parado[c] = tr.freio[c] = tr.freando[c] = false; tr.dest[c] = hospX < 1e8f ? g.nearestNode(hospX, hospZ) : tr.dest[c]; }
    }
    return;
  }
  case PARTINDO: {
    if (carro < 0) { encerrar(tr, phys); return; }
    if (tr.parado[c]) { tr.parado[c] = tr.freio[c] = tr.freando[c] = false; }
    const float d = std::hypot(tr.x[c] - foco.x, tr.z[c] - foco.z);
    if (t > 90.f || d > 170.f || (d > 70.f && (tr.x[c] - foco.x) * camF.x + (tr.z[c] - foco.z) * camF.z < 0)) encerrar(tr, phys);
    return;
  }
  default: return;
  }
}

void Socorro::draw(const Peds &p) const {
  if (fase < INDO || fase > LEVANDO || !p.multidao || !p.multidao->pronto()) return;
  Multidao &md = *p.multidao;
  if (fase == LEVANDO) { // maca: lona clara entre os dois
    const float mx = (sx[0] + sx[1]) * 0.5f, mz = (sz[0] + sz[1]) * 0.5f, my = (sy[0] + sy[1]) * 0.5f + 0.72f;
    rlPushMatrix(); rlTranslatef(mx, my, mz); rlRotatef(std::atan2(sx[0] - sx[1], sz[0] - sz[1]) * RAD2DEG, 0, 1, 0);
    DrawCube({0, 0, 0}, 0.56f, 0.06f, 1.9f, Color{205, 92, 40, 255});
    DrawCube({-0.3f, -0.02f, 0}, 0.045f, 0.045f, 2.3f, Color{150, 152, 158, 255}); DrawCube({0.3f, -0.02f, 0}, 0.045f, 0.045f, 2.3f, Color{150, 152, 158, 255});
    rlPopMatrix();
    rlDrawRenderBatchActive();
  }
  md.comecar();
  for (int k = 0; k < 2; ++k) {
    const int tipo = md.tipo(k * 5 + 3, k);
    const bool corre = fase == INDO && vit >= 0 && std::hypot(p.x[std::size_t(vit)] - sx[k], p.z[std::size_t(vit)] - sz[k]) > 12.f;
    const Multidao::Clipe c = fase == ATENDENDO ? Multidao::AGACHAR : corre ? Multidao::CORRER : Multidao::ANDAR;
    md.desenhar(tipo, c, fase == ATENDENDO ? 0.6f : passo[k] / md.passada(tipo, c), sx[k], sy[k], sz[k], syaw[k], Multidao::ID_LIVRE + 40 + k);
  }
  md.fim();
}
