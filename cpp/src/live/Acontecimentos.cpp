#include "live/Acontecimentos.hpp"

#include "ai/Traffic.hpp"
#include "map/Terrain.hpp"

#include <cmath>

namespace Live {

namespace {
// Valores dos acontecimentos (dados num só lugar; m e m/s)
constexpr float ZONA_ACIDENTE = 70.f, VMAX_ACIDENTE = 3.5f;
constexpr float ZONA_TRANSITO = 140.f, VMAX_TRANSITO = 2.2f;
constexpr float ZONA_ALAGAMENTO = 60.f, VMAX_ALAGAMENTO = 3.f;
constexpr float ZONA_INCENDIO = 50.f, VMAX_INCENDIO = 4.f;
constexpr float FUGA_DISTANCIA = 450.f; // m: para onde o fugitivo tenta ir
} // namespace

void Acontecimentos::desfazer(int k, Physics &phys, Traffic &tr) {
  Estado &s = e_[k];
  for (int &c : s.carros) { if (c >= 0) tr.liberar(phys, c); c = -1; }
  tr.semZona(k);
  s.on = false; s.t = 0; s.cercado = false;
}

void Acontecimentos::reiniciar(Physics &phys, Traffic &tr) {
  for (int k = 0; k < MAX_EVENTOS; ++k) if (e_[k].on) desfazer(k, phys, tr);
}

int Acontecimentos::ativos() const {
  int n = 0;
  for (const Estado &s : e_) n += s.on;
  return n;
}

void Acontecimentos::update(const Noticias &n, Physics &phys, Traffic &tr, RoadGraph &g, const Terrain &ter, float px, float pz, float dt) {
  (void)ter;
  for (int k = 0; k < MAX_EVENTOS; ++k) {
    Estado &s = e_[k];
    if (k >= n.n) { if (s.on) desfazer(k, phys, tr); continue; }
    const EventoReal &ev = n.eventos[std::size_t(k)];
    if (s.on && s.id != ev.id) desfazer(k, phys, tr); // outra notícia ocupou esta vaga
    const float d = std::hypot(ev.x - px, ev.z - pz);
    if (s.on && d > raioDesfazer) { desfazer(k, phys, tr); continue; }
    if (!s.on) {
      if (d > raioAtivar || g.empty()) continue;
      float tt; if (g.nearestEdge(ev.x, ev.z, tt, 80.f) < 0) continue; // rua do lugar ainda não carregou
      s.on = true; s.id = ev.id; s.t = 0; s.cercado = false;
      switch (ev.tipo) {
      case TipoEvento::Acidente:
        s.carros[0] = tr.spawnParado(phys, g, ter, ev.x, ev.z, false, 0.55f, 0.f, 0.f);
        s.carros[1] = tr.spawnParado(phys, g, ter, ev.x, ev.z, false, -1.9f, 1.2f, 4.2f);
        s.carros[2] = tr.spawnParado(phys, g, ter, ev.x, ev.z, true, 0.2f, 3.2f, -10.f);
        tr.zona(k, ev.x, ev.z, ZONA_ACIDENTE, VMAX_ACIDENTE);
        break;
      case TipoEvento::Roubo: {
        const float a = float(ev.id % 628u) * 0.01f;
        const int dest = g.nearestNode(ev.x + std::cos(a) * FUGA_DISTANCIA, ev.z + std::sin(a) * FUGA_DISTANCIA);
        s.carros[0] = tr.spawnFuga(phys, g, ter, ev.x, ev.z, dest);
        s.carros[1] = tr.spawnPerseguidor(phys, g, ter, ev.x, ev.z, s.carros[0]);
        s.carros[2] = tr.spawnPerseguidor(phys, g, ter, ev.x, ev.z, s.carros[0]);
        break;
      }
      case TipoEvento::Transito:
        s.carros[0] = tr.spawnParado(phys, g, ter, ev.x, ev.z, false, 0.f, 0.f, 0.f); // carro quebrado na pista
        tr.zona(k, ev.x, ev.z, ZONA_TRANSITO, VMAX_TRANSITO);
        break;
      case TipoEvento::Alagamento:
        tr.zona(k, ev.x, ev.z, ZONA_ALAGAMENTO, VMAX_ALAGAMENTO);
        break;
      case TipoEvento::Incendio:
        s.carros[0] = tr.spawnParado(phys, g, ter, ev.x, ev.z, true, 0.3f, 4.f, -8.f);
        tr.zona(k, ev.x, ev.z, ZONA_INCENDIO, VMAX_INCENDIO);
        break;
      default: break;
      }
      continue;
    }
    // acontecendo: conduz a perseguição
    s.t += dt;
    if (ev.tipo == TipoEvento::Roubo && !s.cercado) {
      const int f = s.carros[0];
      const bool chegou = f >= 0 && tr.act[std::size_t(f)] && tr.pathLen[std::size_t(f)] > 0 && tr.pathPos[std::size_t(f)] <= 0;
      if (f < 0 || !tr.act[std::size_t(f)] || s.t > tempoFuga || chegou) {
        s.cercado = true; // as viaturas cercam: o fugitivo para e elas encostam nele
        if (f >= 0 && tr.act[std::size_t(f)]) tr.freio[std::size_t(f)] = true;
      }
    }
  }
}

} // namespace Live
