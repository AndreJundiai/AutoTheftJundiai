#include "world/Mestre.hpp"
/**
 * TERMINAL do aeroporto: saguão com check-in, lanchonete e loja; raio-X; sala de embarque com janelão e dois portões; esteira de bagagem.
 *        v=27  ┌─────────── janelão ───────────┐
 *              │ (desembarque) │ portões       │
 *              │  esteira de   │ cadeiras      │
 *              │  bagagem      │ sala embarque │
 *        v=14  │               ├──┐ raio-X ┌───┤
 *        v=10  ├── ▯ ──────────┴──┘        └───┤
 *              │ check-in     painel    loja   │
 *              │ filas              lanchonete │
 *        v=0   └────────────  ▯  ──────────────┘
 */
void Plantas::terminal(Mestre &q) {
  Planta &p = q.p; Obra &o = q.o; const Color par{226, 230, 233, 255}, faixa{44, 98, 150, 255}, piso{202, 206, 210, 255}, teto{240, 243, 245, 255}, balcao{44, 98, 150, 255}, metal{150, 156, 162, 255}, preto{28, 30, 34, 255}, madeira{170, 128, 84, 255}, amarelo{240, 190, 40, 255};
  constexpr float L = 14.f, V1 = 10.f, V2 = 14.f, V3 = 27.f, ALTO = 4.4f;
  p.nome = "Aeroporto"; p.classe = "Terminal de passageiros"; p.luz = 1;
  q.chao(-L, L, 0, V1, piso, teto, ALTO); q.chao(-L, L, V1, V3, piso, teto, ALTO); q.juntas(-L, L, 0, V1, 2.f, Color{176, 181, 186, 255}); q.juntas(-L, L, V1, V3, 2.f, Color{176, 181, 186, 255});
  q.parede(-L, 0, L, 0, par, faixa, {L}, ALTO, 3.f); q.parede(-L, 0, -L, V3, par, faixa, {}, ALTO); q.parede(L, 0, L, V3, par, faixa, {}, ALTO);
  q.parede(-L, V1, L, V1, par, faixa, {1.6f, L}, ALTO, 2.6f); q.parede(-3.f, V1, -3.f, V3, par, faixa, {}, ALTO); q.parede(5.f, V1, 5.f, V2, par, faixa, {}, ALTO); q.parede(5.f, V2, L, V2, par, faixa, {}, ALTO);
  q.lampadas(-L, L, 0, V1, 4.0f, ALTO); q.lampadas(-L, L, V1, V3, 4.4f, ALTO);
  o.caixa(0, 0, 1.4f, 0.05f, 0, Mestre::PORTA_H, Color{140, 176, 190, 255}, true); o.caixa(0, 0.06f, 0.015f, 0.02f, 0, Mestre::PORTA_H, Mestre::BRANCO);
  // janelão da sala de embarque: céu claro e a pista lá fora
  o.caixa(0, V3, L, 0.08f, 0, 0.5f, par, true); o.caixa(0, V3, L, 0.08f, 3.6f, ALTO, par, true); p.m.mat = Mat::LUZ_INTERIOR; o.faceV(V3 - 0.02f, -1, -L, L, 1.5f, 3.6f, Color{176, 212, 238, 255}); o.faceV(V3 - 0.03f, -1, -L, L, 0.95f, 1.5f, Color{128, 164, 112, 255}); o.faceV(V3 - 0.04f, -1, -L, L, 0.5f, 0.95f, Color{116, 120, 126, 255}); p.m.mat = Mat::INTERIOR;
  o.caixa(0, V3 + 0.1f, L, 0.05f, 0.4f, 3.7f, par, true); for (float u = -L + 1.4f; u < L; u += 2.8f) o.caixa(u, V3 - 0.06f, 0.05f, 0.06f, 0.5f, 3.6f, metal);
  // check-in: três balcões com balança, filas de fita
  for (int k = 0; k < 3; ++k) { const float u = -10.6f + float(k) * 3.0f; o.caixa(u, 8.2f, 0.95f, 0.32f, 0, 1.08f, balcao, true); o.caixa(u, 8.2f, 1.0f, 0.38f, 1.08f, 1.13f, Mestre::BRANCO); o.caixa(u - 0.4f, 8.25f, 0.2f, 0.03f, 1.13f, 1.5f, preto); o.caixa(u + 1.32f, 8.15f, 0.3f, 0.4f, 0, 0.32f, metal, true); o.caixa(u + 1.32f, 8.15f, 0.28f, 0.38f, 0.32f, 0.35f, preto);
    q.placa(u, V1 - 0.09f, 2.75f, 0, -1, 0.3f, faixa, k == 0 ? "CHECK-IN 1" : k == 1 ? "CHECK-IN 2" : "CHECK-IN 3"); for (const float s : {-0.75f, 0.75f}) { for (const float v : {3.4f, 4.9f, 6.4f}) o.caixa(u + s, v, 0.03f, 0.03f, 0, 0.95f, metal, true); o.caixa(u + s, 4.9f, 0.01f, 1.5f, 0.82f, 0.9f, faixa); } }
  // painel de voos em cima da passagem, loja e lanchonete
  const Vector3 te = q.f.p(0, V1 - 0.18f, o.y0 + 3.28f); p.telas.push_back({te.x, te.y, te.z, q.f.yaw(0, -1), 4.4f, 1.9f}); o.caixa(0, V1 - 0.12f, 2.28f, 0.05f, 2.25f, 4.3f, preto);
  o.caixa(8.6f, 8.0f, 1.7f, 0.32f, 0, 1.0f, madeira, true); o.caixa(8.6f, 8.0f, 1.76f, 0.38f, 1.0f, 1.05f, Mestre::BRANCO); q.placa(8.6f, V1 - 0.09f, 3.1f, 0, -1, 0.34f, Color{196, 84, 60, 255}, "LOJA DA TERRA DA UVA");
  constexpr Color PROD[6] = {{146, 62, 128, 255}, {232, 176, 60, 255}, {70, 140, 96, 255}, {206, 84, 70, 255}, {88, 128, 190, 255}, {238, 228, 206, 255}};
  for (int r = 0; r < 3; ++r) { o.caixa(8.6f, V1 - 0.25f, 2.3f, 0.16f, 0.85f + float(r) * 0.55f, 0.89f + float(r) * 0.55f, madeira); for (int k = 0; k < 13; ++k) o.caixa(6.5f + float(k) * 0.35f, V1 - 0.27f, 0.09f, 0.09f, 0.89f + float(r) * 0.55f, 1.1f + float(r) * 0.55f + 0.05f * float((k * 7 + r) % 3), PROD[(k * 5 + r * 3) % 6]); }
  o.caixa(12.4f, 3.4f, 0.34f, 2.1f, 0, 1.05f, Color{178, 64, 52, 255}, true); o.caixa(12.4f, 3.4f, 0.4f, 2.16f, 1.05f, 1.1f, Mestre::BRANCO); q.placa(L - 0.09f, 3.4f, 3.0f, -1, 0, 0.36f, Color{178, 64, 52, 255}, "LANCHONETE"); o.caixa(13.6f, 2.4f, 0.22f, 0.4f, 0.9f, 1.5f, metal); o.caixa(13.6f, 3.9f, 0.24f, 0.9f, 0, 0.9f, metal, true); o.caixa(12.4f, 4.6f, 0.26f, 0.5f, 1.1f, 1.45f, Color{190, 216, 226, 255});
  for (int k = 0; k < 3; ++k) { const float u = 6.6f + float(k % 2) * 2.9f, v = 1.9f + float(k) * 1.6f; o.caixa(u, v, 0.36f, 0.36f, 0.72f, 0.76f, Mestre::BRANCO, true); o.caixa(u, v, 0.04f, 0.04f, 0, 0.72f, metal); q.cadeira(u - 0.75f, v, 1, 0, Color{178, 64, 52, 255}); q.cadeira(u + 0.75f, v, -1, 0, Color{178, 64, 52, 255}); }
  // raio-X: esteira, túnel, pórtico
  o.caixa(2.4f, 12.f, 0.42f, 1.8f, 0, 0.78f, metal, true); o.caixa(2.4f, 12.f, 0.36f, 1.78f, 0.78f, 0.8f, preto); o.caixa(2.4f, 12.f, 0.55f, 0.75f, 0.8f, 1.5f, Color{206, 212, 216, 255}, true); o.caixa(2.4f, 11.24f, 0.36f, 0.01f, 0.82f, 1.3f, preto); o.caixa(2.4f, 12.76f, 0.36f, 0.01f, 0.82f, 1.3f, preto);
  for (const float s : {-0.62f, 0.62f}) o.caixa(0.6f + s, 12.f, 0.09f, 0.3f, 0, 2.2f, metal, true); o.caixa(0.6f, 12.f, 0.71f, 0.3f, 2.2f, 2.4f, metal, true); q.placa(0.6f, 11.68f, 2.3f, 0, -1, 0.15f, amarelo, "RAIO-X"); q.placa(5.f - 0.09f, 12.f, 1.9f, -1, 0, 0.17f, faixa, "Armas ficam guardadas no balcão"); o.caixa(-1.4f, 12.f, 0.9f, 0.05f, 0, 1.05f, metal, true);
  // sala de embarque
  for (int r = 0; r < 3; ++r) for (int k = 0; k < 6; ++k) q.cadeira(4.6f + float(k) * 0.72f + (k > 2 ? 0.7f : 0.f), 16.6f + float(r) * 2.3f, 0, 1, Color{62, 76, 100, 255});
  for (int k = 0; k < 2; ++k) { const float u = 1.0f + float(k) * 9.6f; o.caixa(u + 1.5f, V3 - 1.6f, 0.5f, 0.28f, 0, 1.08f, balcao, true); o.caixa(u, V3 - 0.13f, 0.75f, 0.04f, 0, Mestre::PORTA_H, Color{90, 108, 124, 255}); q.placa(u, V3 - 0.2f, 2.55f, 0, -1, 0.4f, amarelo, k ? "PORTÃO 2" : "PORTÃO 1"); }
  o.caixa(12.9f, 20.f, 0.32f, 1.3f, 0, 1.05f, madeira, true); q.placa(L - 0.09f, 20.f, 2.7f, -1, 0, 0.3f, Color{146, 62, 128, 255}, "CAFÉ E REVISTAS"); q.vaso(13.4f, 15.f); q.vaso(-2.4f, 26.3f); q.vaso(L - 0.5f, 0.6f); q.vaso(-L + 0.5f, 0.6f);
  // desembarque: esteira oval (as malas são de game/Aeroporto) e quem espera
  const float cu = -8.6f, cv = 18.f; o.caixa(cu, cv, 1.25f, 4.2f, 0, 0.42f, metal, true); o.caixa(cu, cv, 1.15f, 4.1f, 0.42f, 0.44f, preto); o.caixa(cu, cv, 0.38f, 3.3f, 0.44f, 0.95f, Color{208, 214, 218, 255}, true); q.placa(cu, V1 + 0.09f, 3.0f, 0, 1, 0.34f, faixa, "BAGAGEM"); q.placa(-3.f - 0.09f, 18.f, 2.6f, -1, 0, 0.3f, faixa, "DESEMBARQUE");
  o.caixa(-12.9f, 12.4f, 0.5f, 0.9f, 0, 1.0f, balcao, true); q.placa(-L + 0.09f, 12.4f, 2.2f, 1, 0, 0.2f, faixa, "TRABALHE AQUI");
  // caminhos
  const int nP = q.no(0, 1.4f), nS = q.no(0, 5.2f), nR0 = q.no(0.6f, 9.2f), nR1 = q.no(0.6f, 12.f), nE0 = q.no(0.6f, 14.6f), nC = q.no(-3.4f, 2.6f), nA = q.no(3.6f, 5.2f), nAl = q.no(10.9f, 5.8f), nLo = q.no(6.f, 6.7f);
  q.liga(nP, nS); q.liga(nS, nR0); q.liga(nR0, nR1); q.liga(nR1, nE0); q.liga(nP, nC); q.liga(nS, nC); q.liga(nS, nA); q.liga(nA, nLo); q.liga(nLo, nAl); q.liga(nLo, nR0);
  const int nB0 = q.no(-12.4f, 2.6f), nB1 = q.no(-12.4f, 9.2f), nB2 = q.no(-12.4f, 11.2f), nB3 = q.no(-11.4f, 13.2f), nB4 = q.no(-5.6f, 13.2f), nB5 = q.no(-5.6f, 23.2f), nB6 = q.no(-11.4f, 23.2f); q.liga(nC, nB0); q.liga(nB0, nB1); q.liga(nB1, nB2); q.liga(nB2, nB3); q.liga(nB3, nB4); q.liga(nB4, nB5); q.liga(nB5, nB6); q.liga(nB6, nB3);
  const int nE1 = q.no(0.9f, 24.2f), nE2 = q.no(10.9f, 24.2f), nE3 = q.no(11.2f, 15.3f), nE4 = q.no(2.6f, 15.3f); q.liga(nE0, nE1); q.liga(nE1, nE2); q.liga(nE2, nE3); q.liga(nE3, nE4); q.liga(nE4, nE0);
  const int nX = q.no(-1.9f, 7.45f); q.liga(nX, nR0); q.posto(Papel::NINGUEM, Planta::EM_PE, -1.9f, 7.45f, 1, 0, nX); // quem fez o check-in sai por aqui
  q.posto(Papel::DESEMBARQUE, Planta::EM_PE, -5.6f, 26.2f, 0, -1, nB5); o.caixa(-5.6f, V3 - 0.13f, 0.75f, 0.04f, 0, Mestre::PORTA_H, Color{90, 108, 124, 255});
  q.posto(Papel::PORTA_TERMINAL, Planta::EM_PE, 0, 1.0f, 0, 1, nP);
  for (int k = 0; k < 3; ++k) { const float u = -10.6f + float(k) * 3.0f; const int n = q.no(u, 2.6f); q.liga(n, nC); q.liga(n, nB0); q.posto(Papel::GUICHE, Planta::EM_PE, u, 9.1f, 0, -1, -1); for (int f = 0; f < 4; ++f) q.posto(Papel::FILA, Planta::EM_PE, u, 6.85f - float(f) * 1.05f, 0, 1, n); }
  q.posto(Papel::VIGIA, Planta::EM_PE, 1.5f, 13.3f, 0, -1, -1); q.posto(Papel::VIGIA, Planta::EM_PE, 3.6f, 12.f, -1, 0, -1); q.posto(Papel::VIGIA, Planta::EM_PE, -1.4f, 9.2f, 0, -1, -1);
  q.posto(Papel::LOJISTA, Planta::EM_PE, 8.6f, 9.1f, 0, -1, -1); q.posto(Papel::LOJISTA, Planta::EM_PE, 13.15f, 3.4f, -1, 0, -1); q.posto(Papel::LOJISTA, Planta::EM_PE, 13.5f, 20.f, -1, 0, -1); for (int k = 0; k < 2; ++k) q.posto(Papel::GUICHE, Planta::EM_PE, 2.5f + float(k) * 9.6f, V3 - 0.9f, 0, -1, -1);
  for (int r = 0; r < 3; ++r) { const float v = 16.6f + float(r) * 2.3f; const int n = q.no(3.6f, v + 0.75f), m = q.no(7.05f, v + 0.75f); q.liga(n, m); q.liga(n, nE4); if (r == 2) q.liga(n, nE1); for (int k = 0; k < 6; ++k) if (!(r == 1 && k == 5)) q.posto(Papel::EMBARQUE, Planta::SENTADO, 4.6f + float(k) * 0.72f + (k > 2 ? 0.7f : 0.f), v, 0, 1, k < 3 ? n : m); }
  q.sofa(4.6f + 5 * 0.72f + 0.7f, 16.6f + 2.3f, 0, 1, "[E] sentar");
  q.posto(Papel::PORTAO, Planta::EM_PE, 1.0f, V3 - 0.7f, 0, 1, nE1); q.posto(Papel::PORTAO, Planta::EM_PE, 10.6f, V3 - 0.7f, 0, 1, nE2);
  for (const float v : {15.2f, 17.f, 18.8f, 20.6f}) { q.posto(Papel::MALA, Planta::EM_PE, -6.9f, v, -1, 0, nB4); q.posto(Papel::MALA, Planta::EM_PE, -10.3f, v, 1, 0, nB3); }
  for (int k = 0; k < 3; ++k) { const float u = 6.6f + float(k % 2) * 2.9f, v = 1.9f + float(k) * 1.6f; q.posto(Papel::FREGUES, Planta::SENTADO, u - 0.75f, v, 1, 0, nA); q.posto(Papel::FREGUES, Planta::SENTADO, u + 0.75f, v, -1, 0, nAl); } q.posto(Papel::FREGUES, Planta::EM_PE, 11.5f, 4.2f, 1, 0, nAl); q.posto(Papel::FREGUES, Planta::EM_PE, 8.0f, 7.2f, 0, 1, nLo);
  for (const auto &t : {std::pair{-1.6f, 3.4f}, std::pair{2.0f, 7.6f}, std::pair{4.4f, 3.0f}}) q.posto(Papel::TRIPULANTE, Planta::EM_PE, t.first, t.second, 0, -1, nS); q.posto(Papel::TRIPULANTE, Planta::EM_PE, 8.f, 24.6f, 0, 1, nE1); q.posto(Papel::TRIPULANTE, Planta::EM_PE, -4.4f, 24.f, -1, 0, nB5);
  // ações
  q.acao(AcaoSala::SAIR, 0, 0.9f, 1.5f, "[E] sair do aeroporto"); q.acao(AcaoSala::CHECKIN, -7.6f, 7.1f, 1.3f, "[E] comprar passagem"); q.acao(AcaoSala::CHECKIN, -4.6f, 7.1f, 1.3f, "[E] comprar passagem"); q.acao(AcaoSala::CHECKIN, -10.6f, 7.1f, 1.3f, "[E] comprar passagem");
  q.acao(AcaoSala::RAIOX, 0.6f, 10.9f, 0.95f, "[E] passar pelo raio-X"); q.acao(AcaoSala::PORTAO, 1.0f, V3 - 1.4f, 1.7f, "[E] embarcar"); q.acao(AcaoSala::PORTAO, 10.6f, V3 - 1.4f, 1.7f, "[E] embarcar"); q.acao(AcaoSala::LANCHE, 11.5f, 3.f, 1.3f, "[E] pedir um lanche"); q.acao(AcaoSala::LANCHE, 12.1f, 20.f, 1.3f, "[E] pedir um café"); q.acao(AcaoSala::LOJA, 9.4f, 7.1f, 1.2f, "[E] ver a loja");
  q.acao(AcaoSala::EMPREGO, -11.9f, 12.4f, 1.3f, "[E] ver os trabalhos do aeroporto"); q.acao(AcaoSala::PEGAR, -8.6f, 13.2f, 1.3f, "[E] pegar uma mala"); q.acao(AcaoSala::PEGAR, -8.6f, 22.9f, 1.3f, "[E] pegar uma mala");
  p.entrada = q.f.p(0, 1.3f, o.y0 + 0.1f); p.entradaYaw = q.f.yaw(0, 1);
}
