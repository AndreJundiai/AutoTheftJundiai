#pragma once
#include "game/Programador.hpp"
#include "ui/Celular.hpp"
#include "ui/Notebook.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
/**
 * TESTE DO PROGRAMADOR (ATJ_PROGRAMADOR=1 com --teste-mapa): abre o notebook pelo celular, faz encomendas (pedido incompleto, correção, entrega, recusa), roda
 * cada coisa no simulador, conversa, confere o limite, a chuva pedida, o apagar e o jogo salvo. Fotos: claudio-*.png.
 */
struct RoteiroProgramador {
  bool ligado = false, fim = false, pronta = false; int acao = 0; char foto[40] = "";
  void quadro(float dt, float simT, float &dinheiro, float hora, Programador &p, Notebook &nb, Celular &cel) {
    if (simT < 5.f || fim) return;
    Simulador &cr = nb.sim; t += dt; const auto vai = [&] { ++passo; t = 0; feito = false; }; const auto fotoDe = [&](const char *n) { std::snprintf(foto, sizeof foto, "claudio-%s.png", n); pronta = true; };
    const auto ok = [&](bool v, const char *n) { std::printf("programador: %-60s %s\n", n, v ? "ok" : "FALHOU"); std::fflush(stdout); falhas += !v; };
    const auto manda = [&](const char *s) { p.apagar(true); p.escrever(s); p.enviar(); };
    const auto cabe = [&](int k, bool testes) { std::string s = "Quero"; for (std::size_t i = 0; i < p.palavras.size(); ++i) if (p.atual()->precisa >> i & 1) { s += " " + p.palavras[i].texto; if (--k == 0) break; } if (testes) s += ", teste antes de entregar"; return s; };
    if (t > 40.f) { ok(false, "passo sem resposta"); std::printf("  parou no passo %d, tela %d\n", passo, p.tela); fim = true; return; }
    if (pronta) return; // espera a foto do passo
    static constexpr const char *PEDE[] = {"uma rampa vermelha grande", "tres blocos azuis", "um letreiro grande amarelo escrito BORA JUNDIAI", "um robô que dança verde", "um palco roxo", "um disco voador prata azul", "uma estátua dourada gigante", "uma fonte de água branca", "duas bolas laranja gigantes", "uma torre rosa", "fogos de artifício vermelhos"};
    static constexpr const char *NOME[] = {"rampa", "blocos", "letreiro", "robo", "palco", "disco", "estatua", "fonte", "bolas", "torre", "fogos"};
    static constexpr int QTD[] = {1, 3, 1, 1, 1, 1, 1, 1, 2, 1, 1};
    switch (passo) {
    case 0: {
      bool todas = true; for (std::size_t k = 0; k < p.encomendas.size(); ++k) { unsigned long long r = 0; for (std::size_t i = 0; i < p.palavras.size(); ++i) if (p.encomendas[k].precisa >> i & 1) r |= p.achar(p.palavras[i].texto.c_str()); todas = todas && (r & p.encomendas[k].precisa) == p.encomendas[k].precisa; } ok(todas && p.encomendas.size() >= 10, "toda encomenda dá para resolver com os botões");
      todas = true; for (std::size_t i = 0; i < p.criacoes.size(); ++i) { Programador::Pedido d; if (!p.entender(p.criacoes[i].texto.c_str(), d) || d.tipo != int(i)) { todas = false; std::printf("  nao entendeu: %s\n", p.criacoes[i].texto.c_str()); } } ok(todas, "cada botão de criar é entendido como a coisa certa");
      cel.abrir(Celular::INICIO); vai(); } break;
    case 1: if (t > 0.8f && !feito) { feito = true; ok(cel.tem(Celular::NOTEBOOK), "o celular tem o Cláudio Code"); fotoDe("celular"); break; } if (feito) { acao = Celular::NOTEBOOK; vai(); } break;
    case 2: if (t < 0.6f) break; ok(p.aberto() && !cel.aberto, "o notebook abre"); fotoDe("inicio"); vai(); break;
    case 3: m0 = dinheiro; h0 = hora; p.encomenda(); manda(cabe(2, false).c_str()); vai(); break;
    case 4: if (t > 1.6f && !feito) { feito = true; ok(p.tela == Programador::PENSANDO, "o Cláudio pensa antes de responder"); fotoDe("pensando"); break; } if (p.tela != Programador::RESPOSTA) break; ok(p.nTem == 2 && p.nPrecisa > 2 && p.podeCorrigir() && !p.testou, "percebe o que faltou no pedido"); fotoDe("faltou"); passo = 40; break;
    case 40: p.corrigir(); passo = 4; vai(); break; // depois da foto
    case 5: if (t < 0.4f) break; p.escrever(cabe(99, true).c_str()); fotoDe("escrevendo"); vai(); break;
    case 6: p.enviar(); vai(); break;
    case 7: if (p.tela != Programador::RESPOSTA) break; ok(p.nTem == p.nPrecisa && p.testou && !p.podeCorrigir(), "a correção completa o pedido"); fotoDe("pronto"); passo = 70; break;
    case 70: p.entregar(); passo = 7; vai(); break;
    case 8: if (t < 0.5f) break; std::printf("  recebeu R$ %.0f, %d pontos\n", double(dinheiro - m0), p.pontos); ok(dinheiro - m0 == p.ganho && p.ganho > 20 && p.ganho < 100 && p.projetos == 1, "o cliente paga"); ok(std::fabs(std::fmod(hora - h0 + 24.f, 24.f) - p.horas) < 0.1f, "o serviço leva uma hora de jogo"); m0 = dinheiro; p.encomenda(); manda("oi, tudo bem?"); vai(); break;
    case 9: if (p.tela != Programador::RESPOSTA) break; ok(p.nTem == 0 && !p.podeEntregar() && p.tentativa == 0, "conversar não gasta tentativa nem dá para entregar"); p.entregar(); ok(dinheiro == m0 && p.tela == Programador::RESPOSTA, "e não paga nada"); p.criarLivre(); p.escrever("tres blocos azuis"); fotoDe("criar"); vai(); break;
    case 10: p.abrir(); cr.limpar(); p.criarLivre(); vai(); break;
    case 11: // cada coisa, uma por vez, rodando na simulação
      if (t > 0.5f && !feito) { feito = true; manda(PEDE[k]); break; }
      if (feito && p.tela == Programador::RESPOSTA && tFoto == 0) { if (p.criar.quantos != QTD[k] || cr.quantas() != QTD[k]) { ok(false, NOME[k]); std::printf("  pediu %d, fez %d\n", p.criar.quantos, cr.quantas()); } tFoto = t; }
      if (tFoto > 0 && !tirou && t > tFoto + 2.f) { tirou = true; fotoDe(NOME[k]); break; }
      if (tirou) { tirou = false; cr.limpar(); p.corrigir(); t = 0; feito = false; tFoto = 0; if (++k == 11) { ok(true, "as 11 coisas pedidas por escrito rodam na simulação"); vai(); } } break;
    case 12: { int n = 0; for (int i = 0; i < 4; ++i) n += cr.por(Programador::BLOCO + i, 3, 1.f, Color{47, 111, 224, 255}, "OI"); ok(n == Simulador::MAX && cr.quantas() == n, "no máximo 10 coisas na cena");
      const std::string b = p.salvo(); Programador z; z.abrirSalvo(b); ok(z.pontos == p.pontos && z.projetos == p.projetos && p.pontos > 0, "a carreira fica salva"); manda("faça chover"); vai(); } break;
    case 13: if (p.tela != Programador::RESPOSTA) break; if (!feito) { feito = true; tFoto = t; } if (t < tFoto + 1.f) break; ok(cr.chuva > 0, "chove só na simulação"); fotoDe("cheia"); p.corrigir(); manda("apague tudo"); vai(); break;
    case 14: if (p.tela != Programador::RESPOSTA) break; ok(cr.vazio(), "apaga a cena quando pede"); p.corrigir(); manda("cria um carro de verdade na rua"); vai(); break;
    case 15: if (p.tela != Programador::RESPOSTA) break; ok(p.falou && cr.vazio(), "não faz coisa de verdade: explica e oferece simular"); fotoDe("conversa"); passo = 150; break;
    case 150: p.corrigir(); manda("quem é você?"); passo = 15; vai(); break;
    case 16: if (p.tela != Programador::RESPOSTA) break; ok(p.falou, "conversa quando perguntam quem ele é"); vai(); break;
    default: fim = true; break;
    }
  }
  bool aquece() const { return ligado; }
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  int passo = 0, falhas = 0, k = 0; float t = 0, m0 = 0, h0 = 0, tFoto = 0; bool feito = false, tirou = false;
};
