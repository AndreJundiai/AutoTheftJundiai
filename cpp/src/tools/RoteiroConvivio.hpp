#pragma once
#include "ai/Traffic.hpp"
#include "core/Entrada.hpp"
#include "game/Convivio.hpp"
#include "game/Interiores.hpp"
#include "game/Player.hpp"
#include "map/Streamer.hpp"
#include <cmath>
#include <cstdio>
/**
 * TESTE DO CONVÍVIO (ATJ_CONVIVIO=1 com --teste-mapa): numa loja de verdade do mapa, as pessoas cumprimentam, conversam,
 * viram para o jogador, reclamam de correria e, se ele bate, abaixam e chamam a polícia; quem sai antes da ligação escapa. Fotos: convivio-*.png.
 */
struct RoteiroConvivio {
  bool ligado = false, fim = false, pronta = false, temCam = false; char foto[32] = ""; Vector3 olho{}, alvo{};
  void quadro(float dt, float simT, FrameInput &in, float &camYaw, Player &pl, Interiores &i, const Convivio &c, Wanted &w, Streamer &m) {
    if (simT < 3.f || fim || (passo == 0 && m.pending() > 0)) return;
    t += dt; const auto vai = [&] { ++passo; t = 0; feito = false; }; const auto ok = [&](bool q, const char *n) { std::printf("convivio: %-52s %s\n", n, q ? "ok" : "FALHOU"); std::fflush(stdout); falhas += !q; };
    const auto fotoDe = [&](const char *n) { std::snprintf(foto, sizeof foto, "convivio-%s.png", n); pronta = true; };
    const auto poe = [&](float d) { pl.teleport(JPH::RVec3(px + nx * d, chao + 0.1f, pz + nz * d)); };
    if (t > 60.f) { ok(false, "passo sem resposta"); std::printf("  parou no passo %d\n", passo); fim = true; return; }
    const InteriorInfo *a = i.atual();
    switch (passo) {
    case 0: { float bd = 1e9f; const Vector3 p = pl.position(); // a loja mais perto com gente e com alguém em pé
      m.forEachInterior([&](const InteriorInfo &q) { const float d = std::hypot(q.portaX - p.x, q.portaZ - p.z); bool pe = false; for (int k = 0; k < i.presentes(q); ++k) pe |= q.vagas[k].pose == InteriorInfo::PARADO; if (pe && i.presentes(q) >= 3 && d < bd) { bd = d; px = q.portaX; pz = q.portaZ; nx = q.nx; nz = q.nz; chao = q.chaoY; sem = q.semente; } });
      ok(bd < 1e8f, "achou uma loja com gente"); if (bd > 1e8f) { fim = true; return; } poe(1.6f); w.level = 0; f0 = c.falas; vai(); break; }
    case 1: if (t > 3.f && !feito) { feito = true; ok(a && a->semente == sem && c.falas > f0, "o balcão cumprimenta quem entra"); fotoDe("cumprimento"); } if (t > 26.f) { ok(c.falas - f0 >= 3, "as pessoas conversam sobre o lugar"); vai(); } break;
    case 2: { if (!a) break; if (t < 2.f * dt) { q = -1; for (int k = 0; k < i.presentes(*a); ++k) if (a->vagas[k].pose == InteriorInfo::PARADO) q = k; if (q < 0) { ok(false, "alguém em pé"); vai(); break; } } // chega ao lado de quem está em pé
      const auto &g = a->vagas[q]; const Vector3 p = pl.position(); if (t < 0.1f) pl.teleport(JPH::RVec3(g.x + std::cos(g.yaw) * 1.1f, chao + 0.1f, g.z - std::sin(g.yaw) * 1.1f));
      if (t > 2.5f) { const auto k = i.cliente(*a, q); const float d = std::remainder(std::atan2(p.x - k.x, p.z - k.z) - k.yaw, 2.f * PI); ok(std::fabs(d) < 0.35f || std::hypot(p.x - k.x, p.z - k.z) > 1.8f, "quem está em pé vira para o jogador"); vai(); } break; }
    case 3: if (t < 2.f * dt) { poe(1.2f); f0 = c.broncas; } camYaw = std::atan2(nx, nz) + PI + (int(t / 1.1f) % 2 ? PI : 0.f); in.fwd = 1; in.run = true; // vai e volta correndo
      if (c.broncas > f0) { ok(true, "correr lá dentro leva bronca"); vai(); } else if (t > 20.f) { ok(false, "correr lá dentro leva bronca"); vai(); } break;
    case 4: if (t < 2.f * dt) { poe(1.6f); w.level = 0; } if (t > 1.f && !feito) { feito = true; in.golpe = true; } if (t > 2.6f && !viu) { viu = true; ok(i.susto > 0, "se alguém bate, as pessoas abaixam"); fotoDe("susto"); } if (viu && t > 3.f) { pl.teleport(JPH::RVec3(px - nx * 4.f, m.height(px - nx * 4.f, pz - nz * 4.f) + 0.3f, pz - nz * 4.f)); vai(); } break; // sai antes
    case 5: if (t > 8.f) { ok(w.level == 0, "quem sai antes da ligação escapa"); poe(1.6f); viu = false; vai(); } break;
    case 6: if (t > 1.f && !feito) { feito = true; in.golpe = true; } if (w.level > 0) { ok(true, "quem fica é denunciado"); fim = true; } else if (t > 12.f) { ok(false, "quem fica é denunciado"); fim = true; } break;
    }
    temCam = passo == 1 || passo == 4; if (temCam) { olho = {px + nx * 0.6f, chao + 2.1f, pz + nz * 0.6f}; if (a) alvo = {a->atX, chao + 1.f, a->atZ}; }
  }
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  int passo = 0, falhas = 0, f0 = 0, q = -1; float t = 0, px = 0, pz = 0, nx = 0, nz = 0, chao = 0; std::uint32_t sem = 0; bool feito = false, viu = false;
};
