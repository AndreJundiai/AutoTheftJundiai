#pragma once
#include "game/Evolucao.hpp"
#include "ai/Traffic.hpp"
#include "core/Entrada.hpp"
#include "game/CentroCompras.hpp"
#include "game/EnterExit.hpp"
#include "map/Streamer.hpp"
#include "raymath.h"
#include <cmath>
#include <cstdio>
#include <cstring>
/**
 * TESTE DO SHOPPING (ATJ_TESTE_SHOPPING=entra | compra | guardas | estaciona | fura | cinema no Míni; boliche | festa no Míni; atividades no Míni; aqui | andares | garagem | fichas no JundiAQUI; com --teste-mapa): o jogador anda de verdade, pela porta da rua, escada rolante,
 * elevador, balcão e mesa; os guardas avisam, põem para fora e a porta fica fechada. Fotos: shopping-*.png.
 */
struct RoteiroShopping {
  const Treino *treino = nullptr; const Evolucao *evolui = nullptr;
  bool ligado = false, fim = false, pronta = false, celular = false /* faz de conta que o celular está aceso */; int escolha = 0; char foto[40] = ""; const char *qual = "";
  void comecar(const char *q) { ligado = q != nullptr; qual = q ? q : ""; Q = !std::strcmp(qual, "aqui") || !std::strcmp(qual, "andares") || !std::strcmp(qual, "garagem") || !std::strcmp(qual, "fichas") ? 0 : 1; }
  struct Garagem { Vehicle *const *cars; EnterExit &ee; EventBus<> &bus; Traffic &transito; };
  void quadro(float dt, float simT, FrameInput &in, Vivo &v, CentroCompras &c, const Streamer &m, int estrelas, const Garagem &g) {
    if (simT < 3.f || fim) return; t += dt; total += dt; tela = tela || (v.trans.ativa() && !esperaTela);
    if (!v.trans.ativa()) esperaTela = false;
    Player &pl = v.player; const auto &l = c.lugar[Q]; const Vector3 p = pl.position(); using namespace PlantaShopping;
    if (passo == 0) { if (l.ok && m.pending() == 0) { rua(v, l); vai(); } else if (t > 60.f) { ok(false, "o shopping abriu no mapa"); fim = true; } return; }
    if (t > 60.f) { const auto q = c.local(Q, p); ok(false, "passo sem resposta"); std::printf("  parou no passo %d em u %.1f v %.1f y %.1f, andar %d\n", passo, double(q.u), double(q.v), double(q.y), c.andar); if (const Patio *g2 = c.patios[Q].mapa()) { float a, w; const Vector3 k = g.cars[0]->position(v.phys); g2->local(k.x, k.z, a, w); std::printf("  carro em a %.1f w %.1f, %.1f m acima do piso, %.1f m/s\n", double(a), double(w), double(k.y - g2->alto(a, w)), double(g.cars[0]->speed(v.phys))); } fim = true; return; }
    const auto E = [&](float quando) { if (!feito && t > quando) { feito = true; in.pressE = true; } };
    const auto anda = [&](float u, float w, float perto = 0.5f) { const auto q = c.local(Q, p); const float d = std::hypot(u - q.u, w - q.v); if (d < perto) return true; v.camYaw = l.f.yaw(u - q.u, w - q.v) + PI; in.fwd = 1; return false; };
    const auto leva = [&](float u, float w, int andar) { const Vector3 q = l.f.p(u, w, l.y + SOBE * float(andar) + 0.1f); pl.teleport(JPH::RVec3(q.x, q.y, q.z)); pl.speed = 0; };
    const auto ate = [&](int id, int andar) { for (const Planta::Acao &a : c.gente.de().acoes) if (a.id == id && std::fabs(a.y - l.y - SOBE * float(andar)) < 1.f) { pl.teleport(JPH::RVec3(a.x, a.y + 0.1f, a.z)); pl.speed = 0; return true; } return false; };
    const auto loja = [&](const char *n, int &num) { const auto &ce = c.dados.centro[Q]; for (int a = 0; a < int(ce.andares.size()); ++a) for (const auto &j : ce.andares[std::size_t(a)].lojas) if (j.nome == n) { num = numero(a, j.vaga); return a; } num = -1; return 0; };
    if (!std::strcmp(qual, "entra")) switch (passo) {
      case 1: if (t > 1.5f) { fotoDe("porta"); vai(); } break;
      case 2: if (anda(0, 2)) { ok(c.dentro && !tela, "entra andando pela porta, sem tela preta"); vai(); } break;
      case 3: if (anda(0, 7.5f)) { fotoDe("saguao"); vai(); } break;
      case 4: if (anda(U0 - 1.8f, 9)) vai(); break;
      case 5: if (anda(U0 - 1.6f, V[0], 0.25f)) { fotoDe("escada"); vai(); } break;
      case 6: if (t > 1.2f && t < 2.2f) { const auto q = c.local(Q, p); if (!feito) { feito = true; u0 = q.u; y0 = q.y; } } else if (feito && t > 3.5f && !medido) { medido = true; const auto q = c.local(Q, p); ok(q.u > u0 + 0.7f && q.y > y0 + 0.4f, "parado no degrau, a escada rolante sobe"); } if (feito && !medido) break; // parado: só a escada leva
        if (anda(-1.0f, V[0], 0.4f)) { ok(c.andar == 1 && std::fabs(c.local(Q, p).y - SOBE) < 0.4f, "escada rolante: chegou ao Piso 2"); fotoDe("piso2"); vai(); } break;
      case 7: if (anda(-1.0f, V[1], 0.3f)) vai(); break;
      case 8: if (anda(U0 - 1.6f, V[1], 0.4f)) { ok(c.andar == 0 && std::fabs(c.local(Q, p).y) < 0.4f, "a outra faixa desce ao Piso 1"); vai(); } break;
      case 9: case 11: if (t < 2 * dt) ate(AcaoSala::ELEVADOR, passo == 9 ? 0 : 1); if (t > 0.5f && !feito) { esperaTela = true; E(0.5f); } if (t > 2.f) { ok(c.andar == (passo == 9 ? 1 : 0) && c.dentro, passo == 9 ? "elevador sobe" : "elevador desce"); vai(); } break;
      case 10: if (t > 20.f) { int n = 0, sobe = 0; for (int i = 0; i < Salas::N; ++i) if (const auto k = std::size_t(i); c.gente.act[k]) { ++n; sobe += c.gente.y[k] > l.y + 2.f; } ok(n > 25 && sobe > 5 && n - sobe > 5, "gente nos dois andares"); std::printf("  %d pessoas, %d no Piso 2\n", n, sobe); fotoDe("praca"); vai(); } break;
      case 12: if (t < 2 * dt) leva(0, 6, 0); if (t > 0.3f && anda(0, 1.5f)) vai(); break;
      case 13: if (anda(0, -RECUO - 6.f, 1.f)) { ok(!c.dentro && !tela && std::fabs(p.y - m.height(p.x, p.z)) < 1.f, "sai andando para a rua"); fotoDe("rua"); vai(); } break;
      case 14: v.hora = 23.5f; if (t > 3.f) { ok(c.portaFechada(int(Q)), "de noite a grade fecha"); vai(); } break;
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
    } else if (!std::strcmp(qual, "estaciona") || !std::strcmp(qual, "fura")) patio(dt, in, v, c, estrelas, g);
    else if (!std::strcmp(qual, "garagem")) garagem(dt, in, v, c, l, estrelas, g, anda, ate);
    else if (!std::strcmp(qual, "andares")) andares(v, c, l, E, anda, leva);
    else if (!std::strcmp(qual, "atividades")) atividades(dt, in, v, c, l, E, anda, leva, ate, loja);
    else if (!std::strcmp(qual, "aqui")) aqui(in, v, c, l, E, anda, leva, ate, loja);
    else if (!std::strcmp(qual, "boliche")) boliche(in, v, c, E, leva, ate, loja);
    else if (!std::strcmp(qual, "fichas")) brincaFichas(in, v, c, E, leva, ate, loja);
    else if (!std::strcmp(qual, "festa")) epoca(v, c, l, E, leva, ate);
    else if (!std::strcmp(qual, "cinema")) { esperaTela = true; cinema(in, v, c, l, E, anda, leva, ate, loja); }
    else switch (passo) { // guardas
      case 1: if (anda(0, 6)) vai(); break;
      case 2: { const float u = int(t / 2.5f) % 2 ? 8.f : -8.f; anda(u, 9, 0.2f); in.run = true; if (c.nivel >= 1) { ok(estrelas == 0, "correr: o guarda avisa, sem polícia"); std::printf("  aviso aos %.1f s\n", double(t)); fotoDe("aviso"); vai(); } break; }
      case 3: if (t > 1.f && !feito) { for (int i = 0; i < Salas::N; ++i) if (const auto k = std::size_t(i); c.gente.act[k] && c.gente.papel[k] == Papel::VITRINE && c.gente.estado[k] == Salas::FICA && c.gente.y[k] < l.y + 1.f) { pl.teleport(JPH::RVec3(c.gente.x[k] + 0.8f, c.gente.y[k] + 0.1f, c.gente.z[k])); feito = true; break; } t = 1.f; } else if (feito && t > 1.4f) { in.empurrar = true; if (c.nivel >= 3 || t > 3.f) { ok(c.nivel >= 3, "empurrar alguém: expulso"); vai(); } } break;
      case 4: esperaTela = true; if (t > CentroCompras::PRAZO + 3.f) { ok(!c.dentro && estrelas >= 1, "posto para fora e a polícia é chamada"); vai(); } break;
      case 5: if (t < 2 * dt) rua(v, l); anda(0, 2); if (t > 7.f) { ok(!c.dentro && c.portaFechada(int(Q)), "expulso: a grade não deixa voltar"); fotoDe("expulso"); vai(); } break;
      case 6: { const std::string s = c.salvo(); c.expulsoAte = {}; c.abrir(s); ok(c.expulsoAte[Q] > v.relogio(), "a expulsão fica no jogo salvo"); c.expulsoAte = {}; vai(); break; }
      case 7: if (t > 2.f) { ok(estrelas < 2 ? !c.portaFechada(int(Q)) : c.portaFechada(int(Q)), "passado o prazo, a porta abre (com duas estrelas, não)"); fim = true; } break;
    }
  }
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  std::array<float, Evolucao::N> xpAntes{}; int certas = 0;
  /** Cinema: cordão, bilheteria, pipoca, poltrona, filme com pausa e volta, celular aceso e o prêmio do fim. */
  template <class A, class B, class C_, class D, class F> void cinema(FrameInput &in, Vivo &v, CentroCompras &c, const CentroCompras::Lugar &l, A &&E, B &&anda, C_ &&leva, D &&ate, F &&loja) {
    SalaCinema &s = c.cine; Cinema &f = s.projetor; const Vector3 p = v.player.position(); const auto q = c.local(Q, p); namespace K = PlantaShopping::Sala; const bool comeco = visto != passo; visto = passo; constexpr float C7 = K::ASSENTO0 + K::ASSENTO * 6.f;
    const auto cadeira = [&](int r) { const Vector3 w = l.f.p(C7, K::FILA0 + K::PASSO * float(r) - 0.62f, l.y + PlantaShopping::SOBE + K::SOBE_FILA * float(r) + 0.1f); v.player.teleport(JPH::RVec3(w.x, w.y, w.z)); v.player.speed = 0; };
    switch (passo) {
      case 1: if (comeco) { leva(13.f, 23.f, 1); v.hora = 14; v.dinheiro = 200; v.vida = 30; ok(l.planta && l.planta->cinema, "a sala cabe dentro do prédio"); } v.camYaw = l.f.yaw(0.35f, 1) + PI; if (t > 3.f) { fotoDe("cinema-saguao"); vai(); } break;
      case 2: if (!feito) feito = anda(K::PORTA_U, 27.f, 0.3f); else anda(K::PORTA_U, 33.f); if (feito && t > 7.f) { ok(q.v < PlantaShopping::FUNDO, "sem ingresso, o cordão não deixa passar"); fotoDe("cinema-cordao"); vai(); } break;
      case 3: if (comeco) { alvo = loja("Movicomigo", num); ate(AcaoSala::BALCAO + num, alvo); } E(0.8f); if (t > 1.3f) { ok(v.painel.aberto() && v.painel.dono == SalaCinema::P_FILME, "a bilheteria mostra filmes e sessões"); fotoDe("cinema-bilheteria"); antes = v.dinheiro; vai(); } break;
      case 4: if (t > 0.3f && !feito) { feito = true; escolha = 1; } if (t > 0.9f && !medido) { medido = true; ok(v.painel.aberto() && v.painel.dono == SalaCinema::P_LUGAR, "escolhe a poltrona"); escolha = 2; } if (t > 1.5f) { ok(s.bilhete.ativo && std::fabs(antes - v.dinheiro - 18.f) < 0.1f, "paga a matinê: R$ 18"); vai(); } break;
      case 5: if (comeco) { ate(AcaoSala::PIPOCA, 1); antes = v.dinheiro; } E(0.8f); if (t > 1.3f && !medido) { medido = true; escolha = 1; } if (t > 1.8f) { ok(std::fabs(antes - v.dinheiro - 30.f) < 0.1f && v.vida > 40.f, "a pipoca custa R$ 30"); leva(K::PORTA_U, 27.f, 1); vai(); } break;
      case 6: if (anda(K::PORTA_U, 33.f)) { ok(c.dentro && s.naSala() && !tela, "entra na sala andando, no mesmo prédio"); fotoDe("cinema-sala"); vai(); } break;
      case 7: if (anda(K::PORTA_U, K::FILA0 + 2.f * K::PASSO - 0.62f, 0.2f)) { ok(std::fabs(q.y - PlantaShopping::SOBE - 2.f * K::SOBE_FILA) < 0.25f, "sobe os degraus do corredor"); vai(); } break;
      case 8: if (anda(C7, K::FILA0 + 2.f * K::PASSO - 0.62f, 0.3f)) { int n = 0; for (int i = 0; i < Salas::N; ++i) n += c.gente.act[std::size_t(i)] && c.gente.papel[std::size_t(i)] == Papel::PLATEIA; ok(n >= 6, "tem plateia"); vai(); } break;
      case 9: if (comeco) cadeira(0); if (!medido) { E(0.6f); if (t > 1.f) { medido = true; ok(!s.assistindo, "a poltrona dos outros não serve"); cadeira(2); feito = false; } } else E(1.6f); if (t > 2.2f) { ok(s.assistindo && std::fabs(v.hora - 15.5f) < 0.1f, "senta na C7 e a sessão começa"); vai(); } break;
      case 10: if (f.fase == Cinema::TRAILER && t > 8.f && !medido) { medido = true; fotoDe("cinema-trailer"); f.vel = 6; } if (f.fase == Cinema::FILME) { ok(medido, "aviso do celular e trailers antes do filme"); f.vel = 1; vai(); } break;
      case 11: celular = t > 1.f && t < 4.f; if (t > 5.f && !medido) { medido = true; ok(s.relogio() == SalaCinema::RELOGIO, "o relógio do jogo anda a um quarto"); ok(s.reclamacoes > 0, "celular aceso: a plateia reclama"); /* no teste a hora fica parada: confere o fator que o laço usa */ fotoDe("cinema-filme"); f.vel = 30; } if (medido && f.t > 300.f) { f.vel = 1; vai(); } break;
      case 12: if (!medido && t > 1.f && *f.legenda()) { medido = true; fotoDe("cinema-legenda"); t = 1.f; } if (medido) E(2.f); if (feito && t > 2.5f) { ok(v.painel.aberto() && v.painel.dono == SalaCinema::P_OPCOES, "E abre as opções"); escolha = 1; vai(); } break;
      case 13: if (t > 1.f && !medido && *f.legenda()) { medido = true; ok(s.telaCheia, "tela cheia"); fotoDe("cinema-tela-cheia"); t = 1.f; } if (medido) E(2.f); if (feito && t > 2.5f) { escolha = 4; vai(); } break;
      case 14: if (t > 0.6f) { ok(!s.assistindo && !c.sentado && s.bilhete.pos > 295.f, "pausa e levanta"); antes = s.bilhete.pos; const std::string g = c.salvo(); s.bilhete = {}; c.abrir(g); ok(s.bilhete.ativo && std::fabs(s.bilhete.pos - antes) < 0.2f && s.bilhete.lugar == 1, "o filme pausado fica no jogo salvo"); std::printf("  parou em %.1f s\n", double(antes)); vai(); } break;
      case 15: if (comeco) { leva(K::PORTA_U, 27.f, 1); v.hora = 22.7f; } if (t > 2.5f && !medido) { medido = true; ok(c.dentro && !c.portaFechada(int(Q)), "depois das dez, só quem tem ingresso fica"); cadeira(2); } if (medido) E(3.5f); if (t > 4.2f) { ok(s.assistindo && f.fase == Cinema::FILME && std::fabs(f.t - antes) < 3.f, "volta de onde parou"); antes = float(c.presentes); f.vel = 40; vai(); } break;
      case 16: if (!s.assistindo) { ok(v.vida > 99.f && c.presentes == int(antes) + 2 && s.vistos.size() == 1 && !s.bilhete.ativo, "viu até o fim: vida cheia e brinde"); ok(f.cenasVistas >= int(f.filme().cenas.size()) && f.risos > 3, "passou todas as cenas, com risos"); std::printf("  %d cenas, %d falas, %d risos\n", f.cenasVistas, f.falasDitas, f.risos); f.vel = 1; fotoDe("cinema-fim"); vai(); } break;
      case 17: if (t > 1.f) { ok(!c.sentado, "levanta no fim"); fim = true; } break;
    }
  }
  /** JundiAQUI por dentro: os dois pisos, restaurante com bip, perfume, vitrine com alarme e a poltrona VIP. */
  /** Quem está perto do jogador (mesmo andar). */
  static int perto(const CentroCompras &c, const Vector3 &p, float raio, bool soTrabalho) { int n = 0; for (int i = 0; i < Salas::N; ++i) if (const auto k = std::size_t(i); c.gente.act[k] && std::fabs(c.gente.y[k] - p.y) < 2.f && std::hypot(c.gente.x[k] - p.x, c.gente.z[k] - p.z) < raio) n += !soTrabalho || c.gente.papel[k] == Papel::VENDEDOR || c.gente.papel[k] == Papel::GARCOM || c.gente.papel[k] == Papel::ARTISTA; return n; }
  /** JundiAQUI inteiro a pé, da rua ao terraço e à ala nova pela galeria, só andando e pela escada rolante. */
  template <class A, class B, class C_> void andares(Vivo &v, CentroCompras &c, const CentroCompras::Lugar &l, A &&E, B &&anda, C_ &&leva) {
    using namespace PlantaShopping; const Vector3 p = v.player.position(); const auto q = c.local(int(Q), p); const Ala N = ALA[0]; (void)E;
    switch (passo) {
      case 1: v.hora = 15.f; if (t > 1.5f) { fotoDe("a-pe"); vai(); } break;
      case 2: if (anda(0, 7.5f)) { ok(c.dentro && !tela, "entra a pé pela calçada, sem passar pelo estacionamento"); vai(); } break;
      case 3: if (anda(U0 - 1.8f, 9)) vai(); break;
      case 4: if (anda(U0 - 1.6f, V[0], 0.25f)) vai(); break;
      case 5: if (anda(-1.0f, V[0], 0.4f)) { ok(c.andar == 1, "primeira escada: segundo andar"); vai(); } break;
      case 6: if (anda(LANCE[1][0] - 0.8f, V[0], 0.25f)) vai(); break;
      case 7: if (anda(LANCE[1][1] + 1.6f, V[0], 0.4f)) { ok(c.andar == 2 && std::fabs(q.y - 2.f * SOBE) < 0.4f, "segunda escada: terceiro andar"); fotoDe("terceiro"); vai(); } break;
      case 8: if (anda(11.4f, 8.5f)) vai(); break;
      case 9: if (anda(0, 6.5f)) vai(); break;
      case 10: if (anda(0, -2.4f)) { ok(c.dentro && c.andar == 2 && perto(c, p, 14.f, false) > 0, "terraço com vista e gente"); fotoDe("terraco"); vai(); } break;
      case 11: v.camYaw = l.f.yaw(0, -1) + PI; if (t > 1.5f) { fotoDe("vista"); vai(); } break;
      case 12: if (anda(0, 6.5f)) vai(); break;
      case 13: if (anda(11.4f, 9.6f)) vai(); break;
      case 14: if (anda(11.4f, V[1], 0.3f)) vai(); break;
      case 15: if (anda(LANCE[1][0] - 1.4f, V[1], 0.4f)) { ok(c.andar == 1, "a segunda escada também desce"); vai(); } break;
      case 16: if (anda(-1.6f, V[1], 0.3f)) vai(); break;
      case 17: if (anda(U0 - 1.6f, V[1], 0.4f)) { ok(c.andar == 0, "de volta ao térreo"); vai(); } break;
      case 18: if (anda(U0 - 1.6f, 20.f)) vai(); break;
      case 19: if (anda(5, 20.f)) vai(); break;
      case 20: if (anda(3, 40)) { ok(c.dentro, "a galeria é dentro do shopping"); fotoDe("galeria"); vai(); } break;
      case 21: if (anda(N.u, N.v + 9.f)) { ok(c.dentro && c.abriga(p) && !tela, "a galeria leva à ala nova, andando"); vai(); } break;
      case 22: if (t > 8.f) { const int n = perto(c, p, 30.f, true), m = perto(c, p, 30.f, false); ok(n >= 5 && m >= n + 5, "ala nova com vendedores e público"); std::printf("  %d trabalhando e %d no total perto daqui\n", n, m); fotoDe("ala-nova"); vai(); } break;
      case 23: if (anda(N.u + U0 - 1.8f, N.v + 9.f)) vai(); break;
      case 24: if (anda(N.u + U0 - 1.6f, N.v + V[0], 0.25f)) vai(); break;
      case 25: if (anda(N.u - 1.0f, N.v + V[0], 0.4f)) { ok(c.andar == 1, "a escada rolante da ala nova sobe"); fotoDe("ala-segundo"); vai(); } break;
      case 26: if (t < 0.1f) leva(N.u, N.v + 6.f, 2); if (t > 3.f) { ok(c.dentro && c.andar == 2 && perto(c, p, 30.f, true) >= 3, "terceiro andar da ala nova"); fotoDe("ala-terceiro"); fim = true; } break;
    }
  }
  /** Ala nova do Míni e o que se faz nela: cantar, jogar, dançar, cortar o cabelo, correr. */
  template <class A, class B, class C_, class D, class F> void atividades(float dt, FrameInput &in, Vivo &v, CentroCompras &c, const CentroCompras::Lugar &l, A &&E, B &&anda, C_ &&leva, D &&ate, F &&loja) {
    constexpr struct { const char *loja, *foto; int op; } O[6] = {{"Goela Solta Karaokê", "karaoke", 1}, {"Taco Torto Sinuca", "sinuca", 1}, {"Dois pra Lá", "danca", 1}, {"Barba, Cabelo & Fofura", "barbearia", 1}, {"Esperto Fit", "esteira", 1}, {"Esperto Fit", "pesos", 2}}; (void)l; const auto &o = O[std::size_t(rodada)];
    switch (passo) {
      case 1: v.hora = 15.f; if (t < 2 * dt) leva(20, 18.5f, 0); if (t > 1.f && anda(42, 18.5f)) { ok(c.dentro && !tela && c.local(int(Q), v.player.position()).u > PlantaShopping::L + 5.f, "passa andando para a ala nova"); fotoDe("ala-mini"); vai(); } break;
      case 2: if (t < 2 * dt) { v.dinheiro = 300; v.vida = 40; alvo = loja(o.loja, num); ok(num >= 0 && ate(AcaoSala::BALCAO + num, alvo), o.loja); } E(2.5f); if (t > 3.f) { ok(v.painel.aberto() && v.painel.dono == CentroCompras::P_BALCAO, "o balcão mostra o que dá para fazer"); escolha = o.op; antes = v.dinheiro; u0 = float(c.feitas); xpAntes = evolui->xp; vai(); } break;
      case 3: if (t > 4.f && !medido) { medido = true; ok(c.fazendo() && v.dinheiro < antes, "pagou e está fazendo"); fotoDe(o.foto); }
        if (rodada >= 4 && treino->ligado() && std::fabs(treino->bola() - 0.78f) < 0.05f) { in.pressE = true; certas = treino->pontos; } // no ritmo
        if (medido && float(c.feitas) > u0) { ok(!c.fazendo() && v.vida > 40.f - 0.1f && v.player.clipeForcado < 0, "terminou e voltou a andar"); if (rodada >= 4) { const auto q = std::size_t(rodada == 4 ? Evolucao::FOLEGO : Evolucao::FORCA); std::printf("  %s +%.1f, %d certas\n", Evolucao::NOME[q], double(evolui->xp[q] - xpAntes[q]), certas); ok(certas >= 8 && evolui->xp[q] > xpAntes[q] + 4.f, "treino no ritmo sobe o atributo"); } if (++rodada < 6) passo = 1; else passo = 3; vai(); } break;
      case 4: if (t < 2 * dt) { alvo = loja(O[0].loja, num); ate(AcaoSala::BALCAO + num, alvo); } E(1.f); if (t > 1.5f) { escolha = 1; antes = float(c.feitas); vai(); } break;
      case 5: if (t > 3.f) in.fwd = 1; if (t > 4.f) { ok(!c.fazendo() && float(c.feitas) == antes, "andar interrompe, sem ganhar o efeito"); fim = true; } break;
    }
  }
  template <class A, class B, class C_, class D, class F> void aqui(FrameInput &in, Vivo &v, CentroCompras &c, const CentroCompras::Lugar &l, A &&E, B &&anda, C_ &&leva, D &&ate, F &&loja) {
    using namespace PlantaShopping; const Vector3 p = v.player.position(); const auto q = c.local(int(Q), p); const bool comeco = visto != passo; visto = passo;
    const auto compra = [&](const char *n, int op) { if (comeco) { alvo = loja(n, num); ok(num >= 0 && ate(AcaoSala::BALCAO + num, alvo), n); antes = v.dinheiro; } E(0.8f); if (t > 1.3f && !medido) { medido = true; ok(v.painel.aberto() && v.painel.dono == CentroCompras::P_BALCAO, "o balcão atende"); escolha = op; } return t > 1.8f; };
    switch (passo) {
      case 1: if (t > 1.5f) { v.dinheiro = 900; v.hora = 12.5f; fotoDe("aqui-porta"); vai(); } break;
      case 2: if (anda(0, 2)) { ok(c.dentro && c.centro == 0 && !tela, "entra andando no JundiAQUI, sem tela preta"); vai(); } break;
      case 3: if (anda(0, 7.5f)) { fotoDe("aqui-saguao"); vai(); } break;
      case 4: if (anda(U0 - 1.8f, 9)) vai(); break;
      case 5: if (anda(U0 - 1.6f, V[0], 0.25f)) vai(); break;
      case 6: if (anda(-1.0f, V[0], 0.4f)) { ok(c.andar == 1 && std::fabs(q.y - SOBE) < 0.4f, "a escada rolante chega ao Piso Serra"); fotoDe("aqui-serra"); vai(); } break;
      case 7: if (compra("Outbeco", 1)) { ok(c.pedido == CentroCompras::MESA && antes - v.dinheiro > 50.f, "Outbeco: paga e leva o bip"); vai(); } break;
      case 8: if (c.pedido == CentroCompras::FAZENDO) { ok(true, "o bip toca"); vai(); } break;
      case 9: if (comeco) { const Planta::Acao *b = nullptr; float bd = 1e9f; for (const Planta::Acao &a : c.gente.de().acoes) if (a.id == AcaoSala::SENTAR && std::fabs(a.y - p.y) < 1.5f) if (const float d = std::hypot(a.x - p.x, a.z - p.z); d < bd) { bd = d; b = &a; } if (b) v.player.teleport(JPH::RVec3(b->x, b->y + 0.1f, b->z)); v.player.speed = 0; } E(0.6f); if (c.pedido == CentroCompras::COMENDO) { ok(c.sentado, "o garçom leva o prato à mesa"); fotoDe("aqui-outbeco"); vai(); } break;
      case 10: if (c.pedido == CentroCompras::SEM) { if (!medido) { medido = true; ok(true, "come até o fim"); } in.fwd = 1; if (!c.sentado) vai(); } break;
      case 11: if (compra("Cê Fora!", 1)) { ok(c.perfume > 0, "a amostra perfuma"); fotoDe("aqui-perfume"); vai(); } break;
      case 12: if (compra("Vidrovski", 3)) { ok(c.nivel == 1 && !c.estrela, "a vitrine apita e o guarda avisa"); fotoDe("aqui-joias"); vai(); } break;
      case 13: if (comeco) { ate(AcaoSala::ELEVADOR, 0); esperaTela = true; } E(0.6f); if (t > 1.f && !medido) { medido = true; ok(v.painel.aberto() && v.painel.dono == CentroCompras::P_ELEVADOR, "o elevador pergunta o andar"); escolha = 3; } if (t > 2.5f) { ok(c.dentro && c.andar == 1, "elevador até o Piso Serra"); vai(); } break;
      case 14: if (comeco) { ok(l.planta && l.planta->cinema, "a sala de cinema cabe no prédio"); alvo = loja("CinePipocas", num); ate(AcaoSala::BALCAO + num, alvo); antes = v.dinheiro; } E(0.8f); if (t > 1.3f && !medido) { medido = true; ok(v.painel.dono == SalaCinema::P_FILME, "a bilheteria mostra filmes"); escolha = 1; } if (t > 1.8f) { ok(v.painel.dono == SalaCinema::P_LUGAR, "escolhe a poltrona"); escolha = 4; vai(); } break;
      case 15: if (t > 0.6f) { ok(c.cine.bilhete.vip && std::fabs(antes - v.dinheiro - 60.f) < 0.1f, "poltrona VIP: R$ 60"); leva(Sala::PORTA_U, 27.f, 1); vai(); } break;
      case 16: if (anda(Sala::PORTA_U, 33.f)) { ok(c.dentro && c.cine.naSala(), "entra na sala andando"); fotoDe("aqui-sala"); vai(); } break;
      case 17: if (comeco) { const Vector3 w = l.f.p(Sala::ASSENTO0 + Sala::ASSENTO * 6.f, Sala::FILA0 + Sala::PASSO * 2.f - 0.62f, l.y + SOBE + Sala::SOBE_FILA * 2.f + 0.1f); v.player.teleport(JPH::RVec3(w.x, w.y, w.z)); v.player.speed = 0; } E(0.6f); if (t > 8.f) { ok(c.cine.assistindo, "senta na VIP e a sessão começa"); fotoDe("aqui-filme"); vai(); } break;
      case 18: E(0.4f); if (t > 0.9f && !medido) { medido = true; escolha = 4; } if (t > 1.6f) { ok(!c.sentado, "pausa e levanta"); const std::string s = c.salvo(); c.cine.bilhete = {}; c.perfume = 0; c.abrir(s); ok(c.cine.bilhete.vip && c.perfume > 0, "poltrona VIP e perfume ficam no jogo salvo"); vai(); } break;
      case 19: if (comeco) leva(0, 6, 0); if (t > 0.3f && anda(0, 1.5f)) vai(); break;
      case 20: if (anda(0, -RECUO - 6.f, 1.f)) { ok(!c.dentro, "sai andando para a rua"); fim = true; } break;
    }
  }
  /** Boliche do Canaleta: sem pagar não joga; paga, joga a partida inteira e recebe o total. */
  template <class A, class B, class D, class F> void boliche(FrameInput &in, Vivo &v, CentroCompras &c, A &&E, B &&leva, D &&ate, F &&loja) {
    Brincadeiras &j = c.brinca; using J = Brincadeiras; const bool comeco = visto != passo; visto = passo;
    switch (passo) {
      case 1: if (comeco) leva(0, 5, 0); if (t > 2.f) { v.dinheiro = 200; alvo = loja("Boliche do Canaleta", num); leva(25.f, 19.6f, alvo); v.player.heading = v.camYaw = 0; vai(); } break;
      case 2: if (comeco) v.camYaw = c.lugar[Q].f.yaw(0, 1) + PI; if (t > 1.6f && !medido) { medido = true; fotoDe("boliche-loja"); } if (t > 2.f) { ok(ate(AcaoSala::BOLICHE, alvo), "a pista do meio tem ação"); vai(); } break;
      case 3: E(0.4f); if (t > 0.8f) { ok(!j.jogando() && !tela, "sem pagar, não joga"); ate(AcaoSala::BALCAO + num, alvo); vai(); } break;
      case 4: E(0.4f); if (t > 0.9f) { ok(v.painel.aberto(), "o balcão abre"); escolha = 1; antes = v.dinheiro; vai(); } break;
      case 5: if (t > 0.5f) { ok(j.partidas == 1 && std::fabs(antes - v.dinheiro - 20.f) < 0.1f, "paga a partida: R$ 20"); ate(AcaoSala::BOLICHE, alvo); vai(); } break;
      case 6: E(0.4f); if (t > 1.2f) { ok(j.jogo == J::BOLICHE && j.partidas == 0 && !tela, "começa a jogar, sem tela preta"); fotoDe("boliche-mira"); num = 0; vai(); } break;
      case 7: t = std::min(t, 5.f); // mira perto do meio e solta com a barra no verde
        if (j.fase == J::MIRA && j.lado < 0.05f) in.side = 1; else if (j.fase == J::MIRA) { if (alvo != 100) { alvo = 100; in.pressE = true; } } else if (j.fase == J::DIRECAO) { if (std::fabs(j.seta + 0.25f) < 0.12f) in.pressE = true; } else if (j.fase == J::FORCA) { if (j.barra > 0.62f && j.barra < 0.84f) in.pressE = true; }
        else if (j.fase == J::ROLA) { alvo = 0; if (!medido && j.bola.a > 6.1f && j.emPe() < 9) { medido = true; fotoDe("boliche-pinos"); } } else if (j.fase == J::FIM) { ok(j.nLances >= J::RODADAS + 1 && j.total() > 15 && j.recordeBoliche == j.total(), "joga as cinco rodadas e marca o recorde"); std::printf("  %d lances, %d pontos\n", j.nLances, j.total()); fotoDe("boliche-fim"); vai(); } break;
      case 8: E(1.f); if (t > 1.6f) { ok(!j.jogando(), "E fecha o placar"); const std::string s = c.salvo(); const int r = j.recordeBoliche; j.recordeBoliche = 0; c.abrir(s); ok(j.recordeBoliche == r, "o recorde fica no jogo salvo"); fim = true; } break;
    }
  }
  /** Quentura Park: fichas, basquete e máquina de pelúcia. */
  template <class A, class B, class D, class F> void brincaFichas(FrameInput &in, Vivo &v, CentroCompras &c, A &&E, B &&leva, D &&ate, F &&loja) {
    Brincadeiras &j = c.brinca; using J = Brincadeiras; const bool comeco = visto != passo; visto = passo;
    switch (passo) {
      case 1: if (comeco) leva(0, 5, 0); if (t > 2.f) { v.dinheiro = 200; andarQ = loja("Quentura Park", num); leva(25.f, 19.6f, andarQ); vai(); } break;
      case 2: if (comeco) v.camYaw = c.lugar[Q].f.yaw(0, 1) + PI; if (t > 1.6f && !medido) { medido = true; fotoDe("quentura-loja"); } if (t > 2.f) { ate(AcaoSala::BASQUETE, andarQ); vai(); } break;
      case 3: E(0.4f); if (t > 0.8f) { ok(!j.jogando(), "sem ficha, não joga"); ate(AcaoSala::BALCAO + num, andarQ); vai(); } break;
      case 4: E(0.4f); if (t > 0.9f) { ok(v.painel.aberto(), "o balcão vende fichas"); escolha = 2; vai(); } break;
      case 5: if (t > 0.5f) { ok(j.fichas == 5, "cinco fichas por R$ 20"); ate(AcaoSala::BASQUETE, andarQ); vai(); } break;
      case 6: E(0.4f); if (t > 0.8f) { ok(j.jogo == J::BASQUETE && j.fichas == 4, "a ficha entra no basquete"); vai(); } break;
      case 7: { const float bom = 0.62f; if (j.fase == J::MIRA && j.resta > 16.f && std::fabs(j.barra - bom) < 0.03f) in.pressE = true; if (j.cestas > 1 && !medido && j.voando[0] && j.bp[0].y > 0.1f) { medido = true; fotoDe("basquete"); } t = std::min(t, 5.f); if (j.fase == J::FIM) { ok(j.cestas >= 4 && j.recordeBasquete == j.placar, "faz cestas e marca o recorde"); std::printf("  %d cestas, %d pontos\n", j.cestas, j.placar); fotoDe("basquete-fim"); vai(); } break; }
      case 8: E(1.f); if (t > 1.5f) { ok(!j.jogando(), "fecha o basquete"); antes = float(c.presentes); alvo = 0; ate(AcaoSala::GARRA, andarQ); vai(); } break;
      case 9: E(0.4f); if (t > 0.8f) { ok(j.jogo == J::GARRA, "a ficha entra na máquina de pelúcia"); fotoDe("garra"); vai(); } break;
      case 10: { t = std::min(t, 5.f); if (j.fase == J::MIRA) { int b = -1; float bd = 9; for (int i = 0; i < J::PELUCIAS; ++i) if (const auto k = std::size_t(i); j.gha[k] && std::fabs(j.gx[k]) < 0.55f && std::fabs(j.gz[k]) < 0.55f) if (const float d = std::hypot(j.gx[k] - j.cx, j.gz[k] - j.cz); d < bd) { bd = d; b = i; } if (b >= 0) { const float dx = j.gx[std::size_t(b)] - j.cx, dz = j.gz[std::size_t(b)] - j.cz; if (std::hypot(dx, dz) < 0.04f) in.pressE = true; else { in.side = std::clamp(-dx * 12.f, -1.f, 1.f); in.fwd = std::clamp(dz * 12.f, -1.f, 1.f); } } }
        if (j.fase == J::LEVA && !medido) { medido = true; fotoDe("garra-leva"); } if (j.fase == J::FIM) { ++alvo; if (j.ganhou || j.fichas == 0) { ok(j.ganhou && j.pelucias == 1, "a garra entrega a pelúcia"); std::printf("  %d tentativas\n", alvo); fotoDe("garra-fim"); vai(); } else { in.pressE = true; if (!j.jogando()) ate(AcaoSala::GARRA, andarQ); } } if (!j.jogando()) in.pressE = true; break; }
      case 11: E(1.f); if (t > 1.6f) { ok(!j.jogando() && c.presentes > int(antes), "a pelúcia vira presente"); const std::string s = c.salvo(); const int f = j.fichas, p = j.pelucias; j.fichas = j.pelucias = 0; c.abrir(s); ok(j.fichas == f && j.pelucias == p, "fichas e pelúcias ficam no jogo salvo"); fim = true; } break;
    }
  }
  /** Época do ano (ATJ_DIA=MM-DD): decoração, quem atende, fila, brinde uma vez por dia, e o carrossel do Paçoca Park. */
  template <class A, class B, class D> void epoca(Vivo &v, CentroCompras &c, const CentroCompras::Lugar &l, A &&E, B &&leva, D &&ate) {
    const bool comeco = visto != passo; visto = passo; const auto olha = [&](float u, float w, float du, float dw) { if (comeco) { leva(u, w, andarQ); } v.player.heading = l.f.yaw(du, dw); v.camYaw = v.player.heading + PI; };
    switch (passo) {
      case 1: if (comeco) { v.hora = 15.f; leva(0, 5, 0); } if (t > 2.f) { ok(c.festa.ativa(), "a festa do dia está montada"); int n = 0; for (int i = 0; i < Salas::N; ++i) n += c.gente.act[std::size_t(i)] && c.gente.papel[std::size_t(i)] == Papel::FILA_FESTA; ok(n >= 2, "tem fila"); andarQ = 0; vai(); } break;
      case 2: olha(5.2f, 8.2f, 0.62f, 0.6f); if (t > 1.5f) { fotoDe("festa"); vai(); } break;
      case 3: if (comeco) { ok(ate(AcaoSala::FESTA, 0), "dá para falar com quem atende"); v.vida = 50; antes = float(c.presentes); } v.player.heading = l.f.yaw(0, 1); v.camYaw = v.player.heading + PI; E(0.8f); if (t > 1.3f && !medido) { medido = true; ok(v.vida > 57.f, "ganha o brinde do dia"); fotoDe("festa-perto"); } if (t > 1.8f) vai(); break;
      case 4: if (comeco) v.vida = 50; E(0.4f); if (t > 1.f) { ok(v.vida < 51.f, "só uma vez por dia"); const std::string s = c.salvo(); c.festa.diaGanhou = -1; c.abrir(s); ok(c.festa.diaGanhou == v.dia, "o jogo salvo lembra o dia"); andarQ = 1; vai(); } break;
      case 5: olha(3.6f, 9.9f, 0.7f, 0.5f); if (t > 1.5f) { fotoDe("festa-cima"); andarQ = 0; vai(); } break;
      case 6: olha(18.4f, 11.2f, 0.75f, 0.6f); if (t > 0.6f && !feito) { feito = true; for (int i = 0; i < Salas::N; ++i) if (const auto k = std::size_t(i); c.gente.act[k] && c.gente.papel[k] == Papel::CARROSSEL) { u0 = c.gente.x[k]; num = i; } } if (t > 2.6f) { ok(num >= 0 && std::fabs(c.gente.x[std::size_t(num)] - u0) > 0.05f, "o carrossel do Paçoca Park gira com gente"); fotoDe("pacoca"); vai(); } break;
      case 7: if (comeco) leva(PlantaShopping::Festa::U, 10.6f, 0); if (t > 0.3f) { fim = true; } break;
    }
  }
  /** Garagem do JundiAQUI: desce a rampa dirigindo, estaciona, sobe a escada a pé, paga, chama o manobrista e sai. */
  template <class B, class D> void garagem(float dt, FrameInput &in, Vivo &v, CentroCompras &c, const CentroCompras::Lugar &l, int estrelas, const Garagem &g, B &&anda, D &&ate) {
    Estacionamento &e = c.patios[Q]; const Patio *p = e.mapa(); if (!p || !p->coberto) { if (t > 20.f) { ok(false, "o shopping tem garagem"); fim = true; } return; }
    Vehicle &k = *g.cars[0]; float a, w; const Vector3 pc = k.position(v.phys); p->local(pc.x, pc.z, a, w); const float vel = std::fabs(k.speed(v.phys)), C = p->cancela; const bool comeco = visto != passo; visto = passo; const auto E = [&](float q) { if (!feito && t > q) { feito = true; in.pressE = true; } }; const auto qj = c.local(int(Q), v.player.position());
    const auto poe = [&](float pa, float pw, float dw) { const Vector3 q = p->p(pa, pw, p->alto(pa, std::max(0.f, pw)) + 0.8f); g.transito.limpar(v.phys, q.x, q.z, 45.f); /* o carro surge no meio da rua: ninguém pode estar chegando nela */ k.teleport(v.phys, q.x, q.y, q.z, p->rumo(0, dw)); g.ee.forcar(v.player, &k, g.bus); v.camYaw = p->rumo(0, dw) + PI; };
    const auto mira = [&](float alvoA) { const Vector3 f = k.forward(v.phys); const float fa = f.x * p->f.ex + f.z * p->f.ez, fw = -(f.x * p->f.ix + f.z * p->f.iz), quer = std::clamp((alvoA - a) * 0.25f, -0.4f, 0.4f) - fa, y = p->rumo(0, 1), esq = std::cos(y) * p->f.ex - std::sin(y) * p->f.ez; in.side = std::clamp(-quer * esq * (fw > 0 ? 1.f : -1.f) * 2.f, -1.f, 1.f); }; // como quem dirige: endireita na pista
    const auto vaiAPe = [&](const Patio::Ponto &q) { v.player.teleport(JPH::RVec3(q.x, q.y + 0.1f, q.z)); v.player.speed = 0; };
    switch (passo) {
      case 1: if (comeco) { v.dinheiro = 200; std::printf("  rampa de %.1f m, piso %.1f m abaixo da entrada, %d vagas\n", double(p->porta), double(l.y - p->guarda.y), int(p->vagas.size())); poe(p->meio[0], -4.f, 1); } if (t > 1.5f) { mira(p->meio[0]); if (w < C - 5.4f) in.fwd = vel < 4.f ? 0.6f : 0.f; else in.handbrake = true; } if (w > C - 6.f && vel < 0.3f && t > 4.f) { ok(w < C && c.naGaragem(pc) && !tela, "desce a rampa dirigindo e entra no prédio"); fotoDe("garagem-cancela"); vai(); } break;
      case 2: E(1.f); if (t > 1.3f && !medido) { medido = true; ok(g.ee.estado == Estado::DIRIGINDO && e.tiquete.ativo, "E pega o tíquete, sem descer do carro"); } if (t > 3.2f) { ok(e.aberta(0), "a cancela sobe"); vai(); } break;
      case 3: mira(p->meio[0]); if (w < C + 5.f) in.fwd = 0.5f; else { in.handbrake = true; if (t > 5.f) { float y = 0; ok(!e.aberta(0) && c.naGaragem(pc, &y) && pc.y > y && pc.y < y + 1.6f, "o carro fica no chão da garagem"); fotoDe("garagem"); vai(); } } break;
      case 4: if (comeco) { num = -1; for (int i = 0; i < int(p->vagas.size()); ++i) if (p->vagas[std::size_t(i)].nome[3] == 'A' && p->vagas[std::size_t(i)].tipo == Patio::COMUM && num < 0) num = i; const auto &q = p->vagas[std::size_t(num)]; k.teleport(v.phys, q.x, q.y + 0.8f, q.z, q.yaw); }
        if (t > 1.5f && !medido) { medido = true; in.pressE = true; } if (t > 4.f) { ok(e.vaga == num && e.carro == 0 && estrelas == 0, "o jogo guarda a vaga"); std::printf("  meu carro: %s\n", e.nomeDaVaga()); fotoDe("garagem-vaga"); v.hora += 1.f; vai(); } break;
      case 5: if (comeco) { v.player.teleport(JPH::RVec3(l.planta->portaBaixo.x, l.planta->portaBaixo.y + 0.1f, l.planta->portaBaixo.z)); v.player.speed = 0; } if (t > 0.5f && anda(29.2f, 28.3f, 0.3f)) { fotoDe("garagem-escada"); vai(); } break;
      case 6: if (anda(20.8f, 28.3f, 0.3f)) { ok(std::fabs(qj.y + l.planta->garagem * 0.5f) < 0.4f, "sobe o primeiro lance"); vai(); } break;
      case 7: if (anda(20.8f, 25.5f, 0.3f)) vai(); break;
      case 8: if (anda(29.2f, 25.5f, 0.3f)) vai(); break;
      case 9: if (anda(29.2f, 22.8f, 0.3f)) { ok(c.dentro && c.andar == 0 && std::fabs(qj.y) < 0.3f && !tela, "a escada chega ao Piso Nove, sem tela preta"); fotoDe("garagem-topo"); vai(); } break;
      case 10: if (comeco) { ate(AcaoSala::ELEVADOR, 0); esperaTela = true; } E(0.6f); if (t > 1.f && !medido) { medido = true; ok(v.painel.aberto() && v.painel.dono == CentroCompras::P_ELEVADOR, "o elevador pergunta o andar"); escolha = 1; } if (t > 2.5f) { ok(!c.dentro && c.naGaragem(v.player.position()), "elevador até a garagem"); vai(); } break;
      case 11: if (comeco) { vaiAPe(p->totem2); antes = v.dinheiro; } v.player.heading = p->rumo(0, 1); v.camYaw = v.player.heading + PI; E(0.8f); if (t > 1.4f) { ok(v.painel.aberto() && v.painel.dono == Estacionamento::P_TOTEM, "o totem mostra tempo e valor"); fotoDe("garagem-totem"); escolha = 1; vai(); } break;
      case 12: if (t > 1.f) { ok(std::fabs(antes - v.dinheiro - 19.f) < 0.5f, "paga R$ 19"); const std::string q = c.salvo(); const float r = v.relogio(); e.tiquete = {true, false, r - 0.2f, -1, 0, 0}; ok(e.liberado(r), "15 minutos de graça"); e.tiquete.entrou = r - 5.f; ok(std::fabs(e.devido(r) - 28.f) < 0.1f, "5 horas de carro: R$ 28"); e.tiquete.moto = true; ok(std::fabs(e.devido(r) - 15.f) < 0.1f, "5 horas de moto: R$ 15"); e.tiquete = {}; c.abrir(q); ok(e.tiquete.ativo && e.tiquete.pago > 18.f && e.vaga == num && !c.patios[1].tiquete.ativo, "tíquete e vaga ficam no jogo salvo"); vai(); } break;
      case 13: if (comeco) { vaiAPe(p->manobrista); antes = v.dinheiro; } E(0.8f); if (t > 1.3f && !medido) { medido = true; ok(v.painel.dono == Estacionamento::P_MANOBRISTA, "o manobrista atende"); fotoDe("garagem-manobrista"); escolha = 1; } if (t > 2.6f) { ok(std::hypot(pc.x - p->entrega.x, pc.z - p->entrega.z) < 2.f && antes - v.dinheiro > 14.f, "o manobrista traz o carro"); vai(); } break;
      case 14: if (comeco) poe(p->meio[1], C + 14.f, -1); mira(p->meio[1]); if (t > 1.f) in.fwd = w > C + 5.4f ? (vel < 3.f ? 0.7f : 0.f) : e.aberta(1) || w < C ? (vel < 6.f ? 1.f : 0.3f) : 0.f; if (w > C && w < C + 5.6f && !e.aberta(1)) in.handbrake = true; if (w < p->porta * 0.5f && !medido) { medido = true; fotoDe("garagem-saida"); } if (w < -1.f) { in.fwd = 0; in.handbrake = true; ok(e.saidas == 1 && estrelas == 0 && !e.tiquete.ativo, "pagou: a cancela abre e o carro sobe para a rua"); vai(); } break;
      case 15: if (t > 0.5f) { ok(!c.naGaragem(pc), "de volta à rua"); fim = true; } break;
    }
    (void)dt;
  }
  /** Pátio: tíquete, vaga, pagamento, cancela; ou furar a cancela da saída. */
  void patio(float dt, FrameInput &in, Vivo &v, CentroCompras &c, int estrelas, const Garagem &g) {
    Estacionamento &e = c.patios[Q]; const Patio *p = e.mapa(); if (!p) { if (t > 20.f) { ok(false, "o shopping tem pátio"); fim = true; } return; }
    const bool fura = !std::strcmp(qual, "fura"); Vehicle &k = *g.cars[0]; float a, w; { const Vector3 q = k.position(v.phys); p->local(q.x, q.z, a, w); } const float vel = std::fabs(k.speed(v.phys));
    const auto poe = [&](float pa, float pw, float da, float dw) { const Vector3 q = p->p(pa, pw, p->alto(pa, std::max(0.f, pw)) + 0.8f); k.teleport(v.phys, q.x, q.y, q.z, p->rumo(da, dw)); g.ee.forcar(v.player, &k, g.bus); v.camYaw = p->rumo(da, dw) + PI; };
    const auto desce = [&] { in.pressE = true; }; const auto E = [&](float q) { if (!feito && t > q) { feito = true; in.pressE = true; } }; const float s = p->centroCancela(1), h = p->centroCancela(0);
    switch (passo) {
      case 1: if (t < 2 * dt) { v.dinheiro = 200; poe(h, -5.5f, 0, 1); } if (t > 1.5f) { if (w < 0.f) in.fwd = vel < 2.5f ? 0.4f : 0.f; else in.handbrake = true; } if (t > 5.f) in.fwd = std::max(in.fwd, 0.6f), in.handbrake = false; if (t > 8.f) { ok(w < p->cancela, "sem tíquete, a cancela segura o carro"); fotoDe("cancela"); vai(); } break;
      case 2: if (t < 0.5f) in.fwd = -0.2f; E(1.2f); if (t > 1.5f && t < 1.9f) ok2(g.ee.estado == Estado::DIRIGINDO && e.tiquete.ativo, "E pega o tíquete, sem descer do carro"); if (t > 3.2f) { ok(e.aberta(0), "a cancela sobe"); vai(); } break;
      case 3: if (w < 8.f) in.fwd = 0.5f; else { in.handbrake = true; if (t > 4.f) { ok(!e.aberta(0), "entrou e a cancela desceu"); vai(); } } break;
      case 4: if (t < 2 * dt) { num = -1; for (int i = 0; i < int(p->vagas.size()); ++i) if (p->vagas[std::size_t(i)].nome[0] == 'A' && p->vagas[std::size_t(i)].tipo == Patio::COMUM && num < 0) num = i; const auto &q = p->vagas[std::size_t(num)]; k.teleport(v.phys, q.x, q.y + 0.8f, q.z, q.yaw); }
        if (t > 1.5f && !medido) { medido = true; desce(); } if (t > 4.f) { ok(e.vaga == num && e.carro == 0, "o jogo guarda a vaga"); std::printf("  meu carro: %s\n", e.nomeDaVaga()); fotoDe("vaga"); v.hora += 1.f; if (fura) passo = 9; vai(); } break;
      case 5: if (t < 2 * dt) { ok(estrelas == 0, "estacionar não chama a polícia"); poe(s, 9.5f, 0, -1); } if (t > 1.f && w > 8.f) in.fwd = vel < 2.f ? 1.f : 0.f; else in.handbrake = true; if (t > 11.f) { ok(!e.aberta(1), "sem pagar, a cancela não abre"); ok(e.esperando() == 2, "o motorista de trás espera e buzina"); fotoDe("espera"); vai(); } break;
      case 6: if (t < 2 * dt) { k.teleport(v.phys, p->vagas[std::size_t(num)].x, p->vagas[std::size_t(num)].y + 0.8f, p->vagas[std::size_t(num)].z, p->vagas[std::size_t(num)].yaw); } if (t > 1.f && !medido) { medido = true; desce(); antes = v.dinheiro; } if (t > 3.f && t < 3.f + 2 * dt) v.player.teleport(JPH::RVec3(p->totem.x, p->totem.y + 0.1f, p->totem.z)); if (t > 3.f) { v.player.heading = p->rumo(1, 0); v.camYaw = v.player.heading + PI; } E(4.f);
        if (t > 4.6f) { ok(v.painel.aberto() && v.painel.dono == Estacionamento::P_TOTEM, "o totem mostra tempo e valor"); fotoDe("totem"); escolha = 1; vai(); } break;
      case 7: if (t > 1.f && !medido) { medido = true; ok(std::fabs(antes - v.dinheiro - 18.f) < 0.5f, "paga R$ 18"); const std::string q = e.salvo(); e.tiquete = {}; ok(std::fabs(e.devido(v.relogio()) - 50.f) < 0.1f, "tíquete perdido custa R$ 50");
          const float r = v.relogio(); e.tiquete.ativo = true; e.tiquete.entrou = r - 0.25f; ok(e.liberado(r), "até 20 minutos é de graça"); e.tiquete.entrou = r - 2.f; ok(!e.liberado(r) && std::fabs(e.devido(r) - 18.f) < 0.1f, "2 horas de carro: R$ 18"); e.tiquete.moto = true; ok(std::fabs(e.devido(r) - 11.f) < 0.1f, "2 horas de moto: R$ 11");
          e.abrir(q); ok(e.tiquete.ativo && e.tiquete.pago > 17.f && e.vaga == num, "tíquete e vaga ficam no jogo salvo");
          char x[64]; std::snprintf(x, sizeof x, "0,0,0,0,-1,%d,70|", v.dia); e.tiquete.pago = 0; c.abrir(x + e.salvo()); } // almoçou por R$ 70 no shopping
        if (t > 1.3f) { ok(e.devido(v.relogio()) <= 0, "almoço de R$ 60 ou mais libera o estacionamento"); e.tiquete.pago = 18; c.abrir("0,0,0,0,-1,-1,0|" + e.salvo()); vai(); } break;
      case 8: if (!feito) { if (e.esperando()) break; feito = true; t = 0; poe(s, 9.5f, 0, -1); std::printf("  o carro de trás foi embora\n"); } if (t > 1.f) in.fwd = w > 7.2f ? (vel < 2.f ? 1.f : 0.f) : e.aberta(1) ? 1.f : 0.f; if (w > 0.f && w < 7.4f && !e.aberta(1)) in.handbrake = true; if (w < -1.f) { in.fwd = 0; in.handbrake = true; ok(e.saidas == 1 && estrelas == 0 && !e.tiquete.ativo, "pagou: a cancela abre e o carro sai"); fotoDe("saida"); fim = true; } break;
      case 10: if (t < 2 * dt) { poe(s, 19.f, 0, -1); } if (t > 1.f && w > 0) in.fwd = 1; if (w < 1.f || t > 9.f) { ok(e.quebrada(1) && e.furadas == 1 && estrelas >= 1, "furar a cancela: quebra e a polícia é chamada"); std::printf("  %.0f km/h\n", double(vel) * 3.6); fotoDe("furou"); fim = true; } break;
    }
  }
  void ok2(bool q, const char *n) { if (!medido) { medido = true; ok(q, n); } }
  std::size_t Q = 1; /* 0 JundiAQUI, 1 Míni */ int visto = -1, passo = 0, andarQ = 0, falhas = 0, num = -1, alvo = 0, rodada = 0; float t = 0, total = 0, u0 = 0, y0 = 0, antes = 0; bool feito = false, medido = false, tela = false, esperaTela = false;
  void vai() { ++passo; t = 0; feito = medido = false; }
  void ok(bool c, const char *n) { std::printf("shopping: %-52s %s\n", n, c ? "ok" : "FALHOU"); std::fflush(stdout); falhas += !c; }
  void fotoDe(const char *n) { std::snprintf(foto, sizeof foto, "shopping-%s.png", n); pronta = true; }
  static void rua(Vivo &v, const CentroCompras::Lugar &l) { const Vector3 q = l.f.p(0, -PlantaShopping::RECUO - 6.f, l.y + 0.5f); v.player.teleport(JPH::RVec3(q.x, q.y, q.z)); v.player.speed = 0; v.player.heading = l.f.yaw(0, 1); v.camYaw = v.player.heading + PI; }
};
