#include "game/Interiores.hpp"
#include "ai/Peds.hpp"
#include "game/NamedNpcs.hpp"
#include "map/Streamer.hpp"
#include "render/Multidao.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
constexpr float RAIO_ACAO = 1.6f;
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
    if (!tp.propria && quemAtende(in, npcs) < 0) peds.drawStatic(mat, in.atX, in.chaoY, in.atZ, in.atYaw, varianteAtende(in), 0.f, true);
    // clientes: animados pela hora (sem estado por pessoa)
    const int n = int(float(std::min(in.nVagas, tp.clientes)) * movimentoLoja(hora, in.comida) + 0.5f); // cheio no almoço, vazio de madrugada
    for (int i = 0; i < n; ++i) {
      const InteriorInfo::Vaga &g = in.vagas[i];
      const int var = int((in.semente >> 3) + std::uint32_t(i) * 7u);
      if (g.pose == InteriorInfo::ANDANDO && peds.multidao && peds.multidao->pronto()) {
        const float L = std::hypot(g.x2 - g.x, g.z2 - g.z) + 1e-3f, v = 0.9f, per = 2.f * L / v + 3.f; // ida, volta e paradinhas
        float s = std::fmod(t + float(i) * 1.7f + float(in.semente % 97u), per);
        float u, yaw; bool anda = true;
        if (s < L / v) { u = s * v / L; yaw = std::atan2(g.x2 - g.x, g.z2 - g.z); }
        else if (s < L / v + 1.5f) { u = 1; yaw = std::atan2(g.x2 - g.x, g.z2 - g.z); anda = false; }
        else if (s < 2.f * L / v + 1.5f) { u = 1 - (s - L / v - 1.5f) * v / L; yaw = std::atan2(g.x - g.x2, g.z - g.z2); }
        else { u = 0; yaw = std::atan2(g.x - g.x2, g.z - g.z2); anda = false; }
        Multidao &md = *peds.multidao;
        md.comecar();
        const int tipo = md.tipo(var);
        md.desenhar(tipo, anda ? Multidao::ANDAR : Multidao::PARADO, anda ? s * v / md.passada(tipo, Multidao::ANDAR) : t / 3.2f, g.x + (g.x2 - g.x) * u, in.chaoY, g.z + (g.z2 - g.z) * u, yaw);
        md.fim();
      } else if (g.pose == InteriorInfo::SENTADO && peds.multidao && peds.multidao->pronto()) {
        Multidao &md = *peds.multidao;
        md.comecar();
        md.desenhar(md.tipo(var), Multidao::SENTAR, 0.5f, g.x, in.chaoY, g.z, g.yaw);
        md.fim();
      } else {
        peds.drawStatic(mat, g.x, in.chaoY, g.z, g.yaw, var, 0.f, true);
      }
    }
  }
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
  if (tp.preco > 0) std::snprintf(buf, sizeof buf, "[E] %s — R$ %.2f", tp.acaoTexto.c_str(), double(tp.preco));
  else std::snprintf(buf, sizeof buf, "[E] %s", tp.acaoTexto.c_str());
  return buf;
}

bool Interiores::usar(float px, float pz, float &dinheiro, float &vida, char *msg, std::size_t cap) {
  const int a = acaoDe(px, pz);
  if (a < 0) return false;
  const InteriorInfo &in = *ativo[a];
  const TipoInterior &tp = cat.tipos[std::size_t(in.tipo)];
  if (tp.acaoTexto.empty()) return false;
  onde = &in;
  if (tp.espera > 0) { // saque: uma vez a cada `espera` segundos por lugar
    Espera *e = nullptr;
    for (Espera &q : espera) if (q.sem == in.semente) e = &q;
    if (e && t < e->ate) { if (tp.acaoEspera.empty()) std::snprintf(msg, cap, "Limite de saque atingido. Volte daqui a %.0f s.", double(e->ate - t)); else std::snprintf(msg, cap, "%s", tp.acaoEspera.c_str()); return true; }
    if (!e) { e = &espera[0]; for (Espera &q : espera) if (q.ate < e->ate) e = &q; }
    e->sem = in.semente; e->ate = t + tp.espera;
  }
  if (tp.preco > dinheiro) { std::snprintf(msg, cap, "Dinheiro insuficiente: custa R$ %.2f.", double(tp.preco)); return true; }
  dinheiro -= tp.preco;
  if (tp.efeito == TipoInterior::CONSERTO || tp.efeito == TipoInterior::DESCANSO || tp.efeito == TipoInterior::GARAGEM || tp.efeito == TipoInterior::ESTILO) { pedido = tp.efeito; pago = tp.preco; }
  if (tp.efeito == TipoInterior::DINHEIRO) dinheiro += tp.valor;
  else if (tp.efeito != TipoInterior::NADA) vida = std::min(100.f, vida + tp.valor);
  std::snprintf(msg, cap, "%s", tp.acaoMsg.c_str());
  return true;
}
