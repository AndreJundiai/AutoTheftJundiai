#pragma once
#include "ai/Percepcao.hpp"
#include "ai/Peds.hpp"
#include "ai/Traffic.hpp"
#include "game/Policia.hpp"
#include "map/Terrain.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
/**
 * TESTE DOS NPCs, etapa 1 (ATJ_NPCS_TESTE=1 com --teste-mapa): o que acontece longe ou nas costas ninguém percebe; tiro perto de um grupo dá reações diferentes
 * e fora de sincronia; crime sem quem veja não conta; ligação interrompida não sobe o nível; ninguém fica preso nem decide à toa.
 */
struct RoteiroNpcs {
  bool ligado = false, fim = false;
  void quadro(float dt, float simT, Peds &p, Percepcao &per, Policia &po, Wanted &w, Traffic &tr, Physics &phys, const Terrain &ter, float px, float pz) {
    if (simT < 6.f || fim) return;
    t += dt; presos(p, dt, px, pz);
    po.ajuste.viaturas[0] = 0; for (int i = 0; i < Traffic::N; ++i) if (tr.act[std::size_t(i)] && tr.cop[std::size_t(i)]) tr.liberar(phys, i); // sem polícia vendo: só as pessoas contam
    switch (passo) {
    case 0: { // nas costas e longe do ouvido
      if (!nova(dt)) { if (t < 1.4f) return; nota(!per.viuCrime(quem) || !p.act[std::size_t(quem)], "agressão nas costas, longe: não percebe"); prox(); return; }
      quem = escolhe(p, px, pz); if (quem < 0) { t = 0; return; } const auto k = std::size_t(quem);
      per.emitir(Est::AGRESSAO, {p.x[k] - std::sin(p.yaw[k]) * 30.f, p.y[k], p.z[k] - std::cos(p.yaw[k]) * 30.f}, -1, true); return; }
    case 1: // crime sem ninguém que veja
      if (nova(dt)) { po.ajuste.testemunhaAte = 0; w.add(1); return; } if (t < 3.f) return;
      nota(w.level == 0 && w.pendente == 0, "crime sem testemunha não conta"); po.ajuste.testemunhaAte = 40.f; prox(); return;
    case 2: { // tiro perto de um grupo
      if (nova(dt)) { quem = escolhe(p, px, pz); if (quem < 0) { t = 0; return; } const auto k = std::size_t(quem); ox = p.x[k] + 9.f; oz = p.z[k]; perto0 = 0; for (std::size_t i = 0; i < std::size_t(Peds::N); ++i) { grupo[i] = p.act[i] && (p.state[i] == Peds::ANDANDO || p.state[i] == Peds::PARADO) && p.gesto[i] != Multidao::TELEFONE && !p.guiado[i] && std::hypot(p.x[i] - ox, p.z[i] - oz) < 38.f; perto0 += grupo[i]; quando[i] = -1; }
        if (perto0 < 4) { t = 0; return; } per.menor = 9; per.maior = 0; per.emitir(Est::TIRO, {ox, p.y[k], oz}); return; }
      for (std::size_t i = 0; i < std::size_t(Peds::N); ++i) if (grupo[i] && quando[i] < 0 && (p.state[i] == Peds::FUGINDO || (p.state[i] == Peds::PARADO && (p.gesto[i] == Multidao::AGACHAR || p.gesto[i] == Multidao::TELEFONE)))) { quando[i] = t; (p.state[i] == Peds::FUGINDO ? correram : p.gesto[i] == Multidao::AGACHAR ? travaram : filmaram)++; }
      if (t < 2.5f) return;
      int n = 0; float a = 9, b = 0; for (std::size_t i = 0; i < std::size_t(Peds::N); ++i) if (grupo[i] && quando[i] > 0) { ++n; a = std::min(a, quando[i]); b = std::max(b, quando[i]); }
      std::printf("npcs: tiro com %d perto: %d reagiram (%d correram, %d travaram, %d filmaram) entre %.2f e %.2f s; reação de %.2f a %.2f s\n", perto0, n, correram, travaram, filmaram, double(a), double(b), double(per.menor), double(per.maior));
      nota(n >= perto0 / 2 && a >= NPC_CONFIG.reacaoDe && per.menor >= NPC_CONFIG.reacaoDe - 0.001f && per.maior <= NPC_CONFIG.reacaoAte + 0.001f && b - a > 0.05f && correram > 0 && travaram + filmaram > 0, "tiro: reações diferentes, cada um no seu tempo"); prox(); return; }
    case 3: { // ligação impedida
      if (t < 14.f) return; // a rua se acalma
      if (po.quemLiga() < 0) { if (int(t) != int(t - dt) && int(t) % 4 == 0 && w.pendente == 0 && w.level == 0) { const int q = escolhe(p, px, pz); if (q >= 0) { const auto k = std::size_t(q); per.emitir(Est::AGRESSAO, {p.x[k] + std::sin(p.yaw[k]) * 8.f, p.y[k], p.z[k] + std::cos(p.yaw[k]) * 8.f}, -1, true); w.add(1); } } if (t < 90.f) return; nota(false, "alguém ligar"); prox(); return; }
      const int q = po.quemLiga(); po.ajuste.testemunhaAte = 0; p.atropelarAPe(q, ter, px, pz, 2.f, 0); nivel0 = w.level; prox(); return; }
    case 4: if (t < 8.f) return; nota(w.level == 0 && nivel0 == 0, "ligação impedida não sobe o nível"); po.ajuste.testemunhaAte = 40.f; prox(); return;
    default:
      if (t < 60.f) return; // um minuto só olhando
      std::printf("npcs: maior tempo parado andando %.1f s, %d rotas refeitas, %.0f decisões por segundo, %d percebidos (%d vistos, %d só ouvidos)\n", double(maiorPreso), p.reRotas, double(float(p.decisoes) / simT), per.vistos + per.ouvidos, per.vistos, per.ouvidos);
      nota(maiorPreso < 14.f, "ninguém fica preso para sempre"); po.ajuste = AjustePolicia{}; fim = true; return;
    }
  }
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  bool nova(float dt) const { return t <= dt * 1.5f; }
  void prox() { ++passo; t = 0; }
  void nota(bool ok, const char *q) { std::printf("npcs: %s %s\n", ok ? "ok" : "FALHOU", q); std::fflush(stdout); falhas += !ok; }
  int escolhe(const Peds &p, float px, float pz) const { int b = -1; float bd = 60.f; for (int i = 0; i < Peds::N; ++i) if (const auto k = std::size_t(i); p.act[k] && !p.guiado[k] && p.state[k] == Peds::ANDANDO) if (const float d = std::hypot(p.x[k] - px, p.z[k] - pz); d < bd) { bd = d; b = i; } return b; }
  void presos(const Peds &p, float dt, float px, float pz) {
    for (std::size_t i = 0; i < std::size_t(Peds::N); ++i) {
      if (!p.act[i] || p.state[i] != Peds::ANDANDO || p.guiado[i] || std::hypot(p.x[i] - px, p.z[i] - pz) > 60.f || std::hypot(p.x[i] - rx[i], p.z[i] - rz[i]) > 0.8f) { rx[i] = p.x[i]; rz[i] = p.z[i]; tp[i] = 0; continue; }
      tp[i] += dt; maiorPreso = std::max(maiorPreso, tp[i]);
    }
  }
  int passo = 0, falhas = 0, quem = -1, perto0 = 0, correram = 0, travaram = 0, filmaram = 0, nivel0 = 0; float t = 0, ox = 0, oz = 0, maiorPreso = 0;
  std::array<bool, Peds::N> grupo{}; std::array<float, Peds::N> quando{}, rx{}, rz{}, tp{};
};
