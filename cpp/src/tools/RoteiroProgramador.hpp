#pragma once
#include "ai/RoadGraph.hpp"
#include "game/Player.hpp"
#include "game/Programador.hpp"
#include "map/Streamer.hpp"
#include "ui/Celular.hpp"
#include "world/Clima.hpp"
#include "world/Criacoes.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
/**
 * TESTE DO PROGRAMADOR (ATJ_PROGRAMADOR=1 com --teste-mapa): abre o notebook pelo celular, faz encomendas (pedido incompleto, correção, entrega, recusa), cria
 * cada coisa na rua, confere o limite, o jogo salvo, a chuva pedida e o apagar. Fotos: claudio-*.png.
 */
struct RoteiroProgramador {
  bool ligado = false, fim = false, pronta = false; int acao = 0; char foto[40] = "";
  void quadro(float dt, float simT, float &dinheiro, float hora, Player &pl, Programador &p, Criacoes &cr, Celular &cel, const Clima &cli, float &camYaw, float &camPitch, Streamer &m, const RoadGraph &g) {
    if (simT < 5.f || fim) return;
    t += dt; const auto vai = [&] { ++passo; t = 0; feito = false; }; const auto fotoDe = [&](const char *n) { std::snprintf(foto, sizeof foto, "claudio-%s.png", n); pronta = true; };
    const auto ok = [&](bool v, const char *n) { std::printf("programador: %-60s %s\n", n, v ? "ok" : "FALHOU"); std::fflush(stdout); falhas += !v; };
    const auto manda = [&](const char *s) { p.apagar(true); p.escrever(s); p.enviar(); };
    const auto cabe = [&](int k, bool testes) { std::string s = "Quero"; for (std::size_t i = 0; i < p.palavras.size(); ++i) if (p.atual()->precisa >> i & 1) { s += " " + p.palavras[i].texto; if (--k == 0) break; } if (testes) s += ", teste antes de entregar"; return s; };
    if (t > 40.f) { ok(false, "passo sem resposta"); std::printf("  parou no passo %d, tela %d\n", passo, p.tela); fim = true; return; }
    if (pronta) return; // espera a foto do passo
    static constexpr const char *PEDE[] = {"uma rampa vermelha grande", "tres blocos azuis", "um letreiro grande amarelo escrito BORA JUNDIAI", "um robô que dança verde", "um palco roxo", "um disco voador prata azul", "uma estátua dourada gigante", "uma fonte de água branca", "duas bolas laranja gigantes", "uma torre rosa", "fogos de artifício vermelhos"};
    static constexpr const char *NOME[] = {"rampa", "blocos", "letreiro", "robo", "palco", "disco", "estatua", "fonte", "bolas", "torre", "fogos"};
    static constexpr int QTD[] = {1, 3, 1, 1, 1, 1, 1, 1, 2, 1, 1};
    switch (passo) {
    case 0: { // no meio de um trecho reto e comprido, olhando ao longo da rua
      int b = -1; float bd = 1e9f; const Vector3 q = pl.position(); for (std::size_t e = 0; e < g.edges.size(); ++e) { const auto &E = g.edges[e]; if (E.len < 45.f || E.w < 6.f) continue; const float d = std::hypot((g.nodes[E.a].x + g.nodes[E.b].x) * 0.5f - q.x, (g.nodes[E.a].z + g.nodes[E.b].z) * 0.5f - q.z); if (d < bd) { bd = d; b = int(e); } }
      if (b < 0) { ok(false, "achou uma rua"); fim = true; return; }
      const auto &E = g.edges[std::size_t(b)]; const auto &A = g.nodes[E.a], &B = g.nodes[E.b]; rumo = std::atan2(B.x - A.x, B.z - A.z); px = A.x + (B.x - A.x) * 0.3f; pz = A.z + (B.z - A.z) * 0.3f;
      bool todas = true; for (std::size_t k = 0; k < p.encomendas.size(); ++k) { unsigned long long r = 0; for (std::size_t i = 0; i < p.palavras.size(); ++i) if (p.encomendas[k].precisa >> i & 1) r |= p.achar(p.palavras[i].texto.c_str()); todas = todas && (r & p.encomendas[k].precisa) == p.encomendas[k].precisa; } ok(todas && p.encomendas.size() >= 10, "toda encomenda dá para resolver com os botões");
      todas = true; for (std::size_t i = 0; i < p.criacoes.size(); ++i) { Programador::Pedido d; if (!p.entender(p.criacoes[i].texto.c_str(), d) || d.tipo != int(i)) { todas = false; std::printf("  nao entendeu: %s\n", p.criacoes[i].texto.c_str()); } } ok(todas, "cada botão de criar é entendido como a coisa certa");
      cel.abrir(Celular::INICIO); vai(); } break;
    case 1: if (t > 0.8f && !feito) { feito = true; ok(cel.tem(Celular::NOTEBOOK), "o celular tem o Cláudio Code"); fotoDe("celular"); break; } if (feito) { acao = Celular::NOTEBOOK; vai(); } break;
    case 2: if (t < 0.6f) break; ok(p.aberto() && !cel.aberto, "o notebook abre"); fotoDe("inicio"); vai(); break;
    case 3: m0 = dinheiro; h0 = hora; p.encomenda(); manda(cabe(2, false).c_str()); vai(); break;
    case 4: if (t > 1.6f && !feito) { feito = true; ok(p.tela == Programador::PENSANDO, "o Cláudio pensa antes de responder"); fotoDe("pensando"); break; } if (p.tela != Programador::RESPOSTA) break; ok(p.nTem == 2 && p.nPrecisa > 2 && p.podeCorrigir() && !p.testou, "percebe o que faltou no pedido"); fotoDe("faltou"); p.corrigir(); vai(); break;
    case 5: if (t < 0.4f) break; p.escrever(cabe(99, true).c_str()); fotoDe("escrevendo"); vai(); break;
    case 6: p.enviar(); vai(); break;
    case 7: if (p.tela != Programador::RESPOSTA) break; ok(p.nTem == p.nPrecisa && p.testou && !p.podeCorrigir(), "a correção completa o pedido"); fotoDe("pronto"); p.entregar(); vai(); break;
    case 8: if (t < 0.5f) break; std::printf("  recebeu R$ %.0f, %d pontos\n", double(dinheiro - m0), p.pontos); ok(dinheiro - m0 == p.ganho && p.ganho > 20 && p.ganho < 100 && p.projetos == 1, "o cliente paga"); ok(std::fabs(std::fmod(hora - h0 + 24.f, 24.f) - p.horas) < 0.1f, "o serviço leva uma hora de jogo"); m0 = dinheiro; p.encomenda(); manda("oi, tudo bem?"); vai(); break;
    case 9: if (p.tela != Programador::RESPOSTA) break; ok(p.nTem == 0 && !p.podeEntregar(), "pedido sem sentido não dá para entregar"); p.entregar(); ok(dinheiro == m0 && p.tela == Programador::RESPOSTA, "e não paga nada"); p.criarLivre(); p.escrever("tres blocos azuis"); fotoDe("criar"); vai(); break;
    case 10: if (p.tela == Programador::INICIO || p.tela == Programador::FECHADO) p.abrir(); acao = 0; cr.limpar(); pl.teleport(JPH::RVec3(px, m.height(px, pz) + 0.3f, pz)); pl.heading = rumo; p.criarLivre(); vai(); break;
    case 11: // cada coisa, uma por vez
      camYaw = rumo + PI; camPitch = -0.12f; pl.heading = rumo;
      if (t > 0.5f && !feito) { feito = true; manda(PEDE[k]); break; }
      if (feito && p.tela == Programador::RESPOSTA) { if (p.criar.quantos != QTD[k] || cr.quantas() != QTD[k]) { ok(false, NOME[k]); std::printf("  pediu %d, fez %d\n", p.criar.quantos, cr.quantas()); } p.fechar(); tFoto = t; }
      if (!p.aberto() && !tirou && t > tFoto + (k == 10 ? 3.4f : 2.f)) { tirou = true; fotoDe(NOME[k]); break; }
      if (tirou) { tirou = false; if (k == 0) for (const auto &c : cr.coisa) if (c.tipo >= 0) ok(std::hypot(c.x - px, c.z - pz) < 14.f && !c.corpo.IsInvalid(), "a rampa fica na frente, com colisão"); cr.limpar(); p.abrir(); p.criarLivre(); t = 0; feito = false; tFoto = 0; if (++k == 11) { ok(true, "criou as 11 coisas pedidas por escrito"); vai(); } } break;
    case 12: { Programador::Pedido d; for (int i = 0; i < 12; ++i) cr.por(Programador::BLOCO + i % 4, px + float(i) * 3.f, m.height(px, pz), pz, 0.5f, 1.f, d.cor, "OI JUNDIAI"); ok(cr.quantas() == Criacoes::MAX, "no máximo 10 coisas na rua");
      const std::string a = cr.salvo(); cr.limpar(); cr.abrir(a); ok(cr.quantas() == Criacoes::MAX && cr.salvo() == a && a.size() < 899 && a.find(' ') == std::string::npos, "as criações voltam iguais no jogo salvo"); std::printf("  %d letras no jogo salvo\n", int(a.size()));
      const std::string b = p.salvo(); Programador z; z.abrirSalvo(b); ok(z.pontos == p.pontos && z.projetos == p.projetos && p.pontos > 0, "a carreira fica salva"); manda("apague tudo"); vai(); } break;
    case 13: if (p.tela != Programador::RESPOSTA) break; ok(cr.quantas() == 0, "apaga tudo quando pede"); c0 = cli.chuva(); p.corrigir(); manda("faça chover"); vai(); break;
    case 14: if (p.tela == Programador::RESPOSTA && p.aberto()) p.fechar(); if (t < 22.f) break; std::printf("  chuva de %.2f para %.2f\n", double(c0), double(cli.chuva())); ok(cli.chuva() > 0.6f, "a chuva pedida chega"); vai(); break;
    default: fim = true; break;
    }
  }
  bool aquece() const { return ligado; }
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  int passo = 0, falhas = 0, k = 0; float t = 0, m0 = 0, h0 = 0, px = 0, pz = 0, rumo = 0, tFoto = 0, c0 = 0; bool feito = false, tirou = false;
};
