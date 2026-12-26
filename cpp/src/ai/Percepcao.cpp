#include "ai/Percepcao.hpp"
#include "physics/Physics.hpp"
#include "render/Multidao.hpp"
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <algorithm>
#include <cmath>

bool Percepcao::livre(const Physics &p, Vector3 a, Vector3 b) {
  const JPH::RRayCast raio(JPH::RVec3(a.x, a.y, a.z), JPH::Vec3(b.x - a.x, b.y - a.y, b.z - a.z)); JPH::RayCastResult h;
  return !p.sys.GetNarrowPhaseQuery().CastRay(raio, h, {}, JPH::SpecifiedObjectLayerFilter(Layer::STATIC));
}

void Percepcao::emitir(Est t, Vector3 p, int vit, bool jogador) {
  if (jogador) tJogador = 0;
  const NpcConfig &c = NPC_CONFIG; int s = -1;
  if (t == Est::TIRO) for (Estimulo &e : est) if (e.ativo && e.tipo == t && std::hypot(e.p.x - p.x, e.p.z - p.z) < c.junta) { e.idade = 0; return; } // o mesmo tiroteio
  for (int k = 0; k < MAX && s < 0; ++k) if (!est[std::size_t(k)].ativo) s = k;
  if (s < 0) { // sem lugar: sai o menos grave (e, entre iguais, o mais velho)
    s = 0; const auto peso = [&](const Estimulo &e) { return c.estimulo[int(e.tipo)].gravidade * 100.f - e.idade; };
    for (int k = 1; k < MAX; ++k) if (peso(est[std::size_t(k)]) < peso(est[std::size_t(s)])) s = k;
    if (est[std::size_t(s)].tipo == Est::CORPO && est[std::size_t(s)].vit >= 0) temCorpo[std::size_t(est[std::size_t(s)].vit)] = false;
  }
  est[std::size_t(s)] = {t, p, vit, jogador, true, t == Est::CORPO ? -c.corpoDepois : 0.f, ++seq}; ++emitidos;
  const std::uint32_t m = ~(1u << s); for (std::size_t i = 0; i < N; ++i) { viuM[i] &= m; ouviuM[i] &= m; }
}

void Percepcao::update(float dt, const Peds &p, const Physics &phys) {
  const NpcConfig &c = NPC_CONFIG; ++quadro; tJogador += dt;
  for (Estimulo &e : est) if (e.ativo && ((e.idade += dt) > c.estimulo[int(e.tipo)].dura || (e.tipo == Est::CORPO && !p.grave(e.vit)))) { e.ativo = false; if (e.tipo == Est::CORPO) temCorpo[std::size_t(e.vit)] = false; }
  if ((tCorpos -= dt) <= 0) { // gente no chão que não vai se levantar sozinha
    tCorpos = 0.5f;
    for (std::size_t i = 0; i < N; ++i) if (!temCorpo[i] && p.grave(int(i)) && !p.socorrido[i]) { temCorpo[i] = true; emitir(Est::CORPO, {p.x[i], p.y[i], p.z[i]}, int(i)); }
  }
  const float dia = std::clamp(std::min(p.hora - 5.5f, 19.f - p.hora), 0.f, 1.f), ve = c.veNoite + (c.veDia - c.veNoite) * dia;
  int raios = c.raiosPorQuadro; comeca = (comeca + 1) % int(N); // quem é atendido primeiro muda a cada quadro
  for (std::size_t n = 0; n < N; ++n) {
    const std::size_t i = (n + std::size_t(comeca)) % N;
    if (!p.act[i]) { viuM[i] = ouviuM[i] = 0; tem[i] = false; tCrime[i] = 1e9f; sabeDe[i] = -1; continue; } // a vaga vai ser de outra pessoa
    tCrime[i] += dt; prox[i] -= dt; if (tem[i]) espera[i] -= dt;
    if (raios <= 0 || prox[i] > 0 || p.state[i] == Peds::CAIDO || p.state[i] == Peds::NALOJA) continue;
    const float fx = std::sin(p.yaw[i]), fz = std::cos(p.yaw[i]);
    for (int s = 0; s < MAX && raios > 0; ++s) {
      const Estimulo &e = est[std::size_t(s)]; const std::uint32_t bit = 1u << s;
      if (!e.ativo || e.idade < 0 || (viuM[i] & bit) || e.vit == int(i)) continue;
      if (e.tipo == Est::CORPO && e.vit == sabeDe[i]) { viuM[i] |= bit; continue; } // já viu como foi
      const float dx = e.p.x - p.x[i], dz = e.p.z - p.z[i], d = std::sqrt(dx * dx + dz * dz), raio = c.estimulo[int(e.tipo)].ouve;
      const bool olha = e.tipo != Est::SIRENE && d < ve && (d < c.colado || dx * fx + dz * fz > c.cosVisao * d), escuta = !(ouviuM[i] & bit) && d < raio;
      if (!olha && !escuta) continue;
      --raios;
      const bool aberto = livre(phys, {p.x[i], p.y[i] + 1.55f, p.z[i]}, {e.p.x, e.p.y + (e.tipo == Est::CORPO ? 0.45f : 1.15f), e.p.z}), viu = olha && aberto;
      if (!viu && !(escuta && d < raio * (aberto ? 1.f : c.paredeAbafa))) { prox[i] = c.refaz * (0.7f + 0.6f * frand()); continue; }
      ouviuM[i] |= bit; if (viu) { viuM[i] |= bit; ++vistos; if (e.vit >= 0) sabeDe[i] = e.vit; } else ++ouvidos;
      const float g = c.estimulo[int(e.tipo)].gravidade;
      if (tem[i] && pend[i].grav > g && !(viu && pend[i].id == e.id)) { if (viu && e.jogador) tCrime[i] = 0; continue; } // algo mais grave já ocupa a cabeça
      const bool mesma = tem[i] && pend[i].id == e.id, distraido = p.state[i] == Peds::PARADO && (p.gesto[i] == Multidao::TELEFONE || p.gesto[i] == Multidao::LIGACAO || p.gesto[i] == Multidao::CONVERSAR);
      pend[i] = {e.tipo, e.p.x, e.p.z, e.vit, viu, e.jogador, g, e.id};
      if (!mesma) { espera[i] = c.reacaoDe + (c.reacaoAte - c.reacaoDe) * (distraido ? 0.6f + 0.4f * frand() : 0.75f * frand()); menor = std::min(menor, espera[i]); maior = std::max(maior, espera[i]); }
      tem[i] = true;
    }
  }
}

bool Percepcao::tirar(int i, Percebido &e) {
  const auto k = std::size_t(i); if (!tem[k] || espera[k] > 0) return false;
  tem[k] = false; e = pend[k]; if (e.viu && e.jogador) tCrime[k] = 0;
  return true;
}
