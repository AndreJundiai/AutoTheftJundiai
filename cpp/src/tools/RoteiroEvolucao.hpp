#pragma once
#include "game/Evolucao.hpp"
#include "game/Fome.hpp"
#include "game/Player.hpp"
#include "core/Entrada.hpp"
#include "ui/Celular.hpp"
#include <cmath>
#include <cstdio>
/**
 * TESTE DA EVOLUÇÃO (ATJ_EVOLUCAO=1 com --teste-mapa): zero não muda nada do jogo de antes; usar sobe, bater atrasa, comer demais ou de menos muda o corpo e volta;
 * o treino premia quem acerta o ritmo; correr de verdade pela rua sobe o fôlego; a tela do celular mostra. Fotos: evolucao-*.png.
 */
struct RoteiroEvolucao {
  bool ligado = false, fim = false, pronta = false; char foto[32] = "";
  void quadro(float dt, float simT, FrameInput &in, float &camYaw, Player &pl, Evolucao &e, Celular &cel) {
    if (simT < 3.f || fim || pronta) return; in = FrameInput{}; t += dt; const auto vai = [&] { ++passo; t = 0; }; const auto fotoDe = [&](const char *n) { std::snprintf(foto, sizeof foto, "evolucao-%s.png", n); pronta = true; };
    const auto ok = [&](bool v, const char *n) { std::printf("evolucao: %-58s %s\n", n, v ? "ok" : "FALHOU"); std::fflush(stdout); falhas += !v; }; const auto perto = [](float a, float b) { return std::fabs(a - b) < 1e-3f; };
    switch (passo) {
    case 0: { Evolucao a; ok(perto(a.disparada(), 1) && perto(a.cansa(), 1) && perto(a.golpe(), 1) && perto(a.pneu(false), 1) && perto(a.pneu(true), 1) && perto(a.pagamento(), 1) && perto(a.largura(), 1) && a.salvo().empty(), "do zero, o jogo é o mesmo de antes");
      Evolucao::Quadro q; q.relogio = 1; a.update(q); q.correu = 0.1f; for (int k = 0; k < 100000; ++k) a.update(q); ok(a.nivel(Evolucao::FOLEGO) >= 2 && a.disparada() > 1.01f && a.cansa() < 1.f && a.subiu() == Evolucao::FOLEGO && a.subiu() < 0, "dez quilômetros correndo sobem o fôlego"); std::printf("  fôlego %.1f\n", double(a.xp[0]));
      Evolucao b, c; q = {}; q.relogio = 1; q.carro = 0.5f; for (int k = 0; k < 40000; ++k) { b.update(q); c.update(q); if (k % 200 == 0) c.bateu(); } ok(b.nivel(Evolucao::DIRECAO) >= 2 && c.xp[Evolucao::DIRECAO] < 0.1f && b.xp[Evolucao::MOTO] <= 0, "dirigir sobe a direção; quem vive batendo não aprende"); std::printf("  direção %.1f em 20 km\n", double(b.xp[2]));
      Evolucao g; q = {}; q.sobra = 60; for (int k = 0; k < 10; ++k) { q.relogio = float(k); g.update(q); } ok(g.corpo > 0.9f && g.largura() > 1.06f && g.cansa() > 1.1f, "comer demais deixa mais cheio e cansa antes"); q.sobra = 0; for (int k = 10; k < 400; ++k) { q.relogio = float(k); g.update(q); } ok(std::fabs(g.corpo) < 0.02f, "comendo direito, volta ao normal"); q.fome = 0; for (int k = 400; k < 440; ++k) { q.relogio = float(k); g.update(q); } ok(g.corpo < -0.9f && g.largura() < 0.94f, "ficar sem comer emagrece");
      Fome f; f.nivel = 90; f.comer(30); ok(perto(f.sobra, 20) && perto(f.nivel, 100), "a barriga cheia avisa o que passou da conta"); for (float &x : g.xp) x = 100; ok(g.disparada() <= 1.101f && g.golpe() <= 1.351f && g.pneu(true) <= 1.061f && g.pagamento() <= 1.101f, "no máximo, a vantagem é pequena");
      Treino r; r.comecar(1); for (float s = 0; s < Treino::DURA; s += 1.f / 60.f) { r.update(1.f / 60.f); if (std::fabs(r.bola() - 0.78f) < 0.05f) r.aperta(); } Treino u; u.comecar(0); for (float s = 0; s < Treino::DURA; s += 1.f / 60.f) { u.update(1.f / 60.f); u.aperta(); } ok(r.pontos == Treino::REPS && u.pontos <= 1 && Treino::ganho(10, 0) > 2.f * Treino::ganho(0, 0) && Treino::ganho(10, 2) < Treino::ganho(0, 0), "o treino premia o ritmo, não quem aperta sem parar");
      Evolucao s; g.corpo = -0.5f; s.abrir(g.salvo()); ok(s.salvo() == g.salvo() && s.subiu() < 0, "volta do jogo salvo sem repetir os avisos"); s = {}; s.abrir("abc"); ok(s.salvo().empty(), "jogo salvo estragado começa do zero"); xp0 = e.xp[0]; x0 = pl.position().x; z0 = pl.position().z; vai(); } break;
    case 1: in.fwd = 1; in.run = true; if (int(t / 2.5f) % 2 != int((t - dt) / 2.5f) % 2) camYaw += 1.9f; if (t > 14.f) { ok(e.xp[0] > xp0 + 0.05f, "correr na rua sobe o fôlego"); std::printf("  fôlego +%.2f em 14 s\n", double(e.xp[0] - xp0)); e.xp = {47, 32, 58, 21, 76}; e.corpo = 1; vai(); } break;
    case 2: if (t < 0.6f) break; if (!feito) { feito = true; ok(pl.largo > 1.05f, "o corpo aparece mais cheio"); fotoDe("corpo"); break; } cel.abrir(); cel.tela = Celular::INICIO; vai(); break;
    case 3: if (t > 0.6f) { fotoDe("apps"); vai(); } break;
    case 4: cel.tela = Celular::EVOLUCAO; if (t > 0.6f) { fotoDe("tela"); vai(); } break;
    default: cel.aberto = false; fim = true; }
  }
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  int passo = 0, falhas = 0; float t = 0, xp0 = 0, x0 = 0, z0 = 0; bool feito = false;
};
