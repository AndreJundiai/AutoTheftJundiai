#pragma once
#include "ai/Peds.hpp"
#include "ai/Traffic.hpp"
#include "core/Entrada.hpp"
#include "game/EnterExit.hpp"
#include "game/Interiores.hpp"
#include "game/Player.hpp"
#include "game/Policia.hpp"
#include "game/Transicao.hpp"
#include "map/Streamer.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
/**
 * TESTE DA POLÍCIA (ATJ_POLICIA=1 com --teste-mapa): crime sem ninguém por perto não conta; testemunha liga e conta; 1 estrela aborda sem atirar e
 * libera quem para; perde o jogador de vista, procura na última posição e desiste; prende (delegacia, multa, dívida); rendição paga menos;
 * bloqueio com 3 estrelas; helicóptero e equipe tática com 5. Em todos: nenhuma viatura nasce à vista. Fotos: policia-<caso>.png.
 */
struct RoteiroPolicia {
  enum Caso { NINGUEM, TESTEMUNHA, ABORDA, FOGE, PRENDE, RENDE, TATICA, BLOQUEIO, N_CASOS };
  bool ligado = false, fim = false, pronta = false, alto = false; char foto[32] = "";
  void quadro(float dt, float simT, FrameInput &in, float &yaw, float &vida, float &dinheiro, Wanted &w, Player &pl, EnterExit &ee, Vehicle *carros, Policia &po, Traffic &tr, Peds &pe, Transicao &tz,
              const Interiores &inte, const RoadGraph &g, const Terrain &ter, Physics &phys, EventBus<> &bus, Streamer &m) {
    if (simT < 3.f || fim) return;
    if (m.pending() > 0 && !tz.ativa() && t <= 0) return; // só começa um caso com o bairro carregado
    vida = 100; t += dt; const Vector3 q = pl.position(); (void)yaw; (void)g; (void)pe;
    pulo = std::hypot(q.x - qx, q.z - qz) > 4.f ? 0.5f : pulo - dt; qx = q.x; qz = q.z; // o teste teleporta o jogador: a distância logo depois não vale
    for (int i = 0; i < Traffic::N; ++i) { // onde nascem as viaturas
      const auto k = std::size_t(i); const bool tem = tr.act[k] && tr.cop[k];
      if (tem && !tinha[k] && t > dt * 1.5f) { // no 1º quadro do caso ela já rodava enquanto o teste esperava o mapa: a distância não é a de onde nasceu
        const Vector3 o = ee.estado == Estado::DIRIGINDO && ee.carro ? ee.carro->position(phys) : q; /* dirigindo, vale o carro: o corpo do jogador fica para trás */ const float d = std::hypot(tr.x[k] - o.x, tr.z[k] - o.z); if (pulo <= 0) perto = std::min(perto, d); ++nasceram;
        if (pulo <= 0 && d < 70.f) std::printf("  viatura %d nasceu a %.0f m: caso %d, t %.1f, estrelas %d, parada %d, chegou %d, em cena %d\n", i, double(d), caso, double(t), int(w.level), int(tr.parado[k]), int(tr.chegou[k]), int(tr.cena[k])); }
      tinha[k] = tem;
    }
    if (t <= dt && tz.ativa()) { t = 0; return; } // o caso anterior acabou no meio de uma prisão: espera a tela clarear
    if (t <= dt && caso != NINGUEM && !m.ready(0, 0) && ee.estado == Estado::APE) { pl.teleport(JPH::RVec3(6, m.height(6, 6) + 3.f, 6)); pl.speed = 0; t = 0; return; } // volta para o bairro e espera
    if (t <= dt) { po.encerrar(w, tr, phys); viu = false; dinheiro0 = dinheiro; tiros0 = po.tiros; if (caso != PRENDE && caso != RENDE) { x0 = 0; z0 = 0; } if (m.ready(0, 0) && ee.estado == Estado::APE && std::hypot(q.x - 6.f, q.z - 6.f) > 60.f) por(pl, m, 6.f, 6.f); }
    if ((td += dt) > 6.f) { td = 0; float bd = 1e9f; int b = -1; for (int i = 0; i < Traffic::N; ++i) if (const auto k = std::size_t(i); tr.act[k] && tr.cop[k]) if (const float d = std::hypot(tr.x[k] - q.x, tr.z[k] - q.z); d < bd) { bd = d; b = i; }
      const auto k = std::size_t(std::max(b, 0)); float pd = -1; for (std::size_t i = 0; i < std::size_t(Policia::N); ++i) if (po.act[i]) { const float d = std::hypot(po.x[i] - q.x, po.z[i] - q.z); if (pd < 0 || d < pd) pd = d; }
      std::printf("  caso %d t %.0f: %d estrelas, estado %d, vendo %d, viatura a %.0f m (v %.1f, parado %d, travado %.1f), %d a pé (%.1f m)\n", caso, double(t), w.level, int(po.estado), int(po.vendo()), b < 0 ? -1. : double(bd), double(tr.speed[k]), int(tr.parado[k]), double(tr.travado[k]), po.aPe(), double(pd)); }
    const auto foto1 = [&](const char *n) { if (!viu) { viu = true; std::snprintf(foto, sizeof foto, "%s", n); pronta = true; } };
    switch (caso) {
    case NINGUEM:
      if (t <= dt) { po.ajuste.testemunhaAte = 0; po.ajuste.viaturas[0] = 0; for (int i = 0; i < Traffic::N; ++i) if (tr.act[std::size_t(i)] && tr.cop[std::size_t(i)]) tr.liberar(phys, i); w.add(2); return; }
      if (t < 3.f) return;
      nota(w.level == 0 && w.pendente == 0, "crime sem ninguém por perto não conta"); po.ajuste = AjustePolicia{}; break;
    case TESTEMUNHA:
      if (t <= dt || (w.pendente == 0 && w.level == 0 && t < 80.f && int(t * 0.2f) != int((t - dt) * 0.2f))) { po.ajuste.testemunhaAte = 60.f; po.ajuste.viaturas[0] = 0; for (int i = 0; i < Traffic::N; ++i) if (tr.act[std::size_t(i)] && tr.cop[std::size_t(i)]) tr.liberar(phys, i); w.add(1); }
      if (w.level == 0 && t < 90.f) { if (w.pendente > 0) antes = true; return; }
      nota(antes && w.level == 1 && po.denuncias > 0, "testemunha liga e a polícia fica sabendo"); std::printf("policia: estrela em %.0f s, %d ligação\n", double(t), po.denuncias); po.ajuste = AjustePolicia{}; break;
    case ABORDA:
      if (t <= dt) { w.impor(1); fimV = Policia::NENHUM; }
      if (po.estado != Policia::PATRULHA) maxEst = std::max(maxEst, int(w.level));
      for (std::size_t k = 0; k < std::size_t(Policia::N); ++k) if (po.act[k] && po.acao[k] == Policia::ORDEM) { alvo(po, k, q); foto1("policia-aborda.png"); }
      if (w.level == 0 && dinheiro >= dinheiro0 && t < 120.f) w.impor(1); // a viatura não achou: chama outra
      if (w.level > 0 && t < 120.f) return;
      if (dinheiro >= dinheiro0) { // não foi liberado: quem estava perto e o que fazia
        std::printf("  jogador em %.1f, %.1f · estado %d · %d abordagens\n", double(q.x), double(q.z), po.estado, po.abordagens);
        for (std::size_t k = 0; k < std::size_t(Policia::N); ++k) if (po.act[k]) std::printf("  policial %d: a %.1f m, acao %d, vel %.1f, desvio %.2f, carro %d\n", int(k), double(std::hypot(po.x[k] - q.x, po.z[k] - q.z)), int(po.acao[k]), double(po.vel[k]), double(po.desvio[k]), po.carro[k]);
        for (std::size_t k = 0; k < std::size_t(Traffic::N); ++k) if (tr.act[k] && tr.cop[k]) std::printf("  viatura %d: a %.1f m, vel %.1f, parada %d, chegou %d\n", int(k), double(std::hypot(tr.x[k] - q.x, tr.z[k] - q.z)), double(tr.speed[k]), int(tr.parado[k]), int(tr.chegou[k]));
      }
      nota(dinheiro < dinheiro0 && po.abordagens > 0 && po.tiros == tiros0, "1 estrela: manda parar, não atira, libera"); std::printf("policia: abordado e liberado em %.0f s, multa R$ %.0f\n", double(t), double(dinheiro0 - dinheiro)); break;
    case FOGE: // espera ser visto, some para longe e confere que a polícia continua onde viu
      if (t <= dt) { w.impor(2); etapa = 0; }
      if (etapa == 0) { if (!po.vendo() || po.aPe() == 0) { if (t > 100.f) { nota(false, "perseguir"); break; } if (w.level == 0) w.impor(2); return; } etapa = 1; te = 0; ux = q.x; uz = q.z; por(pl, m, q.x + 75.f, q.z - 95.f); return; }
      te += dt; if (po.vendo()) { ux = w.ux; uz = w.uz; }
      if (w.level > 0) { if (!po.vendo() && te > 1.f) { erro = std::max(erro, std::hypot(w.ux - ux, w.uz - uz)); procurou |= po.estado == Policia::PROCURAR; if (te > 5.f) foto1("policia-procura.png"); } else if (te > 1.f) { ux = w.ux; uz = w.uz; float mx = q.x + 60.f, mz = q.z - 70.f, md = -1; // foge para o lado mais longe das viaturas, como faria uma pessoa
        for (int k = 0; k < 8; ++k) { const float ang = float(k) * PI / 4, x = q.x + 100.f * std::sin(ang), z = q.z + 100.f * std::cos(ang); float d = 1e9f; for (std::size_t i = 0; i < std::size_t(Traffic::N); ++i) if (tr.act[i] && tr.cop[i]) d = std::min(d, std::hypot(tr.x[i] - x, tr.z[i] - z)); if (d > md) { md = d; mx = x; mz = z; } }
        por(pl, m, mx, mz); te = 0; ++sumidas; } if (t < 200.f) return; }
      std::printf("policia: perdeu de vista e desistiu %.0f s depois · última posição guardada (desvio %.1f m) · fugas %d\n", double(te), double(erro), sumidas + 1);
      nota(w.level == 0 && procurou && erro < 1.f, "perde de vista, procura e desiste"); break;
    case PRENDE: case RENDE:
      if (t <= dt) { w.impor(2); dinheiro = caso == PRENDE ? 50.f : 500.f; dinheiro0 = dinheiro; etapa = 0; }
      if (etapa == 0) {
        for (std::size_t k = 0; k < std::size_t(Policia::N); ++k) if (po.act[k] && std::hypot(po.x[k] - q.x, po.z[k] - q.z) < 3.f) { alvo(po, k, q); if (caso == RENDE ? po.rendido() : true) foto1(caso == PRENDE ? "policia-prende.png" : "policia-rende.png"); }
        const Policia::Jogador j{q.x, q.y, q.z, 0, 0, true}; if (caso == RENDE && !po.rendido() && po.podeRender(w, j)) in.pressE = int(t * 4) != int((t - dt) * 4);
        if (tz.motivo == Transicao::DELEGACIA) { etapa = 1; te = 0; return; }
        if (w.level == 0) w.impor(2);
        if (t > 120.f) { nota(false, caso == PRENDE ? "prender" : "render-se"); break; }
        return;
      }
      te += dt; if (tz.ativa()) return;
      { const char *onde = inte.dentroDe() ? inte.tipoDentro() : nullptr; const bool dele = onde && std::string(onde) == "Delegacia"; const float pagou = dinheiro0 - dinheiro;
        std::printf("policia: %s: pagou R$ %.0f, está em: %s, tela preta %.1f s\n", caso == PRENDE ? "preso" : "rendido", double(pagou), onde ? onde : "rua", double(te));
        std::snprintf(foto, sizeof foto, "policia-delegacia-%d.png", int(caso)); pronta = true; alvoCam = {0, -999, 0};
        nota(w.level == 0 && dele && (caso == PRENDE ? pagou > 49.f && dinheiro < 1.f : pagou > 60.f && pagou < 80.f), caso == PRENDE ? "preso: delegacia, multa e dívida" : "rendição: multa menor"); }
      break;
    case TATICA:
      if (t <= dt) { w.impor(5); por(pl, m, 6.f, 6.f); }
      if (w.level > 0 && w.level < 5) w.impor(5);
      if (po.aPe() > 1 && po.temHeli()) { for (std::size_t k = 0; k < std::size_t(Policia::N); ++k) if (po.act[k] && (po.acao[k] == Policia::ATIRA || po.acao[k] == Policia::COBERTURA)) { alvo(po, k, q); ++cobre; foto1("policia-tatica.png"); } }
      if (t > 14.f && !heliVisto && po.temHeli() && std::hypot(po.posHeli.x - q.x, po.posHeli.z - q.z) < 60.f) { heliVisto = true; alvoCam = po.posHeli; olhoCam = {q.x, q.y + 1.7f, q.z}; std::snprintf(foto, sizeof foto, "policia-heli.png"); pronta = true; return; }
      if ((!heliVisto || po.tiros == tiros0 || !viu) && t < 120.f && !tz.ativa()) return;
      std::printf("policia: 5 estrelas: %d a pé, %d tiros, helicóptero %s\n", po.aPe(), po.tiros - tiros0, heliVisto ? "sim" : "não"); nota(heliVisto && po.tiros > tiros0 && cobre > 0, "helicóptero, equipe tática e cobertura"); break;
    case BLOQUEIO: { // foge de carro numa rua comprida
      if (tz.ativa()) return;
      if (ee.estado != Estado::DIRIGINDO) { if (!m.ready(0, 0)) { por(pl, m, 6.f, 6.f); return; } ee.forcar(pl, &carros[0], bus); }
      if (w.level != 3) w.impor(3);
      if (t <= dt || (tg += dt) > 7.f) { tg = 0; pulo = 0.5f; /* a posição do jogador só acompanha o carro no quadro seguinte */ Vector3 p; float h; const float a = float(++rumoN) * 1.3f, r = 50.f; if (m.nearestRoad(std::sin(a) * r, std::cos(a) * r, p, h)) carros[0].teleport(phys, p.x, m.height(p.x, p.z) + 0.8f, p.z, h + (rumoN & 1 ? PI : 0.f)); }
      in.fwd = ee.carro->speed(phys) < 11.f ? 1.f : 0.f; w.ux = q.x;
      if (po.bloqueios == 0 && t < 150.f) return;
      for (int i = 0; i < Traffic::N; ++i) if (const auto k = std::size_t(i); tr.act[k] && tr.cop[k] && tr.parado[k] && tr.cena[k]) { alvoCam = {tr.x[k], ter.height(tr.x[k], tr.z[k]) + 0.6f, tr.z[k]}; olhoCam = {alvoCam.x + 9.f, alvoCam.y + 5.f, alvoCam.z + 9.f}; foto1("policia-bloqueio.png"); }
      const Vector3 c = ee.carro->position(phys); std::printf("policia: bloqueio em %.0f s, a %.0f m\n", double(t), double(std::hypot(alvoCam.x - c.x, alvoCam.z - c.z)));
      nota(po.bloqueios > 0, "3 estrelas: bloqueio na rua"); break; }
    default: break;
    }
    ++caso; t = 0; if (caso >= N_CASOS) { fim = true; std::printf("policia: %d viaturas nasceram, a mais perto a %.0f m · ré para sair do aperto: %d\n", nasceram, double(perto), tr.res); }
  }
  bool temCam() const { return alvoCam.y > -900.f && (pronta || alvoCam.y > -900.f); }
  Vector3 alvoCam{0, -999, 0}, olhoCam{};
  int resumo() const { const bool b = bons == N_CASOS && perto > 55.f; std::printf("%s\n", b ? "APROVADO" : "REPROVADO"); return b ? 0 : 1; }
private:
  void alvo(const Policia &p, std::size_t k, Vector3 q) { const float dx = p.x[k] - q.x, dz = p.z[k] - q.z, d = std::hypot(dx, dz) + 0.01f; alvoCam = {(p.x[k] + q.x) * 0.5f, q.y + 1.f, (p.z[k] + q.z) * 0.5f}; const float r = std::max(3.6f, d * 0.75f); olhoCam = {alvoCam.x + dz / d * r, q.y + 2.f, alvoCam.z - dx / d * r}; }
  static void por(Player &pl, Streamer &m, float x, float z) { Vector3 p; float h; if (!m.nearestRoad(x, z, p, h)) p = {x, 0, z}; pl.teleport(JPH::RVec3(p.x, m.height(p.x, p.z) + 0.4f, p.z)); }
  void nota(bool certo, const char *o) { std::printf("policia: %-44s %s\n", o, certo ? "ok" : "FALHOU"); std::fflush(stdout); bons += certo; }
  std::array<bool, Traffic::N> tinha{}; int caso = 0, bons = 0, etapa = 0, tiros0 = 0, maxEst = 0, fimV = 0, nasceram = 0, sumidas = 0, cobre = 0, rumoN = 0; bool viu = false, antes = false, procurou = false, heliVisto = false;
  float pulo = 1, qx = 0, qz = 0, td = 0, t = 0, te = 0, tg = 0, perto = 1e9f, dinheiro0 = 0, ux = 0, uz = 0, erro = 0, x0 = 0, z0 = 0;
};
