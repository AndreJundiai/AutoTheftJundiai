#include "world/Salas.hpp"
#include "world/Obra.hpp"
#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace {
constexpr float ALT = 2.95f, PORTA_H = 2.15f;
constexpr Color BRANCO{246, 249, 248, 255}, FERRO{170, 178, 182, 255}, PRETO{26, 28, 32, 255};

/** Mestre de obras: planta em metros, uma folha só para tudo. */
struct Mestre {
  Planta &p; Moldura f; Obra o;
  Mestre(Planta &pl, float x, float y, float z) : p(pl), f{x, z, 1, 0, 0, 1}, o{pl.m, pl.cv, pl.ci, f, y} { p.m.mat = Mat::INTERIOR; }
  float X(float u) const { return f.ox + u; } float Z(float v) const { return f.oz + v; }
  /** Piso e teto de um cômodo. */
  void chao(float u0, float u1, float v0, float v1, Color piso, Color teto, float alt = ALT) {
    const float y = o.y0, cu = (u0 + u1) * 0.5f, cv = (v0 + v1) * 0.5f;
    const Vector3 a = f.p(u0, v0, y), b = f.p(u1, v0, y), c = f.p(u1, v1, y), d = f.p(u0, v1, y);
    p.m.quadOut(a, b, c, d, piso, f.p(cu, cv, y - 1.f), false); o.colTri(a, b, c); o.colTri(a, c, d);
    const Vector3 ta = f.p(u0, v0, y + alt), tb = f.p(u1, v0, y + alt), tc = f.p(u1, v1, y + alt), td = f.p(u0, v1, y + alt);
    p.m.quadOut(ta, tb, tc, td, teto, f.p(cu, cv, y + alt + 1.f), false); o.colTri(ta, tc, tb); o.colTri(ta, td, tc); // o teto segura a câmera
  }
  /** Ladrilhos: juntas escuras a cada `passo` metros. */
  void juntas(float u0, float u1, float v0, float v1, float passo, Color c) {
    for (float u = u0 + passo; u < u1 - 0.1f; u += passo) o.caixa(u, (v0 + v1) * 0.5f, 0.008f, (v1 - v0) * 0.5f, 0, 0.004f, c);
    for (float v = v0 + passo; v < v1 - 0.1f; v += passo) o.caixa((u0 + u1) * 0.5f, v, (u1 - u0) * 0.5f, 0.008f, 0, 0.004f, c);
  }
  void lampadas(float u0, float u1, float v0, float v1, float passo, float alt = ALT) {
    p.m.mat = Mat::LUZ_INTERIOR; const int nu = std::max(1, int((u1 - u0) / passo + 0.5f)), nv = std::max(1, int((v1 - v0) / passo + 0.5f));
    for (int i = 0; i < nu; ++i) for (int k = 0; k < nv; ++k) {
      const float u = u0 + (float(i) + 0.5f) * (u1 - u0) / float(nu), v = v0 + (float(k) + 0.5f) * (v1 - v0) / float(nv), y = o.y0 + alt - 0.02f;
      p.m.quadOut(f.p(u - 0.6f, v - 0.18f, y), f.p(u + 0.6f, v - 0.18f, y), f.p(u + 0.6f, v + 0.18f, y), f.p(u - 0.6f, v + 0.18f, y), Color{255, 250, 236, 255}, f.p(u, v, y + 1.f), false);
    }
    p.m.mat = Mat::INTERIOR;
  }
  /** Parede reta de (u0,v0) a (u1,v1), com vãos de porta (posição ao longo dela, em metros). `faixa` na altura do corrimão. */
  void parede(float u0, float v0, float u1, float v1, Color c, Color faixa, std::initializer_list<float> portas = {}, float alt = ALT, float larg = 1.2f) {
    const bool aoLongoU = std::fabs(u1 - u0) > std::fabs(v1 - v0); const float a0 = aoLongoU ? std::min(u0, u1) : std::min(v0, v1), a1 = aoLongoU ? std::max(u0, u1) : std::max(v0, v1);
    const auto bloco = [&](float a, float b, float ya, float yb, float e, Color k, bool col) { if (b - a < 0.02f) return; const float m = (a + b) * 0.5f, h = (b - a) * 0.5f; if (aoLongoU) o.caixa(m, v0, h, e, ya, yb, k, col); else o.caixa(u0, m, e, h, ya, yb, k, col); };
    float de = a0;
    const auto trecho = [&](float a, float b) { bloco(a, b, 0, alt, 0.07f, c, true); bloco(a, b, 0, 0.1f, 0.08f, escurecer(c, 0.6f), false); bloco(a, b, 0.95f, 1.1f, 0.078f, faixa, false); };
    for (const float d : portas) {
      const float p0 = a0 + d - larg * 0.5f, p1 = p0 + larg; trecho(de, p0); bloco(p0, p1, PORTA_H, alt, 0.07f, c, true);
      for (const float q : {p0, p1}) bloco(q - 0.03f, q + 0.03f, 0, PORTA_H, 0.09f, escurecer(faixa, 0.8f), false);
      de = p1;
    }
    trecho(de, a1);
  }
  /** Luz de lâmpada gravada na cor: cada lado um tom, pé da parede e piso dos cantos mais escuros (o shader do interior não tem direção de luz). */
  void luz(float alt = ALT) {
    MeshData &m = p.m;
    for (std::size_t i = 0; i < m.verts(); ++i) {
      if (m.inf[i * 2] != Mat::INTERIOR) continue;
      const float nx = std::fabs(m.nrm[i * 3]), ny = m.nrm[i * 3 + 1], h = std::clamp((m.pos[i * 3 + 1] - o.y0) / alt, 0.f, 1.f);
      const float k = ny > 0.5f ? 0.90f : ny < -0.5f ? 0.80f : (nx > 0.5f ? 0.80f : 0.94f) * (0.80f + 0.24f * std::sqrt(h));
      for (int c = 0; c < 3; ++c) m.col[i * 4 + std::size_t(c)] = (unsigned char)(std::min(255.f, float(m.col[i * 4 + std::size_t(c)]) * k));
    }
  }
  int no(float u, float v) { p.nos.push_back({X(u), Z(v)}); return int(p.nos.size()) - 1; }
  void liga(int a, int b) { p.arestas.push_back(std::uint16_t(a)); p.arestas.push_back(std::uint16_t(b)); }
  void posto(std::uint8_t papel, Planta::Pose pose, float u, float v, float du, float dv, int n, float y = 0) { p.postos.push_back({X(u), Z(v), o.y0 + y, f.yaw(du, dv), pose, papel, n}); }
  void acao(int id, float u, float v, float raio, const char *t) { p.acoes.push_back({X(u), Z(v), raio, id, t}); }
  void placa(float u, float v, float y, float du, float dv, float tam, Color c, const char *t) { p.placas.push_back({X(u), o.y0 + y, Z(v), f.yaw(du, dv), tam, c, t}); }
  void cadeira(float u, float v, float du, float dv, Color c) {
    o.caixa(u, v, 0.22f, 0.22f, 0.40f, 0.46f, c); o.caixa(u, v, 0.03f, 0.03f, 0, 0.40f, Color{90, 92, 96, 255});
    o.caixa(u - du * 0.21f, v - dv * 0.21f, dv != 0 ? 0.22f : 0.03f, dv != 0 ? 0.03f : 0.22f, 0.46f, 0.92f, c, true);
  }
  void vaso(float u, float v) { o.caixa(u, v, 0.18f, 0.18f, 0, 0.42f, Color{176, 110, 78, 255}, true); for (int k = 0; k < 5; ++k) o.caixa(u + 0.13f * std::cos(float(k) * 1.26f), v + 0.13f * std::sin(float(k) * 1.26f), 0.11f, 0.11f, 0.42f + 0.1f * float(k % 3), 0.85f + 0.12f * float(k % 2), Color{(unsigned char)(52 + k * 8), (unsigned char)(120 + k * 7), 60, 255}); }
  void janela(float u, float v, float lado, float meia) { // janela fosca na parede de trás dos quartos (luz de fora)
    o.caixa(u, v, 0.05f, meia + 0.06f, 0.95f, 2.2f, BRANCO); p.m.mat = Mat::LUZ_INTERIOR; o.faceU(u + lado * 0.056f, lado, v - meia, v - 0.03f, 1.0f, 2.15f, Color{198, 222, 236, 255}); o.faceU(u + lado * 0.056f, lado, v + 0.03f, v + meia, 1.0f, 2.15f, Color{198, 222, 236, 255}); p.m.mat = Mat::INTERIOR;
  }
};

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
  q.parede(-L, 0, L, 0, par, verde, {L}, ALT, 1.8f); q.parede(-L, V2, L, V2, par, verde); q.parede(-L, 0, -L, V2, par, verde); q.parede(L, 0, L, V2, par, verde, {13.f}, ALT, 2.0f);
  q.parede(-L, V1, L, V1, par, verde, {L}, ALT, 2.4f);
  q.parede(-C, V1, -C, V2, par, verde, {3.f, 9.f, 15.f}); q.parede(C, V1, C, V2, par, verde, {5.f, 14.f}, ALT, 1.6f);
  q.parede(-L, 14, -C, 14, par, verde); q.parede(-L, 20, -C, 20, par, verde); q.parede(C, 18, L, 18, par, verde);
  o.caixa(0, 0, 0.9f, 0.05f, 0, PORTA_H, Color{120, 176, 190, 255}, true); o.caixa(0, 0.06f, 0.015f, 0.02f, 0, PORTA_H, BRANCO); // porta de vidro (fechada: sai pelo botão)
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
  o.caixa(5.2f, V1 - 0.12f, 0.8f, 0.05f, 1.5f, 2.3f, PRETO); p.m.mat = Mat::LUZ_INTERIOR; o.faceV(V1 - 0.175f, 1, 4.45f, 5.95f, 1.55f, 2.25f, Color{34, 96, 120, 255}); p.m.mat = Mat::INTERIOR; q.placa(5.2f, V1 - 0.19f, 1.95f, 0, -1, 0.2f, WHITE, "SENHA 042"); q.placa(5.2f, V1 - 0.19f, 1.7f, 0, -1, 0.12f, WHITE, "guichê 1");
  q.placa(0, V1 - 0.09f, 2.5f, 0, -1, 0.24f, verde, "QUARTOS  ·  EMERGÊNCIA"); q.acao(AcaoSala::SAIR, 0, 0.9f, 1.4f, "[E] sair do hospital");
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
  p.entrada = {q.X(0), o.y0 + 0.1f, q.Z(1.6f)}; p.entradaYaw = q.f.yaw(0, 1);
}
}

void Plantas::montar(Planta::Tipo tipo, float x, float y, float z, Planta &p) {
  p = Planta{}; p.tipo = tipo; Mestre q(p, x, y, z);
  switch (tipo) {
  case Planta::HOSPITAL: hospital(q); break;
  default: break;
  }
  q.luz();
}
