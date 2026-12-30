#pragma once
#include "game/Programador.hpp"
#include "ui/Celular.hpp"
#include "ui/Notebook.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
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
    case 1: if (t > 0.8f && !feito) { feito = true; ok(cel.tem(Celular::NOTEBOOK), "o celular tem o Craudinho Códi"); fotoDe("celular"); break; } if (feito) { acao = Celular::NOTEBOOK; vai(); } break;
    case 2: if (t < 0.6f) break; ok(p.aberto() && !cel.aberto, "o notebook abre"); fotoDe("inicio"); vai(); break;
    case 3: m0 = dinheiro; h0 = hora; p.encomenda(); manda(cabe(2, false).c_str()); vai(); break;
    case 4: if (t > 1.6f && !feito) { feito = true; ok(p.tela == Programador::PENSANDO, "o Craudinho pensa antes de responder"); fotoDe("pensando"); break; } if (p.tela != Programador::RESPOSTA) break; ok(p.nTem == 2 && p.nPrecisa > 2 && p.podeCorrigir() && !p.testou, "percebe o que faltou no pedido"); fotoDe("faltou"); passo = 40; break;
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
    // ---- conversa: dados do jogo, propostas e pistas ----
    case 17: { // pistas: o mapa de teste não tem missão, então o objetivo vem daqui
      p.mem = Aprendizado{}; p.conversarTela(); Celular::Dados c; c.missao = "Na cola"; c.objetivo = "Siga o carro sem ser visto"; Assistente::Mundo m; m.cel = &c; m.missoes = 50; m.distMissao = 420; m.dx = 400; static const Guia vazio; m.guia = &vazio; const Imoveis semCasas; m.imoveis = &semCasas; std::string r[4];
      for (int i = 0; i < 4; ++i) { if (i == 3) c.objetivo = "Leve a carga"; p.as.perguntar("me dá uma pista da missão", m, p.mem, p.mv, p.nomePalavra, p.nomeRamo); r[i] = p.as.fala; std::printf("  %s\n", p.as.fala); }
      ok(r[0].find("Pista 1") == 0 && r[0].find("420") == std::string::npos && r[1].find("Pista 2") == 0 && r[2].find("Pista 3") == 0 && r[2].find("420 m") != std::string::npos && r[2].find("leste") != std::string::npos, "três pistas da missão, cada uma mais clara"); ok(r[3].find("Pista 1") == 0, "objetivo novo recomeça as pistas"); vai(); } break;
    case 18: { // uma pergunta por vez: { pergunta, o que tem de aparecer na resposta, proposta esperada }
      static const struct { const char *q, *tem; int prop; } P[] = {{"Quanto dinheiro eu tenho?", "R$", 0}, {"Onde fica o hospital?", "ospital", -1}, {"não", "não mexi", 0}, {"Onde fica o parque da uva", "Parque da Uva", Assistente::GPS_GUIA}, {"deixa pra lá", "não mexi", 0}, {"Que casa eu consigo comprar?", "R$", 0}, {"Quanto eu devo?", "dev", 0}, {"Como ganho dinheiro?", "Programar", -1}, {"O que tem de novo?", "Ubora", 0}, {"Que horas são?", "dia", 0}, {"Qual mundo é melhor?", "feliz", 0}, {"O que aconteceu na Jundiaí do futuro?", "do futuro", 0}, {"E se acabar a gasolina?", "gasolina", Assistente::TESTAR}, {"sim", "Mudei a regra", 0}, {"Quem é o Prado?", "Prado", 0}, {"Qual a capital da França?", "não conheço", 0}, {"O que você aprendeu?", "padrões", 0}, {"O que falta para você evoluir?", "Estagiário", 0}};
      constexpr int N = int(sizeof P / sizeof P[0]);
      if (!feito) { feito = true; dm = dinheiro; manda(P[k2].q); break; }
      if (t < 0.15f) break;
      const bool certo = std::strstr(p.as.fala, P[k2].tem) && (P[k2].prop < 0 || p.as.proposta == P[k2].prop) && dinheiro == dm; if (!certo || std::getenv("ATJ_VERBOSO")) std::printf("  \"%s\" -> %s (proposta %d)\n", P[k2].q, p.as.fala, p.as.proposta); erros += !certo;
      if (k2 == 3) fotoDe("proposta"); if (k2 == 13) { ok(p.mv.tem(p.mv.mundos[0], Multiverso::SEM_GASOLINA) && p.mv.mundos[0].testando == Multiverso::SEM_GASOLINA, "com o sim, muda a regra do mundo e mede"); }
      t = 0; feito = false; if (++k2 == N) { ok(erros == 0, "responde com os dados do jogo e não gasta sem o sim"); vai(); } } break;
    case 19: { // aprende uma palavra do jogador
      auto &e = p.encomendas; int c = -1; for (std::size_t i = 0; i < e.size(); ++i) if (e[i].cliente == "Barbeiro Tião") c = int(i); bool ap = false;
      for (int v = 0; v < 2; ++v) { p.encomendaDe(c); manda("um aplicativo para celular com caderninho"); for (int i = 0; i < 200 && p.tela == Programador::PENSANDO; ++i) p.update(0.05f); p.corrigir(); manda("com agenda de horários"); for (int i = 0; i < 200 && p.tela == Programador::PENSANDO; ++i) p.update(0.05f); }
      p.encomendaDe(c); manda("um aplicativo para celular com caderninho"); for (int i = 0; i < 200 && p.tela == Programador::PENSANDO; ++i) p.update(0.05f); ap = p.nTem == p.nPrecisa; ok(ap && p.mem.vocabulario() == 1, "aprende sozinho uma palavra do jogador"); vai(); } break;
    case 20: { // muitas páginas: os padrões aparecem sem ninguém escrever
      int maior = 0; for (int n = 0; n < 60; ++n) { p.encomenda(); manda(cabe(99, true).c_str()); for (int i = 0; i < 200 && p.tela == Programador::PENSANDO; ++i) p.update(0.05f); if (p.nTem != p.nPrecisa) { ++maior; std::printf("  %s: %s\n", p.atual()->cliente.c_str(), p.atual()->pedido.c_str()); } p.entregar(); p.update(0.f); }
      int certos = 0, tot = 0; for (int a = 0; a < int(p.ramos.size()); ++a) for (int b = 0; b < int(p.palavras.size()); ++b) if (p.mem.sabe(a, b)) { ++tot; certos += p.ramos[std::size_t(a)].gosta[std::size_t(b)] >= 0.45f; }
      std::printf("  60 páginas: %d padrões, %d batem com o gosto escondido, %d visitantes, fase %d\n", tot, certos, p.mem.visitantes, p.as.fase); ok(maior == 0, "clientes sorteados: dá para atender todos"); ok(tot >= 10 && certos * 10 >= tot * 8, "descobre os padrões dos clientes"); ok(p.as.fase >= Assistente::PROFESSOR && p.as.fase < Assistente::SINGULARIDADE, "evolui, mas ainda não é a singularidade"); p.aprendiTela(); vai(); } break;
    case 21: if (t < 0.4f) break; fotoDe("aprendeu"); vai(); break;
    case 22: p.mundosTela(); p.mundo = 1; vai(); break;
    case 23: if (t > 1.2f && !feito) { feito = true; p.mundo = k3; fotoDe(TextFormat("mundo-%d", k3)); break; } if (feito) { if (++k3 == int(p.mv.mundos.size())) vai(); else { p.mundo = k3; t = 0; feito = false; } } break;
    case 24: { // o Craudinho testa as regras sozinho até tirar todas as conclusões duas vezes
      p.mundo = 0; for (int r = 0; r < Multiverso::REGRAS; ++r) if (p.mv.tem(p.mv.mundos[0], r)) p.mv.mudar(0, r); for (int i = 0; i < 20; ++i) p.mv.dia(); p.experimentar = true; const int regras = p.mv.mundos[0].regras; int dias = 0; while (p.tela == Programador::MUNDOS && dias < 600) { p.update(1.01f); ++dias; }
      for (int r = 0; r < Multiverso::REGRAS; ++r) { const auto &e = p.mv.aprendeu[std::size_t(r)]; std::printf("  %-28s x%d  humor %+.0f dinheiro %+.0f ar %+.0f transito %+.0f movimento %+.0f\n", p.mv.regras[std::size_t(r)].c_str(), e.vezes, double(e.media(0)), double(e.media(1)), double(e.media(2)), double(e.media(3)), double(e.media(4))); }
      const auto &A = p.mv.aprendeu; ok(A[Multiverso::SEM_CARRO].media(Multiverso::AR) > 5 && A[Multiverso::SO_CHUVA].media(Multiverso::HUMOR) < 0 && A[Multiverso::FESTA].media(Multiverso::HUMOR) > 0, "as conclusões medidas fazem sentido"); ok(p.mv.mundos[0].regras == regras, "ele desfaz o que mudou para testar");
      std::printf("  singularidade em %d dias simulados\n", dias); ok(p.as.fase == Assistente::SINGULARIDADE && p.tela == Programador::FINAL, "chega à singularidade"); vai(); } break;
    case 25: for (int i = 0; i < 13 && t < 0.5f; ++i) p.update(1.f); if (t < 0.6f) break; fotoDe("singularidade"); vai(); break;
    case 26: { const std::string b = p.salvo(); Programador z; ok(b.find(' ') == std::string::npos && b.size() < 3900, "tudo o que aprendeu cabe no jogo salvo"); std::printf("  %d letras\n", int(b.size())); z = p; z.mem = Aprendizado{}; z.as.fase = 0; for (auto &e : z.mv.aprendeu) e = {}; z.abrirSalvo(b); ok(z.mem.padroes() == p.mem.padroes() && z.mem.vocabulario() == p.mem.vocabulario() && z.as.fase == p.as.fase && z.mv.conclusoes(2) == p.mv.conclusoes(2) && z.mv.mundos[2].dias == p.mv.mundos[2].dias, "e volta igual"); z.abrirSalvo("12:3:4"); ok(z.pontos == 12 && z.projetos == 3, "jogo salvo antigo continua abrindo"); p.inicio(); vai(); } break;
    case 27: if (t < 0.4f) break; fotoDe("inicio2"); vai(); break;
    default: fim = true; break;
    }
  }
  bool aquece() const { return ligado; }
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  int passo = 0, falhas = 0, k = 0, k2 = 0, k3 = 0, erros = 0;float dm = 0; float t = 0, m0 = 0, h0 = 0, tFoto = 0; bool feito = false, tirou = false;
};
