#pragma once
#include "core/Entrada.hpp"
#include "game/Aeroporto.hpp"
#include "game/Cemiterio.hpp"
#include "game/Quedas.hpp"
#include "map/Streamer.hpp"
#include "render/Aeronaves.hpp"
#include "ui/Painel.hpp"
#include "viagem/TravelManager.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
/**
 * TESTE DAS QUEDAS (ATJ_QUEDA=1): o avião bate num prédio comum, o prédio vira escombro, o prejuízo é cobrado e o jogador sai vivo; sair do bairro e abrir o jogo
 * salvo mantém a ruína; lugar protegido aguenta; as vítimas são sepultadas e o tempo passa no cemitério. ATJ_QUEDA=2: de helicóptero até outra cidade e de volta.
 * Fotos: queda-*.png.
 */
struct RoteiroQueda {
  int ligado = 0, escolha = 0; bool fim = false, pronta = false, temCam = false, parado = false; char foto[32] = ""; Vector3 olho{}, alvo{};
  struct Cena { Player &pl; EnterExit &ee; Aeroporto &aero; Quedas &q; Cemiterio &cem; Streamer &mapa; const PlacesIndex &idx; Painel &pn; Hospital &hosp; TravelManager &tm; Transicao &tz; float &vida, &dinheiro, &divida, &hora; int &dia; const int &noticias; };
  void quadro(float dt, float simT, FrameInput &in, Cena c) {
    if (simT < 3.f || fim || pronta) return;
    in = FrameInput{}; t += dt; const auto vai = [&] { ++passo; t = 0; feito = false; };
    const auto fotoDe = [&](const char *n) { std::snprintf(foto, sizeof foto, "queda-%s.png", n); pronta = true; };
    const auto ok = [&](bool v, const char *n) { std::printf("queda: %-66s %s\n", n, v ? "ok" : "FALHOU"); std::fflush(stdout); falhas += !v; };
    const auto por = [&](float x, float z) { c.pl.teleport(JPH::RVec3(x, c.mapa.height(x, z) + 0.4f, z)); };
    const auto voa = [&](int tipo, Vector3 p, float rumo, float vel) { Voo &v = c.aero.voo; v.comecar(tipo, 0, p, rumo); v.noChao = false; v.vel = vel; v.motor = 1; c.ee.estado = Estado::VOANDO; c.pl.visible = false; };
    const auto olha = [&](Vector3 a, float dist, float alto, float giro) { temCam = true; alvo = a; olho = {a.x + std::sin(giro) * dist, a.y + alto, a.z + std::cos(giro) * dist}; };
    if (t > 150.f) { ok(false, "passo sem resposta"); std::printf("  parou no passo %d\n", passo); fim = true; return; }
    if (ligado == 2) { rota(in, c, ok, vai, voa, fotoDe); return; }
    const Vector3 p = c.pl.position();
    switch (passo) {
    case 0: { // um prédio comum por perto, com o caminho livre na frente dele
      if (t < 2.f || c.mapa.pending() > 0) break; float melhor = 1e9f; const auto olhar = [&](float x, float z) { const PredioAlvo *a = c.mapa.predioPerto(x, z, 0.1f); if (!a || a->firme || a->area < 90.f || a->area > 900.f || a->andares < 2) return; const float d = std::hypot(x - p.x, z - p.z); if (d < melhor) { melhor = d; alvoP = *a; } };
      for (int r = 4; r < 60; ++r) for (int k = 0; k < 40; ++k) olhar(p.x + std::sin(0.157f * float(k)) * 6.f * float(r), p.z + std::cos(0.157f * float(k)) * 6.f * float(r));
      ok(melhor < 1e8f, "há um prédio comum por perto"); if (melhor > 1e8f) { fim = true; break; } std::printf("  %.0f m2, %d andares, a %.0f m\n", double(alvoP.area), alvoP.andares, double(melhor));
      chao = c.mapa.height(alvoP.ponto.x, alvoP.ponto.y); vai(); break; }
    case 1: if (!feito) { feito = true; olha({alvoP.ponto.x, chao + 3.f, alvoP.ponto.y}, 34.f, 20.f, 0.7f); fotoDe("antes"); break; } if (t > 0.3f) { temCam = false; dinheiro0 = c.dinheiro = 300.f; divida0 = c.divida; not0 = c.noticias; c.vida = 100.f; c.aero.liberado = 3; voa(Aeronaves::MONOMOTOR, {alvoP.ponto.x - 34.f, alvoP.topo + 17.f, alvoP.ponto.y}, PI * 0.5f, 46.f); c.aero.voo.pitch = -0.42f; c.aero.voo.vy = -19.f; vai(); } break;
    case 2: in.fwd = -1; if (c.aero.voo.ativo) break; 
      ok(c.q.total() == 1 && c.q.predios() >= 1, "o avião bateu e o prédio caiu"); if (!c.q.predios()) { fim = true; break; } alvoP.ponto = c.q.queda(0).predio[0]; chao = c.mapa.height(alvoP.ponto.x, alvoP.ponto.y); ok(c.vida > 0 && c.vida < 20.f && c.hosp.estado == Hospital::FORA, "o personagem se salva por milagre"); std::printf("  vida %.0f, dinheiro %.0f, dívida %.0f, %d prédio(s), %d sepultado(s)\n", double(c.vida), double(c.dinheiro), double(c.divida), c.q.predios(), c.q.mortos());
      ok(c.dinheiro < dinheiro0 && c.divida > divida0 && c.q.prejuizo() >= 2500.f, "o prejuízo sai do bolso e o resto vira dívida"); ok(!(c.aero.liberado & 1) && (c.aero.liberado & 2), "a aeronave foi perdida"); ok(c.noticias > not0, "virou notícia"); ok(c.q.mortos() >= 1, "há vítimas"); ok(std::hypot(p.x - alvoP.ponto.x, p.z - alvoP.ponto.y) < 60.f && !c.mapa.predioPerto(p.x, p.z, 0.2f), "ele fica na rua, fora dos prédios");
      olha({alvoP.ponto.x, chao + 3.f, alvoP.ponto.y}, 34.f, 20.f, 0.7f); vai(); break;
    case 3: if (t > 0.4f && !feito) { feito = true; fotoDe("explosao"); break; } if (t < 5.f || c.mapa.refazendo() || c.mapa.pending() > 0) break; ok(!dePe(c), "o prédio não está mais de pé"); std::printf("  trocou em até %.1f s\n", double(t)); vai(); break;
    case 4: if (t < 0.5f) break; if (!feito) { feito = true; olha({alvoP.ponto.x, chao + 1.5f, alvoP.ponto.y}, 34.f, 20.f, 0.7f); fotoDe("ruina"); break; } if (t < 0.8f) break; olha({alvoP.ponto.x, chao + 1.f, alvoP.ponto.y}, 15.f, 7.f, 0.7f); fotoDe("ruina-perto"); vai(); break;
    case 5: { // jogo salvo: escreve, abre noutro objeto, e o mapa obedece
      Quedas b; b = c.q; const std::string s = c.q.salvo(); b.abrir(s); ok(b.salvo() == s && b.predios() == c.q.predios() && b.mortos() == c.q.mortos(), "o jogo salvo guarda as ruínas"); std::printf("  %s\n", s.c_str()); c.mapa.definirRuinas({}); vai(); break; }
    case 6: if (t < 1.f || c.mapa.refazendo() || c.mapa.pending() > 0) break; ok(dePe(c), "jogo novo: o prédio está de pé"); { Quedas b; b = c.q; b.abrir(c.q.salvo()); c.mapa.definirRuinas(b.ruinas("")); } vai(); break;
    case 7: if (t < 1.f || c.mapa.refazendo() || c.mapa.pending() > 0) break; ok(!dePe(c), "jogo salvo aberto: continua no chão"); longeX = p.x; longeZ = p.z; por(p.x + 3300.f, p.z); vai(); break;
    case 8: if (t < 3.f || c.mapa.pending() > 0) break; por(longeX, longeZ); vai(); break;
    case 9: if (t < 3.f || c.mapa.pending() > 0) break; ok(!dePe(c), "foi embora e voltou: continua no chão"); vai(); break;
    case 10: { // o que não cai (sem prédio comum encostado: a hélice pegaria no vizinho)
      const PredioAlvo *f = nullptr; for (int r = 1; r < 150 && !f; ++r) for (int k = 0; k < 40 && !f; ++k) { const float x = p.x + std::sin(0.157f * float(k)) * 6.f * float(r), z = p.z + std::cos(0.157f * float(k)) * 6.f * float(r); if (const PredioAlvo *a = c.mapa.predioPerto(x, z, 0.1f); a && a->firme && sozinho(c, *a)) f = a; }
      if (!f) { ok(false, "há um lugar protegido por perto"); vai(); break; } const int antes = c.q.predios(); const Vector2 pf = f->ponto; voa(Aeronaves::HELICOPTERO, {pf.x, f->topo + 2.2f, pf.y}, 0, 0); c.aero.voo.vy = -14.f; pre = antes; c.vida = 100.f; vai(); break; }
    case 11: if (c.aero.voo.ativo && t < 20.f) break; std::printf("  %d prédio(s), %d queda(s), voando %d\n", c.q.predios(), c.q.total(), int(c.aero.voo.ativo)); ok(c.q.predios() == pre && c.q.total() == 2, "lugar protegido aguenta a pancada"); ok(c.vida > 0, "e ele se salva de novo"); if (!c.cem.onde(c.idx, cx, cz)) { ok(false, "o cemitério está no mapa"); fim = true; break; } c.dia = c.q.vitima(0).dia + 1; c.hora = 9.6f; por(cx, cz); vai(); break;
    case 12: c.hora = 9.6f; if (t < 3.f || c.mapa.pending() > 0) break; if (!c.cem.achou()) { por(cx, cz); if (t < 40.f) break; } ok(c.cem.achou(), "o cemitério tem a quadra dos sepultados"); if (!c.cem.achou()) { std::printf("  lugar em %.0f, %.0f\n", double(cx), double(cz)); fim = true; break; } std::printf("  quadra a %.0f m do ponto do mapa, %d fileiras\n", double(std::hypot(c.cem.quadra().x - cx, c.cem.quadra().z - cz)), c.cem.quadra().linhas); vai(); break;
    default: cemiterio(in, c, ok, vai, fotoDe, por, olha); break;
    }
  }
  /** Quadros que precisam ser desenhados mesmo no teste sem desenho. */
  bool olhando() const { return pronta || (ligado && temCam); }
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  /** Nenhum outro prédio a 6 m do ponto em que o helicóptero vai cair. */
  static bool sozinho(const Cena &c, const PredioAlvo &a) {
    for (int k = 0; k < 16; ++k) for (const float r : {3.f, 6.f}) { const PredioAlvo *v = c.mapa.predioPerto(a.ponto.x + std::sin(0.3927f * float(k)) * r, a.ponto.y + std::cos(0.3927f * float(k)) * r, 0.1f); if (v && v != &a && !v->firme) return false; }
    return true;
  }
  bool dePe(Cena &c) const { return c.mapa.predioPerto(alvoP.ponto.x, alvoP.ponto.y, 0.1f) != nullptr; }
  template <class Ok, class Vai, class Foto, class Por, class Olha> void cemiterio(FrameInput &in, Cena &c, Ok &ok, Vai &vai, Foto &fotoDe, Por &por, Olha &olha) {
    const CampoSanto &q = c.cem.quadra(); const float s = std::sin(q.yaw), k = std::cos(q.yaw); float x, z; q.cova(0, x, z); const float y = c.mapa.height(x, z); const Vector3 a{x + s * 1.2f, y + 0.5f, z + k * 1.2f}; const Quedas::Vitima &v = c.q.vitima(0);
    static constexpr struct { int dias; float hora; const char *foto; Cemiterio::Fase fase; } E[6] = {{1, 9.6f, "despedida", Cemiterio::DESPEDIDA}, {1, 12.f, "terra", Cemiterio::TERRA}, {6, 12.f, "murcha", Cemiterio::MURCHA}, {11, 12.f, "pedra", Cemiterio::PEDRA}, {21, 12.f, "grama", Cemiterio::GRAMA}, {45, 12.f, "antiga", Cemiterio::ANTIGA}};
    const int i = passo - 13;
    if (i < 6) { c.dia = v.dia + E[i].dias; c.hora = E[i].hora; if (!feito) { feito = true; por(x + s * 7.f, z + k * 7.f); olha(a, i ? 4.2f : 6.5f, i ? 1.6f : 2.4f, q.yaw + 0.5f); ok(Cemiterio::fase(v, float(c.dia) * 24.f + c.hora) == E[i].fase, E[i].foto); return; } if (t > 1.f && t < 2.f) { t = 2.f; fotoDe(E[i].foto); return; } if (t > 2.2f) vai(); return; }
    switch (i) {
    case 6: if (!feito) { feito = true; olha({q.x, y + 1.f, q.z}, 34.f, 13.f, q.yaw + 0.6f); return; } if (t > 1.f && t < 2.f) { t = 2.f; fotoDe("quadra"); return; } if (t > 2.2f) { temCam = false; vai(); } break;
    case 7: if (!feito) { feito = true; por(x + s * 2.2f, z + k * 2.2f); c.dinheiro = 100.f; return; } if (t > 1.f && t < 1.5f) { t = 1.5f; ok(c.cem.dica() != nullptr, "perto da lápide aparece o aviso"); in.pressE = true; } else if (t > 2.f) { ok(c.pn.aberto(), "a lápide abre com nome e história"); fotoDe("lapide"); escolha = 1; vai(); } break;
    case 8: if (t < 0.5f) break; ok(c.dinheiro < 100.f && c.q.vitima(0).flores == c.dia, "deixar flores"); c.pl.heading = 0; feito = false; vai(); break;
    default: in.golpe = t < 0.5f; bateu |= c.pl.batendo(); if (t > 1.f) { ok(!bateu, "no cemitério ninguém bate em ninguém"); fim = true; } }
  }
  template <class Ok, class Vai, class Voa, class Foto> void rota(FrameInput &in, Cena &c, Ok &ok, Vai &vai, Voa &voa, Foto &fotoDe) {
    Aeroporto &a = c.aero; const Vector3 p = c.pl.position();
    switch (passo) {
    case 0: if (t < 2.f || c.mapa.pending() > 0) break; a.liberado = 0; a.aula = true; c.dinheiro = 5000.f; voa(Aeronaves::HELICOPTERO, {p.x, c.mapa.height(p.x, p.z) + 100.f, p.z}, 0, 10.f); vai(); break;
    case 1: in.fwd = 0.6f; if (t < 1.f) break; ok(a.rota, "na aula, a rota para outra cidade já fica livre"); in.camera = true; vai(); break;
    case 2: in.fwd = 0.6f; if (t < 0.3f) break; { const int k = c.tm.acharId("porto-alegre"); ok(a.listaBrasil && k >= 0, "abre a lista das cidades do Brasil"); listaOk = true; indice = k; } vai(); break;
    case 3: if (t < 0.2f) break; if (!c.pn.aberto()) break; ok(true, "confirma a rota"); escolha = 1; vai(); break;
    case 4: in.fwd = 0.6f; in.handbrake = a.voo.altura < 120.f; escureceu |= c.tz.ativa() || a.voo.auto_ || !a.voo.ativo; if (a.nuvem >= 1.f && !feito) { feito = true; ok(a.voo.tipo == Aeronaves::HELICOPTERO, "atravessa as nuvens na própria aeronave"); fotoDe("rota"); break; } if (c.tm.aqui() < 0 || a.etapaRota != Aeroporto::R_NADA) break; ok(!escureceu, "sem cena nem tela preta, no comando o tempo todo"); ok(c.ee.estado == Estado::VOANDO && a.voo.ativo && !a.voo.auto_ && a.voo.altura > 60.f, "chega voando em outra cidade"); ok(a.aula, "a aula continua lá");  a.aula = false; a.liberado = 3; p0 = a.voo.p; vai(); break;
    case 5: in.fwd = 1; if (t > 6.f && !feito) { feito = true; fotoDe("cidade"); break; } if (t < 10.f) break; std::printf("  andou %.0f m\n", double(Vector3Distance(p0, a.voo.p))); ok(Vector3Distance(p0, a.voo.p) > 150.f && a.voo.ativo, "e pode sobrevoar"); in.camera = true; vai(); break;
    case 6: if (t < 0.4f) break; ok(c.pn.aberto(), "de lá, a rota é para Jundiaí"); escolha = 1; vai(); break;
    case 7: in.fwd = 0.6f; in.handbrake = a.voo.altura < 120.f; if (c.tm.aqui() >= 0 || a.etapaRota != Aeroporto::R_NADA) break; ok(c.ee.estado == Estado::VOANDO && a.voo.ativo && !a.voo.auto_, "volta voando para Jundiaí"); vai(); break;
    default: if (t < 4.f) break; ok(a.voo.ativo && std::fabs(p.x) < 15000.f, "e segue no comando"); fim = true; }
  }
public:
  int indice = -1; bool listaOk = false; // o laço confirma a cidade no lugar do toque
private:
  int passo = 0, falhas = 0, not0 = 0, pre = 0; float t = 0, chao = 0, dinheiro0 = 0, divida0 = 0, longeX = 0, longeZ = 0, cx = 0, cz = 0; bool feito = false, bateu = false, escureceu = false; PredioAlvo alvoP; Vector3 p0{};
};
