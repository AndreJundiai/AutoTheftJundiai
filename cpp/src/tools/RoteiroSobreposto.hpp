#pragma once
#include "ai/Traffic.hpp"
#include "core/Entrada.hpp"
#include "game/EmporioVivo.hpp"
#include "game/EnterExit.hpp"
#include "game/Tombo.hpp"
#include "map/Streamer.hpp"
#include <cmath>
#include <cstdio>
#include <cstring>
/**
 * TESTE "UM VEÍCULO DE CADA VEZ EM CADA LUGAR" (ATJ_SOBREPOSTO=1 com --teste-mapa): olha o pátio do Empório e a Rua do Retiro por 2 min e meio e acusa veículo dentro de outro
 * (caixas giradas, com 15 cm de tolerância, por mais de 1 s), veículo em cima de outro e a moto parada no meio da faixa. Depois o jogador é atropelado: tem de cair,
 * levantar fora do veículo e ler na tela o que houve e onde se cura; e, posto dentro de um ônibus, tem de sair sozinho.
 */
struct RoteiroSobreposto {
  bool ligado = false, fim = false; float vigia = 150.f;
  struct Mundo { Player &pl; EnterExit &ee; Physics &phys; Traffic &tr; const Tombo &tombo; const EmporioVivo &emp; const DomPose &dom; const Streamer &m; Vehicle *carros; int nCarros, moto; float &vida; const char *aviso; };
  struct Caixa { float x, y, z, yaw, hw, hl, alto; int tipo, quem; };
  static bool dentro(const Caixa &a, const Caixa &b, float folga) {
    if (a.y > b.y + b.alto - 0.1f || b.y > a.y + a.alto - 0.1f) return false; const float dx = b.x - a.x, dz = b.z - a.z; if (dx * dx + dz * dz > 200.f) return false;
    const float ang[4] = {a.yaw, a.yaw + PI / 2, b.yaw, b.yaw + PI / 2}; for (const float g : ang) { const float ux = std::sin(g), uz = std::cos(g); const auto r = [&](const Caixa &c) { return std::fabs(ux * std::sin(c.yaw) + uz * std::cos(c.yaw)) * (c.hl - folga) + std::fabs(ux * std::cos(c.yaw) - uz * std::sin(c.yaw)) * (c.hw - folga); }; if (std::fabs(dx * ux + dz * uz) > r(a) + r(b)) return false; } return true; }
  void quadro(float dt, float simT, FrameInput &in, Mundo w) {
    if (simT < 2.f || fim) return; in = FrameInput{}; t += dt; const Vector3 p = w.pl.position(); const auto ok = [&](bool v, const char *n) { std::printf("sobreposto: %-66s %s\n", n, v ? "ok" : "FALHOU"); std::fflush(stdout); falhas += !v; };
    const auto vai = [&] { ++passo; t = 0; i0 = -1; };
    switch (passo) {
    case 0: if (w.m.pending() > 0) { t = 0; break; } if (t > 4.f) vai(); break;
    case 1: {
      if (t > vigia) { std::printf("  %d pares de veículos um dentro do outro, %d em cima de outro\n", nRuim, nCima); ok(nRuim == 0, "ninguém dentro de ninguém no pátio e na rua"); ok(nCima == 0, "nenhum veículo em cima de outro"); const Vector3 q = w.carros[w.moto].position(w.phys); Vector3 r; float h, l = 0; w.m.nearestRoad(q.x, q.z, r, h, &l); const float a = (q.x - r.x) * std::cos(h) - (q.z - r.z) * std::sin(h); std::printf("  moto a %.1f m do meio da faixa (rua de %.1f m)\n", double(a), double(l)); ok(std::fabs(a) > l * 0.25f - 0.75f || l < 1.f, "a moto está encostada no meio-fio"); vai(); break; }
      if ((olha -= dt) > 0) break; olha = 0.25f; n = 0; const auto poe = [&](float x, float y, float z, float yaw, CarType tp, int quem) { if (n < MAX && std::hypot(x - p.x, z - p.z) < 130.f) { const CarSpec &e = carSpec(tp); c[n++] = {x, y, z, yaw, e.halfW, e.halfL, e.roof, int(tp), quem}; } };
      for (int k = 0; k < w.nCarros; ++k) { const Vector3 q = w.carros[k].position(w.phys), f = w.carros[k].forward(w.phys); if (!w.carros[k].fora) poe(q.x, q.y, q.z, std::atan2(f.x, f.z), w.carros[k].type, k); }
      for (int k = 0; k < Traffic::N; ++k) if (const auto i = std::size_t(k); w.tr.act[i]) poe(w.tr.x[i], w.tr.y[i], w.tr.z[i], w.tr.yaw[i], w.tr.type[i], 100 + k);
      w.emp.forEachCarro([&](float x, float y, float z, float yaw, CarType tp, int k) { poe(x, y, z, yaw, tp, 1000 + k); });
      for (int a = 0; a < n; ++a) { if (c[a].quem < 200 && c[a].y > w.m.height(c[a].x, c[a].z) + 1.1f) conta(c[a].quem, 9999, w, c[a], c[a]); for (int b = a + 1; b < n; ++b) if (dentro(c[a], c[b], 0.15f)) conta(c[a].quem, c[b].quem, w, c[a], c[b]); }
      for (Par &q : par) if (q.a >= 0 && t - q.visto > 0.6f) q = Par{}; } break;
    case 2: // atropelado: anda até a frente de um veículo ligeiro
      if (i0 < 0) { for (int k = 0; k < Traffic::N && i0 < 0; ++k) if (const auto i = std::size_t(k); w.tr.act[i] && w.tr.speed[i] > 7.f && std::hypot(w.tr.x[i] - p.x, w.tr.z[i] - p.z) < 90.f && !duasRodas(w.tr.type[i])) i0 = k; if (i0 < 0) { if (t > 60.f) { ok(false, "achou um carro em movimento"); passo = 4; } break; }
        const auto i = std::size_t(i0); const float d = carSpec(w.tr.type[i]).halfL + 0.6f; w.vida = 100; w.pl.teleport(JPH::RVec3(w.tr.x[i] + std::sin(w.tr.yaw[i]) * d, w.m.height(w.tr.x[i], w.tr.z[i]) + 0.2f, w.tr.z[i] + std::cos(w.tr.yaw[i]) * d)); t = 0; break; }
      if (w.tombo.ativo()) { ok(w.vida < 99.f, "atropelado: cai e perde saúde"); ok(std::strstr(w.aviso, "atropelado") && std::strstr(w.aviso, "coma"), "a tela diz o que houve e onde se cura"); std::printf("  \"%s\" · saúde %.0f\n", w.aviso, double(w.vida)); vai(); } else if (t > 1.5f) { i0 = -1; if (++vezes > 8) { ok(false, "foi atropelado"); vai(); } } break;
    case 3: if (!w.tombo.ativo() && t > 1.f) { ok(!noVeiculo(w, p), "levantou fora do veículo"); vai(); } else if (t > 12.f) { ok(false, "levantou"); vai(); } break;
    case 4: // dentro de um veículo grande
      if (i0 < 0) { for (int k = 0; k < Traffic::N; ++k) if (const auto i = std::size_t(k); w.tr.act[i] && std::hypot(w.tr.x[i] - p.x, w.tr.z[i] - p.z) < 120.f && (i0 < 0 || carSpec(w.tr.type[i]).halfL > carSpec(w.tr.type[std::size_t(i0)]).halfL)) i0 = k; if (i0 < 0) break; const auto i = std::size_t(i0); w.pl.teleport(JPH::RVec3(w.tr.x[i], w.tr.y[i] + 0.4f, w.tr.z[i])); t = 0; break; }
      if (t > 2.5f) { const auto i = std::size_t(i0); std::printf("  posto dentro de: %s\n", carSpec(w.tr.type[i]).nome); ok(!noVeiculo(w, p), "de dentro de um veículo grande, sai sozinho"); vai(); } break;
    default: fim = true;
    }
  }
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  static constexpr int MAX = 160; struct Par { int a = -1, b = -1; float desde = 0, visto = 0; bool dito = false; };
  bool noVeiculo(const Mundo &w, Vector3 p) const { for (int k = 0; k < Traffic::N; ++k) if (const auto i = std::size_t(k); w.tr.act[i]) { const CarSpec &e = carSpec(w.tr.type[i]); const float dx = p.x - w.tr.x[i], dz = p.z - w.tr.z[i], f = dx * std::sin(w.tr.yaw[i]) + dz * std::cos(w.tr.yaw[i]), l = dx * std::cos(w.tr.yaw[i]) - dz * std::sin(w.tr.yaw[i]); if (std::fabs(f) < e.halfL && std::fabs(l) < e.halfW && p.y < w.tr.y[i] + e.roof - 0.2f) return true; } return false; }
  void conta(int a, int b, const Mundo &w, const Caixa &ca, const Caixa &cb) {
    Par *q = nullptr; for (Par &k : par) if (k.a == a && k.b == b) q = &k; if (!q) { for (Par &k : par) if (k.a < 0) { q = &k; break; } if (!q) return; *q = {a, b, t, t, false}; } q->visto = t; if (q->dito || t - q->desde < 1.f) return; q->dito = true; (b == 9999 ? nCima : nRuim)++;
    float lx, lz; w.dom.local(ca.x, ca.z, lx, lz); std::printf("  aos %.0f s: %s (%d) %s %s (%d) em %.0f, %.0f da loja\n", double(t), carSpec(CarType(ca.tipo)).nome, a, b == 9999 ? "em cima de algo" : "dentro de", b == 9999 ? "" : carSpec(CarType(cb.tipo)).nome, b, double(lx), double(lz)); std::fflush(stdout); }
  Caixa c[MAX]; Par par[64]; int passo = 0, n = 0, nRuim = 0, nCima = 0, falhas = 0, i0 = -1, vezes = 0; float t = 0, olha = 0;
};
