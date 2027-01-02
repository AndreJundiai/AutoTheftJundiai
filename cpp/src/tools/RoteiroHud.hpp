#pragma once
#include "audio/Voz.hpp"
#include "raylib.h"
#include "ui/HudJogo.hpp"
#include "ui/Baloes.hpp"
#include "ui/Escala.hpp"
#include "ui/Toque.hpp"
#include <cmath>
#include <iterator>
#include <cstdio>
#include <cstring>
/**
 * TESTE "NADA EM CIMA DE NADA" (ATJ_HUD=1 com --teste-mapa): passa por tamanhos de janela (deitada, estreita e em pé) e por situações cheias (ligação, fome e dívida, aviso com
 * conversa, serviço de táxi, pergunta do E, Guia, ao volante) e confere, caixa por caixa, que nada do HUD cobre outra coisa nem sai da tela. Confere também que a voz de quem está
 * atrás da câmera vira legenda, e que o dinheiro sai com vírgula.
 */
struct RoteiroHud {
  bool ligado = false, fim = false;
  static constexpr int TAM[4][2] = {{1280, 720}, {960, 540}, {640, 360}, {480, 900}}; static constexpr int NT = 4, NS = 6, DONO = 8077; // dono: número que nenhuma pessoa da rua usa
  struct Mundo { float &fome, &divida, &dinheiro; char *toast; std::size_t nToast; float &toastT; char *dialogo; std::size_t nDialogo; float &dialogoT; bool &guia; Voz &voz; const char *frase; Voz::Jeito jeito; Vector3 atras; Baloes &baloes; Vector3 frente; };
  /** Antes da simulação: monta a situação. Devolve verdadeiro quando quer o jogador ao volante. */
  bool monta(float dt, Mundo w) {
    if (fim) return false; if (espera > 0) { espera -= dt; return false; } if (q == 0) { SetWindowSize(TAM[tam][0], TAM[tam][1]); w.dinheiro = 12345.67f; }
    w.fome = sit >= 1 ? 20.f : 100.f; w.divida = sit >= 1 ? 1234.5f : 0.f; w.guia = sit == 4; w.toastT = 0; w.dialogoT = 0;
    if (sit == 0) for (int k = 0; k < 3; ++k) if (!w.baloes.falando(900 + k)) w.baloes.falar(900 + k, "Vai matar alguém assim, moço!", w.frente.x + 0.2f * float(k), w.frente.y, w.frente.z, 2.f); // três falando no mesmo lugar
    if (sit == 2 || sit == 3) { std::snprintf(w.toast, w.nToast, "A barra laranja é a fome: desce com o tempo e, vazia, tira sua saúde. Coma numa padaria, num restaurante ou na geladeira de casa."); w.toastT = 2; }
    if (sit == 3) { std::snprintf(w.dialogo, w.nDialogo, "Dona Marta: \"O pão sai quentinho às cinco da tarde, mas quem chega cedo pega a fornada do queijo. Volte sempre!\""); w.dialogoT = 2; if (q == 0) { w.voz.calar(DONO); qVoz = -1; } if (q >= 2 && qVoz < 0 && w.voz.dizer(DONO, w.frase, w.jeito, w.atras)) qVoz = q; } // frase com nome próprio não tem gravação: tenta a próxima
    return sit == 5;
  }
  /** Depois de desenhar o HUD. Devolve verdadeiro quando quer uma foto (nome em `foto`). */
  bool confere(char *foto, std::size_t n, bool falando) { // falando: a voz atrás da câmera ainda toca depois do desenho
    if (fim || espera > 0) return false; if (GetScreenWidth() != TAM[tam][0] && ++semJanela < 200) return false; if (sit == 3 && qVoz >= 0 && falando && q > qVoz) { int m = 0; const HudJogo::Caixa *d = HudJogo::caixas(m); bool l = false; for (int i = 0; i < m; ++i) l |= !std::strcmp(d[i].nome, "legenda"); ++ouviu; legendas += l; } if (++q < 12) return false; semJanela = 0; int nc = 0; const HudJogo::Caixa *c = HudJogo::caixas(nc); const float W = Ui::uiW(), H = Ui::uiH();
    for (int a = 0; a < nc; ++a) { if (c[a].r.x < -1 || c[a].r.y < -1 || c[a].r.x + c[a].r.width > W + 1 || c[a].r.y + c[a].r.height > H + 1) { ++ruins; std::printf("  %dx%d, situação %d: \"%s\" sai da tela (%.0f,%.0f %.0fx%.0f)\n", TAM[tam][0], TAM[tam][1], sit, c[a].nome, double(c[a].r.x), double(c[a].r.y), double(c[a].r.width), double(c[a].r.height)); }
      for (int b = a + 1; b < nc; ++b) { const Rectangle r = GetCollisionRec(c[a].r, c[b].r); if (r.width > 2.f && r.height > 2.f) { ++ruins; std::printf("  %dx%d, situação %d: \"%s\" em cima de \"%s\" (%.0fx%.0f)\n", TAM[tam][0], TAM[tam][1], sit, c[a].nome, c[b].nome, double(r.width), double(r.height)); } } }
    total += nc; int juntos = 0;
    for (int a = 0; a < Baloes::nVistos; ++a) { juntos += Baloes::vistos[a] >= 900 && Baloes::vistos[a] < 903;
      for (int b = a + 1; b < Baloes::nVistos; ++b) if (const Rectangle r = GetCollisionRec(Baloes::caixas[a], Baloes::caixas[b]); r.width > 2.f && r.height > 2.f) { ++ruins; std::printf("  %dx%d, situação %d: balão em cima de balão (%.0fx%.0f)\n", TAM[tam][0], TAM[tam][1], sit, double(r.width), double(r.height)); } }
    baloesJuntos = std::max(baloesJuntos, juntos);
    std::snprintf(foto, n, "hud-%dx%d-%d.png", TAM[tam][0], TAM[tam][1], sit); q = 0; if (++sit == NS) { sit = 0; if (++tam == NT) fim = true; } return true;
  }
  int resumo() {
    const auto ok = [&](bool v, const char *t) { std::printf("hud: %-66s %s\n", t, v ? "ok" : "FALHOU"); falhas += !v; }; std::printf("  %d caixas conferidas em %d telas · voz atrás da câmera: %d de %d quadros com legenda\n", total, NT * NS, legendas, ouviu);
    ok(fim && total > NT * NS * 3, "todas as telas foram conferidas"); ok(baloesJuntos == 3, "três pessoas falando no mesmo lugar: três balões"); ok(ruins == 0, "nada em cima de nada e nada fora da tela"); ok(ouviu > 0 && legendas == ouviu, "quem fala fora da tela tem legenda"); ok(!std::strcmp(Hud::reais(12345.67f), "R$ 12.345,67"), "dinheiro no formato brasileiro");
    ok(botoesEncostados() == 0, "celular: nenhum botão em cima de outro, do minimapa ou fora da tela");
    std::printf("%s\n", falhas ? "REPROVADO" : "APROVADO"); return falhas;
  }
private:
  static constexpr float MAPA_X = 74.f, MAPA_Y = 164.f, MAPA_R = 60.f; // minimapa do celular (HudJogo.cpp): canto de cima, à direita
  /** Botões de toque em telas de celular (medidas lógicas): deitado com e sem a barra do navegador, pequeno e tablet. */
  static int botoesEncostados() {
    static constexpr float TELA[6][2] = {{750, 342}, {844, 390}, {667, 331}, {680, 400}, {889, 400}, {680, 510}}; int ruim = 0;
    for (const auto &t : TELA) {
      const BotoesToque b = ToqueUi::botoesEm(t[0], t[1]); const struct { const char *nome; Vector2 c; float r; } v[] = {{"E", b.e, b.rE}, {"PULAR", b.freio, b.rM}, {"BATER", b.buzina, b.rM}, {"TÁXI", b.taxi, b.rM}, {"GUIA", b.guia, b.rT}, {"ABAIXA", b.camera, b.rT}, {"MENU", b.pausa, b.rT}, {"CELULAR", b.cel, b.rT}, {"minimapa", {t[0] - MAPA_X, MAPA_Y}, MAPA_R}};
      for (std::size_t i = 0; i < std::size(v); ++i) { if (v[i].c.x - v[i].r < 0 || v[i].c.y - v[i].r < 0 || v[i].c.x + v[i].r > t[0] || v[i].c.y + v[i].r > t[1]) { ++ruim; std::printf("  %.0fx%.0f: \"%s\" sai da tela\n", double(t[0]), double(t[1]), v[i].nome); }
        for (std::size_t j = i + 1; j < std::size(v); ++j) if (const float d = std::hypot(v[i].c.x - v[j].c.x, v[i].c.y - v[j].c.y); d < v[i].r + v[j].r) { ++ruim; std::printf("  %.0fx%.0f: \"%s\" em cima de \"%s\"\n", double(t[0]), double(t[1]), v[i].nome, v[j].nome); } }
    }
    return ruim;
  }
  float espera = 4.f; int q = 0, semJanela = 0, sit = 0, tam = 0, ruins = 0, total = 0, falhas = 0, ouviu = 0, legendas = 0, baloesJuntos = 0; int qVoz = -1; // quadro em que a voz começou
};
