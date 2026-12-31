#pragma once
#include "ai/RoadGraph.hpp"
#include "ai/Traffic.hpp"
#include "game/EnterExit.hpp"
#include "game/Player.hpp"
#include "game/Trabalhos.hpp"
#include "game/Vehicle.hpp"
#include "map/Streamer.hpp"
#include "ui/Celular.hpp"
#include <cmath>
#include <cstdio>
#include <span>
/**
 * TESTE DOS TRABALHOS (ATJ_TRABALHOS=1 com --teste-mapa): o celular lista todos e recusa o que ainda não foi liberado; depois faz uma entrega, uma ronda
 * da trilha, um guincho (o carro vem atrás da picape) e uma corrida na Serra, confere o pagamento, os recordes e o jogo salvo. Fotos: trabalho-*.png.
 * As viagens são saltos: o teste não mede se o prazo e as medalhas são justos para quem dirige.
 */
struct RoteiroTrabalhos {
  bool ligado = false, fim = false, pronta = false; int pede = -2; char foto[32] = "";
  void quadro(float dt, float simT, float &dinheiro, Player &pl, EnterExit &ee, EventBus<> &bus, Physics &phys, Vehicle &picape, Trabalhos &tr, Celular &c, Traffic &tf, const RoadGraph &g, const Terrain &ter, Streamer &m) {
    if (simT < 3.f || fim) return;
    t += dt; salto -= dt; const auto vai = [&] { ++passo; t = 0; feito = false; }; const auto fotoDe = [&](const char *n) { std::snprintf(foto, sizeof foto, "trabalho-%s.png", n); pronta = true; };
    const auto ok = [&](bool v, const char *n) { std::printf("trabalhos: %-58s %s\n", n, v ? "ok" : "FALHOU"); std::fflush(stdout); falhas += !v; };
    const auto vaiA = [&](float x, float z, float yaw) { // salta e só solta quando o chão de lá chegou
      const bool chao = m.ready(x, z); const float y = m.height(x, z) + (chao ? 0.f : 3.f);
      if (ee.estado == Estado::DIRIGINDO) { tf.limpar(phys, x, z, 8.f); ee.carro->teleport(phys, x, y + 0.9f, z, yaw); } else pl.teleport(JPH::RVec3(x, y + 0.4f, z)); return chao;
    };
    if (t > 150.f) { ok(false, "passo sem resposta"); std::printf("  parou no passo %d, etapa %d: %s\n", passo, tr.etapa, tr.linha()); fim = true; return; }
    float x, z; const bool marca = tr.marcador(x, z);
    const auto segue = [&](float lado) { if (marca && salto <= 0) { const Vector3 p = ee.estado == Estado::DIRIGINDO ? ee.carro->position(phys) : pl.position(); const float d = std::hypot(p.x - x, p.z - z); if (d > lado + 2.f || !m.ready(p.x, p.z)) { vaiA(x, z + lado, 0); salto = m.ready(x, z) ? 1.5f : 0.05f; } } };
    switch (passo) {
    case 0: if (!c.aberto && t < 0.5f) c.abrir(Celular::TRABALHOS); if (t > 1.f && !feito) { feito = true; ok(tr.lista.size() == 7 && c.tem(Celular::TRABALHO), "celular lista os trabalhos"); fotoDe("celular"); } if (feito && !pronta) { c.aberto = false; pede = 1; vai(); } break;
    case 1: if (t > 0.3f) { ok(tr.atual < 0, "guincho fechado antes da missão que libera"); pede = 0; m0 = dinheiro; vai(); } break;
    case 2: if (tr.etapa == Trabalhos::BUSCAR && !feito) { feito = true; ok(!c.aberto && tr.atual == 0, "entregador recebe um chamado"); } if (feito && tr.etapa == Trabalhos::BUSCAR) { segue(5.f); if (salto > 0 && salto < 0.4f && !tirou && m.pending() == 0) { tirou = true; fotoDe("entrega"); } if (tirou && !pronta) vaiA(x, z + 1.f, 0); } if (tr.etapa == Trabalhos::LEVAR) { ok(tr.prazo > 60.f, "pega o pacote e o prazo começa"); vai(); } break;
    case 3: if (tr.etapa == Trabalhos::LEVAR) segue(0); else { ok(dinheiro > m0 + 5.f && tr.lista[0].feitos == 1, "entrega paga"); std::printf("  entrega: R$ %.0f\n", double(dinheiro - m0)); pede = -1; vai(); } break;
    case 4: if (t > 0.3f) { ok(tr.atual < 0, "o celular encerra o trabalho"); m0 = dinheiro; tr.comecar(3); vai(); } break;
    case 5: if (tr.etapa == Trabalhos::IR) segue(0); if (tr.etapa == Trabalhos::PROVA) { ok(tr.nPontos == tr.lista[3].pontos && tr.comprimento > 200.f, "ronda montada na trilha da Serra"); std::printf("  ronda: %.0f m em %.0f s\n", double(tr.comprimento), double(tr.prazo)); vai(); } break;
    case 6: if (tr.etapa == Trabalhos::PROVA) { if (tr.ponto == 0 && !feito) { segue(6.f); if (salto > 0 && salto < 0.4f && m.pending() == 0) { feito = true; fotoDe("trilha"); } } else if (!pronta && t - tUlt > 0.8f) { tUlt = t; vaiA(x, z, 0); } } else { ok(dinheiro > m0 && tr.lista[3].recorde > 0 && tr.atual < 0, "ronda paga e guarda o tempo"); std::printf("  ronda: R$ %.0f\n", double(dinheiro - m0)); m0 = dinheiro; tUlt = 0; tirou = false; tr.comecar(1); vai(); } break;
    case 7: if (t < 0.5f) break; if (ee.estado == Estado::APE) { ok(tr.etapa == Trabalhos::PROCURA, "guincho espera a picape"); ee.forcar(pl, &picape, bus); vaiA(cx, cz, 0); } if (tr.etapa == Trabalhos::PROCURA && !m.ready(cx, cz)) vaiA(cx, cz, 0); if (tr.etapa == Trabalhos::BUSCAR) { ok(true, "guincho recebe um chamado"); vai(); } break;
    case 8: if (tr.etapa == Trabalhos::BUSCAR) { segue(6.f); } else { ok(tr.engatado, "carro engatado na picape"); fotoDe("guincho"); vai(); } break;
    case 9: { // a picape anda em linha reta: o carro tem de vir junto, sem esticar
      const Vector3 p = ee.carro->position(phys), f = ee.carro->forward(phys); (void)f; const float d = std::hypot(p.x - tr.reboqueX, p.z - tr.reboqueZ); if (t > 0.5f) { dMin = std::min(dMin, d); dMax = std::max(dMax, d); }
      if (t < 5.f) phys.bodies().SetLinearVelocity(ee.carro->body, JPH::Vec3(f.x * 7.f, phys.bodies().GetLinearVelocity(ee.carro->body).GetY(), f.z * 7.f)); else if (!feito) { feito = true; fotoDe("reboque"); std::printf("  reboque: de %.1f a %.1f m do meio da picape\n", double(dMin), double(dMax)); ok(dMin > 3.f && dMax < 6.5f, "o carro puxado acompanha sem esticar"); } else if (!pronta) vai(); break; }
    case 10: if (tr.etapa == Trabalhos::LEVAR) segue(0); else { ok(dinheiro > m0 && !tr.engatado && tr.lista[1].feitos == 1, "guincho pago e carro solto"); std::printf("  guincho: R$ %.0f\n", double(dinheiro - m0)); m0 = dinheiro; tr.comecar(2); vai(); } break;
    case 11: if (tr.etapa == Trabalhos::IR) segue(0); if (tr.etapa == Trabalhos::PROVA) { ok(tr.nPontos >= 4 && tr.comprimento > 300.f, "percurso na estrada da Serra"); std::printf("  corrida: %.0f m, %d pontos\n", double(tr.comprimento), tr.nPontos); float pior = 0; for (int k = 0; k < tr.nPontos; ++k) { float tt; const auto &q = tr.pts[std::size_t(k)]; const int e = g.nearestEdge(q.x, q.y, tt, 40.f); if (e < 0 || g.edges[std::size_t(e)].w < 3.f) pior = 99; } ok(pior < 1.f, "todos os pontos ficam numa rua de carro"); vai(); } break;
    case 12: if (tr.etapa == Trabalhos::PROVA) { if (tr.ponto == 1 && !feito) { segue(22.f); if (salto > 0 && salto < 0.4f && m.pending() == 0) { feito = true; fotoDe("corrida"); } else if (tr.ponto != 1) feito = true; } else if (!pronta && t - tUlt > 0.8f) { tUlt = t; vaiA(x, z, 0); } }
      else { ok(tr.lista[2].recorde > 0 && tr.lista[2].medalha == 3 && dinheiro > m0, "corrida dá medalha, recorde e prêmio"); m0 = dinheiro; tr.comecar(4); vai(); } break;
    case 13: if (tr.etapa == Trabalhos::IR) segue(0); if (tr.etapa == Trabalhos::PROVA) { ok(tr.comprimento > 700.f, "percurso da corrida de rua"); std::printf("  corrida de rua: %.0f m, %d pontos\n", double(tr.comprimento), tr.nPontos); tr.parar(); vai(); } break;
    case 14: if (t < 0.3f) break; if (ee.estado == Estado::DIRIGINDO) { ee.estado = Estado::APE; ee.carro = nullptr; pl.visible = true; vaiA(cx, cz, 0); salto = 4; break; } if (salto > 0 || !m.ready(cx, cz) || m.pending() > 0) break; // de volta ao centro: ônibus
      if (!feito) { feito = true; m0 = dinheiro; pede = 5; break; } if (t < 1.f) break; { Vehicle *v = extra(); ok(v && v->type == CarType::ONIBUS && tr.atual == 5, "o ônibus aparece na rua com o trabalho"); if (!v) { fim = true; break; } const Vector3 a = v->position(phys), b = pl.position(); std::printf("  onibus a %.0f m\n", double(std::hypot(a.x - b.x, a.z - b.z))); ee.forcar(pl, v, bus); vai(); } break;
    case 15: if (tr.etapa == Trabalhos::PROVA) { ok(tr.nPontos >= 2 && tr.comprimento > 300.f, "linha montada em rua larga"); std::printf("  linha: %.0f m, %d pontos, prazo %.0f s\n", double(tr.comprimento), tr.nPontos, double(tr.prazo)); vai(); } break;
    case 16: if (tr.etapa == Trabalhos::PROVA) { if (tr.ponto != visto) { visto = tr.ponto; salto = 0; } segue(9.f); if (tr.ponto == 0 && !feito && salto > 0 && salto < 0.4f && m.pending() == 0) { feito = true; fotoDe("onibus"); } } else { ok(dinheiro > m0 && tr.levados > 0 && tr.aBordo == 0 && tr.lista[5].feitos == 1, "linha completa: todos desceram e ela foi paga"); std::printf("  linha: %d pessoas, R$ %.0f\n", tr.levados, double(dinheiro - m0)); tr.parar(); vai(); } break;
    case 17: if (ee.estado == Estado::DIRIGINDO) { ee.estado = Estado::APE; ee.carro = nullptr; pl.visible = true; vaiA(cx, cz, 0); salto = 4; break; } if (salto > 0 || !m.ready(cx, cz) || m.pending() > 0) break;
      if (!feito) { feito = true; ok(!extra() || std::hypot(extra()->position(phys).x - pl.position().x, extra()->position(phys).z - pl.position().z) < 46.f, "o ônibus vai embora depois do trabalho"); m0 = dinheiro; pede = 6; tUlt = t; break; } if (t - tUlt < 1.f) break; { Vehicle *v = extra(); ok(v && v->type == CarType::AMBULANCIA && tr.atual == 6, "a ambulância aparece na rua com o trabalho"); if (!v) { fim = true; break; } ee.forcar(pl, v, bus); vai(); } break;
    case 18: if (tr.etapa == Trabalhos::BUSCAR) { segue(5.f); if (!feito && salto > 0 && salto < 0.4f && m.pending() == 0) { feito = true; ok(tr.sirene(), "sirene ligada com o chamado"); fotoDe("ambulancia"); } } if (tr.etapa == Trabalhos::LEVAR) { ok(true, "paciente embarca na ambulância"); vai(); } break;
    case 19: if (tr.etapa == Trabalhos::LEVAR) segue(0); else { ok(dinheiro > m0 && tr.lista[6].feitos == 1, "chegada ao hospital paga"); std::printf("  ambulancia: R$ %.0f\n", double(dinheiro - m0)); tr.parar(); vai(); } break;
    default: {
      const std::string s = tr.salvo(); Trabalhos n; n.lista = tr.lista; for (auto &q : n.lista) { q.feitos = q.medalha = 0; q.recorde = 0; } n.abrir(s); bool igual = true; for (std::size_t i = 0; i < n.lista.size(); ++i) igual = igual && n.lista[i].feitos == tr.lista[i].feitos && n.lista[i].medalha == tr.lista[i].medalha && std::fabs(n.lista[i].recorde - tr.lista[i].recorde) < 0.1f;
      ok(igual && s.find(' ') == std::string::npos && s.size() < 300, "recordes voltam do jogo salvo"); n.abrir("lixo;:::;guincho:x;"); ok(n.salvo() == s, "jogo salvo estragado não apaga recordes"); (void)ter; fim = true; }
    }
  }
  std::span<Vehicle *> frota; // os do jogador e, no fim, o de serviço (quando há)
  Vehicle *extra() const { for (Vehicle *v : frota) if (deServico(v->type)) return v; return nullptr; }
  bool aquece() const { return ligado; }
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  int visto = -1, passo = 0, falhas = 0; float t = 0, salto = 0, m0 = 0, tUlt = 0, dMin = 99, dMax = 0; static constexpr float cx = 0, cz = 0; bool feito = false, tirou = false;
};
