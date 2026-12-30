#pragma once
#include "core/Entrada.hpp"
#include "game/Colecao.hpp"
#include "game/Guia.hpp"
#include "game/PlacesIndex.hpp"
#include "game/Player.hpp"
#include "map/Streamer.hpp"
#include "ai/Traffic.hpp"
#include "world/Regioes.hpp"
#include <cstring>
#include <cmath>
#include <cstdio>
/**
 * TESTE DA COLEÇÃO (ATJ_COLECAO=1 com --teste-mapa): passa por todos os lugares, confere que cada cacho dourado apareceu em chão firme e ANDA até ele para pegar.
 * No fim confere o prêmio e o jogo salvo. Fotos: colecao-*.png.
 */
struct RoteiroColecao {
  bool ligado = false, fim = false, pronta = false; char foto[48] = "";
  void quadro(float dt, float simT, FrameInput &in, float &camYaw, Player &pl, Colecao &c, const Guia &guia, const PlacesIndex &onde, const Streamer &m, float &dinheiro, const Regioes &reg, Traffic &tr) {
    if (simT < 3.f || fim || pronta) return; in = FrameInput{}; t += dt; const auto ok = [&](bool v, const char *n) { std::printf("colecao: %-52s %s\n", n, v ? "ok" : "FALHOU"); std::fflush(stdout); falhas += !v; };
    const auto por = [&](float x, float z) { pl.teleport(JPH::RVec3(x, m.height(x, z) + 0.4f, z)); pl.speed = 0; };
    if (local < 0) { if (!onde.finished() && t < 120.f) return; ok(int(c.locais.size()) >= 20 && c.total() == 0, "a lista tem os lugares e começa vazia"); Colecao k; k.abrir("|ffffffffffffffff"); ok(k.total() == Colecao::N, "o jogo salvo guarda os cinquenta"); Colecao z; z.abrir("1,2,3,4,5,0"); ok(z.total() == 0 && z.salvo().empty(), "jogo salvo antigo começa do zero"); antes = dinheiro; local = 0; t = 0; }
    if (local >= int(c.locais.size())) { ok(c.total() == Colecao::N, "os cinquenta foram pegos a pé"); std::printf("  %d de 50, mais longe do lugar: %.0f m\n", c.total(), double(longe)); ok(c.total() < Colecao::N || dinheiro - antes > 50.f * c.premio * 0.9f + c.premioFinal * 0.9f, "prêmio de cada um e da coleção completa"); Colecao k; k.abrir(c.salvo()); ok(k.total() == c.total(), "salva e abre igual"); fim = true; return; }
    const auto &l = c.locais[std::size_t(local)]; const char *nome = guia.lugares[std::size_t(l.guia)].nome.c_str(); float x, z; if (!onde.get(l.guia, x, z)) { std::printf("  %s: lugar não achado no mapa\n", nome); ++falhas; ++local; t = 0; return; }
    if (etapa == 0) { if (t < 2.f * dt || (t > 3.f && !chegou && m.pending() == 0)) { por(x + 6.f, z + 6.f); chegou = t > 3.f; } int n = 0; for (int k = 0; k < l.quantos; ++k) { Vector3 p; n += c.lugar(l.primeiro + k, p); } if (n == l.quantos || t > 45.f) { if (n < l.quantos) { std::printf("  %s: %d de %d cachos\n", nome, n, l.quantos); ++falhas; } etapa = 1; qual = 0; t = 0; } return; }
    if (qual >= l.quantos) { // e a região deste lugar é a certa?
      constexpr const char *ONDE[][2] = {{"catedral", "centro"}, {"terminal-vila-arens", "terminal"}, {"maxi-shopping", "comercio"}, {"parque-cidade", "parque"}, {"rota-vinho", "rural"}, {"serra-japi", "serra"}};
      for (const auto &o : ONDE) if (l.id == o[0]) { const Regioes::Regiao *r = reg.aqui(); std::printf("  região: %s, gente %.2f, carros %.2f\n", r ? r->id.c_str() : "bairro", double(reg.gente), double(reg.carros)); if (!r || r->id != o[1]) ++falhas;
        std::array<int, std::size_t(CarType::COUNT)> n{}; for (int k = 0; k < 4000; ++k) ++n[std::size_t(tr.sortearTipo())]; const auto pc = [&](CarType c2) { return 0.025f * float(n[std::size_t(c2)]); }; // sem região: picape 9%, ônibus 5%, táxi 5%, esportivo 3%
        std::printf("  de cada 100 carros: %.0f picapes, %.0f ônibus, %.0f táxis, %.0f esportivos\n", double(pc(CarType::PICAPE)), double(pc(CarType::ONIBUS)), double(pc(CarType::TAXI)), double(pc(CarType::ESPORTIVO)));
        const bool certo = !std::strcmp(o[1], "centro") ? pc(CarType::TAXI) > 9 : !std::strcmp(o[1], "terminal") ? pc(CarType::ONIBUS) > 8 : !std::strcmp(o[1], "comercio") ? pc(CarType::ESPORTIVO) > 6 : !std::strcmp(o[1], "rural") || !std::strcmp(o[1], "serra") ? pc(CarType::PICAPE) > 20 && reg.carros < 0.6f && reg.gente < 0.6f : reg.carros < 0.85f; ok(certo, "a região tem os carros dela"); } std::printf("  %s: %d cacho(s)\n", nome, l.quantos - c.faltam(l)); std::fflush(stdout); ++local; etapa = 0; chegou = false; t = 0; return; }
    const int i = l.primeiro + qual; Vector3 p; if (c.tem(i) || !c.lugar(i, p)) { ++qual; t = 0; vira = 0; return; }
    if (t < 1.5f * dt) { longe = std::max(longe, std::hypot(p.x - x, p.z - z)); const float a = 1.7f * float(vira); por(p.x + 3.2f * std::sin(a), p.z + 3.2f * std::cos(a)); return; }
    const Vector3 q = pl.position(); camYaw = std::atan2(p.x - q.x, p.z - q.z) + PI; if (t > 0.6f) in.fwd = 1; if (!fotografou && t > 0.5f && qual == 0 && (local == 0 || local == 2 || local == 7 || local == 10)) { fotografou = true; std::snprintf(foto, sizeof foto, "colecao-%s.png", l.id.c_str()); pronta = true; } else if (t > 1.f) fotografou = false;
    if (t > 5.f) { if (++vira < 4) { t = 0; return; } std::printf("  %s: o cacho %d não dá para pegar (%.1f %.1f, altura %.1f; jogador %.1f %.1f, altura %.1f)\n", nome, qual + 1, double(p.x), double(p.z), double(p.y), double(q.x), double(q.z), double(q.y)); ++falhas; ++qual; vira = 0; t = 0; }
  }
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  int local = -1, etapa = 0, qual = 0, vira = 0, falhas = 0; float t = 0, antes = 0, longe = 0; bool chegou = false, fotografou = false;
};
