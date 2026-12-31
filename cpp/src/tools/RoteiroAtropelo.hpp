#pragma once
#include "ai/Peds.hpp"
#include "ai/Percepcao.hpp"
#include "ai/Traffic.hpp"
#include "game/Socorro.hpp"
#include "game/Vehicle.hpp"
#include "map/Streamer.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
/**
 * TESTE DO ATROPELAMENTO (ATJ_ATROPELA=1 com --teste-mapa): leva o carro em linha reta por cima de um pedestre em
 * baixa, média e alta velocidade, sem deixar a pessoa desviar; depois repete 20 passadas com a esquiva ligada e
 * espera a ambulância levar a vítima. Fotos: atropelo-<passo>-<ms>.png.
 */
struct RoteiroAtropelo {
  static constexpr float VEL[3] = {3.f, 7.f, 16.f}; // m/s: 11, 25 e 58 km/h
  static constexpr int PASSADAS = 20;
  bool ligado = false, fim = false; float v = 0; char foto[48] = "";
  Vector3 camAlvo{}, camOlho{};
  /** Sem parede nem poste nos 9 m à frente (o corpo não pode bater em nada: mede-se só o choque). */
  static bool aberto(const Peds &p, std::size_t k, const Physics &phys, const Streamer &mapa) {
    const float x = p.x[k] + std::sin(p.yaw[k]) * 9.f, z = p.z[k] + std::cos(p.yaw[k]) * 9.f, lx = std::cos(p.yaw[k]) * 0.5f, lz = -std::sin(p.yaw[k]) * 0.5f;
    for (const float s : {-1.f, 0.f, 1.f}) if (!Percepcao::livre(phys, {p.x[k] + lx * s + std::sin(p.yaw[k]) * 0.6f, p.y[k] + 0.9f, p.z[k] + lz * s + std::cos(p.yaw[k]) * 0.6f}, {x + lx * s, mapa.height(x, z) + 0.9f, z + lz * s})) return false;
    return true;
  }
  void quadro(float dt, float simT, Peds &p, const Socorro &soc, const Traffic &tr, Vehicle &carro, Physics &phys, const Streamer &mapa) {
    if (simT < 3.f) { v = 0; return; }
    t += dt; pronta = false;
    if (passo == 3) { // vítima do último choque: espera o socorro
      v = 0; const auto k = std::size_t(alvo);
      if (alvo >= 0 && p.act[k]) olhar(p.x[k], p.y[k], p.z[k], p.yaw[k] + 0.9f, 6.5f);
      if (soc.fase != fase) { fase = soc.fase; tf = 0; std::printf("socorro: %.0f s, fase %d\n", double(t), int(fase)); std::fflush(stdout); }
      tf += dt;
      if ((fase >= Socorro::VINDO && fase <= Socorro::LEVANDO) && tf >= 1.6f && tf - dt < 1.6f) tirar(TextFormat("socorro-%d.png", int(fase)));
      if (soc.atendidos > 0 || t > 120.f) { tSocorro = soc.atendidos > 0 ? t : -1.f; passo = 4; t = 0; alvo = -1; p.ajuste.chancePular = chance; p.ajuste.chanceDistraido = distr; }
      (void)tr; return;
    }
    if (passo > 3 + PASSADAS) { fim = true; return; }
    if (alvo < 0) { // escolhe quem está andando na calçada, longe de outra gente
      if (passo == 0) { chance = p.ajuste.chancePular; distr = p.ajuste.chanceDistraido; p.ajuste.chancePular = p.ajuste.chanceDistraido = -1.f; }
      for (int i = (ult + 1) % Peds::N, n = 0; n < Peds::N; ++n, i = (i + 1) % Peds::N)
        if (const auto k = std::size_t(i); p.act[k] && p.state[k] == Peds::ANDANDO && !p.corredor[k] && (passo > 2 || t > 8.f || aberto(p, k, phys, mapa))) { alvo = i; break; }
      if (alvo < 0) { v = 0; return; }
      ult = alvo; const auto k = std::size_t(alvo); rumo = p.yaw[k]; vel = passo < 3 ? VEL[passo] : 10.f; ande = -(vel * 1.6f + 3.f); t = 0; bateu = false; px = p.x[k]; pz = p.z[k];
      if (passo > 3) p.state[k] = Peds::ANDANDO;
    }
    const auto k = std::size_t(alvo);
    if (!bateu && ande < -1.f) { px = p.x[k]; pz = p.z[k]; }
    ande += vel * dt; v = vel;
    if (passo <= 3 || (!pulouAlvo && !p.pulo_(alvo) && ande < -vel * 1.3f)) { cx0 = px; cz0 = pz; } // com esquiva: o carro não segue quem já pulou
    const float cx = cx0 + std::sin(rumo) * ande, cz = cz0 + std::cos(rumo) * ande;
    carro.teleport(phys, cx, mapa.height(cx, cz) + 0.45f, cz, rumo);
    olhar(p.x[k], p.y[k], p.z[k], rumo + 1.9f, 6.f);
    if (passo < 3) {
      if (!bateu && (p.tropecou(alvo) || p.state[k] == Peds::CAIDO)) { bateu = true; tb = 0; caiu = p.state[k] == Peds::CAIDO; forte = p.grave(alvo); x0 = p.x[k]; z0 = p.z[k]; }
      if (bateu) {
        for (const float q : {0.12f, 0.45f, 1.1f, 2.4f}) if (tb < q && tb + dt >= q) tirar(TextFormat("atropelo-%d-%04d.png", passo + 1, int(q * 1000)));
        tb += dt; alto = std::max(alto, p.y[k] - mapa.height(p.x[k], p.z[k])); v = tb > 0.3f ? 0 : v;
        if (tb > 0.3f) ande -= vel * dt;
      }
      if (tb > 4.5f || t > 9.f) {
        std::printf("atropelo a %2.0f km/h: %s · corpo andou %.1f m · altura máx. %.2f m · agora %s\n", double(vel * 3.6f), !bateu ? "NAO BATEU" : !caiu ? "tropeçou" : !forte ? "caiu" : "foi arremessado",
                    double(std::hypot(p.x[k] - x0, p.z[k] - z0)), double(alto), p.state[k] == Peds::CAIDO ? (p.grave(alvo) ? "no chão, espera socorro" : "levantando") : "de pé");
        std::fflush(stdout);
        ok[passo] = bateu && (passo == 0 ? !caiu && p.state[k] != Peds::CAIDO : passo == 1 ? caiu && !forte && !p.grave(alvo) : forte && p.grave(alvo) && p.voo(alvo) > 3.f);
        alto = 0; tb = 0; ++passo; t = 0; if (passo < 3) alvo = -1;
      }
    } else if (pulouAlvo |= p.pulo_(alvo), atingiu |= p.state[k] == Peds::CAIDO; ande > 6.f) {
      nPulou += pulouAlvo; nAting += atingiu; nSalvo += pulouAlvo && !atingiu; pulouAlvo = atingiu = false; ++passo; alvo = -1; }
  }
  void olhar(float x, float y, float z, float a, float d) { camAlvo = {x, y + 0.9f, z}; camOlho = {x + std::sin(a) * d, y + 2.2f, z + std::cos(a) * d}; }
  void tirar(const char *nome) { std::snprintf(foto, sizeof foto, "%s", nome); pronta = true; }
  bool fotoAgora() const { return pronta; }
  int resumo(const Peds &p, const Socorro &soc) const {
    std::printf("esquiva a 36 km/h: %d passadas, %d pularam para o lado (%d escaparam), %d atingidos\nsocorro: %s\n", PASSADAS, nPulou, nSalvo, nAting, tSocorro > 0 ? TextFormat("vítima levada em %.0f s", double(tSocorro)) : "NAO CHEGOU");
    const bool bom = ok[0] && ok[1] && ok[2] && soc.atendidos > 0 && nSalvo >= PASSADAS / 2;
    std::printf("%s\n", bom ? "APROVADO" : "REPROVADO"); return bom ? 0 : 1;
  }
private:
  int passo = 0, alvo = -1, ult = -1, nPulou = 0, nAting = 0, nSalvo = 0; bool bateu = false, pulouAlvo = false, atingiu = false, caiu = false, forte = false, pronta = false, ok[3]{}; Socorro::Fase fase = Socorro::NADA;
  float t = 0, tb = 0, tf = 0, rumo = 0, vel = 0, ande = 0, px = 0, pz = 0, cx0 = 0, cz0 = 0, x0 = 0, z0 = 0, alto = 0, chance = 0, distr = 0, tSocorro = -1;
};
