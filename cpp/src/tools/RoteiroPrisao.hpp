#pragma once
#include "core/Entrada.hpp"
#include "game/Interiores.hpp"
#include "game/Pena.hpp"
#include "game/Player.hpp"
#include "game/Policia.hpp"
#include "game/Portas.hpp"
#include "game/Salas.hpp"
#include "game/Transicao.hpp"
#include "map/Streamer.hpp"
#include "ui/Painel.hpp"
#include <cmath>
#include <cstdio>
/**
 * TESTE DA PRISÃO (ATJ_PRISAO=1 com --teste-mapa): crime comum termina na delegacia (com gente presa atrás da grade); crime extremamente grave leva à
 * penitenciária, com advogado (menos dias, dívida se faltar dinheiro) ou defensoria (de graça, mais dias); solto na portaria, sai andando. Fotos: prisao-*.png.
 */
struct RoteiroPrisao {
  bool ligado = false, fim = false, pronta = false, temCam = false; int escolha = 0; char foto[32] = ""; Vector3 olho{}, alvo{};
  void quadro(float dt, float simT, FrameInput &in, float &camYaw, float &vida, float &dinheiro, float &divida, float hora, int dia, Player &pl, const Policia &po, Wanted &w, const Pena &pe, const Interiores &it, const Salas &s, const Painel &pn, const Transicao &tz, const Portas &portas, Streamer &m) {
    if (simT < 3.f || fim || (passo == 0 && m.pending() > 0)) return;
    t += dt; vida = 100; const auto vai = [&] { ++passo; t = 0; feito = false; }; const auto fotoDe = [&](const char *n) { std::snprintf(foto, sizeof foto, "prisao-%s.png", n); pronta = true; };
    const auto ok = [&](bool c, const char *n) { std::printf("prisao: %-56s %s\n", n, c ? "ok" : "FALHOU"); std::fflush(stdout); falhas += !c; };
    const auto rende = [&](int estrelas) { // comete o crime e se entrega ao primeiro policial que chega
      const Vector3 q = pl.position(); if (w.level != estrelas) w.impor(estrelas); w.ux = q.x; w.uz = q.z; const Policia::Jogador j{q.x, q.y, q.z, 0, 0, true};
      if (!po.rendido() && po.podeRender(w, j)) in.pressE = int(t * 4) != int((t - dt) * 4);
      if (t > 8.f && !po.rendido() && !po.podeRender(w, j)) { // com 5 estrelas eles atiram de trás da viatura, a 20 ou 30 m: quem quer se render anda até o mais perto
        float bd = 1e9f; for (std::size_t k = 0; k < std::size_t(Policia::N); ++k) if (po.act[k]) if (const float d = std::hypot(po.x[k] - q.x, po.z[k] - q.z); d < bd) { bd = d; camYaw = std::atan2(po.x[k] - q.x, po.z[k] - q.z) + PI; }
        if (bd < 60.f) in.fwd = 1;
      }
      return tz.ativa();
    };
    const auto anda = [&](float u, float v) { const Vector3 q = pl.position(); const float dx = u - s.vao.u(q), dv = v - s.vao.v(q); if (std::hypot(dx, dv) < 0.4f) return true; camYaw = s.vao.f.yaw(dx, dv) + PI; in.fwd = 1; return false; };
    if (passo >= 9) telaPreta = telaPreta || tz.ativa();
    if (t > 150.f) { ok(false, "passo sem resposta"); std::printf("  parou no passo %d\n", passo);
      const Vector3 q = pl.position(); std::printf("  estrelas %d, viu %d, a pe %d, jogador em %.0f, %.0f\n", w.level, int(po.vendo()), po.aPe(), double(q.x), double(q.z)); for (std::size_t k = 0; k < std::size_t(Policia::N); ++k) if (po.act[k]) std::printf("  policial %d: acao %d a %.1f m\n", int(k), int(po.acao[k]), double(std::hypot(po.x[k] - q.x, po.z[k] - q.z)));
      fim = true; return; }
    const InteriorInfo *a = it.atual();
    switch (passo) {
    case 0: dinheiro = 1000; divida = 0; if (rende(2)) vai(); break;
    case 1: if (!tz.ativa() && t > 1.f) { ok(!pe.ocupado() && a && it.tipoDentro() && std::string(it.tipoDentro()) == "Delegacia", "crime comum: só a delegacia");
        ok(a && a->nPresos > 0, "delegacia com gente presa"); if (a && a->nPresos) { const auto &g = a->presos[1]; alvo = {g.x, a->chaoY + 1.0f, g.z}; const Vector3 p = pl.position(); const float d = std::hypot(p.x - g.x, p.z - g.z) + 1e-3f; olho = {g.x + (p.x - g.x) / d * 3.4f, a->chaoY + 1.65f, g.z + (p.z - g.z) / d * 3.4f}; temCam = true; } vai(); } break;
    case 2: if (t > 1.f && !feito) { feito = true; fotoDe("delegacia"); } if (feito && !pronta) { temCam = false; vai(); } break;
    case 3: { Vector3 rp; float rh; const Vector3 q = pl.position(); if (m.nearestRoad(q.x, q.z, rp, rh)) pl.teleport(JPH::RVec3(rp.x, m.height(rp.x, rp.z) + 0.4f, rp.z)); vai(); } break;
    case 4: if (t > 1.f) { dinheiro = 1000; divida = 0; if (rende(5)) vai(); } break;
    case 5: if (pn.aberto() && tz.preto <= 0) { ok(s.ativa() && s.tipo() == Planta::PRISAO && s.noLugar(), "crime extremamente grave: penitenciária, dentro da cidade"); ok(pe.dias == 6 && pe.diasCom(true) == 2 && pe.diasCom(false) == 5, "rendeu-se: 6 dias; advogado 2, defensoria 5"); fotoDe("cela"); dia0 = dia; hora0 = hora; tinha = dinheiro; devia = divida; vai(); } break;
    case 6: if (!pronta && t > 0.5f) { escolha = 1; vai(); } break;
    case 7: if (t > 0.7f && !feito) { feito = true; fotoDe("dias"); }
        if (!pe.ocupado()) { ok(std::fabs(float(dia - dia0) * 24.f + hora - hora0 - 48.f) < 0.2f, "com advogado: 2 dias no relógio"); ok(dinheiro < 0.01f && std::fabs(divida - devia - (1500.f - tinha)) < 1.f, "o que faltou do advogado virou dívida"); vai(); } break;
    case 8: if (t > 0.5f) { const float v = s.vao.v(pl.position()); ok(s.ativa() && v > 0 && v < 5.8f, "solto na portaria, do lado de fora da grade"); std::printf("prisao: %d pessoas dentro\n", s.vivos()); vai(); } break;
    case 9: if (!feito) { feito = true; const Vector3 q = s.ponto(0.6f, 7.2f, 1.7f), r = s.ponto(-0.4f, 20.f, 1.1f); olho = q; alvo = r; temCam = true; } if (t > 1.f && t - dt <= 1.f) fotoDe("corredor"); if (t > 1.2f && !pronta) { const Vector3 q = s.ponto(3.6f, 0.9f, 1.75f), r = s.ponto(-2.4f, 6.f, 1.1f); olho = q; alvo = r; fotoDe("portaria"); vai(); } break;
    case 10: if (!pronta) { temCam = false; if (anda(0, -4.f)) { ok(!s.ativa() && !telaPreta && std::fabs(pl.position().y - m.height(pl.position().x, pl.position().z)) < 1.5f, "sai andando pela porta, sem tela preta"); vai(); } } break;
    case 11: if (!feito && t > 1.2f) { feito = true; ok(portas.p[9].ok, "porta da penitenciária na rua"); const Vector3 q = s.ponto(-2.5f, -9.f, 2.0f), r = s.ponto(0, 0, 1.9f); olho = q; alvo = r; temCam = true; } if (t > 2.f && t - dt <= 2.f) fotoDe("rua"); if (t > 2.2f && !pronta) { temCam = false; dinheiro = 1000; divida = 0; vai(); } break;
    case 12: if (rende(5)) vai(); break;
    case 13: if (pn.aberto() && tz.preto <= 0) { dia0 = dia; hora0 = hora; tinha = dinheiro; escolha = 2; vai(); } break;
    case 14: if (t > 0.5f && !pe.ocupado()) { ok(std::fabs(float(dia - dia0) * 24.f + hora - hora0 - 120.f) < 0.2f && std::fabs(dinheiro - tinha) < 0.01f, "defensoria: 5 dias, sem pagar"); fim = true; } break;
    }
  }
  bool aquece() const { return temCam || passo == 5 || passo == 7; }
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  int passo = 0, falhas = 0, dia0 = 0; float t = 0, hora0 = 0, tinha = 0, devia = 0; bool feito = false, telaPreta = false;
};
