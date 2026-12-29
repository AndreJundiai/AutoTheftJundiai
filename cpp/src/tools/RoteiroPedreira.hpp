#pragma once
#include "core/AllocCounter.hpp"
#include "core/Entrada.hpp"
#include "game/EnterExit.hpp"
#include "game/Player.hpp"
#include "map/Streamer.hpp"
#include "world/Objetos.hpp"
#include "world/Pedreira.hpp"
#include "raymath.h"
#include <cstdio>
/**
 * TESTE DA PEDREIRA (ATJ_PEDREIRA=1 com --teste-mapa): vai até lá, o carro sobe a rampa do piso até a entrada, o jogador abre um túnel no soco e
 * anda por dentro dele, a carga de demolição (botão E) abre um buraco e o jogador cai nele sem atravessar o chão. Nada aloca no laço.
 */
struct RoteiroPedreira {
  enum Fase { IR, RAMPA, TUNEL, CARGA, BURACO, N_FASES };
  bool ligado = false, fim = false, pronta = false; char foto[32] = ""; Vector3 camAlvo{}, camOlho{};
  void quadro(float dt, float simT, FrameInput &in, float &yaw, float &vida, Player &pl, EnterExit &ee, Vehicle &carro, const Objetos &ob, Pedreira &pe, EventBus<> &bus, Physics &p, const Streamer &m) {
    pronta = false; if (fim) return;
    const auto al = Alloc::count(); if (t < 0.5f || pronta0 || m.busy) al0 = al; else if (al != al0) { std::printf("  alocou %llu na fase %d aos %.2f s\n", (unsigned long long)(al - al0), fase, double(t)); aloc += al - al0; al0 = al; } pronta0 = false; vida = 100;
    const float a = t; t += dt; const auto em = [&](float s) { return a < s && t >= s; }; const Vector3 q = pl.position(); const Cava &c = pe.onde();
    const auto mundo = [&](float u, float w) { return Vector2{c.x + c.ex * u - c.ez * w, c.z + c.ez * u + c.ex * w}; };
    const auto poe = [&](float u, float w, float alto) { const Vector2 k = mundo(u, w); pl.teleport(JPH::RVec3(k.x, pe.topo(k.x, k.y) + alto, k.y)); };
    const auto clique = [&](const char *n) { std::snprintf(foto, sizeof foto, "pedreira-%s.png", n); pronta = pronta0 = true; };
    if (fase == IR) {
      if (!pe.achou()) { if (t > 150) diz(false, "terreno não encontrado"), fim = true; return; }
      if (!foi) { foi = true; Alloc::vigiarDriver(); const Vector2 k = mundo(Cava::MEIO + 14.f, 0); pl.teleport(JPH::RVec3(k.x, m.height(k.x, k.y) + 1.f, k.y)); t = 0.6f; return; }
      const Vector2 k = mundo(Cava::MEIO + 14.f, 0); if (!pe.viva()) { pl.teleport(JPH::RVec3(k.x, m.height(k.x, k.y) + 1.f, k.y)); if (t > 60) diz(false, "não montou"), fim = true; return; }
      const Vector2 o = mundo(38.f, -34.f), v = mundo(-12.f, 4.f); camOlho = {o.x, pe.topo(o.x, o.y) + 9.f, o.y}; camAlvo = {v.x, c.piso + 2.f, v.y};
      if (!tv) { tv = true; t = 1; return; } if (em(2.f)) clique("vista"); if (t < 2.5f) return;
      diz(true, "montada"); rampa(pe); return;
    }
    if (fase == RAMPA) { // dirige do piso até lá em cima
      if (em(0.6f)) { carro.consertar(); const Vector2 k = mundo(-12.f, w0); carro.teleport(p, k.x, pe.topo(k.x, k.y) + 0.8f, k.y, std::atan2(c.ex, c.ez)); ee.forcar(pl, &carro, bus); y0 = pe.topo(k.x, k.y); }
      const Vector3 v = carro.position(p); if (t > 2.f) { in.fwd = carro.speed(p) < 8.f ? 0.8f : 0.f; const Vector3 fr = carro.forward(p); in.side = std::clamp((w0 - (-(v.x - c.x) * c.ez + (v.z - c.z) * c.ex)) * 0.12f - (-fr.x * c.ez + fr.z * c.ex) * 1.6f, -1.f, 1.f); }
      const Vector2 o = mundo(22.f, w0 > 0 ? w0 - 16.f : w0 + 16.f); camOlho = {o.x, c.piso + 7.f, o.y}; camAlvo = v; if (em(4.5f)) clique("rampa");
      const float u = (v.x - c.x) * c.ex + (v.z - c.z) * c.ez; if (u < Cava::MEIO + 4.f && t < 22.f) return;
      char s[120]; std::snprintf(s, sizeof s, "carro subiu %.1f m e saiu em %.0f s", double(v.y - y0), double(t)); diz(u >= Cava::MEIO + 4.f && v.y - y0 > 5.f, s); ee.carro = nullptr; ee.estado = Estado::APE; pl.visible = true; tem = false; return;
    }
    if (fase == TUNEL) { // anda contra o paredão do fundo batendo: soco abre, corpo passa
      if (em(0.6f)) { poe(-8.f, 0, 0.3f); in.fwd = 0; b0 = pe.buracos; }
      yaw = std::atan2(-c.ex, -c.ez) + PI; if (t > 1.2f) { in.fwd = 0.5f; if (std::fmod(t, 0.6f) < dt) { in.golpe = true; } }
      const float u = (q.x - c.x) * c.ex + (q.z - c.z) * c.ez; const bool teto = pe.topo(q.x, q.z) > q.y + 2.f; if (teto && !tem) { tem = true; uTeto = u; }
      const Vector2 o = mundo(u + 5.5f, 1.2f); camOlho = {o.x, q.y + 1.9f, o.y}; camAlvo = {q.x, q.y + 1.2f, q.z}; if (tem && uTeto - u > 2.5f && !clicou) { clicou = true; clique("tunel"); }
      if (!(tem && uTeto - u > 5.f) && t < 60.f) return;
      char s[160]; std::snprintf(s, sizeof s, "túnel de %.1f m com teto em %d golpes que cavaram, %.0f s · refazer %.1f ms", double(tem ? uTeto - u : 0.f), pe.buracos - b0, double(t), double(pe.msLote)); diz(tem && uTeto - u > 5.f, s); clicou = false; return;
    }
    if (fase == CARGA) { // planta no meio do pátio e corre
      if (em(0.6f)) { poe(0, 0, 0.3f); b0 = pe.buracos; Vector2 k = mundo(0, 0); y0 = pe.topo(k.x, k.y); }
      yaw = std::atan2(-c.ex, -c.ez) + PI; if (em(1.6f)) in.pressE = true; if (t > 2.f && t < 5.4f) { yaw += PI; in.fwd = 1; in.run = true; }
      bool fogo = false; ob.forEachFogo([&](int, Vector3 f) { fogo = true; alvo = f; }); acendeu |= fogo; const Vector2 o = mundo(14.f, 9.f); camOlho = {o.x, c.piso + 6.f, o.y}; camAlvo = {alvo.x, alvo.y + 1.f, alvo.z}; if (!acendeu) camAlvo = q;
      if (em(3.f)) clique("carga"); if (acendeu && !fogo && !clicou && t > 3) { if ((espera += dt) > 0.15f) { clicou = true; clique("estouro"); } } if (t < 9.f) return; if (em(9.f)) { clique("buraco"); return; } if (t < 9.3f) return;
      const float f = y0 - pe.topo(alvo.x, alvo.z); char s[120]; std::snprintf(s, sizeof s, "acendeu %d · buraco de %.1f m de fundura", acendeu, double(f)); diz(acendeu && pe.buracos > b0 && f > 1.2f, s); return;
    }
    if (fase == BURACO) { if (em(0.6f)) pl.teleport(JPH::RVec3(alvo.x, y0 + 1.5f, alvo.z)); camOlho = {alvo.x + 7, y0 + 5, alvo.z}; camAlvo = q; if (t < 4.f) return;
      const float h = q.y - pe.topo(q.x, q.z); char s[120]; std::snprintf(s, sizeof s, "parou a %.2f m do fundo do buraco, %.1f m abaixo do pátio", double(h), double(y0 - q.y)); diz(std::fabs(h) < 0.7f && q.y < y0 - 0.8f, s); fim = true; }
  }
  int resumo() const { const bool b = bons == N_FASES && aloc == 0; std::printf("alocacoes no sistema dentro do laco: %llu\n%s\n", (unsigned long long)aloc, b ? "APROVADO" : "REPROVADO"); return b ? 0 : 1; }
private:
  void diz(bool ok, const char *txt) { static constexpr const char *N[] = {"montagem", "rampa", "túnel", "carga", "buraco"}; std::printf("pedreira %-9s %s · %s\n", N[fase], txt, ok ? "ok" : "FALHA"); bons += ok; t = 0; ++fase; }
  /** De que lado do pátio desce a rampa (muda com a semente): o lado em que o meio do caminho está mais alto que o piso e sem parede. */
  void rampa(const Pedreira &pe) { const Cava &c = pe.onde(); float melhor = 1e9f; for (float w = -20.f; w <= 20.f; w += 0.5f) { float pior = 0, y = 0; for (float u = -10.f; u < 38.f; u += 1.5f) { const float h = pe.topo(c.x + c.ex * u - c.ez * w, c.z + c.ez * u + c.ex * w); if (u > -10.f) pior = std::max(pior, std::fabs(h - y)); y = h; } if (pior < melhor) { melhor = pior; w0 = w; } } }
  std::uint64_t al0 = 0, aloc = 0; Vector3 alvo{}; float t = 0, w0 = 0, y0 = 0, uTeto = 0, espera = 0; int fase = IR, bons = 0, b0 = 0; bool foi = false, tv = false, tem = false, clicou = false, acendeu = false, pronta0 = false;
};
