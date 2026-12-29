#pragma once
#include "ai/RoadGraph.hpp"
#include "core/Entrada.hpp"
#include "game/Ambientes.hpp"
#include "map/Streamer.hpp"
#include "ui/Celular.hpp"
#include <cmath>
#include <cstdio>
/**
 * TESTE DAS CASAS ANUNCIADAS (ATJ_IMOVEIS=1 com --teste-mapa): as ruas são achadas no mapa, o celular lista, a porta fica na rua do anúncio, e dá para
 * visitar, alugar, renovar e comprar pelo preço do anúncio, entrando andando. Também o vencimento e o que vai para o jogo salvo. Fotos: imovel-*.png.
 */
struct RoteiroImoveis {
  bool ligado = false, fim = false, pronta = false; int escolha = 0; char foto[32] = "";
  void quadro(float dt, float simT, FrameInput &in, float &camYaw, float &dinheiro, int &dia, Player &pl, Imoveis &im, const Ambientes &am, const Salas &s, const Painel &pn, Celular &c, const Transicao &tz, const Portas &po, Streamer &m) {
    if (simT < 3.f || fim) return;
    t += dt; const auto vai = [&] { ++passo; t = 0; feito = false; }; const auto fotoDe = [&](const char *n) { std::snprintf(foto, sizeof foto, "imovel-%s.png", n); pronta = true; };
    const auto ok = [&](bool v, const char *n) { std::printf("imoveis: %-54s %s\n", n, v ? "ok" : "FALHOU"); std::fflush(stdout); falhas += !v; };
    const auto anda = [&](float u, float v) { const Vector3 a = pl.position(); const float dx = u - s.vao.u(a), dv = v - s.vao.v(a); if (std::hypot(dx, dv) < 0.35f) return true; camYaw = s.vao.f.yaw(dx, dv) + PI; in.fwd = 0.6f; return false; };
    const auto &p = po.p[Imoveis::VAGA];
    const auto naPorta = [&] { pl.teleport(JPH::RVec3(p.x + std::sin(p.yaw) * 1.4f, m.height(p.x, p.z) + 0.3f, p.z + std::cos(p.yaw) * 1.4f)); pl.heading = p.yaw + PI; camYaw = p.yaw; };
    const auto longe = [&] { const Vector3 q = s.montada() ? s.vao.f.p(0, -9.f, 0) : Vector3{p.x + std::sin(p.yaw) * 9.f, 0, p.z + std::cos(p.yaw) * 9.f}; pl.teleport(JPH::RVec3(q.x, m.height(q.x, q.z) + 0.4f, q.z)); }; // a porta só bate com o jogador a mais de 7 m
    const auto E = [&](float quando) { if (!feito && t > quando) { feito = true; in.pressE = true; } };
    if (passo > 3) telaPreta = telaPreta || tz.ativa();
    if (t > 90.f) { ok(false, "passo sem resposta"); std::printf("  parou no passo %d, casa %d\n", passo, casa); fim = true; return; }
    switch (passo) {
    case 0: { int n = 0; for (const auto &q : im.lista) n += q.ponto; if (n == int(im.lista.size()) || t > 45.f) { std::printf("imoveis: %d de %d ruas achadas no mapa\n", n, int(im.lista.size())); for (const auto &q : im.lista) if (!q.ponto) std::printf("  sem ponto: %s\n", q.rua.c_str()); ok(n * 4 >= int(im.lista.size()) * 3, "ruas dos anúncios achadas no mapa"); if (!n) { fim = true; break; } vai(); } break; }
    case 1: if (!c.aberto && t < 0.5f) c.abrir(Celular::IMOVEIS); if (t > 1.f && !feito) { feito = true; ok(c.tem(Celular::GPS_CASA), "celular lista as casas anunciadas"); fotoDe("celular"); } if (feito && !pronta && t > 1.5f) { c.aberto = false; vai(); } break;
    case 2: // três ruas, uma por vez: a porta tem de aparecer em cada uma
      if (t <= dt) { while (casa < int(im.lista.size()) && !(im.lista[std::size_t(casa)].ponto && im.lista[std::size_t(casa)].aluguel > 0 && im.lista[std::size_t(casa)].venda > 0)) ++casa; if (casa >= int(im.lista.size())) { ok(false, "três casas visitadas"); fim = true; break; } }
      if (const auto &q = im.lista[std::size_t(casa)]; !(im.perto == casa && p.ok)) { if (int(t) != int(t - dt) || t <= dt) pl.teleport(JPH::RVec3(q.x, m.height(q.x, q.z) + 0.6f, q.z)); if (t > 60.f) { std::printf("  sem porta: %s\n", q.rua.c_str()); ok(false, "porta na rua do anúncio"); ++casa; t = 0; } }
      else { std::printf("imoveis: porta em %s\n", q.rua.c_str()); vai(); } break;
    case 3: if (t < 2.f * dt) naPorta(); if (t > 1.5f && m.pending() == 0 && !feito) { feito = true; const char *r = m.nomeRua(p.x + std::sin(p.yaw) * 1.5f, p.z + std::cos(p.yaw) * 1.5f); char a[96] = ""; if (r) Guia::chaveRua(r, a, sizeof a); ok(im.lista[std::size_t(casa)].norma == a, "a rua da porta é a do anúncio"); std::snprintf(nome, sizeof nome, "rua%d", vistas + 1); fotoDe(nome); }
      if (feito && !pronta) { if (++vistas < 3) { ++casa; passo = 2; t = 0; feito = false; } else vai(); } break;
    case 4: dinheiro = 100; E(0.3f); if (pn.aberto() && t > 0.8f && !escolheu) { escolheu = true; fotoDe("anuncio"); } else if (escolheu && !pronta) { escolheu = false; escolha = 1; vai(); } break; // sem dinheiro: não aluga
    case 5: if (t > 0.4f) { ok(!im.meu(casa) && dinheiro == 100, "sem dinheiro não aluga"); vai(); } break;
    case 6: { const auto &q = im.lista[std::size_t(casa)]; if (t < 2.f * dt) { naPorta(); dinheiro = q.aluguel * 2.f + q.venda + 50.f; } E(0.4f); if (feito && pn.aberto() && t > 0.7f && !escolheu) { escolheu = true; escolha = 1; } if (escolheu && !pn.aberto() && im.meu(casa)) { ok(std::fabs(dinheiro - (q.aluguel + q.venda + 50.f)) < 1.f && q.ate == dia + im.diasAluguel, "aluga pelo preço do anúncio, 30 dias"); vai(); } break; }
    case 7: if (s.aberta > 0.85f && anda(0, 1.6f)) { ok(s.ativa() && s.tipo() == Planta::CASA7 && s.noLugar(), "entra andando na casa alugada"); vai(); } break;
    case 8: if (t < 2.f * dt) { const Vector3 q = s.vao.f.p(0, 2.2f, 0); pl.teleport(JPH::RVec3(q.x, s.de().entrada.y, q.z)); pl.heading = s.vao.f.yaw(0, 1); camYaw = pl.heading + PI; } if (t > 1.f && !feito) { feito = true; ok(am.minha(s.tipo()), "a casa alugada é do jogador"); fotoDe("dentro"); } if (feito && !pronta) vai(); break;
    case 9: if (t < 2.f * dt) { const Vector3 q = s.vao.f.p(0, 1.4f, 0); pl.teleport(JPH::RVec3(q.x, s.de().entrada.y, q.z)); } if (t > 0.4f && anda(0, -1.6f)) { ok(!s.ativa() && !telaPreta, "sai andando, sem tela preta"); vai(); } break;
    case 10: { const auto &q = im.lista[std::size_t(casa)]; if (t < 2.f * dt) { longe(); escolheu = false; } if (t > 1.5f && t - dt <= 1.5f) naPorta(); E(2.5f); if (feito && pn.aberto() && t > 3.f && !escolheu) { escolheu = true; fotoDe("minha"); } else if (escolheu && !pronta) { escolha = 3; ate0 = q.ate; vai(); } break; }
    case 11: { const auto &q = im.lista[std::size_t(casa)]; if (t > 0.5f) { ok(q.ate == ate0 + im.diasAluguel && std::fabs(dinheiro - (q.venda + 50.f)) < 1.f, "paga mais 30 dias"); const std::string sv = im.salvo(); Imoveis::Imovel g = q; im.lista[std::size_t(casa)].ate = 0; im.abrir(sv); ok(q.ate == g.ate && !q.comprado, "aluguel volta do jogo salvo"); dia = q.ate; vai(); } break; }
    case 12: if (t > 1.6f) { ok(!im.meu(casa) && im.lista[std::size_t(casa)].ate == 0 && c.naoLidas > 0, "aluguel vence e o celular avisa"); vai(); } break;
    case 13: { const auto &q = im.lista[std::size_t(casa)]; if (t < 2.f * dt) { longe(); escolheu = false; } if (t > 1.5f && t - dt <= 1.5f) naPorta(); E(2.5f); if (feito && pn.aberto() && t > 3.f && !escolheu) { escolheu = true; escolha = 2; } if (escolheu && t > 3.8f) { ok(q.comprado && std::fabs(dinheiro - 50.f) < 1.f, "compra pelo preço do anúncio"); const std::string sv = im.salvo(); im.lista[std::size_t(casa)].comprado = false; im.abrir(sv); ok(q.comprado, "casa comprada volta do jogo salvo"); fim = true; } break; }
    }
  }
  bool aquece() const { return passo == 1 || passo == 3 || passo == 8; }
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  int passo = 0, falhas = 0, casa = 0, vistas = 0, ate0 = 0; float t = 0; bool feito = false, escolheu = false, telaPreta = false; char nome[12] = "";
};
