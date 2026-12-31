#pragma once
#include "game/LagoVivo.hpp"
#include "game/Lazer.hpp"
#include "game/Player.hpp"
#include "map/Streamer.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
/**
 * TESTE DO LAZER (ATJ_LAZER=1 com --teste-mapa): acha o gramado do parque perto do começo e bate os cinco pênaltis; depois vai ao Parque da Cidade, chega à beira
 * do lago de verdade, pesca com os mesmos comandos do jogador, deixa um peixe escapar e confere pagamento, limite do dia e jogo salvo. Fotos: lazer-*.png.
 */
struct RoteiroLazer {
  const LagoVivo *vivo = nullptr; bool ligado = false, fim = false, pronta = false; char foto[32] = "";
  template <class Lugar> void quadro(float dt, float simT, FrameInput &in, float &din, Player &pl, Lazer &l, const Streamer &m, Lugar &&lugar) {
    if (simT < 3.f || fim || pronta) return; in = FrameInput{}; t += dt; const auto vai = [&] { ++passo; t = 0; }; const auto fotoDe = [&](const char *n) { std::snprintf(foto, sizeof foto, "lazer-%s.png", n); pronta = true; };
    const auto ok = [&](bool v, const char *n) { std::printf("lazer: %-60s %s\n", n, v ? "ok" : "FALHOU"); std::fflush(stdout); falhas += !v; }; const auto por = [&](float x, float z) { pl.teleport(JPH::RVec3(x, m.height(x, z) + 0.3f, z)); };
    if (t > 200.f) { ok(false, "passo sem resposta"); std::printf("  parou no passo %d (fase %d, blocos por vir %d)\n", passo, l.fase, m.pending()); fim = true; return; }
    switch (passo) {
    case 0: { int g = 0; for (int k = 0; k < 400; ++k) { const float x = -2.8f + 5.6f * float(k % 20) / 19.f, y = 0.2f + 2.2f * float(k / 20) / 19.f; g += Lazer::defende(x, y, 0.f); } ok(Lazer::defende(0, 1, 0) && !Lazer::defende(2.3f, 0.3f, 0) && !Lazer::defende(-2.3f, 1.9f, -1.65f) && g > 40 && g < 160, "o goleiro alcança o meio e perde nos cantos"); vai(); } break;
    case 1: { const ParqueInfo *p = nullptr; float bd = 1e9f; const Vector3 e = pl.position(); int n = 0; m.forEachParque([&](const ParqueInfo &q) { ++n; const float d = std::hypot(q.cx - e.x, q.cz - e.z); if (d < bd && d > pulo) { bd = d; p = &q; } }); if (!p) { if (t > 40.f || pulo > 0) { ok(false, "há um parque com gramado livre"); std::printf("  %d parques\n", n); passo = 6; t = 0; } break; } pulo = bd; por(p->pracaX + 9.f, p->pracaZ); vai(); } break;
    case 2: if (l.temGol) { ok(true, "o parque tem gramado livre para o gol"); std::printf("  parque a %.0f m do começo\n", double(pulo)); por(l.golX + l.gdx * Lazer::MARCA + 0.5f, l.golZ + l.gdz * Lazer::MARCA); vai(); } else if (t > 25.f) { passo = 1; t = 0; } break;
    case 3: if (t < 1.f) break; if (!feito) { feito = true; ok(l.dica() && !l.temAgua, "perto da bola aparece a dica"); fotoDe("gol"); break; } in.pressE = true; din0 = din; feito = false; vai(); break;
    case 4: if (t < 0.4f) break; if (!feito) { feito = true; ok(l.jogo == Lazer::FUTEBOL, "E começa a disputa"); } if (const float a = std::fabs(l.ladoEm(dt)); l.fase == Lazer::LADO && t0 > 0.35f && a > 0.7f && a < 0.93f) in.pressE = true; /* mira pelo relógio do jogo: com poucos quadros por segundo, um relógio à parte erra o gol */ if (l.fase == Lazer::ALTURA && !viu) { viu = true; fotoDe("mira"); }
      if (const float a = l.alturaEm(dt); l.fase == Lazer::ALTURA && t0 > 0.2f && a > 0.82f && a < 0.93f) in.pressE = true; if (l.fase == Lazer::VOA && t0 > 0.42f && !voou) { voou = true; fotoDe("chute"); } t0 = l.fase == antes ? t0 + dt : 0; antes = l.fase; if (l.fase == Lazer::FIM && t0 > 0.3f) { ok(l.cobranca == Lazer::COBRANCAS && l.gols >= Lazer::PRECISA, "cinco cobranças, e chute no canto alto entra"); std::printf("  %d gols\n", l.gols); ok(std::fabs(din - din0 - (l.gols >= Lazer::PRECISA ? l.premio : 0.f)) < 0.01f, "o prêmio sai só com três gols"); fotoDe("fim"); vai(); } break;
    case 5: if (t < 1.2f) break; if (l.ocupado()) { in.pressE = true; break; } ok(true, "a disputa termina e devolve o controle"); vai(); break;
    case 6: { float x, z; if (!lugar("parque-cidade", x, z)) break; por(x, z); lx = x; lz = z; vai(); } break;
    case 7: { por(lx, lz); if (t < 4.f || m.pending() > 0 || !m.ready(lx, lz)) break; float bd = 1e9f, bx = 0, bz = 0; for (int r = 1; r < 110; ++r) for (int k = 0; k < 48; ++k) { const float a = 0.1308997f * float(k), x = lx + std::sin(a) * 5.f * float(r), z = lz + std::cos(a) * 5.f * float(r); const float d = 5.f * float(r); if (d < bd && m.naAgua(x, z)) { bd = d; bx = x; bz = z; } }
      if (bd > 1e8f) { if (t > 60.f) { ok(false, "o Parque da Cidade tem lago"); fim = true; } break; } ok(true, "o Parque da Cidade tem lago"); std::printf("  água a %.0f m do meio do parque\n", double(bd)); // anda do lago para fora até a margem
      for (float s = 0; s < bd; s += 0.5f) { const float x = bx + (lx - bx) * s / bd, z = bz + (lz - bz) * s / bd; if (!m.naAgua(x, z)) { mx = x + (lx - bx) / bd * 1.2f; mz = z + (lz - bz) / bd * 1.2f; break; } } por(mx, mz); vai(); } break;
    case 8: if (t < 1.5f) break; if (!l.dica()) { if (t > 6.f) { ok(false, "na margem aparece a dica de pescar"); fim = true; } break; } ok(l.temAgua, "na margem aparece a dica de pescar"); in.pressE = true; vai(); break;
    case 9: { ok(l.jogo == Lazer::PESCA, "E começa a pescaria"); din0 = din; n0 = l.peixes; vai(); } break;
    case 10: // pesca como uma pessoa: lança, espera, puxa e cuida da linha
      if (l.fase != antes) { antes = l.fase; t0 = 0; } else t0 += dt; if (l.fase == Lazer::LANCA && t0 > 0.6f) { in.pressE = true; ++lances; } if (l.fase == Lazer::ESPERA && t0 > 1.2f && !espera) { espera = true; fotoDe("boia"); } if (l.fase == Lazer::FISGA && t0 > 0.45f) { if (!perdeu) { if (t0 > 1.f) perdeu = true; } else in.pressE = true; }
      if (l.fase == Lazer::BRIGA) { puxa = puxa ? l.tensao < 0.72f : l.tensao < 0.35f; in.fwd = puxa ? -1.f : 0.f; if (t0 > 1.f && !brigou) { brigou = true; fotoDe("briga"); } } if (l.fase == Lazer::PEIXE && t0 > 0.4f) { ok(l.peixes == n0 + 1, "quem perde a hora lança de novo e depois pega o peixe"); std::printf("  %s de %.2f kg depois de %d lances\n", Lazer::ESPECIE[l.especie].nome, double(l.peso), lances); ok(perdeu && din > din0 && din - din0 <= 73.f, "o clube paga pelo peso"); fotoDe("peixe"); vai(); } break;
    case 11: if (t < 1.f) break; l.pagos = l.peixesDia; din0 = din; in.pressE = true; vai(); break;
    case 12: if (l.fase != antes) { antes = l.fase; t0 = 0; } else t0 += dt; if (l.fase == Lazer::LANCA && t0 > 0.6f) in.pressE = true; if (l.fase == Lazer::FISGA && t0 > 0.3f) in.pressE = true; if (l.fase == Lazer::BRIGA) { puxa = puxa ? l.tensao < 0.72f : l.tensao < 0.35f; in.fwd = puxa ? -1.f : 0.f; }
      if (l.fase == Lazer::PEIXE && t0 > 0.4f && l.peixes > n0 + 1) { ok(din == din0, "depois do limite do dia não paga"); vai(); } break;
    case 13: in.pressE = t < dt * 1.5f; if (t > 1.f) in.fwd = 1.f; if (!l.ocupado()) { ok(true, "andar para a frente guarda a vara"); ok(vivo && vivo->pronto(), "o lago tem píer, barcos e gente"); vai(); } break;
    default: { const std::string s = l.salvo(); Lazer n; n.abrirSalvo("1:2:3;0:0:-1;" + s); ok(n.salvo() == s && s.find(' ') == std::string::npos && s.size() < 90, "recordes voltam do jogo salvo"); Lazer q; q.abrirSalvo("|x:1"); ok(q.salvo().empty(), "jogo salvo estragado começa do zero"); fim = true; } }
  }
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  int passo = 0, falhas = 0, antes = -1, n0 = 0, lances = 0; float t = 0, t0 = 0, din0 = 0, lx = 0, lz = 0, mx = 0, mz = 0, pulo = -1; bool feito = false, viu = false, voou = false, espera = false, perdeu = false, brigou = false, puxa = false;
};
