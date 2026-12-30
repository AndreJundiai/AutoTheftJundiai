#pragma once
#include "game/Policia.hpp"
#include "game/Salvo.hpp"
#include "game/Comercio.hpp"
#include "ai/Traffic.hpp"
#include "ui/Celular.hpp"
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
/**
 * TESTE DO CELULAR (ATJ_CELULAR_APP=1 com --teste-mapa): abre todas as telas, marca e desliga o GPS, paga dívida, liga para contatos, tira foto,
 * chama a ambulância (cura) e a polícia (a viatura chega), e o jogo salvo guarda veículos e conta. Fotos: celular-<tela>.png.
 */
struct RoteiroCelular {
  bool ligado = false, fim = false, pronta = false; char foto[32] = ""; int acao = 0, valor = 0; // o jogo executa e zera
  void quadro(float dt, float simT, Celular &c, float &vida, float &dinheiro, float &divida, bool gps, Traffic &tr, Physics &phys, const Policia &po, Economia &eco, Comercio &com, int &dia, Vehicle &meu, Vector3 jog, const std::string &pasta) {
    const Vector3 onde = meu.position(phys); const float doCarro = std::hypot(onde.x - jog.x, onde.z - jog.z);
    if (simT < 4.f || fim) return;
    t += dt;
    if (passo < Celular::N_TELAS) { // uma foto de cada tela
      if (t <= dt) { if (passo == 0) { divida = 180.f; dinheiro = 400.f; c.receber("Mãe", "Não esquece do pão, filho!", 1, 9.5f); } c.abrir(passo); return; }
      if (t > 0.5f && !pronta) { static const char *const N[] = {"inicio", "mapa", "contatos", "banco", "camera", "mensagens", "emergencia", "agenda", "negocios", "imoveis", "trabalhos", "corrida"}; std::snprintf(foto, sizeof foto, "celular-%s.png", N[passo]); pronta = true; if (passo != Celular::CAMERA && passo != Celular::INICIO) nota(c.linhas() > 0, N[passo]); proximo(); }
      return;
    }
    switch (passo - Celular::N_TELAS + 9) { // 9: o primeiro passo depois das fotos das telas
    case 9: if (t <= dt) { nota(c.naoLidas == 0, "abrir as mensagens zera o aviso"); acao = Celular::GPS; valor = 0; return; } if (t < 0.5f) return; nota(gps, "GPS marcado"); acao = Celular::GPS_LIMPA; proximo(); return;
    case 10: if (t < 0.5f) return; nota(!gps, "GPS desligado"); d0 = divida; m0 = dinheiro; acao = Celular::PAGAR; valor = 50; proximo(); return;
    case 11: if (t < 0.5f) return; nota(std::fabs(d0 - divida - 50.f) < 0.1f && std::fabs(m0 - dinheiro - 50.f) < 0.1f, "paga parte da dívida"); acao = Celular::PAGAR; valor = 1000000; proximo(); return;
    case 12: if (t < 0.5f) return; nota(divida < 0.01f && dinheiro >= 0, "quita a dívida"); acao = Celular::LIGAR; valor = 2; m0 = dinheiro; proximo(); return;
    case 13: if (t < 0.5f) return; nota(dinheiro < m0, "guincho cobra e atende"); acao = Celular::FOTO; proximo(); return;
    case 14: if (t < 1.5f) return; nota(c.fotos == 1 && c.miniatura.id && std::filesystem::exists(pasta + "foto-1.png"), "foto guardada"); vida = 45; m0 = dinheiro; acao = Celular::AMBULANCIA; proximo(); return;
    case 15: vida = std::min(vida, vida > 90.f ? 100.f : 45.f); if (vida < 99.f && t < 170.f) return; std::printf("celular: ambulância em %.0f s\n", double(t)); nota(vida >= 99.f && dinheiro < m0, "ambulância vem, cura e cobra"); for (int i = 0; i < Traffic::N; ++i) if (tr.act[std::size_t(i)] && tr.cop[std::size_t(i)]) tr.liberar(phys, i); /* a viatura tem que vir de longe */ acao = Celular::POLICIA; proximo(); return;
    case 16: if (static int visto = -1; int(t / 10.f) != visto) { visto = int(t / 10.f); int ativos = 0; for (int i = 0; i < Traffic::N; ++i) { const std::size_t k = std::size_t(i); ativos += tr.act[k]; if (tr.act[k] && tr.cop[k]) std::printf("celular: chamada t %.0f: viatura %d a %.0f m do ponto, %.1f m/s, travada %.1f s, em (%.0f, %.0f), na frente %d, gente %.1f, vermelho %d, cruzando %d\n", double(t), i, double(std::hypot(tr.x[k] - tr.polX, tr.z[k] - tr.polZ)), double(tr.speed[k]), double(tr.travado[k]), double(tr.x[k]), double(tr.z[k]), int(tr.naFrente[k]), double(tr.esperaGente[k]), int(tr.vermelho[k]), int(tr.cruzando[k])); if (tr.act[k] && tr.cop[k] && tr.speed[k] < 0.5f) for (int q = 0; q < Traffic::N; ++q) { const std::size_t o = std::size_t(q); if (const float d = std::hypot(tr.x[o] - tr.x[k], tr.z[o] - tr.z[k]); q != i && tr.act[o] && d < 12.f) std::printf("celular:   perto dela: carro %d a %.1f m, %.0f graus a frente, parado %d, fis %d, %.1f m/s, imovel %.1f s\n", q, double(d), double(std::atan2(tr.x[o] - tr.x[k], tr.z[o] - tr.z[k]) - tr.yaw[k]) * 57.3, int(tr.parado[o]), int(tr.fis[o]), double(tr.speed[o]), double(tr.imovel[o])); } } if (!po.atendeu) std::printf("celular: chamada t %.0f: %d carros, quer %d viaturas\n", double(t), ativos, tr.viaturas); }
      if (!po.atendeu && t < 120.f) return; std::printf("celular: viatura em %.0f s\n", double(t)); nota(po.atendeu, "viatura atende ao chamado"); proximo(); return;
    case 17: // negócios: bloqueado antes da missão, compra, e só rende quando o dia vira
      if (t <= dt) { dinheiro = 5000; for (int i = 0; i < int(eco.negocios.size()); ++i) if (preso < 0 && !com.falta(i).empty()) preso = i; else if (livre < 0 && com.falta(i).empty()) livre = i; acao = Celular::NEGOCIO; valor = preso; return; }
      if (t < 0.5f) return; nota(preso >= 0 && livre >= 0 && !eco.dono(preso) && dinheiro == 5000.f, "negócio bloqueado não vende antes da missão"); acao = Celular::NEGOCIO; valor = livre; proximo(); return;
    case 18: if (t < 0.5f) return; nota(eco.dono(livre) && std::fabs(dinheiro - 5000.f + eco.negocios[std::size_t(livre)].preco) < 0.5f, "compra o negócio e cobra o preço"); m0 = dinheiro; acao = Celular::NEGOCIO; valor = livre; proximo(); return;
    case 19: if (t < 0.5f) return; nota(dinheiro == m0, "no mesmo dia o caixa está vazio"); dia += 2; acao = Celular::NEGOCIO; valor = livre; proximo(); return;
    case 20: if (t < 0.5f) return; nota(std::fabs(dinheiro - m0 - 2.f * eco.negocios[std::size_t(livre)].renda) < 0.5f, "dois dias depois, recolhe duas rendas"); dia -= 2; proximo(); return;
    case 21: { // garagem extra: o celular traz o carro (com a tela já lida pelo jogo)
      const int g = eco.indice("garagem"); if (t <= dt) { float cofre = 1e5f; c.abrir(Celular::NEGOCIOS); nota(g >= 0 && eco.comprar(g, cofre, dia, true) == Economia::Compra::FEITA, "compra a garagem extra"); meu.teleport(phys, onde.x + 160.f, onde.y + 4.f, onde.z, 0); return; }
      if (t < 0.6f) return; std::printf("  carro a %.0f m antes de pedir\n", double(doCarro)); antes = doCarro; acao = Celular::CARRO; proximo(); return; }
    case 22: if (t < 0.6f) return; std::printf("  carro a %.0f m\n", double(doCarro)); nota(antes > 100.f && doCarro < 45.f && !c.aberto, "a garagem traz o carro para perto"); proximo(); return;
    default: {
      Salvo::Dados a, b; a.missao = 3; a.dinheiro = 12.5f; a.divida = 90; a.hospital = 40; a.dia = 4; a.hora = 13.5f; a.id = "x"; a.casa = true; a.estacao = 2; a.veiculos = "3;c41c20:0:12:0:7;f2f2f2:0:0:0:0"; const std::string q = pasta + "teste-save.txt";
      nota(Salvo::gravar(q, a) && Salvo::ler(q, b) && a == b && b.veiculos == a.veiculos && std::fabs(b.hospital - 40.f) < 0.01f, "salva e lê dinheiro, dívida, conta, data, casa, veículos e estação"); Salvo::apagar(q); fim = true; return; }
    }
  }
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  void proximo() { ++passo; t = 0; }
  void nota(bool ok, const char *q) { std::printf("celular: %s %s\n", ok ? "ok" : "FALHOU", q); std::fflush(stdout); falhas += !ok; }
  int passo = 0, falhas = 0, preso = -1, livre = -1; float t = 0, d0 = 0, m0 = 0, antes = 0;
};
