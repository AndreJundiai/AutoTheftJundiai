#pragma once
#include "ai/NavCalcadas.hpp"
#include "ai/Percepcao.hpp"
#include "ai/Peds.hpp"
#include "ai/RoadGraph.hpp"
#include "ai/Traffic.hpp"
#include "core/Entrada.hpp"
#include "game/Policia.hpp"
#include "map/Streamer.hpp"
#include "DetourCrowd.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
/**
 * MEDIDA DOS NPCs (ATJ_NPCS_MEDE=<cena>:<quantos pedestres> com --teste-mapa): conta, quadro a quadro, os defeitos que a pessoa veria
 * na rua. Cenas: multidao (o jogador parado) · tiroteio (tiros e 4 estrelas) · perseguicao (3 estrelas, o jogador corre e se esconde) ·
 * travado (rua fechada por 40 s) · longo (um pouco de cada). Reprova se passar
 * dos tetos de `resumo` (folga sobre o medido com 50 pessoas na rodada 42 de logs/ANALISE.md; o que nunca pode acontecer tem teto zero).
 */
struct MedidaNpcs {
  bool ligado = false, fim = false; int gente = 0;
  void ligar(bool teste) {
    const char *c0 = teste ? std::getenv("ATJ_NPCS_MEDE") : nullptr, *n = std::getenv("ATJ_NPCS_N");
    if (!c0) return;
    char c[24]; std::snprintf(c, sizeof c, "%s", c0); if (char *q = std::strchr(c, ':')) { *q = 0; n = q + 1; } // "cena:quantos"
    ligado = true; gente = std::clamp(n ? std::atoi(n) : Peds::N, 1, Peds::N);
    cena = !std::strcmp(c, "tiroteio") ? TIROTEIO : !std::strcmp(c, "perseguicao") ? PERSEGUICAO : !std::strcmp(c, "travado") ? TRAVADO : !std::strcmp(c, "longo") ? LONGO : MULTIDAO;
  }
  float duracao() const { static const char *const q = std::getenv("ATJ_NPCS_SEG"); return q ? float(std::atof(q)) : cena == LONGO ? 600.f : 120.f; }
  void quadro(float dt, FrameInput &in, float &vida, Wanted &w, Peds &p, Percepcao &per, Policia &po, Traffic &tr, RoadGraph &g, Physics &phys, const Terrain &ter, const Streamer &m, Vector3 jog, Vector3 cam, Vector3 camF) {
    if (fim || (t < 0 && m.pending() > 0)) return;
    if (t < 0) { t = 0; rss0 = 0; }
    t += dt; vida = 100;
    encenar(dt, in, w, p, per, tr, g, phys, ter, jog);
    if (t < 6.f) { guardar(p, tr); return; } // a rua enche
    if (rss0 == 0 && t > 45.f) rss0 = rss();
    medirGente(dt, p, tr, phys, g, ter, cam, camF);
    medirCarros(dt, tr, phys, cam, camF);
    if (p.nav && p.nav->crowd) { // agentes do Detour que não são de ninguém: obstáculos invisíveis
      int vivos = 0, donos = 0; const dtCrowd &c = *p.nav->crowd;
      for (int i = 0; i < c.getAgentCount(); ++i) vivos += const_cast<dtCrowd &>(c).getAgent(i)->active;
      donos = p.agentes(); fantasmas = std::max(fantasmas, vivos - donos);
    }
    tiros = po.tiros; ult = tr.fantasmas; recuos = tr.recuos; vis = tr.fantasmasVistos; ret = tr.retornos; re = tr.res;  tirosEmGente = po.tirosComGente;
    guardar(p, tr); soma += p.active(); ++quadros;
    if (t > duracao()) { fim = true; rss1 = rss(); }
  }
  int resumo() const {
    static const char *NOMES[] = {"multidao", "tiroteio", "perseguicao", "travado", "longo"};
    const double min = std::max(0.1, double(t) / 60.0);
    std::printf("medida %s com %d (media %.1f na rua) por %.0f s\n", NOMES[cena], gente, quadros ? soma / double(quadros) : 0., double(t));
    int ruins = 0;
    const auto linha = [&](const char *q, double v, double teto, const char *un) { const bool ok = v <= teto; ruins += !ok; std::printf("  %-3s %-46s %8.2f %s (teto %.2f)\n", ok ? "ok" : "RUIM", q, v, un, teto); };
    linha("pessoas que sumiram a vista", sumiu / min, 0.0, "por min");
    linha("pessoas que brotaram a vista", brotou / min, 0.6, "por min");
    linha("agentes fantasmas na calcada", fantasmas, 0, "");
    linha("maior tempo preso andando", double(maiorPreso), 25., "s");
    linha("rodopios", rodopios / min, 5., "por min");
    linha("andando de costas ou de lado", costas / min, 8., "s por min");
    linha("deslizando parado", desliza / min, 3., "s por min");
    linha("atravessaram parede", parede, 0, "");
    linha("fora do chao", flutua / min, 10., "s por min");
    linha("pessoas sobrepostas", junto / min, 1.5, "s por min");
    linha("pessoas dentro de carro parado", dentroCarro / min, 5., "s por min");
    linha("carro em movimento atravessou pessoa", atravessou / min, 2., "por min");
    linha("troca-troca de estado", pisca / min, 5., "por min");
    linha("carros que sumiram a vista", sumiuC / min, 0.5, "por min");
    linha("carros que giraram no lugar", piao / min, 0.2, "por min");
    linha("carros sobrepostos", juntoC / min, 40., "s por min");
    linha("viatura atravessou parede", paredeC, 6, "");
    linha("golpe: corpo mais rapido que o carro", double(golpe), double(Traffic::FOLGA_V) + 0.5, "m/s"); // acima disto, quem está encostado é arremessado
    linha("maior parada de um carro sem motivo", double(maiorParada), 80., "s");
    linha("tiros com civil ou colega na linha", tirosEmGente, 0, "");
    if (fluxoT > 0) std::printf("  fluidez: %.1f carros à volta, %.1f km/h de média, parados %.0f%% do tempo (sinal %.0f · vez na esquina %.0f · gente %.0f · obstáculo %.0f · atrás de outro %.0f · outro %.0f), mais de 12 s parados: %.0f%%\n", fluxoT / t, 3.6 * fluxoV / fluxoT, 100 * (paradoT[0] + paradoT[1] + paradoT[2] + paradoT[3] + paradoT[4] + paradoT[5]) / fluxoT,
      100 * paradoT[0] / fluxoT, 100 * paradoT[1] / fluxoT, 100 * paradoT[2] / fluxoT, 100 * paradoT[3] / fluxoT, 100 * paradoT[4] / fluxoT, 100 * paradoT[5] / fluxoT, 100 * longaT / fluxoT);
    std::printf("  tiros da policia: %d · trânsito: %d rés, %d retornos, %d recuos, %d passaram encostando (%d à vista) · memoria: %.1f MB aos 45 s, %.1f MB no fim\n", tiros, re, ret, recuos, ult, vis, rss0, rss1);
    if (cena == LONGO) linha("memoria que cresceu", rss1 - rss0, 40., "MB");
    std::printf("%s\n", fim && !ruins ? "APROVADO" : "REPROVADO");
    return !fim || ruins;
  }

private:
  double fluxoT = 0, fluxoV = 0, longaT = 0, paradoT[6]{};
  enum Cena { MULTIDAO, TIROTEIO, PERSEGUICAO, TRAVADO, LONGO } cena = MULTIDAO;
  static double rss() {
    double r = 0;
#ifdef __linux__
    if (FILE *f = std::fopen("/proc/self/statm", "r")) { long a = 0, b = 0; if (std::fscanf(f, "%ld %ld", &a, &b) == 2) r = double(b) * 4096. / 1048576.; std::fclose(f); }
#endif
    return r;
  }
  /** Está na tela? (no cone da câmera, perto o bastante para se notar e sem prédio na frente) */
  static bool aVista(const Physics &phys, Vector3 cam, Vector3 f, float x, float y, float z, float ate) {
    const float dx = x - cam.x, dz = z - cam.z, d = std::sqrt(dx * dx + dz * dz), fl = std::sqrt(f.x * f.x + f.z * f.z) + 1e-6f;
    if (d > ate) return false;
    return (dx * f.x + dz * f.z) / (d * fl + 1e-6f) > 0.62f && Percepcao::livre(phys, cam, {x, y + 1.3f, z});
  }
  /** Parede entre a e b: barra na altura `h` e também acima ou abaixo (uma laje fina do mapa, pendurada, não é parede). */
  static bool barra(const Physics &phys, Vector3 a, Vector3 b, float h) {
    const auto livre = [&](float q) { return Percepcao::livre(phys, {a.x, a.y + q, a.z}, {b.x, b.y + q, b.z}); };
    return !livre(h) && (!livre(h + 0.35f) || !livre(h - 0.35f));
  }
  void encenar(float dt, FrameInput &in, Wanted &w, Peds &p, Percepcao &per, Traffic &tr, RoadGraph &g, Physics &phys, const Terrain &ter, Vector3 jog) {
    Cena c = cena;
    if (cena == LONGO) { const int q = int(t / 60.f) % 5; c = q == 1 ? TIROTEIO : q == 2 ? PERSEGUICAO : q == 3 ? TRAVADO : MULTIDAO; }
    const auto cada = [&](float s) { return std::fmod(t, s) < dt; };
    (void)p;
    if (c == TIROTEIO) {
      if (cada(7.f)) { const float a = t * 1.7f; per.emitir(Est::TIRO, {jog.x + std::sin(a) * 12.f, jog.y, jog.z + std::cos(a) * 12.f}); }
      if (w.level < 4 && t > 12.f) { w.impor(4); w.ux = jog.x; w.uz = jog.z; }
      in.fwd = std::fmod(t, 16.f) < 5.f ? -1.f : 0.f; in.run = true; in.lookYaw = 0.008f;
    } else if (c == PERSEGUICAO) {
      if (w.level == 0 && cada(10.f)) { w.impor(3); w.ux = jog.x; w.uz = jog.z; }
      in.fwd = std::fmod(t, 20.f) < 15.f ? -1.f : 0.f; in.run = true; in.lookYaw = 0.006f;
    }
    if (c == TRAVADO && !fechou) { // dois carros atravessados fecham a rua do jogador
      fechou = true; tFecha = 40.f; for (int k = 0; k < 2; ++k) bloco[k] = tr.spawnParado(phys, g, ter, jog.x + 14.f, jog.z, false, PI * 0.45f, k ? 2.4f : -2.4f, 0);
    }
    if (tFecha > 0 && (tFecha -= dt) <= 0) for (int &b : bloco) if (b >= 0) { tr.liberar(phys, b); b = -1; }
    if (c != TRAVADO && tFecha <= 0) fechou = false;
  }
  void guardar(const Peds &p, const Traffic &tr) {
    for (std::size_t i = 0; i < NP; ++i) { era[i] = p.act[i]; ax[i] = p.x[i]; ay[i] = p.y[i]; az[i] = p.z[i]; aw[i] = p.yaw[i]; est[i] = p.state[i]; soc[i] = p.socorrido[i]; dentro[i] = p.state[i] == Peds::NALOJA; }
    for (std::size_t i = 0; i < NC; ++i) { eraC[i] = tr.act[i]; cx[i] = tr.x[i]; cy[i] = tr.y[i]; cz[i] = tr.z[i]; cenaC[i] = tr.cena[i]; }
  }
  void medirGente(float dt, const Peds &p, const Traffic &tr, const Physics &phys, const RoadGraph &g, const Terrain &ter, Vector3 cam, Vector3 f) {
    for (std::size_t i = 0; i < NP; ++i) {
      frio[i] -= dt;
      if (era[i] && !p.act[i] && !soc[i] && !dentro[i] && aVista(phys, cam, f, ax[i], ay[i], az[i], 75.f)) { ++sumiu; if (sumiu <= 8) std::printf("  sumiu %d a %.0f m, estado %d, aos %.1f s\n", int(i), double(std::hypot(ax[i] - cam.x, az[i] - cam.z)), int(est[i]), double(t)); }
      if (!era[i] && p.act[i] && aVista(phys, cam, f, p.x[i], p.y[i], p.z[i], 75.f)) { ++brotou; if (brotou <= 8) std::printf("  brotou %d a %.0f m, aos %.1f s\n", int(i), double(std::hypot(p.x[i] - cam.x, p.z[i] - cam.z)), double(t)); }
      if (!era[i] || !p.act[i]) { preso[i] = gira[i] = 0; nTroca[i] = 0; continue; }
      const float mx = p.x[i] - ax[i], mz = p.z[i] - az[i], v = std::hypot(mx, mz) / dt, d = std::hypot(p.x[i] - cam.x, p.z[i] - cam.z);
      const bool dePe = p.state[i] != Peds::CAIDO && p.state[i] != Peds::NALOJA && !p.pulo_(int(i));
      if (p.state[i] == Peds::ANDANDO && d < 70.f) { if (std::hypot(p.x[i] - rx[i], p.z[i] - rz[i]) > 0.8f) { rx[i] = p.x[i]; rz[i] = p.z[i]; preso[i] = 0; } else { maiorPreso = std::max(maiorPreso, preso[i] += dt); if (preso[i] > 20.f && std::fmod(preso[i], 5.f) < dt) std::printf("  pessoa %d presa ha %.0f s em (%.1f, %.1f), fora %d guiada %d, aos %.0f s\n", int(i), double(preso[i]), double(p.x[i]), double(p.z[i]), int(p.fora[i]), int(p.guiado[i]), double(t)); } } else { preso[i] = 0; rx[i] = p.x[i]; rz[i] = p.z[i]; }
      gira[i] = gira[i] * (1.f - dt * 0.5f) + std::remainder(p.yaw[i] - aw[i], 2 * PI); if (std::fabs(gira[i]) > 2.2f * PI) { ++rodopios; gira[i] = 0; }
      if (dePe && v > 0.6f && v < 12.f && d < 60.f && (mx * std::sin(p.yaw[i]) + mz * std::cos(p.yaw[i])) / (v * dt) < 0.1f) costas += double(dt);
      if (p.state[i] == Peds::PARADO && est[i] == Peds::PARADO && (parouP[i] += dt) > 0.35f && v > 0.25f && v < 12.f) desliza += double(dt);
      if (p.state[i] != Peds::PARADO) parouP[i] = 0;
      if (dePe && d < 60.f && v < 20.f && v > 0.01f && barra(phys, {ax[i], ay[i], az[i]}, {p.x[i] + mx * 0.5f, p.y[i], p.z[i] + mz * 0.5f}, 0.9f)) { ++parede; if (parede <= 5) std::printf("  parede: pessoa %d estado %d fora %d em (%.1f, %.1f)\n", int(i), int(p.state[i]), int(p.fora[i]), double(p.x[i]), double(p.z[i])); }
      if (dePe && d < 60.f && std::fabs(p.y[i] - ter.height(p.x[i], p.z[i]) - g.elevacaoRodas(ter, p.x[i], p.z[i])) > 0.25f) flutua += double(dt);
      if (est[i] != p.state[i]) { if (t - tTroca[i] > 4.f) { tTroca[i] = t; nTroca[i] = 0; } if (++nTroca[i] == 6) { ++pisca; } }
      if (!dePe || d > 90.f) continue;
      for (std::size_t k = i + 1; k < NP; ++k) if (p.act[k] && p.state[k] != Peds::CAIDO && p.state[k] != Peds::NALOJA && std::fabs(p.x[k] - p.x[i]) + std::fabs(p.z[k] - p.z[i]) < 0.4f && std::hypot(p.x[k] - p.x[i], p.z[k] - p.z[i]) < 0.32f) junto += double(dt);
      const Caixa2D eu{p.x[i], p.z[i], 0, 1, 0.2f, 0.2f};
      for (std::size_t c = 0; c < NC; ++c) {
        if (!tr.act[c] || std::fabs(tr.x[c] - p.x[i]) + std::fabs(tr.z[c] - p.z[i]) > 9.f) continue;
        const CarSpec &s = carSpec(tr.type[c]); if (Caixa2D::folga({tr.x[c], tr.z[c], std::sin(tr.yaw[c]), std::cos(tr.yaw[c]), s.halfW, s.halfL}, eu) > -0.15f) continue;
        if (tr.speed[c] < 1.2f) dentroCarro += double(dt); else if (frio[i] <= 0) { ++atravessou; frio[i] = 3.f; if (atravessou <= 6) std::printf("  carro %d (policia %d, fuga %d, solto %d) a %.1f m/s atravessou a pessoa %d, estado %d\n", int(c), int(tr.cop[c]), int(tr.fuga[c]), int(tr.fis[c]), double(tr.speed[c]), int(i), int(p.state[i])); }
      }
    }
  }
  void medirCarros(float dt, const Traffic &tr, Physics &phys, Vector3 cam, Vector3 f) {
    for (std::size_t i = 0; i < NC; ++i) {
      if (eraC[i] && !tr.act[i] && !cenaC[i] && aVista(phys, cam, f, cx[i], cy[i], cz[i], 110.f)) { ++sumiuC; if (sumiuC <= 5) std::printf("  carro %d sumiu a %.0f m\n", int(i), double(std::hypot(cx[i] - cam.x, cz[i] - cam.z))); }
      if (!tr.act[i] || !eraC[i]) { parou[i] = giraC[i] = andouC[i] = 0; ayC[i] = tr.rumoVisto(int(i)); continue; }
      if (ayC[i] == 0) ayC[i] = tr.rumoVisto(int(i)); // primeiro quadro
      { const float q = std::exp(-dt); giraC[i] = giraC[i] * q + std::fabs(std::remainder(tr.rumoVisto(int(i)) - ayC[i], 2 * PI)); andouC[i] = andouC[i] * q + std::hypot(tr.x[i] - cx[i], tr.z[i] - cz[i]); ayC[i] = tr.rumoVisto(int(i)); // último segundo: quanto girou e quanto andou
        if (giraC[i] > 1.4f && andouC[i] < 1.2f && tr.fis[i] != Traffic::SOLTO) { ++piao; giraC[i] = 0; std::printf("  carro %d girou no lugar em (%.1f, %.1f): rumo %.2f, via %d, trecho %.1f de comprimento\n", int(i), double(tr.x[i]), double(tr.z[i]), double(tr.rumoVisto(int(i))), tr.edge[i], double(tr.t[i])); } }
      if (tr.fis[i] == Traffic::NA_FAIXA) golpe = std::max(golpe, phys.bodies().GetLinearVelocity(tr.body[i]).Length() - std::fabs(tr.speed[i]));
      const float d = std::hypot(tr.x[i] - cam.x, tr.z[i] - cam.z); if (d > 110.f) { parou[i] = 0; continue; }
      if (!tr.cop[i] && !tr.parado[i] && !tr.cena[i]) { // fluidez: quanto do tempo os carros à volta ficam parados, e por quê
        fluxoT += dt; fluxoV += tr.speed[i] * dt; if (tr.speed[i] < 0.5f) { const int m = tr.vermelho[i] ? 0 : tr.cruzando[i] ? 1 : tr.esperaGente[i] > 0.05f ? 2 : tr.barrado[i] ? 3 : tr.naFrente[i] >= 0 ? 4 : 5; paradoT[m] += dt; if (parou[i] > 12.f) longaT += dt; static const bool diz = std::getenv("ATJ_FLUXO"); if (diz && m != 0 && m != 4 && std::fmod(t, 0.5f) < dt) { const int o = tr.noQue[i]; if (o >= 1000 && o < 2000 && o - 1000 < tr.nObst) { const Caixa2D &b = tr.obst[o - 1000]; std::printf("FOB %.0f %.0f %.2f %.2f %d\n", double(b.x), double(b.z), double(b.hw), double(b.hl), int(tr.type[i])); } else std::printf("FOC %d %s\n", m, o < 0 ? "livre" : o < 1000 ? "carro" : "gente"); if (parou[i] > 25.f && o >= 2000 && tr.gente) { const std::size_t g = std::size_t(o - 2000); const Peds &q = *tr.gente; std::printf("GEN %d ped %d estado %d (%.1f, %.1f) vel %.2f guiado %d gesto %d t %.1f fora %d\n", int(i), int(g), int(q.state[g]), double(q.x[g]), double(q.z[g]), double(q.speed[g]), int(q.guiado[g]), int(q.gesto[g]), double(q.timer[g]), int(q.fora[g])); } std::printf("FLX %d %d %.0f %.0f %.1f %d %d %d %d\n", int(i), m, double(tr.x[i]), double(tr.z[i]), double(parou[i]), int(tr.type[i]), tr.fis[i], int(tr.manobra[i]), tr.porque[i]); } }
      }
      if (tr.parado[i] || tr.cop[i] || tr.speed[i] > 0.5f || tr.fis[i] == Traffic::AVARIADO) parou[i] = 0; else if (parou[i] += dt; parou[i] > maiorParada) { maiorParada = parou[i]; if (maiorParada > 40.f && std::fmod(maiorParada, 10.f) < dt) { std::printf("  carro %d parado ha %.0f s em (%.1f, %.1f), vermelho %d, passa %.1f, gente %.1f, imovel %.1f, via %d fis %d, na frente %d, camera a %.0f m, aos %.0f s\n", int(i), double(maiorParada), double(tr.x[i]), double(tr.z[i]), int(tr.vermelho[i]), double(tr.passa[i]), double(tr.esperaGente[i]), double(tr.imovel[i]), int(tr.edge[i]), int(tr.fis[i]), tr.naFrente[i], double(d), double(t)); int c = int(i); for (int v = 0; v < 8 && c >= 0; ++v) { const auto q = std::size_t(c); std::printf("    fila: %d tipo %d (%.1f, %.1f) rumo %.2f via %d v %.1f policia %d parado %d cena %d fis %d vermelho %d barrado %d por %d passa %.1f imovel %.1f manobra %d porque %d cruza %d\n", c, int(tr.type[q]), double(tr.x[q]), double(tr.z[q]), double(tr.yaw[q]), tr.edge[q], double(tr.speed[q]), int(tr.cop[q]), int(tr.parado[q]), int(tr.cena[q]), int(tr.fis[q]), int(tr.vermelho[q]), int(tr.barrado[q]), tr.noQue[q], double(tr.passa[q]), double(tr.imovel[q]), int(tr.manobra[q]), tr.porque[q], int(tr.cruzando[q])); c = tr.naFrente[q] >= 0 ? tr.naFrente[q] : tr.barrado[q] && tr.noQue[q] >= 0 && tr.noQue[q] < Traffic::N ? tr.noQue[q] : -1; } }; }
      if (tr.cop[i] && std::hypot(tr.x[i] - cx[i], tr.z[i] - cz[i]) < 3.f && std::hypot(tr.x[i] - cx[i], tr.z[i] - cz[i]) > 0.01f && barra(phys, {cx[i], cy[i], cz[i]}, {tr.x[i], tr.y[i], tr.z[i]}, 0.6f)) { ++paredeC; if (paredeC <= 5) std::printf("  parede: viatura %d direto %d em (%.1f, %.1f)\n", int(i), int(tr.direto[i]), double(tr.x[i]), double(tr.z[i])); }
      const auto cx2 = [&](std::size_t k) { const CarSpec &s = carSpec(tr.type[k]); return Caixa2D{tr.x[k], tr.z[k], std::sin(tr.yaw[k]), std::cos(tr.yaw[k]), s.halfW * 0.92f, s.halfL * 0.95f}; };
      for (std::size_t k = i + 1; k < NC; ++k) if (tr.act[k] && !tr.cena[k] && !tr.cena[i] && std::fabs(tr.x[k] - tr.x[i]) + std::fabs(tr.z[k] - tr.z[i]) < 14.f && Caixa2D::folga(cx2(i), cx2(k)) < -0.25f) {
        juntoC += double(dt); static const bool diz = std::getenv("ATJ_FLUXO"); if (diz && std::fmod(t, 1.f) < dt) { // quem está dentro de quem, e em que situação
          std::printf("JUNTO %.0f s %d-%d folga %.2f a %.0f m |", double(t), int(i), int(k), double(Caixa2D::folga(cx2(i), cx2(k))), double(d));
          for (const std::size_t q : {i, k}) std::printf(" tipo %d v %.1f passa %.1f fis %d man %d via %d t %.1f parado %d verm %d frente %d barr %d por %d no %d cruza %d gente %.1f imovel %.1f rumo %.2f |", int(tr.type[q]), double(tr.speed[q]), double(tr.passa[q]), int(tr.fis[q]), int(tr.manobra[q]), tr.edge[q], double(tr.t[q]), int(tr.parado[q]), int(tr.vermelho[q]), tr.naFrente[q], int(tr.barrado[q]), tr.porque[q], tr.noQue[q], int(tr.cruzando[q]), double(tr.esperaGente[q]), double(tr.imovel[q]), double(tr.yaw[q]));
          std::printf("\n"); } }
    }
  }
  static constexpr std::size_t NP = std::size_t(Peds::N), NC = std::size_t(Traffic::N);
  std::array<float, NC> giraC{}, andouC{}, ayC{};
  float golpe = 0, t = -1, maiorPreso = 0, maiorParada = 0, tFecha = 0; bool fechou = false; int bloco[2]{-1, -1};
  int recuos = 0, ult = 0, vis = 0, ret = 0, re = 0, sumiu = 0, brotou = 0, fantasmas = 0, rodopios = 0, parede = 0, atravessou = 0, pisca = 0, sumiuC = 0, piao = 0, paredeC = 0, tiros = 0, tirosEmGente = 0, quadros = 0;
  double costas = 0, desliza = 0, flutua = 0, junto = 0, dentroCarro = 0, juntoC = 0, soma = 0, rss0 = 0, rss1 = 0;
  std::array<bool, NP> era{}, soc{}, dentro{}; std::array<float, NP> ax{}, ay{}, az{}, aw{}, rx{}, rz{}, preso{}, gira{}, parouP{}, frio{}, tTroca{}; std::array<Peds::State, NP> est{}; std::array<int, NP> nTroca{};
  std::array<bool, NC> eraC{}, cenaC{}; std::array<float, NC> cx{}, cy{}, cz{}, parou{};
};
