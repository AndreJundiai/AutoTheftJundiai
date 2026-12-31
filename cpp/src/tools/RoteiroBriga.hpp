#pragma once
#include "ai/Peds.hpp"
#include "ai/Traffic.hpp"
#include "core/Entrada.hpp"
#include "game/Player.hpp"
#include "game/Socorro.hpp"
#include "game/VidaRua.hpp"
#include "map/Streamer.hpp"
#include "world/Pets.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
/**
 * TESTE DA BRIGA E DOS ANIMAIS (ATJ_BRIGA=1 com --teste-mapa): soco de longe não pega; golpes até a morte (o corpo não levanta, não anda, não tem
 * IA e só some levado pela ambulância); golpes até o desmaio (acorda); reações diferentes (revidar, filmar, ligar, fugir); e um carro passando por
 * cima dos animais, um soco do lado deles, carinho e comida. Fotos: briga-<caso>.png.
 */
struct RoteiroBriga {
  enum Caso { LONGE, MATA, DESMAIA, REACOES, ANIMAIS, CARINHO, N_CASOS };
  bool ligado = false, fim = false, pronta = false; char foto[32] = ""; Vector3 camAlvo{}, camOlho{}; CarroPerto carro;
  void quadro(float dt, float simT, FrameInput &in, float &yaw, float &vida, Wanted &w, Player &pl, Peds &pe, const Socorro &soc, const VidaRua &vr, Pets &pets, const Traffic &tr, const Streamer &m) {
    pronta = false; if (simT < 3.f || fim || m.pending() > 0) return;
    w.level = 0; carro.existe = false; if (caso != REACOES) vida = 100; t += dt; tc += dt;
    const Vector3 q = pl.position();
    // animais: nunca encostados na lataria de um carro, em caso nenhum
    for (int i = 0; i < Pets::N; ++i) for (int c = 0; c < Traffic::N; ++c) if (const auto k = std::size_t(i), j = std::size_t(c); pets.act[k] && tr.act[j] && dentro(pets.x[k], pets.z[k], tr.x[j], tr.z[j], tr.yaw[j], carSpec(tr.type[j]))) ++tocou;
    switch (caso) {
    case LONGE: // soco a 2,6 m: ninguém sente
      if (alvo < 0) { if (alvo = escolher(pe, m, -1); alvo < 0) return; encostar(pl, pe, 2.6f); t = 0; return; }
      if (t < 0.6f) { encostar(pl, pe, 2.6f); in.golpe = t - dt < 0.1f && t >= 0.1f; return; }
      nota(pe.vida[std::size_t(alvo)] >= 100.f, "soco a 2,6 m não alcança"); break;
    case MATA: case DESMAIA: {
      if (alvo < 0) {
        pe.ajuste.chanceDesmaio = caso == MATA ? 0.f : 1.f; mortes0 = pe.mortes; if (alvo = escolher(pe, m, -1); alvo < 0) return; encostar(pl, pe, 0.9f); t = 0; vida0 = 100; bateu = false; return; }
      const auto k = std::size_t(alvo);
      if (!bateu) {
        if (!pe.act[k] || (t > 14.f && pe.vida[k] == vida0)) { alvo = -1; return; } // sumiu, entrou numa loja ou escapou: outra pessoa
        if (pe.vida[k] != vida0) { vida0 = pe.vida[k]; t = 0; }
        { const float a = pl.heading + 1.75f; camAlvo = {q.x + std::sin(pl.heading) * 0.5f, q.y + 0.95f, q.z + std::cos(pl.heading) * 0.5f}; camOlho = {q.x + std::sin(a) * 3.1f, q.y + 1.3f, q.z + std::cos(a) * 3.1f}; }
        if (pe.state[k] != Peds::CAIDO) { if (std::hypot(pe.x[k] - q.x, pe.z[k] - q.z) > 1.25f && !pl.batendo()) encostar(pl, pe, 0.9f); if ((tg -= dt) <= 0) { tg = 0.5f; in.golpe = true; } }
        if (const int g = pl.golpeAtual(0.32f, 0.55f); g && !(viu >> g & 1)) { viu |= 1 << g; tirar(g == Player::CHUTE ? "briga-chute.png" : g == Player::SOCO ? "briga-soco.png" : "briga-soco2.png"); }
        bateu = caso == MATA ? pe.morto[k] : pe.desmaiado(alvo); if (bateu) { t = 0; levantou = false; pe.ajuste.chanceDesmaio = chance; }
        else if (tc > 150.f) { nota(false, caso == MATA ? "morrer" : "desmaiar"); break; }
        return;
      }
      camAlvo = {pe.x[k], pe.y[k] + 0.4f, pe.z[k]}; camOlho = {pe.x[k] + 3.2f, pe.y[k] + 2.2f, pe.z[k] + 2.6f};
      if (t >= 2.5f && t - dt < 2.5f) { tirar(caso == MATA ? "briga-morto.png" : "briga-desmaio.png"); cx = pe.x[k]; cz = pe.z[k]; }
      if (caso == MATA) {
        levantou |= pe.act[k] && pe.morto[k] && (pe.state[k] != Peds::CAIDO || pe.vaiLevantar(alvo));
        maca |= pe.socorrido[k] || soc.atendidos > 0; if (t > 2.5f && !maca) { if (t < 5.f) { cx = pe.x[k]; cz = pe.z[k]; } /* num barranco o corpo ainda rola: a medida começa com ele parado */ andou = std::max(andou, std::hypot(pe.x[k] - cx, pe.z[k] - cz)); sumiu |= !pe.act[k]; }
        if (soc.atendidos == 0 && t < 200.f) return;
        std::printf("briga: morto não levantou: %s · andou %.2f m · sumiu na cara: %s · ambulância: %s em %.0f s\n", levantou ? "NAO" : "sim", double(andou), sumiu ? "SIM" : "não", soc.atendidos ? "levou" : "NAO CHEGOU", double(t));
        nota(!levantou && andou < 0.6f && !sumiu && soc.atendidos > 0, "morto fica no chão até a ambulância");
      } else {
        if (pe.act[k] && pe.state[k] == Peds::CAIDO && t < 30.f) return;
        nota(pe.act[k] && t > 8.f && t < 30.f && !pe.morto[k], "desmaiado acorda e levanta");
      }
      break; }
    case REACOES: { // bate em gente de cada jeito, um golpe por pessoa, e deixa reagir
      if (vida < 40) vida = 100;
      if (alvo < 0) { const bool todas = nBriga > 0 && levou && vr.filmando > 0 && vr.ligando > 0 && nFuga > 0; if (tc > 260.f || (todas && rodada > 5)) { std::printf("briga: revidaram %d (dano no jogador %s) · filmaram %d · ligaram %d · reações %d\n", nBriga, levou ? "sim" : "NAO", vr.filmando, vr.ligando, vr.reacoes); nota(todas, "reações variadas"); break; }
        if (alvo = escolher(pe, m, jeito); alvo < 0) { if (t > 6.f) { jeito = (jeito + 1) % 4; t = 0; } return; } t = 0; vida0 = vida; encostar(pl, pe, 0.9f); in.empurrar = true; return; }
      const auto k = std::size_t(alvo); olhar(q, 4.f, yaw);
      if (t < 0.5f && pe.vida[k] >= 100.f) encostar(pl, pe, 0.9f);
      if (t >= 1.6f && t - dt < 1.6f) { nBriga += pe.state[k] == Peds::BRIGANDO || pe.vaiRevidar(alvo); nFuga += pe.state[k] == Peds::FUGINDO; std::snprintf(foto, sizeof foto, "briga-reacao-%d.png", jeito); pronta = true; }
      levou |= vida < vida0;
      if (t > (jeito == Peds::REVIDA ? 9.f : 4.f)) { ++rodada; alvo = -1; t = 0; if (rodada % 2 == 0 || jeito == Peds::REVIDA) jeito = (jeito + 1) % 4; }
      return; }
    case ANIMAIS: { // carro fantasma a 70 km/h por cima de cada animal
      if (pets.ativos() < 4 && tc < 30.f) return;
      const float dist = 26.f, v = 19.4f; if (bicho >= 0 && !pets.act[std::size_t(bicho)]) bicho = -1;
      if (bicho < 0) { if (passadas >= 24) { nota(tocou == 0 && passadas >= 24 && pets.desvios > 8, "nenhum carro encosta num animal"); std::printf("animais: %d passadas, %d desvios, %d toques\n", passadas, pets.desvios, tocou); break; }
        if (t > 60.f) { nota(false, "animais por perto"); break; }
        const int i = int(prox++ % Pets::N); if (!pets.act[std::size_t(i)] || pets.alt[std::size_t(i)] > 0) return; bicho = i; rumo = float(prox) * 1.7f; bx = pets.x[std::size_t(i)]; bz = pets.z[std::size_t(i)]; t = 0; }
      const CarSpec &s = carSpec(CarType::SEDAN); carro = {bx + std::sin(rumo) * (t * v - dist), bz + std::cos(rumo) * (t * v - dist), rumo, v, s.halfL, s.halfW, true};
      const auto k = std::size_t(bicho); if (pets.alt[k] < 1.6f && dentro(pets.x[k], pets.z[k], carro.x - std::sin(rumo) * v * dt, carro.z - std::cos(rumo) * v * dt, rumo, s)) ++tocou;
      if (t * v > dist * 1.7f) { bicho = -1; ++passadas; t = 0; }
      return; }
    case CARINHO: {
      if (bicho < 0) { for (int i = (tc < 25.f ? int(rodada % 2) * 3 : 0), n = 0; n < Pets::AVE0 && bicho < 0; ++n) if (const int b = (i + n) % Pets::AVE0; pets.act[std::size_t(b)] && pets.foge[std::size_t(b)] <= 0 && m.ready(pets.x[std::size_t(b)], pets.z[std::size_t(b)])) bicho = b; if (bicho < 0) { if (tc > 90.f) { nota(false, "animal para carinho"); break; } return; } t = 0; }
      const auto k = std::size_t(bicho);
      if (t < 0.4f) { pl.teleport(JPH::RVec3(pets.x[k] - std::sin(pets.rumo[k]) * -0.95f, pets.y[k] + 0.15f, pets.z[k] + std::cos(pets.rumo[k]) * 0.95f)); pets.vel[k] = 0; }
      in.pressE = (t >= 0.5f && t - dt < 0.5f) || (t >= 3.f && t - dt < 3.f && pets.perto(q.x, q.z) == bicho);
      camAlvo = {pets.x[k], pets.y[k] + 0.35f, pets.z[k]}; camOlho = {pets.x[k] + std::cos(pets.rumo[k]) * 2.4f, pets.y[k] + 1.3f, pets.z[k] - std::sin(pets.rumo[k]) * 2.4f};
      if (t >= 1.3f && t - dt < 1.3f) { std::snprintf(foto, sizeof foto, "briga-carinho-%d.png", rodada % 2); pronta = true; }
      if (t < 5.f) return;
      bicho = -1; ++rodada; if (rodada < 2 || ((!pets.carinhos || !pets.comidas) && tc < 90.f)) return; // um carro pode ter espantado o animal: outro
      { in.golpe = true; bool todos = true; for (const float a : pets.x) todos = todos && std::isfinite(a); nota(pets.carinhos > 0 && pets.comidas > 0 && todos, "carinho e comida"); }
      break; }
    default: break;
    }
    ++caso; alvo = bicho = -1; t = tc = 0; rodada = 0; if (caso >= N_CASOS) fim = true;
  }
  int resumo() const { const bool b = bons == N_CASOS; std::printf("%s\n", b ? "APROVADO" : "REPROVADO"); return b ? 0 : 1; }
private:
  static bool dentro(float x, float z, float cx, float cz, float r, const CarSpec &s) { const float dx = x - cx, dz = z - cz; return std::fabs(dx * std::sin(r) + dz * std::cos(r)) < s.halfL && std::fabs(dx * std::cos(r) - dz * std::sin(r)) < s.halfW; }
  int escolher(const Peds &pe, const Streamer &m, int j) const { int b = -1; for (int i = 0; i < Peds::N && b < 0; ++i) if (const auto k = std::size_t(i); pe.act[k] && pe.state[k] == Peds::ANDANDO && !pe.guiado[k] && !pe.ocupado(i) && pe.vida[k] >= 100.f && (j < 0 || pe.jeito(i) == j) && m.ready(pe.x[k], pe.z[k])) b = i; return b; }
  void encostar(Player &pl, const Peds &pe, float d) const { const auto k = std::size_t(alvo); const float r = pe.yaw[k]; pl.teleport(JPH::RVec3(pe.x[k] + std::sin(r) * d, pe.y[k] + 0.02f, pe.z[k] + std::cos(r) * d)); pl.heading = r + PI; }
  void olhar(Vector3 q, float d, float &yaw) { camAlvo = {q.x, q.y + 1.f, q.z}; camOlho = {q.x + d, q.y + 1.9f, q.z + d * 0.7f}; (void)yaw; }
  void tirar(const char *n) { std::snprintf(foto, sizeof foto, "%s", n); pronta = true; }
  void nota(bool certo, const char *o) { std::printf("briga: %-40s %s\n", o, certo ? "ok" : "FALHOU"); std::fflush(stdout); bons += certo; }
  int viu = 0, caso = 0, alvo = -1, bicho = -1, bons = 0, mortes0 = 0, jeito = 0, rodada = 0, nBriga = 0, nFuga = 0, passadas = 0, tocou = 0; unsigned prox = 0;
  bool bateu = false, maca = false, levantou = false, sumiu = false, levou = false; float t = 0, tc = 0, tg = 0, cx = 0, cz = 0, bx = 0, bz = 0, rumo = 0, andou = 0, vida0 = 100; static constexpr float chance = 0.6f; // Peds::ajuste.chanceDesmaio
};
