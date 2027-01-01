#include "ai/Traffic.hpp"
#include "ai/Peds.hpp"
#include "ai/Percepcao.hpp"
#include "ai/RoadGraph.hpp"
#include "game/CarModels.hpp"
#include "map/Terrain.hpp"
#include <algorithm>
#include <cmath>
/**
 * MEIA-VOLTA (fim de rua sem saída, rua fechada): o motorista esterça tudo para a esquerda, vai até a beira, engata a ré com o volante
 * virado para o outro lado e repete até ficar de frente para a volta. Antes o carro trocava de sentido no mesmo lugar, como um carrinho.
 */
void Traffic::comecarManobra(int k) {
  const auto i = std::size_t(k); if (manobra[i] || fis[i] != NA_FAIXA || relogio < manDescansa[i]) return;
  manobra[i] = 1; manYaw[i] = yaw[i] + PI; manT[i] = manParada[i] = 0; manPausa[i] = 0.3f; ++retornos;
}

void Traffic::manobrar(Physics &phys, RoadGraph &g, const Terrain &ter, int k, float dt, float px, float pz) {
  const auto i = std::size_t(k); const CarSpec &sp = carSpec(type[i]); const RoadGraph::Edge &E = g.edges[std::size_t(edge[i])]; const RoadGraph::Node &A = g.nodes[E.a], &B = g.nodes[E.b];
  manT[i] += dt; manParada[i] += dt; seta[i] = -1; travado[i] = imovel[i] = 0;
  const float s = manobra[i] > 0 ? 1.f : -1.f, raio = sp.halfL * 2.3f;
  volante[i] += (s - volante[i]) * std::min(1.f, dt * 6.f); freando[i] = manPausa[i] > 0;
  if (manPausa[i] > 0) { manPausa[i] -= dt; speed[i] = 0; }
  else {
    speed[i] = std::min(speed[i] + 2.f * dt, s > 0 ? ajuste.vManobra : ajuste.vManobra * 0.65f);
    const float a = speed[i] * dt, ny = yaw[i] + a / raio, fx = std::sin(ny), fz = std::cos(ny), nx = x[i] + fx * a * s, nz = z[i] + fz * a * s;
    const float qx = nx + fx * s * (sp.halfL + 0.35f), qz = nz + fz * s * (sp.halfL + 0.35f); // para-choque que vai na frente
    const float ux = (B.x - A.x) / E.len, uz = (B.z - A.z) / E.len, lat = (qx - A.x) * uz - (qz - A.z) * ux, vLat = (fx * uz - fz * ux) * s;
    bool espera = std::hypot(px - qx, pz - qz) < 1.6f;
    if (gente && !espera) for (std::size_t p = 0; p < std::size_t(Peds::N) && !espera; ++p) espera = gente->act[p] && std::fabs(gente->x[p] - qx) + std::fabs(gente->z[p] - qz) < 1.7f;
    bool pontaLivre = true; for (const float q : {0.f, -1.f, 1.f}) if (pontaLivre) { const float l = q * sp.halfW, cx = qx + fz * l, cz = qz - fx * l; pontaLivre = Percepcao::livre(phys, {nx, y[i] + 0.6f, nz}, {cx, y[i] + 0.6f, cz}); } // o meio e as duas quinas do para-choque
    const bool beira = std::fabs(lat) > E.w * 0.5f + 0.4f && lat * vLat > 0;
    if (espera) speed[i] = 0;
    else if (beira || !vagaLivre(k, nx, nz, fx, fz) || !pontaLivre) { manobra[i] = std::int8_t(-manobra[i]); speed[i] = 0; manPausa[i] = 0.45f; }
    else { x[i] = nx; z[i] = nz; yaw[i] = ny; manParada[i] = std::max(0.f, manParada[i] - 4.f * a); wheelRot[i] += a * s / sp.wheelR; }
  }
  const float fx = std::sin(yaw[i]), fz = std::cos(yaw[i]), hF = ter.height(x[i] + fx * 1.6f, z[i] + fz * 1.6f), hB = ter.height(x[i] - fx * 1.6f, z[i] - fz * 1.6f);
  y[i] = (hF + hB) * 0.5f + LIFT; pitch[i] = -std::atan2(hF - hB, 3.2f);
  piso[i] += (g.elevacaoRodas(ter, x[i], z[i]) - piso[i]) * std::min(1.f, dt * 8.f);
  phys.bodies().MoveKinematic(body[i], JPH::RVec3(x[i], y[i], z[i]), JPH::Quat::sRotation(JPH::Vec3::sAxisY(), yaw[i]) * JPH::Quat::sRotation(JPH::Vec3::sAxisX(), pitch[i]), std::max(dt, 1e-3f));
  if (std::fabs(std::remainder(manYaw[i] - yaw[i], 2 * PI)) > 0.22f && manT[i] < ajuste.tManobra && manParada[i] < 6.f) return; // cercado: desiste, e só tenta de novo daqui a pouco
  if (std::fabs(std::remainder(manYaw[i] - yaw[i], 2 * PI)) > 0.22f) manDescansa[i] = relogio + ajuste.descansaManobra;
  manobra[i] = 0; seta[i] = 0;
  if (!voltarParaFaixa(g, ter, k, dt)) { dir[i] = -dir[i]; t[i] = std::max(0.f, E.len - t[i]); }
}

/**
 * RÉ PARA DESTRANCAR A ESQUINA: dois carros de ruas diferentes, um na frente do outro. O que cansou primeiro volta de ré em linha reta,
 * sem encostar em nada, e espera o outro passar. Antes, depois de um tempo, um passava por dentro do outro.
 */
void Traffic::recuar(Physics &phys, RoadGraph &g, const Terrain &ter, int k, float dt, float px, float pz) {
  const auto i = std::size_t(k); const CarSpec &sp = carSpec(type[i]);
  speed[i] = std::min(speed[i] + 1.8f * dt, 1.9f); freando[i] = false; volante[i] += (0.f - volante[i]) * std::min(1.f, dt * 5.f);
  const float a = std::min(speed[i] * dt, recuo[i]), fx = std::sin(yaw[i]), fz = std::cos(yaw[i]), nx = x[i] - fx * a, nz = z[i] - fz * a, bx = nx - fx * (sp.halfL + 0.4f), bz = nz - fz * (sp.halfL + 0.4f);
  const bool livre = std::hypot(px - bx, pz - bz) > 1.7f && vagaLivre(k, nx - fx * 0.25f, nz - fz * 0.25f, fx, fz) && Percepcao::livre(phys, {nx, y[i] + 0.6f, nz}, {bx, y[i] + 0.6f, bz});
  const bool saiu = ajuste.recua - recuo[i] > 0.6f; // já abriu algum espaço?
  if (livre) { x[i] = nx; z[i] = nz; recuo[i] -= a; wheelRot[i] -= a / sp.wheelR; } else recuo[i] = 0;
  const float hF = ter.height(x[i] + fx * 1.6f, z[i] + fz * 1.6f), hB = ter.height(x[i] - fx * 1.6f, z[i] - fz * 1.6f);
  y[i] = (hF + hB) * 0.5f + LIFT; pitch[i] = -std::atan2(hF - hB, 3.2f);
  piso[i] += (g.elevacaoRodas(ter, x[i], z[i]) - piso[i]) * std::min(1.f, dt * 8.f);
  phys.bodies().MoveKinematic(body[i], JPH::RVec3(x[i], y[i], z[i]), JPH::Quat::sRotation(JPH::Vec3::sAxisY(), yaw[i]) * JPH::Quat::sRotation(JPH::Vec3::sAxisX(), pitch[i]), std::max(dt, 1e-3f));
  if (recuo[i] > 0.01f) return;
  recuo[i] = 0; speed[i] = 0;
  if (saiu) { imovel[i] = travado[i] = 0; esperaVez[i] = ajuste.daVez + 0.5f * float(k % 3); }
  else esperaVez[i] = -ajuste.daVez; // parede ou carro atrás: a espera continua contando (antes zerava, e ele ficava ali mais de um minuto)
  voltarParaFaixa(g, ter, k, dt);
}
