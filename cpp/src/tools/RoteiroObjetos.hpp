#pragma once
#include "game/EnterExit.hpp"
#include "game/Player.hpp"
#include "ai/Traffic.hpp"
#include "map/Streamer.hpp"
#include "world/Objetos.hpp"
#include "world/Pets.hpp"
#include "ai/Peds.hpp"
#include "game/Detonacao.hpp"
#include "core/AllocCounter.hpp"
#include <cstdio>
/**
 * TESTE DOS OBJETOS SOLTOS (ATJ_OBJETOS=1 com --teste-mapa): caixote que cai de 4 m quebra e de 0,5 m não; cone chutado anda; dois chutes
 * quebram o caixote; o tambor vermelho pega fogo e estoura (joga gente e carro, poupa bicho, dá polícia se foi o jogador); tirar a base derruba a pilha; o carro espalha o montinho sem parar; e a reserva de corpos nunca passa do limite.
 */
struct RoteiroObjetos {
  enum Caso { ALTA, BAIXA, CONE, CHUTES, PILHA, CARRO, TAMBOR, GENTE, BICHO, RESERVA, N_CASOS };
  static constexpr const char *NOME[N_CASOS] = {"caixote de 4 m", "caixote de 0,5 m", "cone chutado", "caixote, 2 chutes", "pilha sem a base", "carro no montinho", "tambor: 2 chutes", "tambor: gente e carro", "tambor: bicho", "reserva de corpos"};
  bool ligado = false, fim = false, pronta = false; char foto[32] = ""; Vector3 camAlvo{}, camOlho{};
  void quadro(float dt, float simT, Player &pl, EnterExit &ee, Vehicle &carro, Vehicle &carro2, Traffic &tr, Objetos &ob, Detonacao &det, Peds &pe, const Pets &bi, Wanted &proc, float &vida, EventBus<> &bus, Physics &p, Streamer &m) {
    pronta = false; if (simT < 3.f || fim) return;
    const Vector3 c = pl.position();
    for (int i = 0; i < Traffic::N; ++i) if (const auto k = std::size_t(i); tr.act[k] && std::hypot(tr.x[k] - c.x, tr.z[k] - c.z) < 60.f) tr.liberar(p, i); // a rua é só do teste
    if (t < 0) { if (caso == 0 && procura <= 0) Alloc::vigiarDriver();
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
      } else if (caso == GENTE) {
        int g = -1; float bd = 1e9f; for (int i = 0; i < Peds::N; ++i) if (const auto q = std::size_t(i); pe.act[q] && pe.state[q] == Peds::ANDANDO && !pe.guiado[q] && m.ready(pe.x[q], pe.z[q])) if (const float d = std::hypot(pe.x[q] - c.x, pe.z[q] - c.z); d < bd) { bd = d; g = i; }
        if (g < 0) return;
        const auto q = std::size_t(g); const float a = pe.yaw[q]; alvo = {pe.x[q] + std::sin(a) * 4.2f, pe.y[q], pe.z[q] + std::cos(a) * 4.2f}; rumo = a; pl.teleport(JPH::RVec3(alvo.x - std::sin(a) * 14.f, alvo.y + 0.3f, alvo.z - std::cos(a) * 14.f));
        carro2.consertar(); const float cx = alvo.x + std::cos(a) * 3.4f, cz = alvo.z - std::sin(a) * 3.4f; carro2.teleport(p, cx, m.height(cx, cz) + 0.6f, cz, a); der0 = det.derrubados;
      } else if (caso == BICHO) {
        bicho = -1; for (int i = 0; i < Pets::N && bicho < 0; ++i) if (bi.act[std::size_t(i)] && m.ready(bi.x[std::size_t(i)], bi.z[std::size_t(i)])) bicho = i;
        if (bicho < 0) return;
        const auto q = std::size_t(bicho); alvo = {bi.x[q] + 1.2f, m.height(bi.x[q] + 1.2f, bi.z[q]), bi.z[q]}; rumo = 0; pl.teleport(JPH::RVec3(alvo.x, alvo.y + 0.3f, alvo.z - 14.f));
      } else {
        float h; if (!m.nearestRoad(c.x + 6.f, c.z, alvo, h) || !m.ready(alvo.x, alvo.z)) return;
        rumo = h; alvo.y = m.height(alvo.x, alvo.z); pl.teleport(JPH::RVec3(alvo.x - std::sin(rumo) * 1.15f, alvo.y + 0.1f, alvo.z - std::cos(rumo) * 1.15f));
      }
      t = 0; feito = 0; e0 = det.total; vida = 100; proc = Wanted{}; q0 = ob.quebrados; d0 = ob.despedacados; k = -1; return;
    }
    if (const auto al = Alloc::count(); t < 1.f || pronta0) al0 = al; else if (al != al0) { std::printf("  alocou %llu em \"%s\" aos %.2f s\n", (unsigned long long)(al - al0), NOME[caso], double(t)); aloc += al - al0; al0 = al; } // o que veio do sistema no laço (fora o quadro da foto e o de preparar o caso)
    pronta0 = false; const float a = t; t += dt; const auto em = [&](float s) { return a < s && t >= s; };
    const Vector3 cima{alvo.x, alvo.y + 0.05f, alvo.z};
    if (em(0.5f)) switch (caso) {
      case ALTA: k = ob.por(p, m, Mobiliario::CAIXA, {alvo.x, alvo.y + 4.f, alvo.z}, rumo, bus); break;
      case BAIXA: k = ob.por(p, m, Mobiliario::CAIXA, {alvo.x, alvo.y + 0.5f, alvo.z}, rumo, bus); break;
      case CONE: k = ob.por(p, m, Mobiliario::CONE, cima, rumo, bus); break;
      case CHUTES: k = ob.por(p, m, Mobiliario::CAIXA, cima, rumo, bus); break;
      case CARRO: p.bodies().SetLinearVelocity(carro.body, JPH::Vec3(std::sin(rumo) * 12, 0, std::cos(rumo) * 12)); break;
      case TAMBOR: case GENTE: case BICHO: k = ob.por(p, m, Mobiliario::BARRIL_FOGO, cima, rumo, bus); if (caso != TAMBOR && k >= 0) ob.acender(k, false); if (caso == GENTE) pos2 = carro2.position(p); break;
      default: break;
    }
    if ((caso == CONE && em(1.4f)) || (caso == PILHA && em(1.4f))) feito += ob.golpear(p, m, pl.position(), rumo, 3, bus);
    if (caso == TAMBOR && em(4.f)) pl.teleport(JPH::RVec3(alvo.x - std::sin(rumo) * 14.f, m.height(alvo.x - std::sin(rumo) * 14.f, alvo.z - std::cos(rumo) * 14.f) + 0.3f, alvo.z - std::cos(rumo) * 14.f)); // saiu correndo
    if ((caso == CHUTES || caso == TAMBOR) && (em(1.4f) || em(3.f))) { if (em(3.f) && ob.solto(k)) { const Vector3 o = ob.posicao(p, k); pl.teleport(JPH::RVec3(o.x - std::sin(rumo) * 1.1f, o.y + 0.1f, o.z - std::cos(rumo) * 1.1f)); } feito += ob.golpear(p, m, pl.position(), rumo, 3, bus); }
    if (caso == RESERVA && t > 0.5f && t < 5.f) for (int i = 0; i < 2; ++i) { const float g = float(n++) * 2.4f; ob.por(p, m, n % 3 ? Mobiliario::CAIXA : Mobiliario::BARRIL, {alvo.x + std::sin(g) * 2.5f, alvo.y + 6.f, alvo.z + std::cos(g) * 2.5f}, g, bus); }
    mais = std::max(mais, ob.corpos()); cacos = std::max(cacos, ob.cacosVivos());
    if (det.total > e0 && tEx < 0) tEx = t; const bool boom = caso == TAMBOR || caso == GENTE || caso == BICHO; if (boom && k >= 0 && ob.solto(k) && tEx < 0) { const Vector3 o = ob.posicao(p, k); alvo.x = o.x; alvo.z = o.z; }
    const float g = rumo + 1.35f, r = boom ? 11.f : caso == CARRO || caso == RESERVA ? 8.f : 4.5f; camAlvo = {alvo.x, alvo.y + 0.5f, alvo.z}; camOlho = {alvo.x + std::sin(g) * r, std::max(alvo.y, m.height(alvo.x + std::sin(g) * r, alvo.z + std::cos(g) * r)) + 1.9f, alvo.z + std::cos(g) * r};
    if (!boom && em(caso == CARRO ? 1.35f : caso == RESERVA ? 4.8f : 1.75f)) { std::snprintf(foto, sizeof foto, "objeto-%d.png", caso); pronta = true; }
    if (boom) for (int f = 0; f < 4; ++f) { constexpr float TF[4] = {-0.8f, 0.12f, 0.45f, 1.5f}; if (f == 0 ? em(2.4f) && caso != TAMBOR : tEx > 0 && t - tEx >= TF[f] && a - tEx < TF[f]) { std::snprintf(foto, sizeof foto, "objeto-%d-%d.png", caso, f); pronta = true; } }
    pronta0 = pronta;
    if (t < (boom ? 10.f : 6.f)) return;
    const int que = ob.quebrados - q0, des = ob.despedacados - d0; const float anda = ob.solto(k) ? Vector3Distance(ob.posicao(p, k), alvo) : 0.f;
    char txt[160]; std::snprintf(txt, sizeof txt, "soltos %d · despedaçados %d · andou %.1f m · corpos %d de %d · pedaços até %d de %d", que, des, double(anda), mais, Objetos::N, cacos, Objetos::CACOS);
    const float vc = std::hypot(carro.position(p).x - alvo.x, carro.position(p).z - alvo.z);
    const bool ok = caso == ALTA ? des == 1 : caso == BAIXA ? des == 0 && ob.solto(k) : caso == CONE ? feito == 1 && anda > 1.f && anda < 15.f : caso == CHUTES ? feito == 2 && des == 1
      : caso == PILHA ? feito == 1 && que >= 2 : caso == TAMBOR ? feito == 2 && det.total > e0 && proc.pendente + proc.level > 0 : caso == GENTE ? det.derrubados > der0 && Vector3Distance(carro2.position(p), pos2) > 0.4f && proc.pendente + proc.level == 0 : caso == BICHO ? det.total > e0 && bi.act[std::size_t(bicho)] : caso == CARRO ? que >= 2 && des >= 1 && vc < 60.f : mais <= Objetos::N && cacos <= Objetos::CACOS && des > 20;
    if (boom) std::snprintf(txt, sizeof txt, "explosões %d · pessoas no chão %d · carro andou %.1f m · crime do jogador %d · vida %.0f", det.total - e0, det.derrubados - der0, caso == GENTE ? double(Vector3Distance(carro2.position(p), pos2)) : 0., proc.pendente + proc.level, double(vida));
    diz(ok, txt);
  }
  int resumo() const { const bool b = bons == N_CASOS && aloc == 0; std::printf("alocacoes no sistema dentro do laco: %llu\n%s\n", (unsigned long long)aloc, b ? "APROVADO" : "REPROVADO"); return b ? 0 : 1; }
private:
  void diz(bool ok, const char *txt) { std::printf("objeto %-20s %s · %s\n", NOME[caso], txt, ok ? "ok" : "FALHA"); bons += ok; t = tEx = -1; procura = 0; if (++caso >= N_CASOS) fim = true; }
  std::uint64_t al0 = 0, aloc = 0; bool pronta0 = false;
  Vector3 alvo{}, pos2{}; int e0 = 0, der0 = 0, bicho = -1; float tEx = -1; int caso = 0, k = -1, bons = 0, feito = 0, q0 = 0, d0 = 0, mais = 0, cacos = 0, n = 0; float t = -1, procura = 0, rumo = 0;
};
