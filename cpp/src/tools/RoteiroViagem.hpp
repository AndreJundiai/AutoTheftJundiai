#pragma once
#include "ai/Peds.hpp"
#include "ai/Traffic.hpp"
#include "core/Entrada.hpp"
#include "game/Aeroporto.hpp"
#include "game/PlacesIndex.hpp"
#include "viagem/CityGenerator.hpp"
#include <cmath>
#include <cstdio>
/**
 * TESTE DE UMA CIDADE DE VIAGEM (ATJ_VIAGEM_TESTE=1 e ATJ_CIDADE=<id> com --teste-mapa): começa na frente do terminal, passa por todos os bairros e
 * pontos marcantes da receita (bloco montado, chão, rua, trânsito e gente), entra num carro e anda, confere a pista e tenta entrar na água.
 * Fotos: viagem-*.png.
 */
struct RoteiroViagem {
  bool ligado = false, fim = false, pronta = false, temCam = false, noCarro = false; char foto[48] = ""; Vector3 olho{}, alvo{};
  void quadro(float dt, float simT, FrameInput &in, float &yaw, Player &pl, EnterExit &ee, Aeroporto &a, const Traffic &tr, const Peds &pd, const PlacesIndex &idx, int tHosp, int tDel, const CityGenerator &c, Streamer &m, float velocidade) {
    if (simT < 3.f || fim || pronta) return; t += dt; const auto ok = [&](bool q, const char *n) { std::printf("viagem: %-54s %s\n", n, q ? "ok" : "FALHOU"); std::fflush(stdout); falhas += !q; }; const auto vai = [&](int n) { passo = n; t = 0; temCam = false; };
    const CityRecipe &r = c.receita(); const float px = float(pl.position().x), pz = float(pl.position().z); const int nb = int(r.bairros.size()), nm = int(r.marcos.size());
    if (t > 90.f) { ok(false, "passo sem resposta"); std::printf("  parou no passo %d (%d blocos pendentes)\n", passo, m.pending()); fim = true; return; }
    if (passo == 0) { if (m.pending() > 0) return; const Vector2 q = c.terminal(); ok(c.dentro(px, pz) && std::hypot(px - q.x, pz - q.y) < 260.f, "comeca na frente do terminal"); ok(a.campo.comprimento() > 600.f || t < 0, "a pista existe"); float hx = px, hz = pz, dx = px, dz = pz;
      ok(idx.publico(tHosp, hx, hz) && c.dentro(hx, hz), "o hospital e o desta cidade"); ok(idx.publico(tDel, dx, dz) && c.dentro(dx, dz), "a delegacia e a desta cidade"); const float d = std::max(1.f, std::hypot(px - q.x, pz - q.y)); olho = {q.x + (px - q.x) / d * 120.f + 40.f, m.height(px, pz) + 22.f, q.y + (pz - q.y) / d * 120.f}; alvo = {q.x, m.height(q.x, q.y) + 5.f, q.y}; temCam = true; fotoDe("terminal"); passo = 1; t = 0; return; }
    if (passo == 1) { noCarro = true; in.fwd = 1; if (velocidade > 25.f) { ok(true, "dirigir na saida do aeroporto"); vai(2); } else if (t > 20.f) { ok(false, "dirigir na saida do aeroporto"); vai(2); } return; }
    if (passo == 2) { noCarro = false; if (ee.estado == Estado::DIRIGINDO) { in.handbrake = true; if (velocidade < 2.f && t > 1.f) { in.pressE = true; } return; } if (ee.estado == Estado::APE) vai(10); return; }
    if (passo < 10 + nb + nm) { // cada bairro e ponto marcante
      const int k = passo - 10; const bool marco = k >= nb; const std::string &nome = marco ? r.marcos[std::size_t(k - nb)].nome : r.bairros[std::size_t(k)].nome; const Vector2 q = marco ? c.mundo(r.marcos[std::size_t(k - nb)].x, r.marcos[std::size_t(k - nb)].z) : c.mundo(r.bairros[std::size_t(k)].x, r.bairros[std::size_t(k)].z);
      if (t < 2.f * dt) { pos = false; pl.teleport(JPH::RVec3(q.x, c.altura(q.x, q.y) + 2.f, q.y)); }
      if (!m.ready(q.x, q.y) || m.pending() > 0) { pl.teleport(JPH::RVec3(q.x, c.altura(q.x, q.y) + 2.f, q.y)); tPronto = t; return; }
      if (!pos) { Vector3 rua{}; float giro = 0; pos = true; const bool tem = m.nearestRoad(q.x, q.y, rua, giro); if (!tem || std::hypot(rua.x - q.x, rua.z - q.y) > 260.f) { ok(false, nome.c_str()); vai(passo + 1); return; } const float s = std::cos(giro), d = -std::sin(giro); pl.teleport(JPH::RVec3(rua.x + s * 5.5f, m.height(rua.x + s * 5.5f, rua.z + d * 5.5f) + 0.4f, rua.z + d * 5.5f)); maxT = maxP = 0; rx = rua.x; rz = rua.z; ry = rua.y; rg = giro; return; }
      maxT = std::max(maxT, tr.active()); maxP = std::max(maxP, pd.active()); if (t - tPronto < 7.f) return; const float h = m.height(px, pz), py = float(pl.position().y); const bool bom = std::fabs(py - h) < 2.f && maxT >= 4 && maxP >= (marco ? 1 : 4) /* em volta de um estádio há pouca gente */ && !c.naAgua(px, pz);
      char b[120]; std::snprintf(b, sizeof b, "%s (%d carros, %d pessoas)", nome.c_str(), maxT, maxP); ok(bom, b); if (!bom) std::printf("  altura %.1f, chao %.1f\n", double(py), double(h));
      std::snprintf(b, sizeof b, "%02d", k); olho = {rx - std::sin(rg) * 14.f, ry + 4.2f, rz - std::cos(rg) * 14.f}; alvo = marco ? Vector3{q.x, m.height(q.x, q.y) + 7.f, q.y} : Vector3{rx + std::sin(rg) * 30.f, ry + 3.f, rz + std::cos(rg) * 30.f}; if (marco) { const float d = std::max(1.f, std::hypot(q.x - rx, q.y - rz)); olho = {q.x + (rx - q.x) / d * std::max(d, 95.f), ry + 16.f, q.y + (rz - q.y) / d * std::max(d, 95.f)}; } temCam = true; fotoDe(b); ++passo; t = 0; return; }
    if (r.agua.empty()) { fim = true; return; }
    if (passo == 10 + nb + nm) { // margem: anda para dentro da água
      const auto &A = r.agua[0].p; std::size_t i = A.size() / 2; const Vector2 p = c.mundo(A[i].x, A[i].y), q = c.mundo(A[i + 1].x, A[i + 1].y); const float L = std::hypot(q.x - p.x, q.y - p.y); Vector2 n{(q.y - p.y) / L, -(q.x - p.x) / L}; const Vector2 o{(p.x + q.x) * 0.5f, (p.y + q.y) * 0.5f}; if (c.naAgua(o.x + n.x * 12.f, o.y + n.y * 12.f)) n = {-n.x, -n.y};
      if (t < 2.f * dt || !m.ready(o.x, o.y) || m.pending() > 0) { pl.teleport(JPH::RVec3(o.x + n.x * 6.f, c.altura(o.x, o.y) + 1.f, o.y + n.y * 6.f)); tPronto = t; return; }
      if (t - tPronto < 1.f) return; yaw = std::atan2(n.x, n.y); in.fwd = 1; in.run = true; if (t - tPronto > 7.f) { ok(!c.naAgua(px, pz, -0.f) , "a mureta segura quem anda para a agua"); olho = {o.x + n.x * 14.f, m.height(o.x, o.y) + 5.f, o.y + n.y * 14.f}; alvo = {o.x - n.x * 60.f, m.height(o.x, o.y), o.y - n.y * 60.f}; temCam = true; fotoDe("agua"); ++passo; t = 0; } return; }
    fim = true;
  }
  bool aquece() const { return false; }
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  void fotoDe(const char *n) { std::snprintf(foto, sizeof foto, "viagem-%s.png", n); pronta = true; }
  float t = 0, tPronto = 0, rx = 0, ry = 0, rz = 0, rg = 0; int passo = 0, falhas = 0, maxT = 0, maxP = 0; bool pos = false;
};
