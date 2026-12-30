#pragma once
#include "core/Entrada.hpp"
#include "game/EventosRua.hpp"
#include "ai/RoadGraph.hpp"
#include "ai/Traffic.hpp"
#include "map/Streamer.hpp"
#include <cmath>
#include <cstdio>
/**
 * TESTE DOS EVENTOS DE RUA (ATJ_EVENTOS=1 com --teste-mapa): um de cada, com o jogador chegando, vendo e apertando E; depois, longe, tudo some.
 * Batida, assalto (até a polícia alcançar), blitz (devagar e correndo), feira e show no Parque da Uva. Fotos: evento-*.png.
 */
struct RoteiroEventos {
  bool ligado = false, fim = false, pronta = false, semMissao = true; char foto[40] = "";
  template <class L> void quadro(float dt, float simT, FrameInput &in, Vivo &v, EventosRua &e, Traffic &tr, RoadGraph &g, const Terrain &ter, const Streamer &m, L &&lugar) {
    if (simT < 5.f || fim || pronta) return; in = FrameInput{}; t += dt; Player &pl = v.player; const Vector3 p = pl.position(); const auto vai = [&] { ++passo; t = 0; feito = false; }; const auto fotoDe = [&](const char *n) { std::snprintf(foto, sizeof foto, "evento-%s.png", n); pronta = true; };
    const auto ok = [&](bool b, const char *n) { std::printf("eventos: %-60s %s\n", n, b ? "ok" : "FALHOU"); std::fflush(stdout); falhas += !b; }; EventosRua::Quadro q; q.p = p; q.frente = {std::sin(pl.heading), 0, std::cos(pl.heading)};
    const auto por = [&](float x, float z, float ox, float oz) { pl.teleport(JPH::RVec3(x, m.height(x, z) + 0.4f, z)); pl.speed = 0; pl.heading = std::atan2(ox - x, oz - z); v.camYaw = pl.heading + PI; };
    const auto comeca = [&](int k, const char *n) { if (e.tipo == k) return true; if (int(t * 60.f) % 12 == 0 && !e.comecar(k, q, v, tr, g, ter, m) && t > 20.f) { ok(false, n); fim = true; } return e.tipo == k; };
    const auto longe = [&](const char *n) { if (t < 2.f * dt) { const float a = pl.heading + PI; por(e.x + std::sin(a) * 260.f, e.z + std::cos(a) * 260.f, e.x, e.z); } if (t < 3.f) return false; int c = 0; for (int i = 0; i < Traffic::N; ++i) c += tr.act[std::size_t(i)] && tr.cena[std::size_t(i)]; ok(e.tipo == EventosRua::NENHUM && c <= cenas, n); return true; };
    switch (passo) {
    case 0: if (m.pending() > 0) break; cenas = 0; for (int i = 0; i < Traffic::N; ++i) cenas += tr.act[std::size_t(i)] && tr.cena[std::size_t(i)]; v.hora = 10.f; if (comeca(EventosRua::BATIDA, "batida: acha uma rua")) { ok(e.carros[0] >= 0 && e.carros[1] >= 0 && std::hypot(e.x - p.x, e.z - p.z) > 60.f, "batida: dois carros na rua, longe de quem olha"); vai(); } break;
    case 1: if (t < 2.f * dt) por(e.x + 9.f * std::cos(e.rumo), e.z - 9.f * std::sin(e.rumo), e.x, e.z); if (t > 1.2f && !feito) { feito = true; fotoDe("batida"); break; } if (t > 1.6f) { bool deu = false; for (float a = 0; a < 40.f && !deu; a += 0.5f) { const float x = e.x + a * 0.35f * std::cos(a), z = e.z + a * 0.35f * std::sin(a); if (e.dica(x, z)) { por(x, z, e.x, e.z); deu = true; } } ok(deu, "batida: dá para falar com os motoristas"); vai(); } break;
    case 2: if (t > 0.6f && !feito) { feito = true; antes = float(e.feitos); in.pressE = true; } if (t > 1.f) { ok(float(e.feitos) > antes && e.etapa == 1, "batida: E acalma os dois"); vai(); } break;
    case 3: if (longe("batida: longe, tudo some")) vai(); break;
    case 4: if (comeca(EventosRua::BLITZ, "blitz: acha uma rua")) { cobrada = v.dinheiro = 500; EventosRua::Quadro r = q; r.dirigindo = true; r.vel = 25.f; r.carro = {e.x, p.y, e.z}; e.update(dt, r, v, tr, g, ter, m); ok(v.dinheiro < cobrada && e.etapa == 2, "blitz: quem passa correndo leva multa"); cobrada = v.dinheiro; e.update(dt, r, v, tr, g, ter, m); ok(v.dinheiro == cobrada, "blitz: a multa é uma só"); vai(); } break;
    case 5: if (t < 2.f * dt) por(e.x + 7.f * std::cos(e.rumo) - 9.f * std::sin(e.rumo), e.z - 7.f * std::sin(e.rumo) - 9.f * std::cos(e.rumo), e.x, e.z); if (t > 1.2f && !feito) { feito = true; fotoDe("blitz"); break; } if (t > 1.6f) { e.etapa = 0; antes = float(e.feitos); EventosRua::Quadro r = q; r.dirigindo = true; r.vel = 6.f; r.carro = {e.x, p.y, e.z}; e.update(dt, r, v, tr, g, ter, m); ok(v.dinheiro >= cobrada && float(e.feitos) > antes, "blitz: devagar, boa viagem"); vai(); } break;
    case 6: if (longe("blitz: longe, tudo some")) vai(); break;
    case 7: if (comeca(EventosRua::ASSALTO, "assalto: acha uma rua")) { x0 = e.x; z0 = e.z; ok(e.carros[0] >= 0 && e.carros[1] >= 0, "assalto: o carro da fuga e a viatura atrás"); vai(); } break;
    case 8: andou = std::max(andou, std::hypot(e.x - x0, e.z - z0)); if (e.tipo == EventosRua::NENHUM || e.etapa > 0 || t > 100.f) { std::printf("  a fuga andou %.0f m em %.0f s\n", double(andou), double(t)); ok(andou > 60.f && t < 100.f, "assalto: foge pelas ruas e acaba"); vai(); } break;
    case 9: e.parar(v.phys, tr); if (float x, z; lugar("parque-uva", x, z)) { por(x, z, x, z + 1); vai(); } else if (t > 60.f) { ok(false, "Parque da Uva no mapa"); fim = true; } break;
    case 10: if (t < 4.f || m.pending() > 0) break; if (float x, z; t < 4.f + 2.f * dt && lugar("parque-uva", x, z)) por(x, z, x, z + 1); if (t > 5.f && comeca(EventosRua::FEIRA, "feira: acha o gramado")) vai(); break;
    case 11: { const float s = std::sin(e.rumo), c = std::cos(e.rumo); if (t < 2.f * dt) por(e.x - 1.5f * s, e.z - 1.5f * c, e.x + 5.f * s, e.z + 5.f * c); if (t > 1.f && !feito) { feito = true; fotoDe("feira"); break; } if (t > 1.4f) { por(e.x - c * 2.3f + s * 1.6f, e.z + s * 2.3f + c * 1.6f, e.x - c * 5.f, e.z + s * 5.f); v.dinheiro = 100; v.fome.nivel = 40; vai(); } } break;
    case 12: if (t > 0.6f && !feito) { feito = true; in.pressE = true; } if (t > 1.f) { ok(v.dinheiro < 100.f && v.fome.nivel > 60.f, "feira: E compra um pastel e mata a fome"); x0 = p.x; z0 = p.z; vai(); } break;
    case 13: if (t > 0.3f) in.fwd = 1; v.camYaw = std::atan2(-std::cos(e.rumo), std::sin(e.rumo)) + PI; if (t > 3.f) { ok(std::hypot(p.x - x0, p.z - z0) < 2.2f, "feira: a banca é firme, não se atravessa"); vai(); } break;
    case 14: v.hora = 20.f; e.parar(v.phys, tr); if (t > 0.5f && comeca(EventosRua::SHOW, "show: acha o gramado")) vai(); break;
    case 15: { const float s = std::sin(e.rumo), c = std::cos(e.rumo); if (t < 2.f * dt) por(e.x + 9.5f * s, e.z + 9.5f * c, e.x, e.z); if (t > 3.f && !feito) { feito = true; ok(e.som.volume() > 0.1f || !e.som.aberto(), "show: a música toca perto do palco"); fotoDe("show"); break; } if (t > 3.4f) { por(e.x + 3.2f * s, e.z + 3.2f * c, e.x, e.z); v.dinheiro = 100; antes = float(e.feitos); vai(); } } break;
    case 16: if (t > 0.6f && !feito) { feito = true; in.pressE = true; } if (t > 1.f) { ok(v.dinheiro < 100.f && float(e.feitos) > antes, "show: gorjeta para a banda"); vai(); } break;
    case 17: if (longe("show: longe, tudo some")) { ok(!e.som.aberto(), "show: a música para"); vai(); } break;
    default: fim = true; }
  }
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  int passo = 0, falhas = 0, cenas = 0; float t = 0, antes = 0, cobrada = 0, x0 = 0, z0 = 0, andou = 0; bool feito = false;
};
