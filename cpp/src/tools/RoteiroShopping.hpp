#pragma once
#include "core/Entrada.hpp"
#include "game/CentroCompras.hpp"
#include "map/Streamer.hpp"
#include "raymath.h"
#include <cmath>
#include <cstdio>
#include <cstring>
/**
 * TESTE DO SHOPPING (ATJ_TESTE_SHOPPING=entra | compra | guardas, com --teste-mapa): o jogador anda de verdade, pela porta da rua, escada rolante,
 * elevador, balcão e mesa; os guardas avisam, põem para fora e a porta fica fechada. Fotos: shopping-*.png.
 */
struct RoteiroShopping {
  bool ligado = false, fim = false, pronta = false; int escolha = 0; char foto[40] = ""; const char *qual = "";
  void comecar(const char *q) { ligado = q != nullptr; qual = q ? q : ""; }
  void quadro(float dt, float simT, FrameInput &in, Vivo &v, CentroCompras &c, const Streamer &m, int estrelas) {
    if (simT < 3.f || fim) return; t += dt; total += dt; tela = tela || (v.trans.ativa() && !esperaTela);
    if (!v.trans.ativa()) esperaTela = false;
    Player &pl = v.player; const auto &l = c.lugar[1]; const Vector3 p = pl.position(); using namespace PlantaShopping;
    if (passo == 0) { if (l.ok && m.pending() == 0) { rua(v, l); vai(); } else if (t > 60.f) { ok(false, "o shopping abriu no mapa"); fim = true; } return; }
    if (t > 60.f) { const auto q = c.local(1, p); ok(false, "passo sem resposta"); std::printf("  parou no passo %d em u %.1f v %.1f y %.1f, andar %d\n", passo, double(q.u), double(q.v), double(q.y), c.andar); fim = true; return; }
    const auto E = [&](float quando) { if (!feito && t > quando) { feito = true; in.pressE = true; } };
    const auto anda = [&](float u, float w, float perto = 0.5f) { const auto q = c.local(1, p); const float d = std::hypot(u - q.u, w - q.v); if (d < perto) return true; v.camYaw = l.f.yaw(u - q.u, w - q.v) + PI; in.fwd = 1; return false; };
    const auto leva = [&](float u, float w, int andar) { const Vector3 q = l.f.p(u, w, l.y + SOBE * float(andar) + 0.1f); pl.teleport(JPH::RVec3(q.x, q.y, q.z)); pl.speed = 0; };
    const auto ate = [&](int id, int andar) { for (const Planta::Acao &a : c.gente.de().acoes) if (a.id == id && std::fabs(a.y - l.y - SOBE * float(andar)) < 1.f) { pl.teleport(JPH::RVec3(a.x, a.y + 0.1f, a.z)); pl.speed = 0; return true; } return false; };
    const auto loja = [&](const char *n, int &num) { const auto &ce = c.dados.centro[1]; for (int a = 0; a < int(ce.andares.size()); ++a) for (const auto &j : ce.andares[std::size_t(a)].lojas) if (j.nome == n) { num = numero(a, j.vaga); return a; } num = -1; return 0; };
    if (!std::strcmp(qual, "entra")) switch (passo) {
      case 1: if (t > 1.5f) { fotoDe("porta"); vai(); } break;
      case 2: if (anda(0, 2)) { ok(c.dentro && !tela, "entra andando pela porta, sem tela preta"); vai(); } break;
      case 3: if (anda(0, 7.5f)) { fotoDe("saguao"); vai(); } break;
      case 4: if (anda(U0 - 1.8f, 9)) vai(); break;
      case 5: if (anda(U0 - 1.6f, V[0], 0.25f)) { fotoDe("escada"); vai(); } break;
      case 6: if (t > 1.2f && t < 2.2f) { const auto q = c.local(1, p); if (!feito) { feito = true; u0 = q.u; y0 = q.y; } } else if (feito && t > 3.5f && !medido) { medido = true; const auto q = c.local(1, p); ok(q.u > u0 + 0.7f && q.y > y0 + 0.4f, "parado no degrau, a escada rolante sobe"); } if (feito && !medido) break; // parado: só a escada leva
        if (anda(-1.0f, V[0], 0.4f)) { ok(c.andar == 1 && std::fabs(c.local(1, p).y - SOBE) < 0.4f, "escada rolante: chegou ao Piso 2"); fotoDe("piso2"); vai(); } break;
      case 7: if (anda(-1.0f, V[1], 0.3f)) vai(); break;
      case 8: if (anda(U0 - 1.6f, V[1], 0.4f)) { ok(c.andar == 0 && std::fabs(c.local(1, p).y) < 0.4f, "a outra faixa desce ao Piso 1"); vai(); } break;
      case 9: case 11: if (t < 2 * dt) ate(AcaoSala::ELEVADOR, passo == 9 ? 0 : 1); if (t > 0.5f && !feito) { esperaTela = true; E(0.5f); } if (t > 2.f) { ok(c.andar == (passo == 9 ? 1 : 0) && c.dentro, passo == 9 ? "elevador sobe" : "elevador desce"); vai(); } break;
      case 10: if (t > 20.f) { int n = 0, sobe = 0; for (int i = 0; i < Salas::N; ++i) if (const auto k = std::size_t(i); c.gente.act[k]) { ++n; sobe += c.gente.y[k] > l.y + 2.f; } ok(n > 25 && sobe > 5 && n - sobe > 5, "gente nos dois andares"); std::printf("  %d pessoas, %d no Piso 2\n", n, sobe); fotoDe("praca"); vai(); } break;
      case 12: if (t < 2 * dt) leva(0, 6, 0); if (t > 0.3f && anda(0, 1.5f)) vai(); break;
      case 13: if (anda(0, -RECUO - 6.f, 1.f)) { ok(!c.dentro && !tela && std::fabs(p.y - m.height(p.x, p.z)) < 1.f, "sai andando para a rua"); fotoDe("rua"); vai(); } break;
      case 14: v.hora = 23.5f; if (t > 3.f) { ok(c.portaFechada(1), "de noite a grade fecha"); vai(); } break;
      case 15: anda(0, 2); if (t > 7.f) { ok(!c.dentro, "fechado: ninguém passa"); fotoDe("fechado"); fim = true; } break;
    } else if (!std::strcmp(qual, "compra")) switch (passo) {
      case 1: if (t < 2 * dt) leva(0, 5, 0); if (t > 2.f) { v.dinheiro = 500; v.vida = 40; alvo = loja(rodada ? "Reizinho do Burgão" : "Zé Donaldo", num); ok(num >= 0 && ate(AcaoSala::BALCAO + num, alvo), rodada ? "balcão do Reizinho" : "balcão do Zé Donaldo"); vai(); } break;
      case 2: E(1.f); if (t > 1.4f) { ok(v.painel.aberto() && v.painel.dono == CentroCompras::P_BALCAO, "o balcão abre o cardápio"); fotoDe(rodada ? "reizinho" : "ze"); escolha = 1; antes = v.dinheiro; vai(); } break;
      case 3: if (t > 0.5f) { ok(v.dinheiro < antes && c.pedido == CentroCompras::FAZENDO, "paga e recebe a senha"); std::printf("  pagou R$ %.0f, senha '%s'\n", double(antes - v.dinheiro), senha); vai(); } break;
      case 4: if (c.pedido == CentroCompras::PRONTO) { ok(true, "a senha é chamada"); vai(); } break;
      case 5: E(0.4f); if (t > 1.f) { ok(c.pedido == CentroCompras::BANDEJA, "pega a bandeja"); fotoDe("bandeja"); vai(); } break;
      case 6: { if (t < 2 * dt) ate(AcaoSala::SENTAR, alvo); E(0.5f); if (t > 1.2f) { ok(c.sentado, "senta à mesa"); vai(); } break; }
      case 7: v.camYaw = pl.heading + 0.7f; if (t > 1.5f && !medido) { medido = true; fotoDe("comendo"); } if (c.pedido == CentroCompras::SEM) { ok(v.vida > 55.f, "come e recupera vida"); if (rodada) ok(c.coroa, "ganha a coroa de papel"); vai(); } break;
      case 8: if (rodada && t < 1.f) { v.camYaw = pl.heading + 0.5f; if (t > 0.8f && !medido) { medido = true; fotoDe("coroa"); } break; } in.fwd = 1; if (t > 1.6f) { ok(!c.sentado, "levanta andando"); if (!rodada++) { passo = 1; t = 0; feito = medido = false; } else vai(); } break;
      case 9: if (t < 2 * dt) { alvo = loja("Cacau Xô", num); ate(AcaoSala::BALCAO + num, alvo); } E(0.6f); if (t > 1.f) { ok(v.painel.aberto(), "loja de presente abre"); escolha = 1; vai(); } break;
      case 10: if (t > 0.6f) { v.painel.fechar(); ok(c.presentes > 0, "comprou um presente"); std::printf("  %d vendas\n", c.vendas); vai(); } break;
      case 11: { const std::string s = c.salvo(); CentroCompras &outra = c; const int pr = c.presentes; outra.abrir(s); ok(!s.empty() && c.presentes == pr && c.coroa, "o jogo salvo guarda presente e coroa"); fim = true; break; }
    } else switch (passo) { // guardas
      case 1: if (anda(0, 6)) vai(); break;
      case 2: { const float u = int(t / 2.5f) % 2 ? 8.f : -8.f; anda(u, 9, 0.2f); in.run = true; if (c.nivel >= 1) { ok(estrelas == 0, "correr: o guarda avisa, sem polícia"); std::printf("  aviso aos %.1f s\n", double(t)); fotoDe("aviso"); vai(); } break; }
      case 3: if (t > 1.f && !feito) { for (int i = 0; i < Salas::N; ++i) if (const auto k = std::size_t(i); c.gente.act[k] && c.gente.papel[k] == Papel::VITRINE && c.gente.estado[k] == Salas::FICA && c.gente.y[k] < l.y + 1.f) { pl.teleport(JPH::RVec3(c.gente.x[k] + 0.8f, c.gente.y[k] + 0.1f, c.gente.z[k])); feito = true; break; } t = 1.f; } else if (feito && t > 1.4f) { in.empurrar = true; if (c.nivel >= 3 || t > 3.f) { ok(c.nivel >= 3, "empurrar alguém: expulso"); vai(); } } break;
      case 4: esperaTela = true; if (t > CentroCompras::PRAZO + 3.f) { ok(!c.dentro && estrelas >= 1, "posto para fora e a polícia é chamada"); vai(); } break;
      case 5: if (t < 2 * dt) rua(v, l); anda(0, 2); if (t > 7.f) { ok(!c.dentro && c.portaFechada(1), "expulso: a grade não deixa voltar"); fotoDe("expulso"); vai(); } break;
      case 6: { const std::string s = c.salvo(); c.expulsoAte = {}; c.abrir(s); ok(c.expulsoAte[1] > v.relogio(), "a expulsão fica no jogo salvo"); c.expulsoAte = {}; vai(); break; }
      case 7: if (t > 2.f) { ok(estrelas < 2 ? !c.portaFechada(1) : c.portaFechada(1), "passado o prazo, a porta abre (com duas estrelas, não)"); fim = true; } break;
    }
  }
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  int passo = 0, falhas = 0, num = -1, alvo = 0, rodada = 0; float t = 0, total = 0, u0 = 0, y0 = 0, antes = 0; bool feito = false, medido = false, tela = false, esperaTela = false;
  void vai() { ++passo; t = 0; feito = medido = false; }
  void ok(bool c, const char *n) { std::printf("shopping: %-52s %s\n", n, c ? "ok" : "FALHOU"); std::fflush(stdout); falhas += !c; }
  void fotoDe(const char *n) { std::snprintf(foto, sizeof foto, "shopping-%s.png", n); pronta = true; }
  static void rua(Vivo &v, const CentroCompras::Lugar &l) { const Vector3 q = l.f.p(0, -PlantaShopping::RECUO - 6.f, l.y + 0.5f); v.player.teleport(JPH::RVec3(q.x, q.y, q.z)); v.player.speed = 0; v.player.heading = l.f.yaw(0, 1); v.camYaw = v.player.heading + PI; }
};
