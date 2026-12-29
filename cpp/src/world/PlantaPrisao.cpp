#include "world/Mestre.hpp"
#include <array>
/**
 * PENITENCIÁRIA: portaria na entrada (balcão, bancos das visitas), grade, corredor e quatro celas de cada lado.
 *        v=22  ┌──────┬──┬──────┐
 *              │cela 4│  │cela 8│  ← a do jogador
 *              │  ..  │co│  ..  │
 *              │cela 1│rr│cela 5│
 *         v=6  ├──────┘▦▦└──────┤  ← grade
 *              │ balcão  visitas│
 *         v=0  └────── ▯ ───────┘
 */
namespace {
constexpr Color GRADE{58, 62, 68, 255}, CIMENTO{150, 150, 146, 255}, COLCHAO{96, 116, 140, 255};

/** Grade reta do chão até a altura da porta, com a parede por cima; segura o jogador e a câmera. */
void grade(Mestre &q, float u0, float v0, float u1, float v1) {
  Obra &o = q.o; const float du = u1 - u0, dv = v1 - v0, L = std::sqrt(du * du + dv * dv); const int n = std::max(2, int(L / 0.15f));
  for (int k = 0; k <= n; ++k) { const float s = float(k) / float(n); o.caixa(u0 + du * s, v0 + dv * s, 0.014f, 0.014f, 0, 2.3f, GRADE); }
  for (const float y : {0.06f, 1.05f, 2.26f}) o.caixa((u0 + u1) * 0.5f, (v0 + v1) * 0.5f, std::max(0.022f, std::fabs(du) * 0.5f), std::max(0.022f, std::fabs(dv) * 0.5f), y, y + 0.05f, GRADE);
  const Vector3 a = q.f.p(u0, v0, o.y0), b = q.f.p(u1, v1, o.y0), c{b.x, b.y + 2.3f, b.z}, d{a.x, a.y + 2.3f, a.z}; // a colisão é um painel só, dos dois lados
  o.colTri(a, b, c); o.colTri(a, c, d); o.colTri(a, c, b); o.colTri(a, d, c);
}

/** Uma cela: `s` = lado do corredor (-1 esquerda, 1 direita); a cama fica na parede do fundo dela. */
void cela(Mestre &q, float s, float v0, float C, float L, int numero, bool doJogador, Color par, Color faixa) {
  Obra &o = q.o; const float v1 = v0 + 4.f, vm = v0 + 2.f;
  grade(q, s * C, v0 + 0.07f, s * C, v1 - 0.07f); q.parede(s * C, v0, s * C, v1, par, faixa, {2.f}, Mestre::ALT, 3.86f); // só a verga por cima da grade
  o.caixa(s * (L - 1.05f), v0 + 0.62f, 0.95f, 0.45f, 0, 0.44f, CIMENTO, true); o.caixa(s * (L - 1.05f), v0 + 0.62f, 0.92f, 0.42f, 0.44f, 0.54f, COLCHAO); o.caixa(s * (L - 0.32f), v0 + 0.62f, 0.2f, 0.32f, 0.54f, 0.63f, Mestre::BRANCO);
  o.caixa(s * (L - 0.35f), v1 - 0.45f, 0.24f, 0.2f, 0, 0.42f, Mestre::BRANCO, true); o.caixa(s * (L - 0.95f), v1 - 0.5f, 0.05f, 0.45f, 0, 1.1f, CIMENTO, true); o.caixa(s * (L - 0.12f), v1 - 1.25f, 0.12f, 0.2f, 0.72f, 0.86f, Mestre::BRANCO, true); // vaso atrás da mureta e pia
  q.janela(s * (L - 0.03f), vm + 0.1f, -s, 0.45f); for (int k = 0; k < 5; ++k) o.caixa(s * (L - 0.11f), vm - 0.26f + 0.18f * float(k), 0.012f, 0.012f, 0.95f, 2.2f, GRADE);
  static const std::array<const char *, 8> NOME{"CELA 1", "CELA 2", "CELA 3", "CELA 4", "CELA 5", "CELA 6", "CELA 7", "CELA 8"}; q.placa(s * (C - 0.09f), vm, 2.55f, -s, 0, 0.2f, faixa, NOME[std::size_t(numero)]);
  if (doJogador) { q.posto(Papel::JOGADOR, Planta::EM_PE, s * (C + 1.7f), vm + 0.4f, -s, 0, -1); return; }
  switch (numero % 4) { // o que cada um faz na cela
  case 0: q.posto(Papel::PRESO, Planta::EM_PE, s * (C + 0.42f), vm, -s, 0, -1); q.posto(Papel::PRESO, Planta::DEITADO, s * (L - 0.1f), v0 + 0.62f, -s, 0, -1, 0.54f); break;
  case 1: q.posto(Papel::PRESO, Planta::SENTADO, s * (L - 1.2f), v0 + 0.72f, 0, 1, -1); q.posto(Papel::PRESO, Planta::EM_PE, s * (C + 1.6f), v1 - 0.9f, 0, -1, -1); break;
  case 2: q.posto(Papel::PRESO, Planta::EM_PE, s * (C + 0.45f), vm - 0.8f, -s, 0, -1); break;
  default: q.posto(Papel::PRESO, Planta::DEITADO, s * (L - 0.1f), v0 + 0.62f, -s, 0, -1, 0.54f); q.posto(Papel::PRESO, Planta::EM_PE, s * (C + 0.42f), vm + 0.7f, -s, 0, -1); break;
  }
}
}

void Plantas::prisao(Mestre &q) {
  Planta &p = q.p; Obra &o = q.o; const Color par{206, 206, 198, 255}, faixa{74, 92, 116, 255}, piso{142, 144, 142, 255}, teto{214, 214, 208, 255}, junta{116, 118, 118, 255};
  constexpr float L = 6.4f, C = 1.5f, V1 = 6.f, V2 = 22.f; // meia largura, meio corredor, fim da portaria, fundo
  p.nome = "Penitenciária"; p.classe = "Portaria e celas"; p.vao = {1.0f, Mestre::PORTA_H, L, V2, Mestre::ALT};
  q.chao(-L, L, 0, V2, piso, teto); q.juntas(-L, L, 0, V1, 1.f, junta); q.juntas(-C, C, V1, V2, 1.f, junta);
  q.parede(-L, 0, L, 0, par, faixa, {L}, Mestre::ALT, 2.0f); q.parede(-L, V2, L, V2, par, faixa); q.parede(-L, 0, -L, V2, par, faixa); q.parede(L, 0, L, V2, par, faixa);
  q.parede(-L, V1, L, V1, par, faixa, {L}, Mestre::ALT, 2.4f); grade(q, -1.2f, V1, 1.2f, V1);
  for (int k = 1; k < 4; ++k) for (const float s : {-1.f, 1.f}) q.parede(s * C, V1 + 4.f * float(k), s * L, V1 + 4.f * float(k), par, faixa);
  for (int k = 0; k < 8; ++k) cela(q, k < 4 ? -1.f : 1.f, V1 + 4.f * float(k % 4), C, L, k, k == 7, par, faixa);
  q.lampadas(-L, L, 0, V1, 3.4f); q.lampadas(-C, C, V1, V2, 4.f); for (int k = 0; k < 4; ++k) for (const float s : {-1.f, 1.f}) q.lampadas(std::min(s * C, s * L), std::max(s * C, s * L), V1 + 4.f * float(k), V1 + 4.f * float(k + 1), 5.f);
  // ---- caminhos ----
  const int nPorta = q.no(0, 1.2f), nRec = q.no(0, 4.6f), nC0 = q.no(0, 7.f), nC1 = q.no(0, 12.f), nC2 = q.no(0, 17.f), nC3 = q.no(0, 21.f);
  for (const auto &[a, b] : {std::pair{nPorta, nRec}, {nC0, nC1}, {nC1, nC2}, {nC2, nC3}}) q.liga(a, b);
  // ---- portaria ----
  o.caixa(-3.6f, 3.4f, 0.3f, 1.6f, 0, 1.05f, Mestre::BRANCO, true); o.caixa(-3.6f, 3.4f, 0.36f, 1.66f, 1.05f, 1.1f, faixa); o.caixa(-3.65f, 3.0f, 0.03f, 0.24f, 1.18f, 1.5f, GRADE); o.caixa(-3.65f, 3.0f, 0.05f, 0.05f, 1.1f, 1.2f, GRADE);
  o.caixa(-L + 0.3f, 3.4f, 0.22f, 1.4f, 0, 1.9f, Color{120, 128, 138, 255}, true); // armários dos objetos guardados
  for (int k = 0; k < 7; ++k) o.faceU(-L + 0.53f, 1, 2.05f + float(k) * 0.4f, 2.4f + float(k) * 0.4f, 0.95f, 1.8f, Color{98, 108, 120, 255});
  const int nBal = q.no(-2.4f, 3.4f); q.liga(nBal, nRec); q.posto(Papel::ATENDENTE, Planta::EM_PE, -4.4f, 3.0f, 1, 0, nBal); q.placa(-L + 0.1f, 3.4f, 2.4f, 1, 0, 0.3f, faixa, "PORTARIA"); q.placa(0, V1 - 0.09f, 2.55f, 0, -1, 0.24f, faixa, "CELAS");
  int k = 0; for (const float v : {1.6f, 2.4f, 3.2f, 4.0f, 4.8f}) { q.cadeira(L - 0.45f, v, -1, 0, faixa); if (k++ % 2 == 0) q.posto(Papel::ESPERA, Planta::SENTADO, L - 0.45f, v, -1, 0, -1); }
  q.placa(L - 0.1f, 3.2f, 2.4f, -1, 0, 0.24f, faixa, "VISITAS"); q.vaso(L - 0.5f, 0.6f);
  // ---- ronda no corredor ----
  for (const auto &[v, n] : {std::pair{7.4f, nC0}, {12.4f, nC1}, {17.2f, nC2}, {20.8f, nC3}}) q.posto(Papel::VISITA, Planta::EM_PE, 0.5f, v, n % 2 ? 1.f : -1.f, 0, n);
  q.posto(Papel::CARCEREIRO, Planta::EM_PE, -0.5f, 9.f, 0, 1, nC0); q.posto(Papel::CARCEREIRO, Planta::EM_PE, -0.5f, 19.f, 0, -1, nC2);
  p.entrada = q.f.p(0, 4.2f, o.y0 + 0.1f); p.entradaYaw = q.f.yaw(0, -1); // quem é solto sai de frente para a rua
}
