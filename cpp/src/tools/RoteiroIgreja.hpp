#pragma once
#include "ai/Traffic.hpp"
#include "core/Entrada.hpp"
#include "game/Culto.hpp"
#include <cmath>
#include <cstdio>
/**
 * TESTE DA IGREJA (ATJ_IGREJA=1 com --teste-mapa): acha o lugar, área de paz na entrada, entra, passa por todas as partes do culto,
 * senta, ora, louva, oferta, tenta bater (nada acontece), sai com a polícia esperando do lado de fora. Fotos: igreja-*.png.
 */
struct RoteiroIgreja {
  bool ligado = false, fim = false, pronta = false, rastro = false; int escolha = 0; char foto[32] = "";
  void quadro(float dt, float simT, FrameInput &in, float &dinheiro, float &hora, Player &pl, Salas &s, Painel &pn, Transicao &tz, const Portas &po, Ambientes &am, Culto &c, Wanted &w, Streamer &m) {
    if (simT < 3.f || fim || (m.pending() > 0 && passo == 0 && !c.achou())) return;
    t += dt; const auto vai = [&](int n) { passo = n; t = 0; feito = false; }; const auto fotoDe = [&](const char *n) { std::snprintf(foto, sizeof foto, "igreja-%s.png", n); pronta = true; };
    const auto ok = [&](bool q, const char *n) { std::printf("igreja: %-52s %s\n", n, q ? "ok" : "FALHOU"); std::fflush(stdout); falhas += !q; };
    const auto leva = [&](int acao, float du = 0, float dv = 0) { for (const Planta::Acao &a : s.de().acoes) if (a.id == acao) { pl.teleport(JPH::RVec3(a.x + du, s.de().entrada.y, a.z + dv)); return; } };
    const auto conta = [&](std::uint8_t g) { int n = 0; for (int i = 0; i < Salas::N; ++i) n += s.act[std::size_t(i)] && s.gesto[std::size_t(i)] == g; return n; };
    const auto E = [&](float q) { if (!feito && t > q) { feito = true; in.pressE = true; } };
    if (t > 70.f) { ok(false, "passo sem resposta"); std::printf("  parou no passo %d (hora %.2f, %d pessoas)\n", passo, double(hora), s.vivos()); fim = true; return; }
    const Portas::Porta &p = po.p[Culto::PORTA];
    switch (passo) {
    case 0: hora = 9.5f; if (c.achou()) { ok(true, "a igreja tem lugar na cidade"); vai(1); } else pl.teleport(JPH::RVec3(c.onde().x != 0 ? c.onde().x : pl.position().x, m.height(c.onde().x != 0 ? c.onde().x : pl.position().x, c.onde().x != 0 ? c.onde().z : pl.position().z) + 0.3f, c.onde().x != 0 ? c.onde().z : pl.position().z)); break;
    case 1: { const float d = std::max(6.f, c.onde().calcada + 1.f); if (t < 2.f * dt || m.pending() > 0) { pl.teleport(JPH::RVec3(p.x + std::sin(p.yaw) * d, m.height(p.x, p.z) + 0.4f, p.z + std::cos(p.yaw) * d)); pl.heading = p.yaw + PI; if (m.pending() > 0) t = 3.f * dt; } if (t > 9.f) { ok(c.paz(pl.position().x, pl.position().z), "entrada é área de paz"); fotoDe("fora"); vai(2); } break; }
    case 2: if (t < 2.f * dt) pl.teleport(JPH::RVec3(p.x + std::sin(p.yaw) * 1.f, m.height(p.x, p.z) + 0.3f, p.z + std::cos(p.yaw) * 1.f)); if (t > 0.3f && w.level == 0) w.impor(3); E(0.5f); if (s.ativa() && !tz.ativa() && t > 1.5f) { ok(s.tipo() == Planta::IGREJA, "entrar"); fotoDe("recepcao"); gente0 = s.vivos(); vai(3); } break;
    case 3: if (t > 12.f) { ok(s.vivos() > gente0 || s.vivos() >= s.limite(), "gente chegando e sentando"); ok(conta(Gesto::SENTA) > 3, "fiéis sentados antes do culto"); hora = 10.05f; vai(4); } break;
    case 4: if (t < 2.f * dt) leva(AcaoSala::LOUVAR, -1.4f, -4.5f); if (t > 7.f) { ok(c.etapaAgora == Culto::LOUVOR && conta(Gesto::DUAS_MAOS) + conta(Gesto::UMA_MAO) > 4 && conta(Gesto::VIOLAO) > 0 && conta(Gesto::BATE) == 1, "louvor: mãos levantadas e banda tocando"); fotoDe("louvor"); vai(5); } break;
    case 5: if (t < 2.f * dt) leva(AcaoSala::LOUVAR); E(0.4f); if (t > 2.2f) { ok(c.gestoDoJogador() == Gesto::DUAS_MAOS, "o jogador louva"); fotoDe("jogador-louva"); vai(6); } break;
    case 6: in.fwd = -1; if (t > 0.5f) { ok(!c.ocupado(), "e para quando quer"); hora = 10.95f; vai(7); } break;
    case 7: if (t < 2.f * dt) leva(AcaoSala::ORAR); E(0.4f); if (t > 4.f) { ok(c.etapaAgora == Culto::ORACAO && conta(Gesto::AJOELHA) > 0 && conta(Gesto::ORA) > 1, "oração: gente ajoelhada e orando"); ok(c.gestoDoJogador() == Gesto::AJOELHA, "o jogador ajoelha e ora"); fotoDe("oracao"); vai(8); } break;
    case 8: in.fwd = -1; if (t > 0.6f) { hora = 11.6f; vai(9); } break;
    case 9: if (t < 2.f * dt) leva(AcaoSala::SENTAR, 0, 0); E(0.5f); if (t > 4.f) { if (const Vector3 o = pl.position(); c.etapaAgora != Culto::PALAVRA || conta(Gesto::FALA) != 1 || !am.sentado()) rastro = true, std::printf("  etapa %d (hora %.2f), %d pregando, sentado %d, jogador em %.1f, %.1f, acao aqui %d\n", c.etapaAgora, double(hora), conta(Gesto::FALA), int(am.sentado()), double(o.x), double(o.z), s.acao(o.x, o.z)); ok(c.etapaAgora == Culto::PALAVRA && conta(Gesto::FALA) == 1 && am.sentado(), "palavra: alguém prega, o jogador senta"); fotoDe("palavra"); vai(10); } break;
    case 10: in.fwd = 1; if (t > 0.5f) { antes = s.vivos(); in.golpe = in.chutar = in.empurrar = true; if (t > 2.f) { bool todos = s.vivos() == antes; for (int i = 0; i < Salas::N; ++i) todos = todos && (!s.act[std::size_t(i)] || s.papel[std::size_t(i)] != Papel::NINGUEM); ok(todos && c.golpesBarrados > 0, "golpe não existe aqui dentro"); vai(11); } } break;
    case 11: if (t < 2.f * dt) { leva(AcaoSala::OFERTAR); dinheiro = 100; } E(0.4f); if (pn.aberto() && t > 0.8f && escolha == 0 && !foi) { foi = true; fotoDe("oferta"); depois = 2; } if (depois && !pronta && t > 1.f) { escolha = depois; depois = 0; } if (foi && t > 1.8f) { ok(std::fabs(dinheiro - 80.f) < 0.5f && c.ofertado == 20, "ofertar (escolheu R$ 20)"); hora = 12.05f; vai(12); } break;
    case 12: if (t > 22.f) { ok(s.vivos() < antes - 5, "no fim, as pessoas vão embora"); vai(13); } break;
    case 13: if (t < 2.f * dt) { ok(w.level >= 1, "a polícia continua procurando, do lado de fora"); leva(AcaoSala::SAIR); } E(0.4f); if (!s.ativa() && !tz.ativa() && t > 1.f) { ok(std::fabs(pl.position().y - m.height(pl.position().x, pl.position().z)) < 1.6f, "sair"); fim = true; } break;
    }
  }
  bool aquece() const { return ((passo == 1 || passo == 4 || passo == 5 || passo == 7 || passo == 9) && t > 0.9f) || passo == 2; }
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  int passo = 0, falhas = 0, gente0 = 0, antes = 0, depois = 0; float t = 0; bool feito = false, foi = false;
};
