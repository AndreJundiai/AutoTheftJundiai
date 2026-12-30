#pragma once
#include "game/Interiores.hpp"
#include "game/Player.hpp"
#include "map/Streamer.hpp"
#include "ui/Passatempos.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
/**
 * TESTE DOS PASSATEMPOS (ATJ_PASSATEMPOS=1 com --teste-mapa): regras do truco e da sinuca em muitas partidas simuladas; depois abre a tela, paga a ficha, dá uma
 * tacada pela barra e joga uma carta pelo toque, confere prêmio e jogo salvo. Fotos: passatempo-*.png.
 */
struct RoteiroPassatempos {
  bool ligado = false, fim = false, pronta = false; char foto[40] = ""; Passatempos::Entrada e{}; // toque simulado do quadro
  bool aperta = false; // botão E deste quadro
  void quadro(float dt, float simT, float &din, Passatempos &p, Player &pl, const Streamer &m, const Interiores &in) {
    e = {}; aperta = false; if (simT < 3.f || fim || pronta) return; t += dt; const auto vai = [&] { ++passo; t = 0; }; const auto fotoDe = [&](const char *n) { std::snprintf(foto, sizeof foto, "passatempo-%s.png", n); pronta = true; };
    const auto ok = [&](bool v, const char *n) { std::printf("passatempos: %-58s %s\n", n, v ? "ok" : "FALHOU"); std::fflush(stdout); falhas += !v; };
    if (t > 60.f) { ok(false, "passo sem resposta"); std::printf("  parou no passo %d\n", passo); fim = true; return; }
    switch (passo) {
    case 0: { // regras do truco
      using V = std::array<int, 3>; ok(Truco::resultado(V{0, 0, -1}) == 0 && Truco::resultado(V{0, 1, -1}) == -1 && Truco::resultado(V{0, 1, 1}) == 1 && Truco::resultado(V{2, 1, -1}) == 1 && Truco::resultado(V{1, 2, -1}) == 1 && Truco::resultado(V{0, 1, 2}) == 0 && Truco::resultado(V{2, 2, 0}) == 0 && Truco::resultado(V{2, 2, 2}) == 2, "vazas e empates do truco");
      Truco q; q.vira = 9 * 4; const bool gira = q.manilha() == 0 && q.forca(3) > q.forca(2) && q.forca(0) > q.forca(9 * 4 + 3); q.vira = 4; ok(gira && q.manilha() == 2 && q.forca(8) == 10 && q.forca(9 * 4) == 9, "manilha é a carta depois da vira, com a ordem dos naipes");
      int venci = 0, acabou = 0, limite = 0; bool certo = true; unsigned r = 5; const auto sorte = [&] { r = r * 1664525u + 1013904223u; return r >> 16; };
      for (int g = 0; g < 200; ++g) { Truco j; j.comecar(unsigned(g) * 977u + 3u); int k = 0; for (; k < 60000 && j.fase != Truco::ACABOU; ++k) { j.update(0.1f); if (j.fase == Truco::JOGAR) { if (sorte() % 12 == 0) j.pedir(); if (j.fase == Truco::JOGAR) for (int c = 0; c < 3; ++c) if (j.jogar(c)) break; } else if (j.fase == Truco::RESPONDER) j.responder(int(sorte() % 3)); else if (j.fase == Truco::ONZE) j.onze(sorte() % 3 != 0);
          certo = certo && j.pontos[0] <= 12 && j.pontos[1] <= 12 && (j.vale == 1 || j.vale == 3 || j.vale == 6 || j.vale == 9 || j.vale == 12); } acabou += j.fase == Truco::ACABOU; venci += j.venceu == 0; limite = std::max(limite, k); }
      ok(acabou == 200 && certo, "200 partidas de truco terminam com pontos certos"); std::printf("  jogando sem pensar, ganha %d de 200\n", venci); ok(venci > 10 && venci < 110, "o adversário joga melhor que a sorte, mas perde às vezes"); vai(); } break;
    case 1: { // sinuca: um robô simples contra os três níveis
      int fimDe = 0, venceu[3] = {}; bool dentro = true; float maisLonga = 0; for (int g = 0; g < 12; ++g) { Sinuca s; s.comecar(unsigned(g) * 131u + 9u, g % 3); int tac = 0; float roda = 0; for (int k = 0; k < 120000 && s.fase != Sinuca::ACABOU; ++k) { s.update(1.f / 30.f); if (s.fase == Sinuca::ROLANDO) roda += 1.f / 30.f; else { maisLonga = std::max(maisLonga, roda); roda = 0; }
            if (s.fase == Sinuca::MIRA) { float a = 0; bool achou = false; for (int q = 0; q < 720 && !achou; ++q) { a = float((q * 7 + tac * 13) % 720) * 0.00872665f; const auto m = s.mirar(a); achou = m.bola > 0 && (s.faltam(0) == 0 ? m.bola == Sinuca::PRETA : Sinuca::lado(m.bola) == 0); if (achou) { const auto b = std::size_t(m.bola); bool boca = false; for (int c = 0; c < 6; ++c) { const float bx = Sinuca::bocaX(c) - s.x[b], by = Sinuca::bocaY(c) - s.y[b], d = std::hypot(bx, by); boca |= (bx * m.dx + by * m.dy) / d > 0.997f; } achou = boca || q > 600; } } s.tacar(a, 0.55f); ++tac; }
            for (std::size_t b = 0; b < std::size_t(Sinuca::N); ++b) dentro = dentro && (s.fora[b] || (s.x[b] > -0.05f && s.x[b] < Sinuca::C + 0.05f && s.y[b] > -0.05f && s.y[b] < Sinuca::L + 0.05f && std::isfinite(s.vx[b]))); } fimDe += s.fase == Sinuca::ACABOU; venceu[g % 3] += s.venceu == 0; }
      ok(fimDe == 12, "12 partidas de sinuca terminam"); ok(dentro, "nenhuma bola sai da mesa"); std::printf("  robô ganhou %d, %d e %d de 4 (fácil, médio, difícil); tacada mais longa %.1f s\n", venceu[0], venceu[1], venceu[2], double(maisLonga)); ok(maisLonga < 14.f, "as bolas param em tempo razoável"); din = std::max(din, 100.f); m0 = din; p.fixa = 4242; p.abrir(3); vai(); } break;
    case 2: if (t < 0.5f) break; ok(p.aberto(), "a tela do bar abre"); fotoDe("menu"); vai(); break;
    case 3: ok(p.comecar(Passatempos::J_SINUCA, din) && std::fabs(m0 - din - p.ficha) < 0.01f, "a ficha é cobrada"); vai(); break;
    case 4: if (t < 0.6f) break; p.ang = 0.02f; p.forca = 0.7f; fotoDe("sinuca"); vai(); break;
    case 5: if (p.sinuca.tacadas == 0) { ok(p.sinuca.tacar(p.ang, 0.8f), "a tacada sai"); } if (p.sinuca.fase == Sinuca::ROLANDO && t > 1.0f) { float anda = 0; for (std::size_t b = 1; b < std::size_t(Sinuca::N); ++b) anda += std::hypot(p.sinuca.vx[b], p.sinuca.vy[b]); ok(anda > 0, "as bolas se espalham"); fotoDe("tacada"); vai(); } break;
    case 6: if (p.sinuca.fase == Sinuca::ROLANDO || p.sinuca.fase == Sinuca::PENSANDO) { if (p.sinuca.vez == 1) adv = true; if (t < 55.f) break; } ok(p.sinuca.fase == Sinuca::MIRA || p.sinuca.fase == Sinuca::ACABOU || adv, "a vez passa e volta"); p.sinuca.fase = Sinuca::ACABOU; p.sinuca.venceu = 0; m0 = din; vai(); break;
    case 7: if (t < 0.4f) break; ok(std::fabs(din - m0 - p.premio) < 0.01f && p.placar[0].vitorias == 1, "a primeira vitória do dia paga o prêmio"); fotoDe("vitoria"); vai(); break;
    case 8: p.comecar(Passatempos::J_SINUCA, din); p.sinuca.fase = Sinuca::ACABOU; p.sinuca.venceu = 0; m0 = din; vai(); break;
    case 9: if (t < 0.3f) break; ok(din == m0 && p.placar[0].vitorias == 2, "a segunda no mesmo dia não paga de novo"); p.comecar(Passatempos::J_TRUCO, din); vai(); break;
    case 10: if (t < 0.6f) break; fotoDe("truco"); vai(); break;
    case 11: if (p.truco.fase != Truco::JOGAR) break; if (!pediu) { pediu = true; ok(p.truco.pedir() && p.truco.fase == Truco::ESPERA, "pedir truco espera a resposta"); break; } ok(true, "a vez volta depois da resposta"); vai(); break;
    case 12: if (p.truco.fase == Truco::JOGAR) for (int c = 0; c < 3; ++c) if (p.truco.jogar(c)) break; if (p.truco.fase == Truco::RESPONDER) p.truco.responder(1); if (p.truco.fase == Truco::ONZE) p.truco.onze(true); if (p.truco.fase == Truco::FIM_VAZA && !viu) { viu = true; fotoDe("vaza"); } if (viu && p.truco.pontos[0] + p.truco.pontos[1] > 0) { ok(true, "a mão termina e marca pontos"); vai(); } break;
    case 13: { const std::string s = p.salvo(); Passatempos n; n.abrirSalvo(s); ok(n.salvo() == s && s.find(' ') == std::string::npos && s.size() < 100, "placar volta do jogo salvo"); n.abrirSalvo("lixo;::"); ok(n.placar[0].vitorias == 0, "jogo salvo estragado começa do zero"); p.fechar(); ok(!p.aberto(), "a tela fecha"); vai(); } break;
    case 14: { // de verdade: entra num bar da cidade e aperta E
      const InteriorInfo *b = nullptr; int q = 0; m.forEachInterior([&](const InteriorInfo &i) { ++q; if (in.catalogo().tipos[std::size_t(i.tipo)].id == "bar" && (!b || std::hypot(i.portaX - pl.position().x, i.portaZ - pl.position().z) < std::hypot(b->portaX - pl.position().x, b->portaZ - pl.position().z))) b = &i; });
      if (!b) { if (t > 20.f) { ok(false, "há um bar no pedaço carregado"); std::printf("  %d interiores\n", q); fim = true; } break; }
      const float d = 1.5f + 0.5f * float(tenta % 4), l = 0.8f * float(tenta / 4) * (tenta & 1 ? 1.f : -1.f); pl.teleport(JPH::RVec3(b->portaX + b->nx * d - b->nz * l, b->chaoY + 0.2f, b->portaZ + b->nz * d + b->nx * l)); vai(); } break;
    case 15: if (t < 0.7f) break; if (in.atual() && in.catalogo().tipos[std::size_t(in.atual()->tipo)].id == "bar" && !in.dica(pl.position().x, pl.position().z)) { std::printf("  bar: %s\n", in.dentroDe()); fotoDe("bar"); vai(); } else if (++tenta < 16) { passo = 14; t = 0; } else { ok(false, "ficar de pé dentro do bar"); fim = true; } break;
    case 16: if (t < 0.2f) break; aperta = true; vai(); break;
    default: if (t < 0.3f) break; ok(p.aberto() && p.tela == Passatempos::MENU, "dentro do bar, o botão E abre os jogos"); p.fechar(); fim = true; }
  }
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  int tenta = 0, passo = 0, falhas = 0; float t = 0, m0 = 0; bool adv = false, pediu = false, viu = false;
};
