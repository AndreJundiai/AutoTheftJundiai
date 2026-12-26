#include "world/Mestre.hpp"
/**
 * IGREJA: recepção na entrada e auditório com palco, telão, luzes e banda. Sem logotipo: só a cruz e o nome (que vem de data/igreja.json).
 *        v=29  ┌──────────────────┐
 *              │ palco: banda e   │
 *        v=23  │ púlpito, telão   │
 *              │  altar (orar)    │
 *              │ ▤▤▤▤▤ │ ▤▤▤▤▤    │  ← cadeiras, corredor no meio
 *        v=7   ├──────  ▯  ───────┤
 *              │ recepção         │
 *        v=0   └──────  ▯  ───────┘
 */
void Plantas::igreja(Mestre &q) {
  Planta &p = q.p; Obra &o = q.o; const Color par{232, 226, 216, 255}, faixa{150, 112, 74, 255}, piso{196, 184, 168, 255}, escura{58, 60, 72, 255}, carpete{74, 78, 96, 255}, teto{84, 86, 98, 255}, madeira{158, 112, 70, 255}, preto{24, 25, 30, 255};
  constexpr float L = 9.f, V1 = 7.f, VP = 23.f, V2 = 29.f, ALTO = 5.6f, PALCO = 0.55f;
  p.nome = "Igreja"; p.classe = "Lugar de adoração. Respeite."; p.luz = 1;
  q.chao(-L, L, 0, V1, piso, Color{240, 236, 228, 255}); q.juntas(-L, L, 0, V1, 1.5f, Color{170, 158, 142, 255}); q.chao(-L, L, V1, V2, carpete, teto, ALTO);
  q.parede(-L, 0, L, 0, par, faixa, {L}, Mestre::ALT, 2.0f); q.parede(-L, 0, -L, V1, par, faixa); q.parede(L, 0, L, V1, par, faixa); q.parede(-L, V1, L, V1, par, faixa, {L}, ALTO, 2.6f);
  q.parede(-L, V1, -L, V2, Color{196, 188, 178, 255}, faixa, {}, ALTO); q.parede(L, V1, L, V2, Color{196, 188, 178, 255}, faixa, {}, ALTO); q.parede(-L, V2, L, V2, escura, escura, {}, ALTO);
  o.caixa(0, 0, 1.0f, 0.05f, 0, Mestre::PORTA_H, Color{140, 176, 186, 255}, true); o.caixa(0, 0.06f, 0.015f, 0.02f, 0, Mestre::PORTA_H, Mestre::BRANCO);
  q.lampadas(-L, L, 0, V1, 3.4f); q.lampadas(-L, L, V1, VP, 5.2f, ALTO);
  for (int k = 0; k < 5; ++k) for (const float s : {-1.f, 1.f}) o.caixa(s * (L - 0.12f), V1 + 1.8f + float(k) * 3.3f, 0.06f, 0.5f, 0.4f, 4.6f, madeira); // painéis de madeira
  // recepção: balcão de boas-vindas, café, caixa de ofertas
  o.caixa(-5.4f, 3.6f, 0.3f, 1.5f, 0, 1.05f, madeira, true); o.caixa(-5.4f, 3.6f, 0.36f, 1.56f, 1.05f, 1.1f, Mestre::BRANCO); q.placa(-L + 0.09f, 3.6f, 2.3f, 1, 0, 0.34f, faixa, "BEM-VINDO");
  o.caixa(6.8f, V1 - 0.5f, 1.4f, 0.32f, 0, 0.9f, madeira, true); for (int k = 0; k < 6; ++k) o.caixa(5.8f + float(k) * 0.3f, V1 - 0.55f, 0.045f, 0.045f, 0.9f, 1.0f, Mestre::BRANCO); o.caixa(7.8f, V1 - 0.5f, 0.13f, 0.13f, 0.9f, 1.25f, Color{170, 174, 180, 255}); q.placa(6.8f, V1 - 0.09f, 1.9f, 0, -1, 0.2f, faixa, "CAFÉ DA COMUNHÃO");
  o.caixa(3.2f, V1 - 0.4f, 0.26f, 0.2f, 0, 1.1f, madeira, true); o.caixa(3.2f, V1 - 0.4f, 0.1f, 0.015f, 1.1f, 1.105f, preto); q.placa(3.2f, V1 - 0.62f, 0.8f, 0, -1, 0.13f, Mestre::BRANCO, "OFERTAS"); q.acao(AcaoSala::OFERTAR, 3.2f, V1 - 1.2f, 1.1f, "[E] ofertar (se quiser)");
  q.placa(0, V1 - 0.09f, 2.6f, 0, -1, 0.26f, faixa, "Lugar de adoração. Respeite."); q.vaso(-L + 0.5f, 0.6f); q.vaso(L - 0.5f, 0.6f); q.vaso(-2.0f, V1 - 0.4f);
  for (const float v : {1.8f, 3.0f, 4.2f}) q.cadeira(L - 0.45f, v, -1, 0, madeira);
  q.acao(AcaoSala::SAIR, 0, 0.9f, 1.4f, "[E] sair da igreja");
  // caminhos: porta → recepção → corredor do meio, uma parada por fileira
  const int nP = q.no(0, 1.2f), nR = q.no(0, 4.6f), nB = q.no(-4.2f, 4.6f), nD = q.no(0, 7.9f); q.liga(nP, nR); q.liga(nR, nB); q.liga(nR, nD); int ant = nD;
  q.posto(Papel::PORTA_IGREJA, Planta::EM_PE, 0, 0.9f, 0, 1, nP);
  q.posto(Papel::RECEPCAO, Planta::EM_PE, -1.7f, 2.6f, 1, 0, nP); q.posto(Papel::RECEPCAO, Planta::EM_PE, 1.7f, 2.6f, -1, 0, nP); q.posto(Papel::RECEPCAO, Planta::EM_PE, -6.1f, 3.6f, 1, 0, nB); q.posto(Papel::RECEPCAO, Planta::EM_PE, 1.9f, 8.3f, -1, 0, nD);
  constexpr int FILAS = 6; constexpr float V0 = 9.9f, PASSO = 1.75f; const Color cad{92, 104, 140, 255};
  for (int r = FILAS - 1; r >= 0; --r) { // as da frente enchem primeiro
    const float v = V0 + PASSO * float(r); for (int c = 0; c < 6; ++c) for (const float s : {-1.f, 1.f}) { const float u = s * (1.7f + float(c) * 1.05f); q.cadeira(u, v, 0, 1, cad); }
  }
  int nos[FILAS]; for (int r = 0; r < FILAS; ++r) { nos[r] = q.no(0, V0 + PASSO * float(r) + 0.62f); q.liga(ant, nos[r]); ant = nos[r]; }
  // fiéis em pé de igual para igual entre as filas: alternados, para caber metade da igreja no celular fraco sem parecer vazia
  for (int volta = 0; volta < 2; ++volta) for (int r = FILAS - 1; r >= 0; --r) for (int c = 0; c < 6; ++c) for (const float s : {-1.f, 1.f}) if ((c + r + (s > 0)) % 2 == volta && !(r == 2 && c < 2)) q.posto(Papel::FIEL, Planta::SENTADO, s * (1.7f + float(c) * 1.05f), V0 + PASSO * float(r), 0, 1, nos[r]);
  for (const float s : {-1.f, 1.f}) q.sofa(s * 1.7f, V0 + PASSO * 2.f, 0, 1, "[E] sentar"); // guardados para o jogador
  // palco
  o.caixa(0, (VP + V2) * 0.5f, L - 0.1f, (V2 - VP) * 0.5f, 0, PALCO, Color{96, 74, 54, 255}, true); o.caixa(0, VP - 0.18f, 2.2f, 0.18f, 0, PALCO * 0.5f, Color{120, 94, 68, 255}, true); o.caixa(0, VP, L - 0.1f, 0.02f, PALCO - 0.05f, PALCO + 0.01f, faixa);
  p.telas.push_back({q.X(0), o.y0 + 3.55f, q.Z(V2 - 0.2f), q.f.yaw(0, -1), 5.4f, 3.04f}); o.caixa(0, V2 - 0.12f, 2.8f, 0.05f, 1.95f, 5.15f, preto);
  for (const float s : {-1.f, 1.f}) { // cruz de luz de cada lado, caixas de som e refletores
    p.m.mat = Mat::LUZ_INTERIOR; const float u = s * 5.2f; o.faceV(V2 - 0.1f, -1, u - 0.09f, u + 0.09f, 1.7f, 4.6f, Color{255, 232, 184, 255}); o.faceV(V2 - 0.1f, -1, u - 0.8f, u + 0.8f, 3.55f, 3.73f, Color{255, 232, 184, 255}); p.m.mat = Mat::INTERIOR;
    o.caixa(s * 7.9f, VP + 0.8f, 0.4f, 0.4f, PALCO, 2.6f, preto, true); for (const float y : {1.0f, 1.7f, 2.25f}) o.caixa(s * 7.9f, VP + 0.38f, 0.26f, 0.02f, y, y + 0.42f, Color{52, 54, 60, 255});
  }
  o.caixa(0, VP + 0.4f, L - 0.6f, 0.05f, 5.0f, 5.1f, preto); constexpr Color LUZ[4] = {{255, 196, 120, 255}, {150, 190, 255, 255}, {214, 160, 255, 255}, {255, 236, 200, 255}};
  for (int k = 0; k < 8; ++k) { const float u = -7.f + float(k) * 2.f; o.caixa(u, VP + 0.4f, 0.13f, 0.16f, 4.65f, 4.98f, preto); p.m.mat = Mat::LUZ_INTERIOR; o.faceV(VP + 0.23f, -1, u - 0.09f, u + 0.09f, 4.7f, 4.9f, LUZ[k % 4]); p.m.mat = Mat::INTERIOR; }
  // púlpito, microfones, bateria, teclado, caixas de guitarra
  const float Y = PALCO; const int nPal = q.no(3.4f, VP - 0.6f); q.liga(ant, nPal);
  o.caixa(0, VP + 1.0f, 0.34f, 0.22f, Y, Y + 1.05f, madeira, true); o.caixa(0, VP + 1.0f, 0.4f, 0.28f, Y + 1.05f, Y + 1.1f, escurecer(madeira, 0.8f)); o.faceV(VP + 0.77f, -1, -0.03f, 0.03f, Y + 0.35f, Y + 0.85f, Mestre::BRANCO); o.faceV(VP + 0.77f, -1, -0.15f, 0.15f, Y + 0.62f, Y + 0.68f, Mestre::BRANCO);
  for (const float u : {-2.4f, 2.4f, 1.1f, -1.1f}) if (std::fabs(u) > 2.f) { o.caixa(u, VP + 1.05f, 0.012f, 0.012f, Y, Y + 1.38f, preto); o.caixa(u, VP + 1.05f, 0.13f, 0.13f, Y, Y + 0.02f, preto); o.caixa(u, VP + 1.12f, 0.03f, 0.05f, Y + 1.36f, Y + 1.43f, preto); }
  const Color tambor{150, 52, 58, 255}, prata{206, 210, 216, 255}; const float du = -4.4f, dv = VP + 3.7f; // bateria
  o.caixa(du, dv - 0.5f, 0.3f, 0.2f, Y + 0.05f, Y + 0.62f, tambor, true); o.caixa(du, dv - 0.71f, 0.24f, 0.01f, Y + 0.12f, Y + 0.56f, Mestre::BRANCO); for (const float s : {-0.45f, 0.45f}) { o.caixa(du + s, dv - 0.2f, 0.17f, 0.17f, Y + 0.45f, Y + 0.72f, tambor); o.caixa(du + s, dv - 0.2f, 0.18f, 0.18f, Y + 0.72f, Y + 0.735f, Mestre::BRANCO); o.caixa(du + s * 1.7f, dv - 0.35f, 0.015f, 0.015f, Y, Y + 1.15f, prata); o.caixa(du + s * 1.7f, dv - 0.35f, 0.24f, 0.24f, Y + 1.15f, Y + 1.165f, Color{214, 180, 84, 255}); }
  o.caixa(du, dv + 0.4f, 0.17f, 0.17f, Y, Y + 0.47f, preto);
  o.caixa(4.4f, VP + 2.4f, 0.72f, 0.18f, Y + 0.86f, Y + 0.96f, preto, true); o.caixa(4.4f, VP + 2.44f, 0.66f, 0.1f, Y + 0.96f, Y + 0.975f, Mestre::BRANCO); for (const float s : {-0.5f, 0.5f}) o.caixa(4.4f + s, VP + 2.4f, 0.02f, 0.15f, Y, Y + 0.86f, preto);
  for (const float u : {-6.6f, 1.9f}) { o.caixa(u, V2 - 0.7f, 0.36f, 0.2f, Y, Y + 0.75f, Color{44, 42, 44, 255}, true); o.caixa(u, V2 - 0.91f, 0.3f, 0.01f, Y + 0.08f, Y + 0.55f, Color{96, 90, 82, 255}); }
  q.posto(Papel::CANTOR, Planta::EM_PE, -2.4f, VP + 1.35f, 0, -1, -1, Y); q.posto(Papel::CANTOR, Planta::EM_PE, 2.4f, VP + 1.35f, 0, -1, -1, Y); q.posto(Papel::VIOLAO, Planta::EM_PE, -0.9f, VP + 2.9f, 0, -1, -1, Y); q.posto(Papel::VIOLAO, Planta::EM_PE, -6.2f, VP + 2.3f, 0, -1, -1, Y);
  q.posto(Papel::TECLADO, Planta::EM_PE, 4.4f, VP + 2.95f, 0, -1, -1, Y); q.posto(Papel::BATERIA, Planta::SENTADO, du, dv + 0.4f, 0, -1, -1, Y); q.posto(Papel::PREGADOR, Planta::EM_PE, 0, VP + 1.55f, 0, -1, -1, Y);
  // altar: orar e louvar, sempre por escolha
  o.caixa(-3.6f, VP - 1.3f, 1.3f, 0.34f, 0, 0.14f, Color{120, 60, 66, 255}); q.posto(Papel::ALTAR, Planta::EM_PE, -3.6f, VP - 2.0f, 0, 1, -1); q.acao(AcaoSala::ORAR, -3.6f, VP - 1.9f, 1.3f, "[E] ajoelhar e orar"); q.acao(AcaoSala::LOUVAR, 3.4f, VP - 1.9f, 1.3f, "[E] levantar as mãos e louvar");
  p.entrada = {q.X(0), o.y0 + 0.1f, q.Z(1.7f)}; p.entradaYaw = q.f.yaw(0, 1);
}
