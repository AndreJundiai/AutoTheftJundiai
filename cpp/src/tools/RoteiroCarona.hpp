#pragma once
#include "ai/RoadGraph.hpp"
#include "ai/Traffic.hpp"
#include "core/Entrada.hpp"
#include "game/Carona.hpp"
#include "game/EnterExit.hpp"
#include "game/Player.hpp"
#include "game/Transicao.hpp"
#include "map/Streamer.hpp"
#include "ui/Celular.hpp"
#include <cmath>
#include <cstdio>
/**
 * TESTE DA CORRIDA POR APLICATIVO (ATJ_CARONA=1 com --teste-mapa): pede pelo celular, o carro vem pela rua e para, o jogador entra, viaja pelo trânsito até um
 * lugar perto, desce na calçada e paga; depois cancela uma, desce antes em outra e adianta a última até um lugar longe. Fotos: corrida-*.png.
 */
struct RoteiroCarona {
  bool ligado = false, fim = false, pronta = false; int acao = 0, valor = 0; char foto[32] = "";
  void quadro(float dt, float simT, FrameInput &in, float &dinheiro, Player &pl, EnterExit &ee, Carona &c, Celular &cel, Traffic &tr, const Transicao &tela, Streamer &m, RoadGraph &g) {
    if (simT < 5.f || fim) return;
    t += dt; const auto vai = [&] { ++passo; t = 0; feito = false; }; const auto fotoDe = [&](const char *n) { std::snprintf(foto, sizeof foto, "corrida-%s.png", n); pronta = true; };
    const auto ok = [&](bool v, const char *n) { std::printf("corrida: %-58s %s\n", n, v ? "ok" : "FALHOU"); std::fflush(stdout); falhas += !v; };
    const auto lado = [&] { const auto i = std::size_t(c.carro()); const float fx = std::sin(tr.yaw[i]), fz = std::cos(tr.yaw[i]); const float x = tr.x[i] - fz * 1.9f, z = tr.z[i] + fx * 1.9f; pl.teleport(JPH::RVec3(x, m.height(x, z) + 0.3f, z)); };
    const Vector3 p = pl.position();
    if (t > 240.f) { ok(false, "passo sem resposta"); std::printf("  parou no passo %d, etapa %d: %s\n", passo, c.etapa, c.linha()); std::printf("  no passo 4: carro a %.1f m, %.1f m/s, dica %d, tela %d\n", double(d4), double(v4), dica4, tela4); fim = true; return; }
    if (passo > 0) dinheiro = std::max(dinheiro, 1.f);
    const auto pede = [&](float longe, const char *nome) { // uma rua a uns `longe` metros aonde dê para ir de carro
      float tt; const int de = g.nearestEdge(p.x, p.z, tt, 120.f); if (de < 0) return false;
      for (int k = 0; k < 8; ++k) { const float a = 0.38f + 0.785f * float(k); const int e = g.nearestEdge(p.x + std::cos(a) * longe, p.z + std::sin(a) * longe, tt, 90.f); if (e < 0) continue; const int no = int(g.edges[std::size_t(e)].a); int rota[Traffic::PATH]; if (g.astar(int(g.edges[std::size_t(de)].a), no, rota, Traffic::PATH, 5000) < 1) continue; const RoadGraph::Node &n = g.nodes[std::size_t(no)]; c.pedir(nome, n.x, n.z, p.x, p.z); return true; }
      return false; };
    switch (passo) {
    case 0: if (!cel.aberto && t < 0.5f) { dinheiro = 500; cel.abrir(Celular::CORRIDA); } if (t > 1.f && !feito) { feito = true; ok(cel.tem(Celular::PEDIR_CARRO), "celular lista os destinos com preço"); fotoDe("celular"); } if (feito && !pronta) { acao = Celular::PEDIR_CARRO; valor = 0; vai(); } break;
    case 1: if (t < 0.5f) break; ok(c.etapa == Carona::VINDO && !cel.aberto, "o pedido chama um carro"); acao = Celular::LARGAR_CARRO; vai(); break;
    case 2: if (t < 0.5f) break; ok(c.etapa == Carona::NADA && dinheiro == 500.f, "cancelar antes de entrar não custa nada"); ok(pede(260.f, "a rua de cima"), "corrida curta pedida"); vai(); break;
    case 3: if (c.carro() >= 0 && !feito) { feito = true; nasceu = std::hypot(tr.x[std::size_t(c.carro())] - p.x, tr.z[std::size_t(c.carro())] - p.z); }
      if (c.etapa == Carona::ESPERANDO) { const auto i = std::size_t(c.carro()); const float d = std::hypot(tr.x[i] - p.x, tr.z[i] - p.z); std::printf("  nasceu a %.0f m, chegou em %.0f s e parou a %.1f m\n", double(nasceu), double(t), double(d)); ok(nasceu > 44.f && d < 30.f, "o Versonão vem pela rua e para perto"); vai(); } break;
    case 4: if (c.carro() >= 0 && t < 10.f) { const auto i = std::size_t(c.carro()); d4 = std::hypot(tr.x[i] - p.x, tr.z[i] - p.z); v4 = tr.speed[i]; dica4 = c.dica() != nullptr; tela4 = tela.ativa(); }
      if (t > 1.2f && !feito) { feito = true; lado(); } if (feito && t > 2.5f && !tirou) { tirou = true; fotoDe("chegou"); } if (tirou && !pronta && t > 3.f) { in.pressE = true; if (ee.estado == Estado::CARONA) { in.pressE = false; ok(!pl.visible && c.dentro(), "entra como passageiro"); m0 = dinheiro; ax = p.x; az = p.z; vMax = salto = 0; vai(); } } break;
    case 5: if (ee.estado == Estado::CARONA) { const float d = std::hypot(p.x - ax, p.z - az); salto = std::max(salto, d); ax = p.x; az = p.z; vMax = std::max(vMax, tr.speed[std::size_t(c.carro())]); if (t > 9.f && !feito) { feito = true; fotoDe("viagem"); } if (tela.ativa()) adiantou = true; break; }
      if (tela.ativa()) break; { const float d = std::hypot(p.x - c.destX, p.z - c.destZ); std::printf("  viagem de %.0f s, até %.0f km/h, maior passo %.2f m, desceu a %.1f m do destino, pagou R$ %.0f\n", double(t), double(vMax * 3.6f), double(salto), double(d), double(m0 - dinheiro));
        ok(!adiantou && d < 32.f && salto < 3.f, "leva pela rua até o destino, sem saltos"); ok(std::fabs(m0 - dinheiro - c.valor) < 0.5f, "paga o preço combinado na chegada"); ok(ee.estado == Estado::APE && pl.visible && c.etapa == Carona::NADA, "desce na calçada"); fotoDe("desceu"); vai(); } break;
    case 6: if (t < 1.f) break; ok(pede(-420.f, "o outro lado do bairro"), "outra corrida pedida"); vai(); break;
    case 7: if (c.etapa == Carona::ESPERANDO && t > 1.f) { lado(); in.pressE = c.dica() != nullptr; } if (ee.estado == Estado::CARONA) { in.pressE = false; m0 = dinheiro; vai(); } break;
    case 8: if (t > 8.f && !feito) { feito = true; acao = Celular::LARGAR_CARRO; } if (feito && ee.estado == Estado::APE) { ok(m0 - dinheiro > 0 && m0 - dinheiro <= c.valor + 0.1f && !tela.ativa(), "descer antes cobra só o que andou"); vai(); } break;
    case 9: if (t < 1.f) break; c.pedir("longe daqui", p.x + 2600.f, p.z - 900.f, p.x, p.z); vai(); break;
    case 10: if (c.etapa == Carona::ESPERANDO && t > 1.f) { lado(); in.pressE = c.dica() != nullptr; } if (ee.estado == Estado::CARONA) { in.pressE = false; m0 = dinheiro; vai(); } break;
    case 11: if (t > 6.f && t < 40.f && !tela.ativa() && !feito) { feito = true; in.pressE = true; } if (feito && !tela.ativa() && t > 7.f) { const float d = std::hypot(p.x - c.destX, p.z - c.destZ); std::printf("  adiantou: a %.0f m do destino, R$ %.0f\n", double(d), double(m0 - dinheiro)); ok(d < 260.f && ee.estado == Estado::APE && pl.visible && m.ready(p.x, p.z) && std::fabs(m0 - dinheiro - c.valor) < 0.5f, "adiantar leva ao destino e cobra uma vez"); fotoDe("adiantou"); vai(); } break;
    default: if (!pronta) fim = true; break;
    }
  }
  bool aquece() const { return ligado; }
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  int passo = 0, falhas = 0; float t = 0, m0 = 0, ax = 0, az = 0, vMax = 0, salto = 0, nasceu = 0, d4 = 0, v4 = 0; int dica4 = 0, tela4 = 0; bool feito = false, tirou = false, adiantou = false;
};
