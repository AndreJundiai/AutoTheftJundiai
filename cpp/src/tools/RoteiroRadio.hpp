#pragma once
#include "ai/Traffic.hpp"
#include "core/Entrada.hpp"
#include "game/EnterExit.hpp"
#include "game/Radio.hpp"
#include <atomic>
#include <cmath>
#include <cstdio>
/**
 * TESTE DO RÁDIO (ATJ_RADIO=1 com --teste-mapa): liga ao entrar no carro, passa por todas as estações com som de verdade saindo (medido na mistura),
 * volta para a primeira sem recomeçar, volume, desliga, e abafa ao sair do carro até sumir. Fotos: radio-*.png.
 */
struct RoteiroRadio {
  bool temSom = false, ligado = false, fim = false, pronta = false; int aperta = 0; char foto[32] = "";
  /** Num servidor sem placa de som só a lógica é conferida, e o teste diz isso. */
  void comecar() { if (!ligado) return; InitAudioDevice(); temSom = IsAudioDeviceReady(); if (temSom) AttachAudioMixedProcessor(medir); else std::printf("radio: NAO MEDIDO: sem aparelho de som aqui; confiro so a logica\n"); }
  void quadro(float dt, float simT, FrameInput &in, EnterExit &ee, Radio &r, int pendentes) {
    if (simT < 3.f || fim || (pendentes > 0 && passo == 0)) return;
    if (depois && !pronta) { aperta = depois; depois = 0; return; } // o botão vem no quadro seguinte ao da foto
    t += dt; const auto vai = [&](int n) { passo = n; t = 0; feito = false; }; const auto ok = [&](bool c, const char *n) { std::printf("radio: %-52s %s\n", n, c ? "ok" : "FALHOU"); std::fflush(stdout); falhas += !c; };
    const auto uma = [&](float q) { if (feito || t < q) return false; feito = true; return true; };
    switch (passo) {
    case 0: ok(r.estacoes() >= 6, "pelo menos seis estações"); { bool todas = true; for (int i = 0; i < r.estacoes(); ++i) { int a = 0; for (const auto &p : r.de(i).grade) a += p.artista == "propaganda"; todas &= a >= 1; } ok(todas, "todas têm propaganda"); } ok(!r.som().aberto(), "a pé, longe do carro: silêncio"); if (r.estacoes() < 6) { fim = true; break; } r.atual = 0; r.vol = 0.7f; r.ligada = true; for (int i = 0; i < r.estacoes(); ++i) std::printf("  %s %s: %d partes, %.0f s\n", r.de(i).nome.c_str(), r.de(i).freq.c_str(), int(r.de(i).grade.size()), double(r.de(i).total)); vai(1); break;
    case 1: if (ee.estado != Estado::DIRIGINDO) break; if (uma(0.05f)) pico = 0; if (t > 2.5f) { // cada estação: abre, tem nome e sai som
      const bool som = !temSom || (r.som().aberto() && r.som().volume() > 0.2f && pico.load() > 0.01f); tocaram += som; std::printf("  no ar: %s · %s (pico %.2f)\n", r.de(r.atual).nome.c_str(), r.tocando() ? r.tocando()->titulo.c_str() : "-", double(pico.load()));
      std::snprintf(foto, sizeof foto, "radio-%d.png", n + 1); pronta = true; if (n == 0) { rel0 = r.relogio(); pos0 = r.noPonto(); parte0 = r.tocando(); } ++n; depois = Radio::PROXIMA; if (n >= r.estacoes()) { ok(tocaram == n, "todas as estações tocam ao entrar no carro"); vai(2); } else vai(1); } break;
    case 2: if (t > 0.5f) { const float andou = r.relogio() - rel0; ok(r.atual == 0 && andou > 8.f && (r.tocando() != parte0 || std::fabs(r.noPonto() - pos0 - andou) < 0.3f), "a estação continuou enquanto eu ouvia as outras"); if (temSom) ok(std::fabs(r.som().tocado() - r.noPonto()) < 2.5f, "o arquivo está no ponto certo"); vai(3); } break;
    case 3: if (uma(0.1f)) { v0 = r.vol; aperta = Radio::MENOS; } if (t > 0.4f) { ok(r.vol < v0 - 0.05f, "volume desce"); aperta = Radio::MAIS; vai(4); } break;
    case 4: if (t > 0.3f && uma(0.3f)) { ok(std::fabs(r.vol - v0) < 0.01f, "volume sobe"); aperta = Radio::LIGA; } if (t > 1.6f) { ok(!r.ligada && !r.som().aberto(), "desliga"); std::snprintf(foto, sizeof foto, "radio-desligado.png"); pronta = true; depois = Radio::LIGA; vai(5); } break;
    case 5: if (t > 1.f) { ok(r.ligada && (!temSom || r.som().aberto()), "liga de novo"); v0 = r.som().volume(); in.pressE = true; vai(6); } break;
    case 6: if (ee.estado == Estado::APE && t > 2.f && uma(2.f)) { if (temSom) ok(r.som().aberto() && r.som().volume() < v0 * 0.6f && r.som().volume() > 0.01f, "do lado de fora: mais baixo e abafado"); } if (feito) { in.fwd = 1; in.run = true; } if (feito && !r.som().aberto()) { ok(true, "longe do carro: some"); fim = true; } if (t > 14.f) { ok(false, "sair do carro e sumir"); fim = true; } break;
    }
  }
  int resumo() const { std::printf("%s\n", !fim || falhas ? "REPROVADO" : "APROVADO"); return !fim || falhas; }
private:
  static inline std::atomic<float> pico{0};
  static void medir(void *b, unsigned n) { const float *x = static_cast<const float *>(b); float m = pico.load(); for (unsigned i = 0; i < n * 2; ++i) m = std::fmax(m, std::fabs(x[i])); pico = m; }
  int depois = 0, passo = 0, falhas = 0, n = 0, tocaram = 0; float t = 0, rel0 = 0, pos0 = 0, v0 = 0; bool feito = false; const Radio::Parte *parte0 = nullptr;
};
