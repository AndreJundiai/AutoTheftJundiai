#include "game/Detonacao.hpp"
#include "ai/Peds.hpp"
#include "ai/Percepcao.hpp"
#include "ai/Traffic.hpp"
#include "audio/Som.hpp"
#include "game/Policia.hpp"
#include "game/Vehicle.hpp"
#include "map/Streamer.hpp"
#include "world/Explosoes.hpp"
#include "world/Faiscas.hpp"
#include "world/Objetos.hpp"
#include "world/Pets.hpp"
#include "raymath.h"
#include <algorithm>
#include <cmath>

float Detonacao::explodir(const Mundo &m, Vector3 c, bool doJogador, Vector3 jog) {
  if (m.gente.emPaz(c.x, c.z)) { m.efeito.rocha(c); return 0.f; } // porta da igreja: só fumaça
  ++total; const float raio = ajuste.raio, dj = Vector3Distance(c, jog);
  m.efeito.explodir(c); m.faiscas.soltar(c, {0, 0.4f, 0}, 9.f, 18, false); Som::explosao(std::clamp(1.15f - dj / 160.f, 0.f, 1.f), dj / 340.f);
  m.objetos.abalar(m.phys, m.mapa, c, raio, ajuste.objeto, m.bus, doJogador);
  m.transito.abalar(m.phys, c, raio, ajuste.carro);
  for (int i = 0; i < m.nCarros; ++i) { // carros do jogador: a pancada na lata vem da própria física
    const Vector3 p = m.carros[i]->position(m.phys); const float dx = p.x - c.x, dz = p.z - c.z, d = std::hypot(dx, dz); if (d > raio || std::fabs(p.y - c.y) > 4.f) continue;
    const float dv = ajuste.carro * (1.f - d / raio) * std::min(1.4f, 1200.f / m.carros[i]->massa()), k = dv * m.carros[i]->massa() / std::max(d, 0.4f);
    m.phys.bodies().AddImpulse(m.carros[i]->body, JPH::Vec3(dx * k, dv * m.carros[i]->massa() * 0.45f, dz * k), JPH::RVec3(p.x - dx * 0.25f, p.y - 0.35f, p.z - dz * 0.25f));
  }
  derrubados += m.gente.abalar(m.phys, m.ter, c, raio, ajuste.gente, ajuste.dano, doJogador, m.procurado, m.bus);
  m.policia.abalar(c, raio, doJogador, m.procurado);
  m.percepcao.emitir(Est::TIRO, c, -1, doJogador); m.bichos.susto(c.x, c.z, 45.f); // estouro: todo mundo por perto corre
  if (doJogador) m.procurado.add(2);
  m.bus.push({Ev::Explosao, c.x, c.z});
  const float s = dj < raio && std::fabs(jog.y - c.y) < 4.f && Percepcao::livre(m.phys, {c.x, c.y + 0.4f, c.z}, jog) ? 1.f - dj / raio : 0.f;
  return s;
}
