#pragma once
#include "core/Entrada.hpp"
#include "game/EnterExit.hpp"
#include "game/Hospital.hpp"
#include "game/Player.hpp"
#include "game/Portas.hpp"
#include "game/Salas.hpp"
#include "game/Transicao.hpp"
#include "map/Streamer.hpp"
#include "ui/Painel.hpp"
#include <cmath>
#include <cstdio>
/**
 * TESTE DA MORTE E DO HOSPITAL (ATJ_HOSPITAL=1 com --teste-mapa): dano leve (alta na hora), passeio por dentro com pacientes e equipe, sair e entrar
 * pela porta, internação (os dias passam, vida cheia) e sair pagando sem dinheiro (dívida, 60% da vida). Fotos: hospital-*.png.
 */
struct RoteiroHospital {
  bool ligado = false, fim = false, pronta = false; int escolha = 0; char foto[32] = "";
  void quadro(float dt, float simT, FrameInput &in, float &vida, float &dinheiro, float &divida, float hora, int dia, Player &pl, EnterExit &ee, Vehicle *carros, Hospital &h, Salas &s, Painel &pn, Transicao &tz, const Portas &po, Physics &phys, Streamer &m) {
    (void)ee; (void)carros; (void)phys;
    if (simT < 3.f || fim || (m.pending() > 0 && passo == 0)) return;
    t += dt; const auto vai = [&] { ++passo; t = 0; }; const auto fotoDe = [&](const char *n) { std::snprintf(foto, sizeof foto, "hospital-%s.png", n); pronta = true; };
    const auto leva = [&](float u, float v, float yaw) { const Vector3 e = s.de().entrada; pl.teleport(JPH::RVec3(e.x + u, e.y, e.z + v - 1.6f)); pl.heading = yaw; };
    const auto ok = [&](bool c, const char *n) { std::printf("hospital: %-46s %s\n", n, c ? "ok" : "FALHOU"); std::fflush(stdout); falhas += !c; };
    if (t > 60.f) { ok(false, "passo sem resposta"); std::printf("  parou no passo %d\n", passo); fim = true; return; }
    switch (passo) {
    case 0: dinheiro = 1000; divida = 0; h.machucou(Hospital::BRIGA, 20); vida = 0; vai(); break;
    case 1: if (pn.aberto() && tz.preto <= 0) { ok(!h.grave && s.ativa(), "dano leve: acorda na cama, alta na hora"); fotoDe("acordou"); vai(); } break;
    case 2: if (t > 0.5f) { escolha = 1; vai(); } break;
    case 3: if (t > 0.5f) { ok(std::fabs(dinheiro - 940.f) < 1 && vida > 80 && !h.ocupado(), "conta pequena e vida de volta"); std::printf("hospital: %d pessoas dentro\n", s.vivos()); fotoDe("quarto"); vai(); } break;
    case 4: leva(0, 9.5f, 0); if (t > 1.2f) { fotoDe("corredor"); vai(); } break;
    case 5: leva(-0.5f, 1.8f, 0); if (t > 1.2f) { fotoDe("recepcao"); vai(); } break;
    case 6: leva(4.6f, 15.8f, 3.14f); if (t > 14.f) { fotoDe("emergencia"); vai(); } break;
    case 7: leva(-3.f, 10.2f, -1.57f); if (t > 1.2f) { fotoDe("quarto1"); vai(); } break;
    case 8: ok(s.tosses > 0 && s.vivos() >= 14, "pacientes tossindo, equipe e público"); leva(0, 1.0f, 3.14f); vai(); break;
    case 9: if (t > 0.3f && t < 0.3f + 1.5f * dt) in.pressE = true; if (t > 1.f && !tz.ativa()) { ok(!s.ativa() && std::fabs(pl.position().y - m.height(pl.position().x, pl.position().z)) < 1.5f, "sair pela porta"); vai(); } break;
    case 10: if (t > 1.5f) { ok(po.p[0].ok, "porta do hospital na rua"); if (!po.p[0].ok) { fim = true; break; } pl.teleport(JPH::RVec3(po.p[0].x, m.height(po.p[0].x, po.p[0].z) + 0.3f, po.p[0].z)); fotoDe("porta"); vai(); } break;
    case 11: if (t > 0.5f && t < 0.5f + 1.5f * dt) in.pressE = true; if (t > 1.5f && !tz.ativa()) { ok(s.ativa(), "entrar pela porta"); dinheiro = 1000; dia0 = dia; hora0 = hora; h.machucou(Hospital::ATROPELADO, 20); vida = 0; vai(); } break;
    case 12: if (pn.aberto() && tz.preto <= 0) { ok(h.grave && h.dias == 4 && h.contaSair() > h.contaFicar(), "atropelamento forte: 4 dias; sair custa mais"); fotoDe("escolha"); dia0 = dia; hora0 = hora; vai(); } break;
    case 13: if (t > 0.5f) { escolha = 1; vai(); } break;
    case 14: if (t > 1.6f && !viu) { viu = true; fotoDe("dias"); } if (!h.ocupado()) { ok(std::fabs(float(dia - dia0) * 24.f + hora - hora0 - 96.f) < 0.2f && vida >= 100 && std::fabs(dinheiro - 640.f) < 1, "internado: 4 dias no relógio, vida cheia"); dinheiro = 30; h.machucou(Hospital::QUEDA, 11); vida = 0; vai(); } break;
    case 15: if (pn.aberto() && tz.preto <= 0) { escolha = 2; conta = h.contaSair(); vai(); } break;
    case 16: if (t > 0.5f) { ok(std::fabs(vida - 60.f) < 1 && dinheiro < 0.01f && std::fabs(divida - (conta - 30.f)) < 1, "sair agora sem dinheiro: 60% da vida e dívida"); std::printf("hospital: dívida R$ %.0f\n", double(divida)); fim = true; } break;
    }
  }
  /** Meio segundo desenhado antes da foto da emergência: as poses se misturam entre quadros. */
  bool aquece() const { return passo == 6 && t > 13.3f; }
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  int passo = 0, falhas = 0, dia0 = 0; float t = 0, hora0 = 0, conta = 0; bool viu = false;
};
