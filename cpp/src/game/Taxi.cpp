#include "core/Dinheiro.hpp"
#include "game/Taxi.hpp"
#include "ai/Peds.hpp"
#include "game/Guia.hpp"
#include "game/PlacesIndex.hpp"
#include "map/Terrain.hpp"
#include <cmath>
#include <cstdio>

void Taxi::toggle(bool noTaxi, EventBus<> &bus) {
  (void)bus;
  if (!noTaxi) { std::snprintf(buf, sizeof buf, "Entre num táxi (carro branco com placa no teto) para trabalhar de taxista"); return; }
  on = !on; estado = LIVRE; espera = 1.5f;
}

bool Taxi::marcador(float &x, float &z) const {
  if (!on || estado == LIVRE) return false;
  x = estado == BUSCANDO ? paxX : destX; z = estado == BUSCANDO ? paxZ : destZ;
  return true;
}

float Taxi::update(float dt, bool noTaxi, float px, float pz, float vel, int procurado, RoadGraph &g, const Terrain &ter, const PlacesIndex &pi, const Guia &guia, EventBus<> &bus) {
  if (!on) { if (noTaxi) std::snprintf(buf, sizeof buf, "Táxi: aperte T para ligar o taxímetro"); else buf[0] = 0; return 0; }
  if (!noTaxi) { on = false; estado = LIVRE; std::snprintf(buf, sizeof buf, "Saiu do táxi: taxímetro desligado"); return 0; }
  const bool band2 = false; // relógio do dia entra na fase 5 (bandeira 2 à noite)
  if (estado == LIVRE) {
    std::snprintf(buf, sizeof buf, "Taxímetro LIGADO · %d corridas · %s · procurando passageiro...", corridas, Hud::reais(ganhos));
    if ((espera -= dt) > 0 || g.empty()) return 0;
    espera = 1.f;
    // passageiro na calçada, 140–420 m; destino: lugar do Guia a 500–2600 m dele
    const float a = frand() * 6.2832f, r = 140.f + frand() * 280.f;
    float tt; const int e = g.nearestEdge(px + std::cos(a) * r, pz + std::sin(a) * r, tt, 60.f);
    if (e < 0) return 0;
    const RoadGraph::Edge &E = g.edges[std::size_t(e)];
    const RoadGraph::Node &A = g.nodes[E.a], &B = g.nodes[E.b];
    const float dx = B.x - A.x, dz = B.z - A.z, L = std::sqrt(dx * dx + dz * dz) + 1e-6f, u = tt / E.len, off = E.w * 0.5f + 1.3f;
    paxX = A.x + dx * u + dz / L * off; paxZ = A.z + dz * u - dx / L * off; paxY = ter.height(paxX, paxZ);
    int pick = -1, n = 0;
    for (int i = 0; i < int(guia.lugares.size()); ++i) {
      float x, z; if (!pi.get(i, x, z)) continue;
      const float d = std::hypot(x - paxX, z - paxZ);
      if (d > 500.f && d < 2600.f && frand() < 1.f / float(++n)) { pick = i; destX = x; destZ = z; }
    }
    if (pick < 0) return 0;
    destNome = guia.lugares[std::size_t(pick)].nomeAscii.c_str();
    variante = int(frand() * 24); estado = BUSCANDO;
    return 0;
  }
  if (estado == BUSCANDO) {
    const float d = std::hypot(paxX - px, paxZ - pz);
    std::snprintf(buf, sizeof buf, "Táxi: pegue o passageiro que acena (%.0f m) e pare do lado", d);
    if (d < tune.raioEmbarque && std::fabs(vel) < 2.2f) {
      estado = LEVANDO; t = 0; metros = 0; lx = px; lz = pz; bravo = false;
      prazo = 35.f + std::hypot(destX - paxX, destZ - paxZ) * 1.35f / 10.f;
      bus.push({Ev::Chegou});
    }
    return 0;
  }
  // LEVANDO: odômetro, prazo da gorjeta, polícia, chegada
  t += dt; metros += std::hypot(px - lx, pz - lz); lx = px; lz = pz;
  const float valor = tune.bandeirada + metros / 1000.f * tune.kmJogo * (band2 ? tune.km2 : tune.km1);
  const float d = std::hypot(destX - px, destZ - pz);
  std::snprintf(buf, sizeof buf, "Táxi: leve para %s (%.0f m) · %s · gorjeta: %d s", destNome, d, Hud::reais(valor), int(std::fmax(0.f, prazo - t)));
  if (procurado > 0) { estado = LIVRE; espera = 3; std::snprintf(buf, sizeof buf, "Passageiro: 'Polícia?! Me deixa aqui!' (desceu sem pagar)"); return 0; }
  if (d < tune.raioChegada && std::fabs(vel) < 2.5f) {
    const float gorjeta = !bravo && t <= prazo ? valor * tune.gorjetaMax * (1.f - t / prazo * 0.5f) : 0.f;
    const float total = valor + gorjeta;
    ++corridas; ganhos += total; estado = LIVRE; espera = 5;
    bus.push({Ev::CorridaOk, total, gorjeta});
    return total;
  }
  return 0;
}

void Taxi::draw(const Peds &peds, const Material &mat, float simT) const {
  if (on && estado == BUSCANDO) peds.drawStatic(mat, paxX, paxY, paxZ, 0.f, variante, simT); // acenando
}
