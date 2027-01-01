#pragma once
#include "ai/Traffic.hpp"
#include "core/Entrada.hpp"
#include "game/EnterExit.hpp"
#include "game/Missions.hpp"
#include "map/Streamer.hpp"
#include "world/Emporio.hpp"
#include "world/Pets.hpp"
#include <cmath>
#include <cstdio>
#include <cstring>
/**
 * TESTE DA PRIMEIRA MISSÃO JOGADA DE VERDADE (ATJ_JOGADA=1 com --teste-mapa): anda com o direcional, sem teleporte até o caixa, e só aperta E quando a TELA
 * manda ("[E] …"). Pega o pão, confere o aviso em todos os caixas com atendente, paga no último, entrega a sacola e conclui a missão. Depois, só seguindo a
 * tela, entra, dirige e sai de um carro, da moto e da bicicleta. O --teste-missoes não pega isso: ele teleporta para o ponto exato e aperta E às cegas.
 */
struct RoteiroJogada {
  bool ligado = false, fim = false, ruaVazia = false /* o trânsito sai de perto: aqui se confere o aviso e o veículo, não o atropelo */, pronta = false; char foto[32] = "";
  struct Mundo { Player &pl; EnterExit &ee; Physics &phys; Missions &mi; const DomPose &dom; const Streamer &m; const Pets &pets; Vehicle *carros; float &dinheiro; const char *dica; };
  void quadro(float dt, float simT, FrameInput &in, float &camYaw, Mundo w) {
    if (simT < 2.f || fim || pronta) return; in = FrameInput{}; t += dt; const Vector3 p = w.pl.position(); const char *d = w.dica ? w.dica : "";
    const auto vai = [&] { ++passo; t = 0; perna = 0; feito = false; };
    const auto ok = [&](bool v, const char *n) { std::printf("jogada: %-62s %s\n", n, v ? "ok" : "FALHOU"); std::fflush(stdout); falhas += !v; };
    const auto tem = [&](const char *s) { return std::strstr(d, s) != nullptr; };
    const auto fotoDe = [&](const char *n) { std::snprintf(foto, sizeof foto, "jogada-%s.png", n); pronta = true; };
    const auto rumoA = [&](float x, float z) { camYaw = std::atan2(x - p.x, z - p.z) + PI; in.fwd = 1; };
    const auto anda = [&](std::initializer_list<Vector2> c) { // pontos em metros da loja; true = chegou ao último
      if (perna >= int(c.size())) return true;
      float x, z; w.dom.mundo((c.begin() + perna)->x, (c.begin() + perna)->y, x, z); if (std::hypot(x - p.x, z - p.z) < 0.45f) { ++perna; return perna >= int(c.size()); } rumoA(x, z); return false; };
    if (t > 90.f) { float lx, lz; w.dom.local(p.x, p.z, lx, lz); ok(false, "o passo terminou"); std::printf("  parou no passo %d, perna %d, em %.1f, %.1f (loja); aviso \"%s\"; objetivo \"%s\"\n", passo, perna, double(lx), double(lz), d, w.mi.objetivo()); fim = true; return; }
    switch (passo) {
    case 0: if (w.m.pending() > 0) { t = 0; break; } if (w.mi.missao() == 0 && w.mi.tipoEtapa() == 10) { m0 = w.dinheiro; vai(); } break;
    case 1: if (anda({{0, 2.5f}, {0, -4.f}, {-19.9f, -13.4f}, {-19.9f, -41.4f}, {-23.5f, -42.2f}})) { ok(tem("[E] Pegar"), "no balcão do pão, a tela diz [E] Pegar"); in.pressE = true; vai(); } break;
    case 2: if (t > 2.5f) { ok(w.mi.comMercadoria(), "pegou as compras"); vai(); } break;
    case 3: if (anda({{-19.9f, -41.4f}, {-19.9f, -13.4f}, {-2.f, -10.5f}, {6.4f, -9.6f}, {7.0f, -6.7f}})) { ok(tem("[E] Pagar"), "encostado no 1º caixa, a tela diz [E] Pagar"); fotoDe("caixa"); vai(); } break;
    case 4: if (anda({{6.6f, -10.f}, {10.6f, -10.f}, {11.2f, -6.7f}})) { ok(tem("[E] Pagar"), "encostado no 2º caixa também"); vai(); } break;
    case 5: if (anda({{10.6f, -10.f}, {17.9f, -10.f}, {17.9f, -7.2f}})) { ok(tem("[E] Pagar"), "do lado do atendente do 3º caixa também"); ok(w.dinheiro == m0, "e nada foi cobrado antes do E"); in.pressE = true; vai(); } break;
    case 6: if (t > 5.f) { ok(std::fabs(m0 - w.dinheiro - 30.30f) < 0.01f, "pagou R$ 30,30, uma vez só"); ok(w.mi.etapa() == 1 || w.mi.etapa() == 2, "o objetivo passou para a etapa da mãe"); std::printf("  agora: \"%s\"\n", w.mi.objetivo()); vai(); } break;
    case 7: if (anda({{17.9f, -10.f}, {2.f, -10.5f}, {0, -4.f}, {0, 3.f}})) { ok(true, "saiu andando pela porta"); vai(); } break;
    case 8: { float x, z; if (!w.mi.marcador(x, z) || w.mi.cena()) { if (w.mi.cena()) vai(); break; } const float l = std::hypot(x - p.x, z - p.z); // a rua até a mãe já é testada pelas missões: aqui, só os últimos metros a pé
      if (l > 14.f && t > 0.5f) { const float k = 7.f / l, gx = x + (p.x - x) * k, gz = z + (p.z - z) * k; if (!w.m.ready(gx, gz)) break; w.pl.teleport(JPH::RVec3(gx, w.m.height(gx, gz) + 0.4f, gz)); t = 0; } else if (t > 1.f) rumoA(x, z); } break;
    case 9: if (w.mi.missao() > 0) { ok(std::fabs(w.dinheiro - (m0 - 30.30f + 40.f)) < 0.01f, "missão 1 concluída e recompensa paga"); fotoDe("concluida"); vai(); } else if (w.mi.cena()) in.pressE = std::fmod(t, 1.f) < dt; break;
    case 10: case 11: case 12: { // veículos: carro, moto e bicicleta
      constexpr int QUAL[3] = {0, 7, 8}; constexpr const char *NOME[3] = {"carro", "moto", "bicicleta"}; const int q = passo - 10; Vehicle &v = w.carros[QUAL[q]]; const float vel = v.speed(w.phys); char b[80];
      const auto diz = [&](bool c, const char *o) { std::snprintf(b, sizeof b, "%s: %s", NOME[q], o); ok(c, b); };
      switch (perna) {
      case 0: { ruaVazia = true; Vector3 rp; float rh; const Vector3 o = v.position(w.phys); if (!feito && w.m.nearestRoad(o.x, o.z, rp, rh)) { feito = true; t = 0; v.teleport(w.phys, rp.x, w.m.height(rp.x, rp.z) + 0.6f, rp.z, rh + PI); } if (t < 0.8f) break; feito = false; const Vector3 c = EnterExit::portaMotorista(w.phys, v, 1), e = v.right(w.phys); w.pl.teleport(JPH::RVec3(c.x + e.x * 0.5f, c.y + 0.3f, c.z + e.z * 0.5f)); perna = 1; t = 0; } break;
      case 1: if (t > 1.f) { diz(tem("[E] ") && tem(carSpec(v.type).nome), "perto dele, a tela diz [E] e o nome certo"); const Vector3 o = v.position(w.phys); std::printf("  \"%s\" · a %.1f m, porta a %.1f m, altura %.1f, clipe forçado %d, estado %d\n", d, double(std::hypot(o.x - p.x, o.z - p.z)), double(EnterExit::distPorta(w.phys, v, p)), double(p.y - o.y), w.pl.clipeForcado, int(w.ee.estado)); if (!feito) { feito = true; fotoDe(NOME[q]); } in.pressE = true; perna = 2; t = 0; } break;
      case 2: if (w.ee.estado == Estado::DIRIGINDO) { diz(w.ee.carro == &v, "entra no veículo avisado"); perna = 3; t = 0; vMax = 0; yaw0 = std::atan2(v.forward(w.phys).x, v.forward(w.phys).z); } else if (t > 6.f) { diz(false, "entrou"); vai(); } break;
      case 3: in.fwd = vel < 5.f ? 1.f : 0.f; in.side = t > 1.f ? 0.45f : 0.f; /* devagar: a rua é estreita e a moto derruba quem bate */ vMax = std::max(vMax, std::fabs(vel)); if (t > 2.6f) { diz(vMax > 2.5f, "acelera"); diz(std::fabs(std::remainder(std::atan2(v.forward(w.phys).x, v.forward(w.phys).z) - yaw0, 2 * PI)) > 0.06f, "vira"); perna = 4; t = 0; } break;
      case 4: in.fwd = -1; if (vel < -0.4f || t > 8.f) { diz(vel < -0.4f, "freia e dá ré"); perna = 5; t = 0; } break;
      case 5: in.handbrake = true; if (std::fabs(vel) < 0.5f || t > 5.f) { in.pressE = true; perna = 6; t = 0; } break;
      default: if (w.ee.estado == Estado::APE) { diz(true, "sai com E"); vai(); } else if (t > 6.f) { diz(false, "sai com E"); vai(); } } } break;
    case 13: { if (!feito) { bicho = -1; for (int i = 0; i < Pets::N; ++i) if (const auto k = std::size_t(i); w.pets.act[k] && w.pets.tipo(i) != Pets::AVE) { bicho = i; break; } if (bicho < 0) { if (t > 30.f) { std::printf("  nenhum gato ou cachorro por perto: aviso do animal não conferido\n"); vai(); } break; } feito = true; t = 0; }
      const auto k = std::size_t(bicho); if (std::fmod(t, 1.2f) < dt) w.pl.teleport(JPH::RVec3(w.pets.x[k] + 0.9f, w.m.height(w.pets.x[k] + 0.9f, w.pets.z[k]) + 0.3f, w.pets.z[k])); if (tem("carinho") || tem("ração") || t > 12.f) { ok(tem("carinho") || tem("ração"), "perto de gato ou cachorro, a tela diz [E]"); vai(); } } break;
    default: fim = true;
    }
  }
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  int passo = 0, perna = 0, falhas = 0, bicho = -1; bool feito = false; float t = 0, m0 = 0, vMax = 0, yaw0 = 0;
};
