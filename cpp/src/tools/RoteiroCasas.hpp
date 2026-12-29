#pragma once
#include "ai/Traffic.hpp"
#include "core/Entrada.hpp"
#include "game/Ambientes.hpp"
#include "map/Streamer.hpp"
#include <cmath>
#include <cstdio>
/**
 * TESTE DAS CASAS (ATJ_CASAS=1 com --teste-mapa): acha as cinco portas no mapa, entra e sai de cada casa, TV (liga, quatro canais, desliga), sofá,
 * geladeira, compra, cama que salva e o morador que chama a polícia. Fotos: casa-*.png.
 */
struct RoteiroCasas {
  bool ligado = false, fim = false, pronta = false, liberaCentro = false; // liberaCentro: como se a missão que libera o apartamento já estivesse feita
  int escolha = 0; char foto[32] = "";
  void quadro(float dt, float simT, FrameInput &in, float &camYaw, float &vida, float &dinheiro, float &hora, int &dia, Player &pl, Salas &s, Painel &pn, Transicao &tz, const Portas &po, Ambientes &am, Wanted &w, Streamer &m, const auto &longeDe) {
    if (simT < 3.f || fim || (m.pending() > 0 && passo == 0)) return;
    t += dt; const auto vai = [&] { ++passo; t = 0; feito = false; }; const auto fotoDe = [&](const char *n) { std::snprintf(foto, sizeof foto, "casa-%s.png", n); pronta = true; };
    const auto ok = [&](bool c, const char *n) { std::printf("casas: %-46s %s\n", n, c ? "ok" : "FALHOU"); std::fflush(stdout); falhas += !c; };
    const auto leva = [&](int acao, float &fx, float &fz) { for (const Planta::Acao &a : s.de().acoes) if (a.id == acao) { fx = a.x; fz = a.z; pl.teleport(JPH::RVec3(a.x, s.de().entrada.y, a.z)); return true; } return false; };
    const auto E = [&](float quando) { if (!feito && t > quando) { feito = true; in.pressE = true; } }; float fx = 0, fz = 0;
    const auto anda = [&](float u, float v) { const Passagem &q = s.vao; const Vector3 a = pl.position(); const float dx = u - q.u(a), dv = v - q.v(a); if (std::hypot(dx, dv) < 0.35f) return true; camYaw = q.f.yaw(dx, dv) + PI; in.fwd = 0.6f; return false; };
    const auto poe = [&](float v) { const Vector3 q = s.vao.f.p(0, v, 0); pl.teleport(JPH::RVec3(q.x, s.de().entrada.y, q.z)); };
    telaPreta = telaPreta || (passo > 1 && passo != 15 && passo != 16 && tz.ativa());
    if (t > 60.f) { ok(false, "passo sem resposta"); std::printf("  parou no passo %d, casa %d\n", passo, casa); fim = true; return; }
    switch (passo) {
    case 0: if (am.achadas() >= Ambientes::CASAS || t > 50.f) { ok(am.achadas() >= Ambientes::CASAS, "cinco portas no mapa"); if (am.achadas() < Ambientes::CASAS) { fim = true; break; } dinheiro = 2500; vai(); } else pl.teleport(JPH::RVec3(am.ancoraX(), m.height(am.ancoraX(), am.ancoraZ()) + 0.3f, am.ancoraZ())); break;
    case 1: { const auto &p = po.p[std::size_t(1 + casa)]; if (t < 2.f * dt) { pl.teleport(JPH::RVec3(p.x + std::sin(p.yaw) * 1.4f, m.height(p.x, p.z) + 0.3f, p.z + std::cos(p.yaw) * 1.4f)); pl.heading = p.yaw + PI; } if (t > 1.2f && m.pending() == 0) { char n[24]; std::snprintf(n, sizeof n, "porta%d", casa + 1); fotoDe(n); vai(); } break; }
    case 2: E(0.2f); if (casa == Ambientes::A_VENDA && pn.aberto() && t > 0.6f) { fotoDe("venda"); escolha = 1; } if (s.aberta > 0.8f && !viu) { viu = true; char n[24]; std::snprintf(n, sizeof n, "aberta%d", casa + 1); fotoDe(n); } if (s.aberta > 0.85f && anda(0, 1.5f)) { char n[24]; std::snprintf(n, sizeof n, "dentro%d", casa + 1); fotoDe(n); entrou += s.ativa() && s.tipo() == Planta::CASA1 + casa; viu = false; vai(); } break;
    case 3: if (casa == Ambientes::A_VENDA) { ok(am.comprada && std::fabs(dinheiro - 700.f) < 1, "comprou a casa"); passo = 10; t = 0; break; } if (casa == 0) { passo = 6; t = 0; break; } passo = 4; t = 0; break;
    case 4: poe(1.4f); if (t > 0.4f) vai(); break;
    case 5: if (anda(0, -1.6f)) { ok(!s.ativa() && !telaPreta, "sai andando, sem tela preta"); saiu += std::fabs(pl.position().y - m.height(pl.position().x, pl.position().z)) < 1.5f; if (casa == 0) ok(w.level >= 1, "morador assustado chamou a polícia"); w.level = 0; if (++casa >= Ambientes::CASAS) { ok(entrou == 5 && saiu == 5, "entrar e sair das cinco casas"); passo = 20; t = 0; feito = false; break; } passo = 1; t = 0; feito = false; } break;
    case 6: leva(AcaoSala::GELADEIRA, fx, fz); if (t > 2.6f) { fotoDe("morador"); vai(); } break;                                      // 6..9: casa 1, esperando a ligação
    case 7: if (s.susto >= 3) { ok(true, "morador liga para a polícia"); passo = 4; t = 0; feito = false; } break;
    case 10: if (t < 2.f * dt) { leva(AcaoSala::SENTAR, fx, fz); } E(0.5f); if (t > 1.f) { ok(am.sentado(), "sentar no sofá"); passo = 11; t = 0; feito = false; } break;
    case 11: { E(0.1f); if (t > 1.4f) { canais += am.tv.ligada && am.tv.canal == canal; char n[24]; std::snprintf(n, sizeof n, "canal%d", canal + 1); fotoDe(n); if (++canal >= Tv::CANAIS) vai(); else { t = 0; feito = false; } } break; }
    case 12: E(0.1f); if (t > 0.5f) { ok(canais == 4 && !am.tv.ligada, "TV liga, passa quatro canais e desliga"); passo = 13; t = 0; } break;
    case 13: in.fwd = 1; if (t > 0.6f) { ok(!am.sentado(), "levantar do sofá"); vida = 40; feito = false; vai(); } break;
    case 14: if (t < 2.f * dt) leva(AcaoSala::GELADEIRA, fx, fz); E(0.4f); if (t > 0.8f) { ok(vida > 70, "geladeira recupera vida"); fotoDe("cozinha"); vai(); } break;
    case 15: if (t < 2.f * dt) { leva(AcaoSala::CAMA, fx, fz); hora = 22; dia0 = dia; } E(0.4f); if (pn.aberto() && t > 0.9f) { fotoDe("cama"); escolha = 1; vai(); } break;
    case 16: if (t > 0.5f && !tz.ativa()) { ok(dia == dia0 + 1 && std::fabs(hora - 7.f) < 0.3f && vida >= 99, "dormir: outro dia, 7h, vida cheia, salvo"); passo = 4; t = 0; feito = false; } break;
    // 20 em diante: o apartamento do Centro e a garagem
    case 20: { const auto &p = po.p[std::size_t(Ambientes::vaga(Ambientes::CENTRO))]; if (p.ok) { ok(true, "apartamento: porta no Centro"); vai(); } else if (t > 50.f) { ok(false, "apartamento: porta no Centro"); fim = true; } else if (am.centro.tem) pl.teleport(JPH::RVec3(am.centro.x, m.height(am.centro.x, am.centro.z) + 0.3f, am.centro.z)); break; }
    case 21: { const auto &p = po.p[std::size_t(Ambientes::vaga(Ambientes::CENTRO))]; if (t < 2.f * dt) { pl.teleport(JPH::RVec3(p.x + std::sin(p.yaw) * 1.4f, m.height(p.x, p.z) + 0.3f, p.z + std::cos(p.yaw) * 1.4f)); pl.heading = p.yaw + PI; dinheiro = 5000; } if (t > 1.2f && m.pending() == 0) { fotoDe("centro-porta"); vai(); } break; }
    case 22: E(0.2f); if (t > 0.8f) { ok(pn.aberto() && !am.centro.livre, "apartamento: fechado antes da missão"); fotoDe("centro-fechado"); vai(); } break;
    case 23: if (t < 2.f * dt) escolha = 1; if (t > 0.5f && !liberaCentro) { ok(!s.ativa() && !am.centro.comprado && dinheiro > 4999.f, "apartamento: não vende antes da missão"); pn.fechar(); liberaCentro = true; } if (am.centro.livre && t > 1.2f) vai(); break;
    case 24: E(0.2f); if (pn.aberto() && t > 0.6f && !am.centro.comprado) escolha = 1; if (s.aberta > 0.85f && anda(0, 1.5f)) { ok(am.centro.comprado && std::fabs(dinheiro - (5000.f - am.ajuste.precoCentro)) < 1 && s.tipo() == Planta::CASA6, "apartamento: comprou e entrou"); fotoDe("centro-dentro"); vai(); } break;
    case 25: if (t < 2.f * dt) leva(AcaoSala::CAMA, fx, fz); E(0.4f); if (t > 0.9f) { ok(pn.aberto() && pn.dono == Ambientes::P_CAMA, "apartamento: a cama é do jogador"); pn.fechar(); vai(); } break;
    case 26: if (t < 2.f * dt) poe(1.4f); if (s.ativa() || t < 0.2f) { anda(0, -0.9f); } else if (t > 0.5f && s.aberta > 0.5f) { const Vector3 q = s.vao.f.p(0, -9.f, 0); pl.teleport(JPH::RVec3(q.x, m.height(q.x, q.z) + 0.4f, q.z)); fechou = true; } else if (fechou && s.aberta < 0.1f) { const auto &p = po.p[std::size_t(Ambientes::vaga(Ambientes::CENTRO))]; pl.teleport(JPH::RVec3(p.x + std::sin(p.yaw), m.height(p.x, p.z) + 0.3f, p.z + std::cos(p.yaw))); ok(!s.ativa() && !p.livre, "a porta fecha quando ele vai embora"); ok(longeDe(5) > 90.f, "garagem: o SUV está longe"); vai(); } break;
    case 27: E(0.2f); if (pn.aberto() && pn.dono == Ambientes::P_ENTRADA && t > 0.6f) { escolha = 2; vai(); } break;
    case 28: if (t > 0.5f) { ok(pn.aberto() && pn.dono == Ambientes::P_GARAGEM, "garagem: lista de veículos"); fotoDe("garagem"); vai(); } break;
    case 29: if (t > 0.3f) { escolha = 6; vai(); } break;
    case 30: if (t > 1.5f) { ok(longeDe(5) < 40.f && !pn.aberto(), "garagem: o SUV veio para a porta"); fotoDe("garagem-suv"); vai(); } break;
    case 31: E(0.2f); if (pn.aberto() && t > 0.6f) { escolha = 1; } if (s.aberta > 0.85f && anda(0, 1.5f)) { ok(!telaPreta, "nenhuma tela preta nas portas"); ok(s.tipo() == Planta::CASA6, "apartamento: entrar de novo"); fim = true; } break;
    }
  }
  bool aquece() const { return (passo == 11 && t > 0.6f) || (passo == 6 && t > 1.9f) || (passo == 14 && t > 0.3f) || (passo == 25 && t < 0.2f); } // a TV e as poses precisam de alguns quadros desenhados
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  int passo = 0, falhas = 0, casa = 0, entrou = 0, saiu = 0, canal = 0, canais = 0, dia0 = 0; float t = 0; bool feito = false, viu = false, fechou = false, telaPreta = false;
};
