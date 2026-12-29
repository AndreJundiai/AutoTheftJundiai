#include "world/Mestre.hpp"
#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace {
constexpr float ALT = 2.95f, PORTA_H = 2.15f;
constexpr Color BRANCO{246, 249, 248, 255}, FERRO{170, 178, 182, 255}, PRETO{26, 28, 32, 255};

/** Leito completo (cabeceira na parede `up`, saindo no sentido `s`), com mesinha, soro e monitor. */
void leitoHospital(Mestre &q, float up, float s, float v, bool monitor) {
  Obra &o = q.o; const Color azul{150, 196, 206, 255};
  leito(o, up, s, v, azul, true);
  o.caixa(up + s * 0.28f, v + 0.85f, 0.22f, 0.22f, 0, 0.7f, Color{214, 206, 190, 255}, true); o.caixa(up + s * 0.28f, v + 0.85f, 0.05f, 0.05f, 0.7f, 0.86f, Color{130, 180, 220, 255});
  o.caixa(up + s * 0.4f, v - 0.7f, 0.015f, 0.015f, 0, 1.8f, FERRO); o.caixa(up + s * 0.4f, v - 0.7f, 0.07f, 0.03f, 1.5f, 1.78f, Color{224, 238, 244, 255});
  if (monitor) { o.caixa(up + s * 0.1f, v - 0.35f, 0.08f, 0.2f, 1.35f, 1.65f, PRETO); q.p.m.mat = Mat::LUZ_INTERIOR; o.faceU(up + s * 0.185f, s, v - 0.51f, v - 0.19f, 1.4f, 1.6f, Color{30, 120, 84, 255}); q.p.m.mat = Mat::INTERIOR; }
}

/**
 * HOSPITAL: recepção com sala de espera na entrada, corredor no meio, três quartos à esquerda, emergência e o quarto do jogador à direita.
 *        v=26  ┌────────┬──┬────────┐
 *              │quarto 3│  │quarto 4│  ← o jogador acorda aqui
 *              │quarto 2│co│────────│
 *              │quarto 1│rr│emergên.│→ porta das ambulâncias
 *         v=8  ├────────┘  └────────┤
 *              │ recepção    espera │
 *         v=0  └──────── ▯ ─────────┘
 */
void hospital(Mestre &q) {
  Planta &p = q.p; Obra &o = q.o; const Color par{226, 236, 234, 255}, verde{47, 143, 134, 255}, piso{190, 204, 206, 255}, teto{236, 240, 240, 255}, junta{160, 176, 178, 255};
  constexpr float L = 8.f, C = 1.5f, V1 = 8.f, V2 = 26.f; // meia-largura, meio corredor, fim da recepção, fundo
  p.nome = "Hospital"; p.classe = "Recepção, quartos e emergência";
  q.chao(-L, L, 0, V2, piso, teto); q.juntas(-L, L, 0, V1, 1.f, junta); q.juntas(-C, C, V1, V2, 1.f, junta);
  // cascas
  q.parede(-L, 0, L, 0, par, verde, {L}, ALT, 2.0f); q.parede(-L, V2, L, V2, par, verde); q.parede(-L, 0, -L, V2, par, verde); q.parede(L, 0, L, V2, par, verde, {13.f}, ALT, 2.0f);
  q.parede(-L, V1, L, V1, par, verde, {L}, ALT, 2.4f);
  q.parede(-C, V1, -C, V2, par, verde, {3.f, 9.f, 15.f}); q.parede(C, V1, C, V2, par, verde, {5.f, 14.f}, ALT, 1.6f);
  q.parede(-L, 14, -C, 14, par, verde); q.parede(-L, 20, -C, 20, par, verde); q.parede(C, 18, L, 18, par, verde);
  p.vao = {1.0f, PORTA_H, L, V2, ALT}; // a porta de vidro que corre é da fachada (game/PredioRua)
  o.caixa(L, 13, 0.05f, 1.0f, 0, PORTA_H, Color{196, 206, 208, 255}, true); o.caixa(L - 0.06f, 13, 0.01f, 1.0f, 1.2f, 1.45f, Color{200, 60, 50, 255});
  q.lampadas(-L, L, 0, V1, 3.4f); q.lampadas(-C, C, V1, V2, 3.6f); for (const float v : {8.f, 14.f, 20.f}) q.lampadas(-L, -C, v, v + 6, 4.f); q.lampadas(C, L, 8, 18, 4.f); q.lampadas(C, L, 18, 26, 4.f);
  // ---- caminhos ----
  const int nPorta = q.no(0, 1.2f), nRec = q.no(0, 5.2f), nC0 = q.no(0, 8.8f), nC1 = q.no(0, 11), nC2 = q.no(0, 13), nC3 = q.no(0, 17), nC4 = q.no(0, 22), nC5 = q.no(0, 24.6f);
  for (const auto &[a, b] : {std::pair{nPorta, nRec}, {nRec, nC0}, {nC0, nC1}, {nC1, nC2}, {nC2, nC3}, {nC3, nC4}, {nC4, nC5}}) q.liga(a, b);
  // ---- recepção ----
  o.caixa(-4.4f, 4.6f, 0.3f, 1.9f, 0, 1.05f, BRANCO, true); o.caixa(-4.4f, 4.6f, 0.36f, 1.96f, 1.05f, 1.1f, verde); o.caixa(-4.09f, 4.6f, 0.01f, 1.9f, 0.3f, 0.55f, verde);
  for (const float v : {3.7f, 5.5f}) { o.caixa(-4.45f, v, 0.03f, 0.24f, 1.18f, 1.5f, PRETO); o.caixa(-4.45f, v, 0.05f, 0.05f, 1.1f, 1.2f, PRETO); q.cadeira(-5.6f, v, 1, 0, Color{70, 76, 84, 255}); }
  o.caixa(-L + 0.3f, 4.6f, 0.22f, 1.9f, 0, 2.0f, Color{222, 226, 226, 255}, true); for (int k = 0; k < 9; ++k) o.faceU(-L + 0.53f, 1, 2.85f + float(k) * 0.4f, 3.18f + float(k) * 0.4f, 0.9f, 1.25f, k % 3 ? Color{232, 214, 150, 255} : Color{150, 190, 214, 255});
  const int nBal = q.no(-2.9f, 4.6f); q.liga(nBal, nRec); q.posto(Papel::ATENDENTE, Planta::EM_PE, -5.1f, 3.8f, 1, 0, nBal); q.posto(Papel::ATENDENTE, Planta::EM_PE, -5.1f, 5.4f, 1, 0, nBal); q.posto(Papel::ANDARILHO, Planta::EM_PE, -3.5f, 5.3f, -1, 0, nBal);
  q.placa(-L + 0.1f, 4.6f, 2.5f, 1, 0, 0.34f, verde, "RECEPÇÃO"); q.acao(AcaoSala::CONSULTA, -3.3f, 4.0f, 1.5f, "[E] falar com a recepção");
  int k = 0; // sala de espera: fileiras de costas uma para a outra e na parede
  for (const float v : {2.2f, 3.0f, 3.8f, 4.6f, 5.4f, 6.2f}) { q.cadeira(L - 0.45f, v, -1, 0, verde); if (k++ % 3 != 1) q.posto(Papel::ESPERA, Planta::SENTADO, L - 0.45f, v, -1, 0, -1); }
  for (const float u : {2.6f, 3.4f, 4.2f, 5.0f}) { q.cadeira(u, 3.9f, 0, 1, Color{88, 150, 168, 255}); q.cadeira(u, 3.3f, 0, -1, Color{88, 150, 168, 255}); if (k++ % 2) q.posto(Papel::ESPERA, Planta::SENTADO, u, 3.9f, 0, 1, -1); else q.posto(Papel::ESPERA, Planta::SENTADO, u, 3.3f, 0, -1, -1); }
  q.placa(L - 0.1f, 4.2f, 2.45f, -1, 0, 0.26f, verde, "SALA DE ESPERA"); q.vaso(L - 0.5f, 0.6f); q.vaso(-L + 0.5f, 0.6f); q.vaso(L - 0.5f, 7.4f);
  o.caixa(5.2f, V1 - 0.12f, 0.8f, 0.05f, 1.5f, 2.3f, PRETO); p.m.mat = Mat::LUZ_INTERIOR; o.faceV(V1 - 0.175f, -1, 4.45f, 5.95f, 1.55f, 2.25f, Color{34, 96, 120, 255}); p.m.mat = Mat::INTERIOR; q.placa(5.2f, V1 - 0.19f, 1.95f, 0, -1, 0.2f, WHITE, "SENHA 042"); q.placa(5.2f, V1 - 0.19f, 1.7f, 0, -1, 0.12f, WHITE, "guichê 1");
  q.placa(0, V1 - 0.09f, 2.5f, 0, -1, 0.24f, verde, "QUARTOS  ·  EMERGÊNCIA");
  // ---- quartos 1 a 3 ----
  static const char *const QUARTO[4] = {"QUARTO 1", "QUARTO 2", "QUARTO 3", "QUARTO 4"};
  for (int r = 0; r < 3; ++r) {
    const float v0 = 8.f + 6.f * float(r); const int dentro = q.no(-2.6f, v0 + 3.f); q.liga(dentro, r == 0 ? nC1 : r == 1 ? nC3 : nC5); if (r == 2) q.liga(dentro, nC4);
    q.placa(-C + 0.09f, v0 + 4.5f, 1.75f, 1, 0, 0.18f, verde, QUARTO[r]); q.janela(-L + 0.03f, v0 + 3.f, 1, 0.8f);
    for (const float v : {v0 + 1.25f, v0 + 4.6f}) {
      leitoHospital(q, -L + 0.08f, 1, v, false); q.posto(Papel::ACAMADO, Planta::DEITADO, -L + 0.08f, v, 1, 0, -1, 0.56f);
      q.posto(Papel::VISITA, Planta::EM_PE, -L + 2.5f, v, -1, 0, dentro);
    }
    q.cadeira(-3.4f, v0 + 0.6f, 0, 1, Color{88, 150, 168, 255}); if (r != 1) q.posto(Papel::ESPERA, Planta::SENTADO, -3.4f, v0 + 0.6f, 0, 1, -1); // acompanhante
  }
  // ---- emergência: três leitos com cortina, porta das ambulâncias ----
  q.placa(C - 0.09f, 10.8f, 1.85f, -1, 0, 0.22f, Color{200, 60, 50, 255}, "EMERGÊNCIA"); q.placa(L - 0.1f, 15.2f, 1.9f, -1, 0, 0.17f, Color{200, 60, 50, 255}, "AMBULÂNCIAS");
  const int nE = q.no(2.9f, 13), nE2 = q.no(5.2f, 13), nA = q.no(6.9f, 13); q.liga(nC2, nE); q.liga(nE, nE2); q.liga(nE2, nA);
  for (const float u : {2.9f, 4.9f, 6.9f}) { // cabeceira na parede da recepção
    o.caixa(u, 9.1f, 0.46f, 1.0f, 0.18f, 0.5f, Color{228, 230, 230, 255}, true); o.caixa(u, 9.35f, 0.48f, 0.74f, 0.5f, 0.56f, Color{150, 196, 206, 255}); o.caixa(u, 8.4f, 0.32f, 0.22f, 0.5f, 0.62f, BRANCO); o.caixa(u, 8.12f, 0.48f, 0.04f, 0.18f, 1.05f, FERRO);
    o.caixa(u - 0.62f, 8.5f, 0.015f, 0.015f, 0, 1.8f, FERRO); o.caixa(u - 0.62f, 8.5f, 0.03f, 0.07f, 1.5f, 1.78f, Color{224, 238, 244, 255});
    if (u < 6.f) for (int d = 0; d < 9; ++d) o.caixa(u + 1.0f + (d % 2 ? 0.02f : -0.02f), 8.25f + float(d) * 0.25f, 0.02f, 0.125f, 0.3f, 2.1f, d % 2 ? Color{150, 206, 200, 255} : Color{134, 190, 184, 255});
    if (u < 6.f) q.posto(Papel::ACAMADO, Planta::DEITADO, u, 8.08f, 0, 1, -1, 0.56f); else q.posto(Papel::LEITO_LIVRE, Planta::DEITADO, u, 8.08f, 0, 1, nA, 0.56f);
    q.posto(Papel::VISITA, Planta::EM_PE, u, 10.75f, 0, -1, u < 4.f ? nE : u < 6.f ? nE2 : nA);
  }
  o.caixa(3.4f, 17.6f, 1.3f, 0.28f, 0, 0.9f, BRANCO, true); o.caixa(3.4f, 17.6f, 1.34f, 0.32f, 0.9f, 0.95f, FERRO); for (int d = 0; d < 6; ++d) o.caixa(2.4f + float(d) * 0.4f, 17.6f, 0.07f, 0.07f, 0.95f, 1.1f + 0.05f * float(d % 3), d % 2 ? Color{224, 90, 80, 255} : Color{120, 176, 214, 255});
  o.caixa(6.6f, 16.6f, 0.35f, 0.9f, 0.5f, 0.6f, Color{200, 90, 50, 255}, true); for (const float a : {-0.3f, 0.3f}) for (const float b : {-0.8f, 0.8f}) o.caixa(6.6f + a, 16.6f + b, 0.02f, 0.02f, 0, 0.5f, FERRO); // maca de reserva
  q.posto(Papel::PORTA_EMERGENCIA, Planta::EM_PE, 7.4f, 13, -1, 0, nA); q.posto(Papel::VISITA, Planta::EM_PE, 3.6f, 16.9f, 0, 1, nE);
  // ---- quarto 4: o do jogador ----
  const int nJ = q.no(2.9f, 22); q.liga(nC4, nJ); q.placa(C - 0.09f, 20.6f, 1.75f, -1, 0, 0.18f, verde, QUARTO[3]); q.janela(L - 0.03f, 22, -1, 0.8f);
  leitoHospital(q, L - 0.08f, -1, 24.2f, true); leitoHospital(q, L - 0.08f, -1, 20.0f, true);
  q.posto(Papel::JOGADOR, Planta::DEITADO, L - 0.08f, 24.2f, -1, 0, nJ, 0.56f); q.posto(Papel::ACAMADO, Planta::DEITADO, L - 0.08f, 20.0f, -1, 0, -1, 0.56f); q.posto(Papel::VISITA, Planta::EM_PE, L - 2.5f, 24.0f, 1, 0, nJ);
  q.cadeira(2.4f, 25.4f, 0, -1, Color{88, 150, 168, 255}); q.vaso(2.1f, 18.6f);
  // corredor: quem anda (mancando, de muleta) e bancos
  for (const float v : {15.4f, 21.6f}) { o.caixa(-C + 0.35f, v, 0.2f, 0.7f, 0.4f, 0.46f, verde, true); o.caixa(-C + 0.35f, v, 0.03f, 0.6f, 0, 0.4f, FERRO); } q.posto(Papel::ESPERA, Planta::SENTADO, -C + 0.38f, 15.2f, 1, 0, -1);
  q.posto(Papel::ANDARILHO, Planta::EM_PE, 0.6f, 24.8f, 0, -1, nC5); q.posto(Papel::ANDARILHO, Planta::EM_PE, 0.8f, 9.6f, 0, 1, nC0); q.posto(Papel::ANDARILHO, Planta::EM_PE, 2.0f, 6.4f, 0, -1, nRec);
  for (const auto r : {Papel::MEDICO, Papel::MEDICO, Papel::ENFERMEIRA, Papel::ENFERMEIRA, Papel::ENFERMEIRA}) q.posto(std::uint8_t(r), Planta::EM_PE, 0, 11.f + 2.f * float(p.postos.size() % 5), 0, 1, nC2);
  p.entrada = q.f.p(0, 1.6f, o.y0 + 0.1f); p.entradaYaw = q.f.yaw(0, 1);
}
}

void Plantas::montar(Planta::Tipo tipo, const Moldura &f, float y, Planta &p, bool fechada) {
  p = Planta{}; p.tipo = tipo; Mestre q(p, f, y);
  switch (tipo) {
  case Planta::HOSPITAL: hospital(q); break;
  case Planta::CASA1: case Planta::CASA2: case Planta::CASA3: case Planta::CASA4: case Planta::CASA5: Plantas::casa(q, int(tipo) - Planta::CASA1); break;
  case Planta::CASA6: Plantas::casa(q, 5); break;
  case Planta::CASA7: Plantas::casa(q, 6); break;
  case Planta::IGREJA: Plantas::igreja(q); break;
  case Planta::TERMINAL: Plantas::terminal(q); break;
  case Planta::PRISAO: Plantas::prisao(q); break;
  default: break;
  }
  if (fechada && p.vao.largo > 0) { const auto &v = p.vao; q.o.caixa(v.u, 0, v.meia, 0.05f, 0, v.alto, Color{120, 176, 190, 255}, true); q.o.caixa(v.u, 0.06f, 0.015f, 0.02f, 0, v.alto, Mestre::BRANCO); q.acao(AcaoSala::SAIR, v.u, 0.9f, 1.4f, "[E] sair"); } // sem rua atrás do vão: porta fechada e botão
  q.luz(); Plantas::caminhos(p);
}

void Plantas::caminhos(Planta &p) {
  constexpr int M = Planta::MAX_NOS; constexpr std::uint8_t SEM = 255;
  const int n = std::min(int(p.nos.size()), M); std::vector<float> d(std::size_t(n * n), 1e9f); p.prox.assign(std::size_t(M * M), SEM);
  const auto D = [&](int a, int b) -> float & { return d[std::size_t(a * n + b)]; }; const auto P = [&](int a, int b) -> std::uint8_t & { return p.prox[std::size_t(a * M + b)]; };
  const auto passo = [&](int a, int b) { if (a >= n || b >= n) return; const auto &q = p.nos[std::size_t(a)], &r = p.nos[std::size_t(b)]; D(a, b) = std::hypot(q.x - r.x, q.y - r.y, q.z - r.z); P(a, b) = std::uint8_t(b); };
  for (int i = 0; i < n; ++i) { D(i, i) = 0; P(i, i) = std::uint8_t(i); }
  for (std::size_t k = 0; k + 1 < p.arestas.size(); k += 2) { passo(p.arestas[k], p.arestas[k + 1]); passo(p.arestas[k + 1], p.arestas[k]); }
  for (std::size_t k = 0; k + 1 < p.idas.size(); k += 2) passo(p.idas[k], p.idas[k + 1]);
  for (int k = 0; k < n; ++k) for (int i = 0; i < n; ++i) for (int j = 0; j < n; ++j) if (const float s = D(i, k) + D(k, j); s < D(i, j)) { D(i, j) = s; P(i, j) = P(i, k); }
}
