#include "core/Dinheiro.hpp"
#include "game/Interiores.hpp"
#include "ai/Peds.hpp"
#include "game/NamedNpcs.hpp"
#include "map/Streamer.hpp"
#include "render/Multidao.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
}

void Interiores::update(float dt, float px, float pz, const Streamer &mapa) {
  t += dt;
  // os K mais perto (inserção ordenada em array fixo: nada aloca)
  float d2[K]; nAtivos = 0; nCarregados = 0; dentro = nullptr;
  mapa.forEachInterior([&](const InteriorInfo &in) {
    ++nCarregados;
    if (const TipoInterior &tp = cat.tipos[std::size_t(in.tipo)]; tp.propria) minhas[tp.efeito == TipoInterior::GARAGEM] = {in.portaX, in.portaZ};
    const float dx = in.cx - px, dz = in.cz - pz, d = std::sqrt(dx * dx + dz * dz) - in.raio;
    if (d < 0.5f && in.dentro(px, pz)) dentro = &in;
    if (d > RAIO) return;
    if (nAtivos == K && d >= d2[K - 1]) return;
    int k = nAtivos < K ? nAtivos++ : K - 1;
    while (k > 0 && d2[k - 1] > d) { d2[k] = d2[k - 1]; ativo[k] = ativo[k - 1]; --k; }
    d2[k] = d; ativo[k] = &in;
  });
  if (susto > 0) { susto -= dt; atraso += dt; }
  const std::uint32_t antes = lugarDele; lugarDele = dentro ? dentro->semente : 0; if (lugarDele != antes) olha.fill(0); jx = px; jz = pz;
  if (dentro) for (int i = 0; i < dentro->nVagas; ++i) { const auto &g = dentro->vagas[i]; const bool perto = g.pose == InteriorInfo::PARADO && std::hypot(g.x - px, g.z - pz) < 1.8f; float &o = olha[std::size_t(i)]; o += ((perto ? 1.f : 0.f) - o) * std::min(1.f, dt * 4.f); }
}

int Interiores::quemAtende(const InteriorInfo &in, const NamedNpcs &npcs) {
  for (int i = 0; i < NamedNpcs::N; ++i) if (npcs.act[std::size_t(i)] && std::fabs(npcs.x[std::size_t(i)] - in.atX) + std::fabs(npcs.z[std::size_t(i)] - in.atZ) < 0.6f) return i;
  return -1;
}

void Interiores::draw(const Peds &peds, const Material &mat, const NamedNpcs &npcs, Vector3 cam) const {
  for (int a = 0; a < nAtivos; ++a) {
    const InteriorInfo &in = *ativo[a];
    if ((in.cx - cam.x) * (in.cx - cam.x) + (in.cz - cam.z) * (in.cz - cam.z) > (in.raio + 35.f) * (in.raio + 35.f)) continue;
    const TipoInterior &tp = cat.tipos[std::size_t(in.tipo)];
    // atendente genérico se o NPC com nome não estiver no balcão
    if (const bool liga = susto > 0 && in.semente == assustado && peds.multidao && peds.multidao->pronto(); liga && !tp.propria && quemAtende(in, npcs) < 0) { // no telefone com a polícia
      Multidao &md = *peds.multidao; md.comecar(); md.desenhar(md.tipo(varianteAtende(in)), Multidao::LIGACAO, t / Multidao::duracao(Multidao::LIGACAO), in.atX, in.chaoY, in.atZ, in.atYaw); md.fim();
    } else if (!tp.propria && quemAtende(in, npcs) < 0) peds.drawStatic(mat, in.atX, in.chaoY, in.atZ, in.atYaw, varianteAtende(in), 0.f, true);
    // clientes: animados pela hora (sem estado por pessoa)
    if (in.nPresos && peds.multidao && peds.multidao->pronto()) { // atrás da grade da delegacia
      Multidao &md = *peds.multidao; md.comecar();
      for (int i = 0, quem = -1, v = int(in.semente % 997u); i < in.nPresos; ++i) { const auto &g = in.presos[i]; const int antes = quem; for (int k = 0; k < 8 && quem == antes; ++k) quem = md.tipo(++v, 0); // vizinhos de cela não são gêmeos
        const bool senta = g.pose == InteriorInfo::SENTADO; const auto c = senta ? Multidao::SENTAR : Multidao::OLHAR; if (senta) md.cabisbaixo = 0.5f; md.desenhar(quem, c, senta ? 0.5f : t / Multidao::duracao(c) + float(i) * 0.4f, g.x, in.chaoY, g.z, g.yaw); }
      md.fim();
    }
    const int n = presentes(in); const bool medo = susto > 0 && in.semente == assustado, comPack = peds.multidao && peds.multidao->pronto();
    for (int i = 0; i < n; ++i) {
      const InteriorInfo::Vaga &g = in.vagas[i];
      const int var = int((in.semente >> 3) + std::uint32_t(i) * 7u); const Cliente c = cliente(in, i);
      if (!comPack) { peds.drawStatic(mat, c.x, in.chaoY, c.z, c.yaw, var, 0.f, true); continue; }
      Multidao &md = *peds.multidao; const int tipo = md.tipo(var); md.comecar();
      if (medo && g.pose == InteriorInfo::SENTADO) { md.pega = Multidao::MAOS_JUNTAS; md.cabisbaixo = 0.6f; } // encolhido na cadeira
      if (g.pose == InteriorInfo::SENTADO) md.desenhar(tipo, Multidao::SENTAR, 0.5f, c.x, in.chaoY, c.z, c.yaw);
      else if (medo) md.desenhar(tipo, Multidao::AGACHAR, 0.6f, c.x, in.chaoY, c.z, c.yaw); // abaixa até passar
      else md.desenhar(tipo, c.anda ? Multidao::ANDAR : Multidao::PARADO, c.anda ? c.ciclo / md.passada(tipo, Multidao::ANDAR) : t / 3.2f + float(var & 7) * 0.13f, c.x, in.chaoY, c.z, c.yaw);
      md.fim();
    }
  }
}

int Interiores::presentes(const InteriorInfo &in) const { return int(float(std::min(in.nVagas, cat.tipos[std::size_t(in.tipo)].clientes)) * movimentoLoja(hora, in.comida) + 0.5f); } // cheio no almoço, vazio de madrugada

Interiores::Cliente Interiores::cliente(const InteriorInfo &in, int i) const {
  const InteriorInfo::Vaga &g = in.vagas[i]; const float vira = &in == dentro ? olha[std::size_t(i)] : 0.f;
  if (g.pose != InteriorInfo::ANDANDO) { float d = std::remainder(std::atan2(jx - g.x, jz - g.z) - g.yaw, 2.f * PI); if (g.pose == InteriorInfo::SENTADO) d = 0; return {g.x, g.z, g.yaw + d * vira, 0, false}; }
  const float L = std::hypot(g.x2 - g.x, g.z2 - g.z) + 1e-3f, v = 0.9f, per = 2.f * L / v + 3.f, ida = std::atan2(g.x2 - g.x, g.z2 - g.z); // ida, volta e paradinhas
  const float s = std::fmod(t - (in.semente == assustado ? atraso : 0.f) + float(i) * 1.7f + float(in.semente % 97u), per);
  float u = 0, yaw = ida + PI; bool anda = false;
  if (s < L / v) { u = s * v / L; yaw = ida; anda = true; }
  else if (s < L / v + 1.5f) { u = 1; yaw = ida; }
  else if (s < 2.f * L / v + 1.5f) { u = 1 - (s - L / v - 1.5f) * v / L; anda = true; }
  return {g.x + (g.x2 - g.x) * u, g.z + (g.z2 - g.z) * u, yaw, s * v, anda};
}

int Interiores::acaoDe(float px, float pz) const {
  for (int a = 0; a < nAtivos; ++a) {
    const InteriorInfo &in = *ativo[a];
    if (std::hypot(in.acX - px, in.acZ - pz) < RAIO_ACAO) return a;
  }
  return -1;
}

const char *Interiores::dica(float px, float pz) const {
  const int a = acaoDe(px, pz);
  if (a < 0) return nullptr;
  const TipoInterior &tp = cat.tipos[std::size_t(ativo[a]->tipo)];
  if (tp.acaoTexto.empty()) return nullptr;
  if (tp.preco > 0) std::snprintf(buf, sizeof buf, "[E] %s — %s", tp.acaoTexto.c_str(), Hud::reais(tp.preco));
  else std::snprintf(buf, sizeof buf, "[E] %s", tp.acaoTexto.c_str());
  return buf;
}

bool Interiores::usar(float px, float pz, float &dinheiro, float &vida, char *msg, std::size_t cap) {
  const int a = acaoDe(px, pz);
  if (a < 0) return false;
  const InteriorInfo &in = *ativo[a];
  const TipoInterior &tp = cat.tipos[std::size_t(in.tipo)];
  serviu = 0; if (tp.acaoTexto.empty()) return false;
  onde = &in;
  if (tp.espera > 0) { // saque: uma vez a cada `espera` segundos por lugar
    Espera *e = nullptr;
    for (Espera &q : espera) if (q.sem == in.semente) e = &q;
    if (e && t < e->ate) { if (tp.acaoEspera.empty()) std::snprintf(msg, cap, "Limite de saque atingido. Volte daqui a %.0f s.", double(e->ate - t)); else std::snprintf(msg, cap, "%s", tp.acaoEspera.c_str()); return true; }
    if (!e) { e = &espera[0]; for (Espera &q : espera) if (q.ate < e->ate) e = &q; }
    e->sem = in.semente; e->ate = t + tp.espera;
  }
  if (tp.preco > dinheiro) { std::snprintf(msg, cap, "Dinheiro insuficiente: custa %s.", Hud::reais(tp.preco)); return true; }
  dinheiro -= tp.preco; serviu = tp.alimenta;
  if (tp.efeito == TipoInterior::CONSERTO || tp.efeito == TipoInterior::DESCANSO || tp.efeito == TipoInterior::GARAGEM || tp.efeito == TipoInterior::ESTILO) { pedido = tp.efeito; pago = tp.preco; }
  if (tp.efeito == TipoInterior::DINHEIRO) dinheiro += tp.valor;
  else if (tp.efeito != TipoInterior::NADA) vida = std::min(100.f, vida + tp.valor);
  std::snprintf(msg, cap, "%s", tp.acaoMsg.c_str());
  return true;
}
