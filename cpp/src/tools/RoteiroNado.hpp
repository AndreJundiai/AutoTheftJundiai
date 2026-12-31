#pragma once
#include "core/Entrada.hpp"
#include "game/EnterExit.hpp"
#include "game/LagoVivo.hpp"
#include "game/Player.hpp"
#include "game/Vehicle.hpp"
#include "render/Multidao.hpp"
#include "game/Lazer.hpp"
#include "map/Streamer.hpp"
#include "map/Terrain.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
/**
 * TESTE DA ÁGUA (ATJ_NADO=1 com --teste-mapa): vai ao lago do Parque da Cidade, confere que a superfície é plana e que a margem não tem degrau, entra
 * andando com os comandos do jogador, nada devagar e forte até cansar, cai de alto na água, tenta pular e bater, e volta para a grama. Fotos: nado-*.png.
 */
struct RoteiroNado {
  Physics *fis = nullptr; Vehicle *carro = nullptr; EnterExit *ee = nullptr; EventBus<> *bus = nullptr; const LagoVivo *vivo = nullptr; const Multidao *md = nullptr;
  bool ligado = false, fim = false, pronta = false, temCam = false; char foto[32] = ""; Vector3 olho{}, alvo{};
  template <class Lugar> void quadro(float dt, float simT, FrameInput &in, float &yaw, float vida, Player &pl, const Lazer &l, const Streamer &m, const Terrain &ter, Lugar &&lugar) {
    if (simT < 3.f || fim || pronta) return;
    in = FrameInput{}; t += dt; const Vector3 p = pl.position(); pl0 = pl.agua;
    const auto vai = [&] { ++passo; t = 0; feito = false; };
    const auto fotoDe = [&](const char *n) { std::snprintf(foto, sizeof foto, "nado-%s.png", n); pronta = true; };
    const auto ok = [&](bool v, const char *n) { std::printf("nado: %-62s %s\n", n, v ? "ok" : "FALHOU"); std::fflush(stdout); falhas += !v; };
    const auto por = [&](float x, float z, float alto) { pl.teleport(JPH::RVec3(x, m.height(x, z) + alto, z)); };
    const auto anda = [&](float dx, float dz) { yaw = std::atan2(-dx, -dz); in.fwd = 1; };
    const auto lado = [&](float dist, float alto) { temCam = true; alvo = {p.x, p.y - 0.1f, p.z}; olho = {p.x - dz * dist - dx * dist * 0.35f, p.y + alto, p.z + dx * dist - dz * dist * 0.35f}; }; // de lado e um pouco atrás
    if (t > 90.f) { ok(false, "passo sem resposta"); std::printf("  parou no passo %d, água %.2f\n", passo, double(pl.agua)); fim = true; return; }
    switch (passo) {
    case 0: { float x, z; if (!lugar("parque-cidade", x, z)) break; por(x, z, 0.3f); lx = x; lz = z; vai(); } break;
    case 1: {
      por(lx, lz, 0.3f); if (t < 4.f || m.pending() > 0 || !m.ready(lx, lz)) break;
      float bd = 1e9f, bx = 0, bz = 0; for (int r = 1; r < 110; ++r) for (int k = 0; k < 48; ++k) { const float a = 0.1308997f * float(k), x = lx + std::sin(a) * 5.f * float(r), z = lz + std::cos(a) * 5.f * float(r); if (5.f * float(r) < bd && ter.lagos.margem(x, z) > 25.f) { bd = 5.f * float(r); bx = x; bz = z; } }
      if (bd > 1e8f) { ok(false, "o parque tem lago largo o bastante"); fim = true; break; } ok(true, "o parque tem lago largo o bastante");
      dx = (bx - lx) / bd; dz = (bz - lz) / bd; float s = bd; while (s > 0 && ter.lagos.margem(lx + dx * s, lz + dz * s) > 0) s -= 0.25f; mx = lx + dx * s; mz = lz + dz * s;
      float lo = 1e9f, hi = -1e9f; int n = 0; for (int i = -40; i <= 40; ++i) for (int j = -40; j <= 40; ++j) { const float x = bx + float(i) * 6.f, z = bz + float(j) * 6.f; if (ter.lagos.margem(x, z) < 1.f || !m.ready(x, z)) continue; const float h = m.height(x, z); lo = std::min(lo, h); hi = std::max(hi, h); ++n; }
      ok(n > 100 && hi - lo < 0.05f, "a superfície do lago é plana"); std::printf("  %d pontos, desnível de %.3f m\n", n, double(hi - lo));
      float degrau = 0; for (int k = 0; k < 40; ++k) { const float a = m.height(mx - dx * float(k), mz - dz * float(k)), b = m.height(mx - dx * float(k + 1), mz - dz * float(k + 1)); degrau = std::max(degrau, std::fabs(a - b)); }
      ok(degrau < 1.3f, "a margem sobe em rampa, sem paredão"); std::printf("  maior subida em 1 m: %.2f m\n", double(degrau)); por(mx - dx * 3.f, mz - dz * 3.f, 0.3f); vai(); } break;
    case 2: if (t < 1.5f) break; if (!feito) { feito = true; ok(pl.agua == 0 && !pl.nadando(), "na grama está seco"); vida0 = vida; fotoDe("margem"); break; } vai(); break;
    case 3: anda(dx, dz); if (pl.agua > 0.35f && !feito) { feito = true; raso = pl.speed; lado(4.f, 1.2f); fotoDe("raso"); break; } if (pl.nadando()) { ok(feito, "entra andando: primeiro dá pé"); ok(raso < 3.f, "a água pela perna segura o passo"); std::printf("  %.1f m/s no raso\n", double(raso)); temCam = false; vai(); } break;
    case 4: anda(dx, dz); if (t < 3.f) break; ok(pl.nadando() && std::fabs(pl.speed - pl.ajuste.nadar) < 0.25f, "no fundo nada devagar"); std::printf("  %.2f m/s\n", double(pl.speed)); vai(); break;
    case 5: anda(dx, dz); if (!feito) { lado(3.6f, 1.3f); feito = true; fotoDe("devagar"); break; } if (t > 0.4f && t < 0.4f + dt * 1.5f) { fotoDe("braco"); break; } if (t > 0.9f) { temCam = false; vai(); } break;
    case 6: anda(dx, dz); in.run = true; if (t > 2.f && !feito) { feito = true; ok(pl.speed > pl.ajuste.nadarForte - 0.3f, "com pressa nada mais rápido"); std::printf("  %.2f m/s\n", double(pl.speed)); fotoDe("rapido"); break; } if (pl.ofegante()) { ok(t > 6.f, "depois de um tempo cansa"); std::printf("  cansou em %.1f s\n", double(t)); vai(); } break;
    case 7: anda(dx, dz); in.run = true; if (t > 1.5f) { ok(pl.speed < pl.ajuste.nadar + 0.3f, "cansado, volta ao nado devagar"); vai(); } break;
    case 8: in.pular = t < 0.3f; in.golpe = t > 0.3f && t < 0.5f; alto = std::max(t < dt * 1.5f ? -1e9f : alto, p.y); if (t < 2.f) break; ok(alto < m.height(p.x, p.z) + 0.15f && !pl.batendo(), "na água funda não pula nem bate"); ok(!l.dica() && !l.temAgua, "sem dica de pescar dentro da água"); lado(3.f, 0.9f); fotoDe("boiando"); vai(); break;
    case 9: temCam = false; if (t < 0.3f) break; if (!feito) { feito = true; por(p.x, p.z, 13.f); break; } if (t > 4.5f) { ok(vida >= vida0 - 0.01f && pl.nadando(), "cair de 13 m na água não machuca"); por(mx + dx * 6.f, mz + dz * 6.f, 0.1f); vai(); } break;
    case 10: anda(-dx, -dz); if (pl.agua == 0 && t > 1.f) { ok(!pl.nadando(), "sai da água andando pela margem"); in.fwd = 0; vai(); } break;
    case 11: anda(-dx, -dz); if (t > 1.2f) { ok(pl.speed > pl.ajuste.andar - 0.3f, "no seco volta ao passo normal"); fotoDe("saiu"); vai(); } break;
    // ---- gente tem corpo: tenta passar por dentro de um pescador da margem ----
    case 12: { Vector3 q; int k = 20; while (k < 25 && !vivo->pontoDeFoto(k, q)) ++k; if (k == 25) { if (t > 20.f) { ok(false, "há pescador na margem"); vai(); } break; }
      gx = q.x; gz = q.z; por(gx - dx * 2.2f, gz - dz * 2.2f, 0.1f); menor = 1e9f; vai(); } break;
    case 13: if (t < 0.7f) break; yaw = std::atan2(-(gx - p.x), -(gz - p.z)); in.fwd = 1; menor = std::min(menor, std::hypot(gx - p.x, gz - p.z)); if (t < 1.9f) break;
      ok(pl.encostado > 0 && menor > 0.28f, "não atravessa a pessoa que está na frente"); std::printf("  chegou a %.2f m do centro dela\n", double(menor)); vai(); break;
    // ---- carro na água: segura, afunda, afoga, o motorista sai nadando e o carro volta à margem ----
    case 14: { const float r = std::atan2(dx, dz), x = mx - dx * 9.f, z = mz - dz * 9.f; if (!feito) { feito = true; carro->teleport(*fis, x, m.height(x, z) + 0.8f, z, r); ee->forcar(pl, carro, *bus); } if (t > 2.f) vai(); } break;
    case 15: { const Vector3 c = carro->position(*fis); in.fwd = 1; const float v = std::fabs(carro->speed(*fis)); maior = std::max(maior, v); temCam = true; alvo = c; olho = {c.x + dx * 6.f - dz * 3.f, c.y + 2.2f, c.z + dz * 6.f + dx * 3.f};
      if (!carro->afogado() || carro->tAgua < 5.f) break; if (!feito) { feito = true; ok(v < 0.8f && maior > 2.f, "a água segura o carro e o motor afoga"); ok(carro->afunda > 0.5f, "ele afunda"); std::printf("  chegou a %.1f m/s, parou e afundou %.2f m\n", double(maior), double(carro->afunda)); fotoDe("carro"); break; } vai(); } break;
    case 16: if (ee->estado == Estado::DIRIGINDO) { in.pressE = std::fmod(t, 1.f) < dt * 1.5f; break; } if (ee->estado != Estado::APE || t < 3.f) break; if (pl.agua <= 0) { if (t > 8.f) { ok(false, "o motorista sai para a água"); vai(); } break; } ok(true, "o motorista sai para a água"); fotoDe("saiucarro"); vai(); break;
    case 17: { temCam = false; if (!feito) { feito = true; por(mx - dx * 30.f, mz - dz * 30.f, 0.2f); } const Vector3 c = carro->position(*fis); if (carro->afogado() && t < 20.f) break; if (t < 2.f) break; ok(!carro->afogado() && ter.lagos.margem(c.x, c.z) < 0, "o guincho devolve o carro ao seco"); fim = true; } break;
    default: fim = true;}
  }
  /** Quadros que precisam ser desenhados mesmo no teste sem desenho: a pose do nado se forma aos poucos na tela. */
  bool olhando() const { return pronta || (ligado && ((passo == 3 && pl0 > 0.1f && !feito) || (passo == 4 && t > 2.f) || passo == 5 || (passo == 12 || passo == 13) || (passo == 6 && t > 1.2f && t < 2.1f) || (passo == 8 && t > 1.2f))); }
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  float pl0 = 0; int passo = 0, falhas = 0; float t = 0, lx = 0, lz = 0, mx = 0, mz = 0, dx = 0, dz = 1, raso = 9, vida0 = 0, alto = 0, gx = 0, gz = 0, menor = 1e9f, maior = 0; bool feito = false;
};
