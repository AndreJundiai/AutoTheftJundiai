#pragma once
#include "core/Entrada.hpp"
#include "game/Aeroporto.hpp"
#include "game/PlacesIndex.hpp"
#include "viagem/TravelManager.hpp"
#include <cmath>
#include <cstdio>
/**
 * TESTE DA VIAGEM INTEIRA (ATJ_PASSAGEM_TESTE=<id> com --teste-mapa): em Jundiaí vai ao aeroporto, compra a passagem no balcão, passa no raio-X, embarca, a cidade é
 * criada no voo, desembarca, entra no terminal de lá, volta de graça e compra a segunda viagem, já paga. Fotos: passagem-*.png.
 */
struct RoteiroPassagem {
  struct Olha { bool missoes; int carrosPerto; bool naCidade; }; // o que só o jogo sabe
  bool ligado = false, fim = false, pronta = false; int escolha = 0; char foto[48] = "";
  void quadro(float dt, float simT, FrameInput &in, float &camYaw, float &dinheiro, Player &pl, Salas &s, Painel &pn, Transicao &tz, const Portas &po, Aeroporto &a, TravelManager &tm, ListaCidades &lista, const PlacesIndex &idx, Wanted &w, Streamer &m, const Olha &o, Vivo &v) {
    if (simT < 3.f || fim) return; t += dt; total += dt; w.level = 0;
    const auto ok = [&](bool q, const char *n) { std::printf("passagem: %-60s %s\n", n, q ? "ok" : "FALHOU"); std::fflush(stdout); falhas += !q; }; const auto vai = [&](int n) { passo = n; t = 0; feito = false; };
    const auto fotoDe = [&](const char *n) { std::snprintf(foto, sizeof foto, "passagem-%s.png", n); pronta = true; }; const bool inicio = t < 2.f * dt;
    const auto leva = [&](int acao, int qual = 0) { for (const Planta::Acao &q : s.de().acoes) if (q.id == acao && qual-- == 0) { pl.teleport(JPH::RVec3(q.x, s.de().entrada.y, q.z)); return; } }; const auto E = [&](float q) { if (!feito && t > q) { feito = true; in.pressE = true; } };
    if (pronta) return; if (t > 170.f) { ok(false, "passo sem resposta"); std::printf("  parou no passo %d (volta %d, blocos %d, voando %d, transicao %d)\n", passo, volta, m.pending(), tm.voando(), int(tz.fase)); fim = true; return; }
    const Portas::Porta &p = po.p[Aeroporto::PORTA]; float x, z;
    switch (passo) {
    case 0: if (idx.aeroporto(x, z)) { ok(true, volta ? "o aeroporto desta cidade esta no mapa" : "o aeroporto esta no mapa sem ter passado la"); ax = x; az = z; vai(1); } break;
    case 1: if (!p.ok) { if (int(t * 2) != int((t - dt) * 2)) pl.teleport(JPH::RVec3(ax, m.height(ax, az) + 0.4f, az)); } else { ok(std::hypot(p.x - ax, p.z - az) < 200.f, "a porta do terminal fica onde o mapa mostra"); vai(2); } break;
    case 2: if (inicio || (m.pending() > 0 && t < 40.f && !s.ativa())) { pl.teleport(JPH::RVec3(p.x + std::sin(p.yaw) * 1.2f, m.height(p.x, p.z) + 0.4f, p.z + std::cos(p.yaw) * 1.2f)); if (t > 1.f && m.pending() > 0) t = 1.f; } if (t > 3.f && !viu) { viu = true; if (!volta) fotoDe("mapa"); } if (t > 3.5f && s.montada()) { const Vector3 q = pl.position(); const float du = -s.vao.u(q), dv = 2.4f - s.vao.v(q); if (std::hypot(du, dv) > 0.4f) { camYaw = s.vao.f.yaw(du, dv) + PI; in.fwd = 1; break; } } // entra andando pela porta
      if (t > 3.5f && s.ativa() && s.tipo() == Planta::TERMINAL && !tz.ativa()) { viu = false; vai(3); } break;
    case 3: if (inicio) { leva(AcaoSala::CHECKIN, 1); antes = dinheiro; } E(0.4f);
      if (t > 1.f && !viu) { viu = true; ok(pn.aberto() && pn.dono == Aeroporto::P_PASSAGEM, "balcao de passagens"); fotoDe(volta ? "balcao-la" : "balcao"); if (volta) { escolha = 91; vai(5); } else { escolha = 90; vai(4); } } break;
    case 4: if (t > 0.5f && !feito) { feito = true; ok(lista.aberta, "o balcao abre a lista de cidades"); fotoDe("lista"); return; } if (t > 1.f && lista.aberta) { lista.fechar(); a.confirmar(destino = tm.acharId(id), v); fotoDe("confirmar"); return; } if (t > 1.5f && pn.dono == Aeroporto::P_VIAGEM) { escolha = 1; vai(5); } break;
    case 5: if (t > 0.6f) { viu = false; ok(a.temPassagem() && std::fabs(dinheiro - antes) < 0.01f, "passagem no bolso; nada foi cobrado ainda"); vai(6); } break;
    case 6: if (inicio) leva(AcaoSala::RAIOX); E(0.4f); if (t > 1.5f) { ok(a.revistado, "raio-X com passagem"); vai(7); } break;
    case 7: if (inicio) leva(AcaoSala::PORTAO); E(0.4f); if (a.voo.ativo && !tz.ativa()) { t0 = total; ok(segunda ? antes - dinheiro > 50.f : std::fabs(dinheiro - antes) < 0.01f, segunda ? "a segunda viagem e cobrada no portao" : volta ? "a volta e gratis" : "a primeira ida e gratis"); vai(8); } break;
    case 8: if (t > 6.f && !viu) { viu = true; fotoDe(volta ? "voo-volta" : "voo"); return; } if (tm.voando() == TravelManager::NENHUMA && !tz.ativa() && !a.voo.ativo) { viu = false; char b[80]; std::snprintf(b, sizeof b, "voo de %.0f s (minimo 15)", double(total - t0)); ok(total - t0 >= 15.f, b); vai(9); } break;
    case 9: { if (t < 5.f || m.pending() > 0) return; const float q = float(pl.position().y) - m.height(float(pl.position().x), float(pl.position().z)); const bool la = tm.aqui() >= 0;
      ok(la == !volta && o.naCidade == la, la ? "desembarcou na outra cidade" : "desembarcou em Jundiai"); ok(std::fabs(q) < 2.f, "em pe no chao"); ok(o.missoes == !la, la ? "a historia espera em Jundiai" : "a historia continua em Jundiai"); if (!idx.aeroporto(x, z)) x = z = 1e6f; ok(std::hypot(float(pl.position().x) - x, float(pl.position().z) - z) < 300.f, "ao lado do aeroporto");
      if (la) ok(o.carrosPerto >= 3, "ha carros para usar perto do terminal"); std::printf("  %d carros do jogador a menos de 150 m\n", o.carrosPerto); fotoDe(la ? "chegada" : "de-volta"); if (segunda) { fim = true; return; } vai(la ? 0 : 10); volta = la; break; }
    case 10: if (!tm.naMemoria()) { ok(true, "a outra cidade saiu da memoria"); segunda = true; dinheiro = 2000; vai(0); } break;
    }
  }
  const char *id = ""; bool aquece() const { return (passo == 2 && t > 2.f) || passo == 3 || passo == 4 || (passo == 8 && t > 4.5f && !viu) || (passo == 9 && t > 3.5f); }
  int resumo() const { std::printf("%s (%.0f s de jogo)\n", !fim || falhas ? "REPROVADO" : "APROVADO", double(total)); return !fim || falhas; }
private:
  float t = 0, total = 0, t0 = 0, antes = 0, ax = 0, az = 0; int passo = 0, falhas = 0, destino = 0; bool feito = false, viu = false, volta = false, segunda = false;
};
