#pragma once
#include "ai/Peds.hpp"
#include "game/Moradores.hpp"
#include "ui/Caderno.hpp"
#include "raylib.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
/**
 * TESTE DO CASO (ATJ_TESTE_CASO=bom|ruim|olha com --teste-mapa): um jogador automático joga a fofoca do começo ao fim no mapa
 * real, apertando os mesmos botões do caderno e usando só o que ouviu.
 *  - bom: ouve todo mundo, marca as manias, acusa quem não fecha e manda a verdade → final bom;
 *  - ruim: acusa inocentes até a confiança acabar → final ruim;
 *  - olha: não faz nada além de olhar (mede em quanto tempo a fofoca se espalha com as pessoas andando de verdade).
 * O jogador é levado por teleporte; o boato, não: só passa quando os moradores se encontram.
 */
class RoteiroCaso {
public:
  bool ligado = false, fim = false, pronta = false; char foto[40] = "";
  Vector3 levar{}; bool quer = false; // para onde pôr o jogador
  void iniciar(Moradores &m) { const char *e = std::getenv("ATJ_TESTE_CASO"); ligado = e != nullptr; if (!ligado) return; modo = std::strcmp(e, "ruim") == 0 ? 1 : std::strcmp(e, "olha") == 0 ? 2 : 0; m.rapido = modo != 2 && !std::getenv("ATJ_CASO_DEVAGAR"); }
  /** Depois de Moradores::update e antes do desenho. */
  void quadro(float dt, Moradores &m, Caderno &c, const Peds &p) {
    quer = false; // `pronta` quem apaga é o laço, depois da foto
    if (pronta) return;
    if (!m.pronto || fim) return;
    t += dt; espera -= dt;
    int sabem = 0; for (const auto &q : m.jogo.m) sabem += q.sabe;
    if (sabem != antes) { antes = sabem; std::printf("[%5.0f s] sabem o boato: %d (transmissões seguradas: %d, confiança %.0f%%)\n", double(t), sabem, m.jogo.seguradas, double(m.jogo.confianca)); if (sabem == Moradores::N) tTodos = t; }
    for (int i = 0; i < Moradores::N; ++i) comCorpo += m.corpo[std::size_t(i)] >= 0;
    if (m.temRecado && std::strcmp(ult, m.recado)) { std::snprintf(ult, sizeof ult, "%s", m.recado); std::printf("[%5.0f s] %s\n", double(t), ult); }
    if (m.mensageiro() >= 0 && int(t / 30) != int((t - dt) / 30)) for (int i = 0; i < Moradores::N; ++i) { const auto k = std::size_t(i); std::printf("[%5.0f s] %s: estado %d lugar %d destino %d corpo %d falta %.0f chegou há %.0f (%.0f, %.0f)\n", double(t), m.gente[k].nome.c_str(), m.estado[k], m.lugar[k], m.destino[k], m.corpo[k], double(m.falta[k]), double(m.chegouHa[k]), double(m.x[k]), double(m.z[k])); }
    if (espera > 0) return;
    if (m.acabou()) { if (c.tela == Caderno::FIM) { tirar(modo ? "caso-final-ruim.png" : "caso-final-bom.png"); fim = true; } else if (c.aberto()) { c.fechar(m); espera = 0.5f; } return; }
    if (modo == 2) { if (t > 5 && nf == 0) { ++nf; quer = true; levar = na(m.lugares[0]); espera = 6; } else if (nf == 1) { ++nf; tirar("caso-lugar.png"); } if (tTodos > 0 && t > tTodos + 3) fim = true; return; }
    if (c.aberto()) { passo(m, c); return; }
    // quem falta ouvir
    int alvo = -1;
    if (m.jogo.fase == Fofoca::Fase::LIMPA) { if (m.mensageiro() >= 0) return; Fofoca::Versao v; int x; if (m.jogo.temContraBoato(&x, &v)) { alvo = x; envio = v; } }
    else if (modo == 1) { for (int i = 0; i < Moradores::N && alvo < 0; ++i) if (i != m.jogo.impostor && !m.jogo.m[std::size_t(i)].fora) alvo = i; }
    else {
      for (int i = 0; i < Moradores::N && alvo < 0; ++i) if (!m.jogo.m[std::size_t(i)].ouviFato || (m.jogo.m[std::size_t(i)].sabe && !m.jogo.m[std::size_t(i)].ouvi)) alvo = i;
      if (alvo < 0 && sabem >= 5) { alvo = m.jogo.peloCalculo(true); acusar = alvo >= 0; }
    }
    if (alvo < 0) return;
    const auto k = std::size_t(alvo);
    if (m.estado[k] != Moradores::NO_LUGAR && (m.estado[k] != Moradores::ANDANDO || m.corpo[k] < 0)) return;
    if (m.corpo[k] < 0 || std::hypot(p.x[std::size_t(m.corpo[k])] - ult_.x, p.z[std::size_t(m.corpo[k])] - ult_.z) > 2.4f) {
      const auto &l = m.lugares[std::size_t(m.lugar[k])]; const float d = m.corpo[k] < 0 ? 4.f : 1.7f;
      quer = true; ult_ = levar = m.corpo[k] < 0 ? na(l) : Vector3{m.x[k] + std::sin(l.rumo) * d, 0, m.z[k] + std::cos(l.rumo) * d}; espera = 0.6f; return;
    }
    if (!viLugar && modo == 0) { viLugar = true; tirar("caso-lugar.png"); espera = 0.2f; return; }
    if (modo == 0 && !testeiBatida) { testeiBatida = true; m.viramAtropelo(m.x[k], m.z[k]); }
    c.conversar(alvo, m); if (modo == 0 && etapaBatida++ == 0) std::printf("testemunha: %s\n", m.ultimaFala(alvo));
    etapa = 0; espera = 1.2f;
  }
  int resumo(const Moradores &m) const {
    std::printf("caso: %.0f s · quem inventou: %s · transmissões %d (seguradas %d) · erros %d · confiança %.0f%% · corpos na rua (média) %.1f · todos ouviram aos %.0f s · fase %d\n", double(m.jogo.tempo), m.gente[std::size_t(m.jogo.impostor)].nome.c_str(), m.jogo.transmissoes, m.jogo.seguradas,
                m.jogo.erros, double(m.jogo.confianca), double(comCorpo) / std::max(1.0, double(t) * 60), double(tTodos), int(m.jogo.fase));
    const bool ok = modo == 2 ? tTodos > 0 : m.jogo.fase == (modo ? Fofoca::Fase::FINAL_RUIM : Fofoca::Fase::FINAL_BOM);
    std::printf("%s\n", ok ? "APROVADO" : "REPROVADO"); return ok ? 0 : 1;
  }
private:
  static Vector3 na(const Moradores::Lugar &l) { return {l.x + std::sin(l.rumo) * 3.f, 0, l.z + std::cos(l.rumo) * 3.f}; }
  void tirar(const char *n) { std::snprintf(foto, sizeof foto, "%s", n); pronta = true; }
  void passo(Moradores &m, Caderno &c) { // um botão por vez, com tempo para a tela aparecer
    const int i = c.com; espera = 0.8f;
    if (m.jogo.fase == Fofoca::Fase::LIMPA && i == m.jogo.impostor) { if (!confessou) { confessou = true; tirar("caso-confissao.png"); } else c.apertar(Caderno::B_FECHAR, m); return; }
    if (m.jogo.fase == Fofoca::Fase::LIMPA) {
      if (etapa == 0) c.apertar(Caderno::B_VERDADE, m); else if (etapa == 1) { c.rascunho = envio; espera = 0.1f; } else if (etapa == 2) tirar("caso-contra.png"); else c.apertar(Caderno::B_ENVIAR, m);
      ++etapa; return;
    }
    if (modo == 1 || acusar) { if (etapa == 1 && acusar) tirar("caso-acusa.png"); else c.apertar(etapa >= 3 ? Caderno::B_FECHAR : Caderno::B_ACUSAR, m); if (++etapa > 3) acusar = false; if (etapa == 3 && acusar) etapa = 0, acusar = false; return; }
    switch (etapa++) {
      case 0: c.apertar(Caderno::B_RADIO, m); break;
      case 1: { Fofoca::Mania q{}; if (m.jogo.maniasPossiveis(i, &q) == 1) c.palpite[std::size_t(i)] = int(q); c.apertar(Caderno::B_BOATO, m); break; }
      case 2: if (nf++ == 0) tirar("caso-conversa.png"); else if (m.jogo.m[std::size_t(i)].alega >= 0 && m.jogo.m[std::size_t(m.jogo.m[std::size_t(i)].alega)].ouvi && nf < 90) { nf = 90; c.apertar(Caderno::B_CADERNO, m); etapa = 5; } break;
      case 5: tirar("caso-caderno.png"); break;
      default: c.fechar(m);
    }
  }
  int modo = 0, etapa = 0, antes = 0, nf = 0; bool acusar = false, confessou = false, viLugar = false, testeiBatida = false; int etapaBatida = 0; float t = 0, espera = 1, tTodos = 0; double comCorpo = 0; Vector3 ult_{1e9f, 0, 0}; Fofoca::Versao envio{}; char ult[192] = "";
};
