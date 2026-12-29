#pragma once
#include "game/EnterExit.hpp"
#include "game/Player.hpp"
#include "ai/Traffic.hpp"
#include "map/Streamer.hpp"
#include "world/Objetos.hpp"
#include <cstdio>
/**
 * TESTE DOS OBJETOS SOLTOS (ATJ_OBJETOS=1 com --teste-mapa): caixote que cai de 4 m quebra e de 0,5 m não; cone chutado anda; dois chutes
 * quebram o caixote; tirar a base derruba a pilha; o carro espalha o montinho sem parar; e a reserva de corpos nunca passa do limite.
 */
struct RoteiroObjetos {
  enum Caso { ALTA, BAIXA, CONE, CHUTES, PILHA, CARRO, RESERVA, N_CASOS };
  static constexpr const char *NOME[N_CASOS] = {"caixote de 4 m", "caixote de 0,5 m", "cone chutado", "caixote, 2 chutes", "pilha sem a base", "carro no montinho", "reserva de corpos"};
  bool ligado = false, fim = false, pronta = false; char foto[32] = ""; Vector3 camAlvo{}, camOlho{};
  void quadro(float dt, float simT, Player &pl, EnterExit &ee, Vehicle &carro, Traffic &tr, Objetos &ob, EventBus<> &bus, Physics &p, Streamer &m) {
    pronta = false; if (simT < 3.f || fim) return;
    const Vector3 c = pl.position();
    for (int i = 0; i < Traffic::N; ++i) if (const auto k = std::size_t(i); tr.act[k] && std::hypot(tr.x[k] - c.x, tr.z[k] - c.z) < 60.f) tr.liberar(p, i); // a rua é só do teste
    if (t < 0) {
      if (m.pending() > 0) return;
      if ((procura += dt) > 20.f) { diz(false, "SEM LUGAR"); return; }
      if (caso == PILHA || caso == CARRO) {
        float bd = 1e9f; bool tem = false; // a pilha do mapa mais perto (nos blocos já carregados)
        m.forEachSolto([&](const Solto &s) { if (s.arrancado || s.alto < 0.2f) return; const float d = std::hypot(s.x - c.x, s.z - c.z); if (d < bd) { bd = d; alvo = {s.x, s.y - s.alto, s.z}; tem = true; } });
        if (!tem) return;
        Vector3 r{}; float h; if (!m.nearestRoad(alvo.x, alvo.z, r, h)) return;
        rumo = std::atan2(alvo.x - r.x, alvo.z - r.z); // vem da rua
        const float d = caso == PILHA ? 1.15f : 9.f, x = alvo.x - std::sin(rumo) * d, z = alvo.z - std::cos(rumo) * d;
        if (caso == PILHA) { if (ee.estado != Estado::APE) return; pl.teleport(JPH::RVec3(x, m.height(x, z) + 0.1f, z)); }
        else { carro.consertar(); carro.teleport(p, x, m.height(x, z) + 0.6f, z, rumo); if (ee.estado != Estado::DIRIGINDO) ee.forcar(pl, &carro, bus); }
      } else {
        float h; if (!m.nearestRoad(c.x + 6.f, c.z, alvo, h) || !m.ready(alvo.x, alvo.z)) return;
        rumo = h; alvo.y = m.height(alvo.x, alvo.z); pl.teleport(JPH::RVec3(alvo.x - std::sin(rumo) * 1.15f, alvo.y + 0.1f, alvo.z - std::cos(rumo) * 1.15f));
      }
      t = 0; feito = 0; q0 = ob.quebrados; d0 = ob.despedacados; k = -1; return;
    }
    const float a = t; t += dt; const auto em = [&](float s) { return a < s && t >= s; };
    const Vector3 cima{alvo.x, alvo.y + 0.05f, alvo.z};
    if (em(0.5f)) switch (caso) {
      case ALTA: k = ob.por(p, m, Mobiliario::CAIXA, {alvo.x, alvo.y + 4.f, alvo.z}, rumo, bus); break;
      case BAIXA: k = ob.por(p, m, Mobiliario::CAIXA, {alvo.x, alvo.y + 0.5f, alvo.z}, rumo, bus); break;
      case CONE: k = ob.por(p, m, Mobiliario::CONE, cima, rumo, bus); break;
      case CHUTES: k = ob.por(p, m, Mobiliario::CAIXA, cima, rumo, bus); break;
      case CARRO: p.bodies().SetLinearVelocity(carro.body, JPH::Vec3(std::sin(rumo) * 12, 0, std::cos(rumo) * 12)); break;
      default: break;
    }
    if ((caso == CONE && em(1.4f)) || (caso == PILHA && em(1.4f))) feito += ob.golpear(p, m, pl.position(), rumo, 3, bus);
    if (caso == CHUTES && (em(1.4f) || em(3.f))) { if (em(3.f) && ob.solto(k)) { const Vector3 o = ob.posicao(p, k); pl.teleport(JPH::RVec3(o.x - std::sin(rumo) * 1.1f, o.y + 0.1f, o.z - std::cos(rumo) * 1.1f)); } feito += ob.golpear(p, m, pl.position(), rumo, 3, bus); }
    if (caso == RESERVA && t > 0.5f && t < 5.f) for (int i = 0; i < 2; ++i) { const float g = float(n++) * 2.4f; ob.por(p, m, n % 3 ? Mobiliario::CAIXA : Mobiliario::BARRIL, {alvo.x + std::sin(g) * 2.5f, alvo.y + 6.f, alvo.z + std::cos(g) * 2.5f}, g, bus); }
    mais = std::max(mais, ob.corpos()); cacos = std::max(cacos, ob.cacosVivos());
    const float g = rumo + 1.35f, r = caso == CARRO || caso == RESERVA ? 8.f : 4.5f; camAlvo = {alvo.x, alvo.y + 0.5f, alvo.z}; camOlho = {alvo.x + std::sin(g) * r, alvo.y + 1.9f, alvo.z + std::cos(g) * r};
    if (em(caso == CARRO ? 1.35f : caso == RESERVA ? 4.8f : 1.75f)) { std::snprintf(foto, sizeof foto, "objeto-%d.png", caso); pronta = true; }
    if (t < 6.f) return;
    const int que = ob.quebrados - q0, des = ob.despedacados - d0; const float anda = ob.solto(k) ? Vector3Distance(ob.posicao(p, k), alvo) : 0.f;
    char txt[160]; std::snprintf(txt, sizeof txt, "soltos %d · despedaçados %d · andou %.1f m · corpos %d de %d · pedaços até %d de %d", que, des, double(anda), mais, Objetos::N, cacos, Objetos::CACOS);
    const float vc = std::hypot(carro.position(p).x - alvo.x, carro.position(p).z - alvo.z);
    const bool ok = caso == ALTA ? des == 1 : caso == BAIXA ? des == 0 && ob.solto(k) : caso == CONE ? feito == 1 && anda > 1.f && anda < 15.f : caso == CHUTES ? feito == 2 && des == 1
      : caso == PILHA ? feito == 1 && que >= 2 : caso == CARRO ? que >= 2 && des >= 1 && vc < 60.f : mais <= Objetos::N && cacos <= Objetos::CACOS && des > 20;
    diz(ok, txt);
  }
  int resumo() const { const bool b = bons == N_CASOS; std::printf("%s\n", b ? "APROVADO" : "REPROVADO"); return b ? 0 : 1; }
private:
  void diz(bool ok, const char *txt) { std::printf("objeto %-20s %s · %s\n", NOME[caso], txt, ok ? "ok" : "FALHA"); bons += ok; t = -1; procura = 0; if (++caso >= N_CASOS) fim = true; }
  Vector3 alvo{}; int caso = 0, k = -1, bons = 0, feito = 0, q0 = 0, d0 = 0, mais = 0, cacos = 0, n = 0; float t = -1, procura = 0, rumo = 0;
};
