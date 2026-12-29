#include "world/Mestre.hpp"
/**
 * CASAS: sete casas em cinco plantas, todas com sala, cozinha, quarto e banheiro. Móveis montados peça a peça; as cores vêm da tabela ESTILO.
 */
namespace {
struct Estilo { const char *nome; Color parede, faixa, piso, pisoFrio, sofa, movel, colcha, detalhe; };
constexpr Estilo ESTILO[7] = {
  {"Casa da Dona Alzira", {238, 222, 196, 255}, {150, 104, 66, 255}, {150, 98, 62, 255}, {206, 196, 182, 255}, {136, 62, 54, 255}, {104, 66, 42, 255}, {196, 120, 132, 255}, {212, 172, 80, 255}},   // antiga, madeira escura
  {"Casa do Seu Nivaldo", {214, 226, 220, 255}, {70, 120, 104, 255}, {176, 160, 138, 255}, {196, 210, 212, 255}, {58, 92, 112, 255}, {150, 112, 74, 255}, {76, 126, 150, 255}, {224, 132, 60, 255}},   // popular
  {"Apartamento da Bia", {232, 232, 236, 255}, {120, 96, 150, 255}, {196, 172, 142, 255}, {222, 224, 228, 255}, {142, 112, 164, 255}, {226, 222, 214, 255}, {214, 176, 206, 255}, {250, 196, 84, 255}},   // claro, aberto
  {"Casa à venda", {240, 238, 232, 255}, {86, 112, 86, 255}, {186, 146, 104, 255}, {214, 220, 220, 255}, {96, 122, 98, 255}, {198, 166, 124, 255}, {120, 156, 128, 255}, {200, 90, 60, 255}},           // a que o jogador pode comprar
  {"Casa da família Prado", {226, 232, 240, 255}, {62, 78, 108, 255}, {112, 84, 62, 255}, {232, 232, 230, 255}, {52, 56, 66, 255}, {68, 62, 60, 255}, {70, 88, 130, 255}, {196, 170, 112, 255}},          // grande, moderna
  {"Apartamento à venda", {236, 230, 222, 255}, {92, 40, 74, 255}, {124, 84, 58, 255}, {206, 208, 214, 255}, {44, 66, 84, 255}, {74, 52, 40, 255}, {112, 44, 82, 255}, {222, 178, 84, 255}},              // Centro, a segunda que o jogador pode comprar
  {"Casa anunciada", {242, 236, 224, 255}, {124, 92, 62, 255}, {168, 118, 78, 255}, {210, 206, 198, 255}, {88, 104, 120, 255}, {160, 120, 82, 255}, {150, 138, 116, 255}, {196, 120, 66, 255}},          // endereço de verdade, interior imaginário
};
constexpr Color COURO{40, 42, 48, 255}, INOX{188, 194, 198, 255}, LOUCA{248, 250, 250, 255};

/** Sofá virado para (0,dv) ou (du,0), `n` lugares. Quem senta fica no meio. */
void sofa(Mestre &q, float u, float v, float du, float dv, int n, Color c) {
  const float L = 0.36f * float(n) + 0.1f; const bool aU = dv != 0; const auto cx = [&](float a, float b, float ha, float hb, float y0, float y1, Color k, bool col) { aU ? q.o.caixa(u + a, v + b * dv, ha, hb, y0, y1, k, col) : q.o.caixa(u + b * du, v + a, hb, ha, y0, y1, k, col); };
  cx(0, 0, L, 0.42f, 0.08f, 0.40f, escurecer(c, 0.85f), true); for (int k = 0; k < n; ++k) cx(-L + (float(k) + 0.5f) * 2 * L / float(n), 0.05f, L / float(n) - 0.02f, 0.36f, 0.40f, 0.48f, c, false);
  cx(0, -0.36f, L, 0.10f, 0.40f, 0.92f, c, true); for (const float s : {-1.f, 1.f}) cx(s * (L + 0.08f), 0, 0.09f, 0.42f, 0.08f, 0.64f, escurecer(c, 0.9f), true);
}
/** Rack com TV na parede atrás de (u,v), virada para (du,dv). */
void tv(Mestre &q, float u, float v, float du, float dv, Color movel) {
  const bool aU = dv != 0; const auto cx = [&](float a, float b, float ha, float hb, float y0, float y1, Color k, bool col) { aU ? q.o.caixa(u + a, v + b * dv, ha, hb, y0, y1, k, col) : q.o.caixa(u + b * du, v + a, hb, ha, y0, y1, k, col); };
  cx(0, 0.22f, 0.9f, 0.2f, 0, 0.5f, movel, true); cx(0, 0.43f, 0.42f, 0.01f, 0.1f, 0.4f, escurecer(movel, 0.8f), false); cx(0, 0.12f, 0.66f, 0.03f, 0.62f, 1.40f, Color{18, 20, 24, 255}, false); cx(0, 0.14f, 0.12f, 0.08f, 0.5f, 0.64f, Color{18, 20, 24, 255}, false);
  const Vector3 te = q.f.p(aU ? u : u + 0.156f * du, aU ? v + 0.156f * dv : v, q.o.y0 + 1.01f); q.p.telas.push_back({te.x, te.y, te.z, q.f.yaw(du, dv), 1.24f, 0.70f});
  q.acao(AcaoSala::TV, aU ? u : u + 1.3f * du, aU ? v + 1.3f * dv : v, 1.35f, "[E] televisão");
}
void mesaJantar(Mestre &q, float u, float v, int lugares, Color movel, Color c) {
  const float L = lugares > 2 ? 0.75f : 0.42f; q.o.caixa(u, v, L, 0.42f, 0.72f, 0.77f, movel, true); for (const float a : {-1.f, 1.f}) for (const float b : {-1.f, 1.f}) q.o.caixa(u + a * (L - 0.07f), v + b * 0.35f, 0.03f, 0.03f, 0, 0.72f, movel);
  for (int k = 0; k < lugares; ++k) { const float s = k % 2 ? 1.f : -1.f, a = lugares > 2 ? (k < 2 ? -0.36f : 0.36f) : 0.f; q.cadeira(u + a, v + s * 0.68f, 0, -s, c); }
  q.o.caixa(u, v, 0.13f, 0.13f, 0.77f, 0.85f, Color{226, 232, 236, 255}); for (int k = 0; k < 3; ++k) q.o.caixa(u + 0.05f * float(k - 1), v + 0.04f * float(k % 2), 0.045f, 0.045f, 0.85f, 0.92f, k == 1 ? Color{214, 60, 44, 255} : Color{236, 176, 50, 255});
}
/** Bancada na parede u = up (sai no sentido `s`), de va a vb: armários, pia, fogão e, na ponta vb, a geladeira. */
void cozinhaU(Mestre &q, float up, float s, float va, float vb, const Estilo &e) {
  Obra &o = q.o; const float vg = vb - 0.4f, vf = vb - 0.85f, vm = (va + vf) * 0.5f, L = (vf - va) * 0.5f;
  o.caixa(up + s * 0.31f, vm, 0.30f, L, 0.08f, 0.86f, e.movel, true); o.caixa(up + s * 0.32f, vm, 0.32f, L + 0.01f, 0.86f, 0.91f, Color{84, 86, 92, 255}); for (float v = va + 0.25f; v < vf - 0.2f; v += 0.5f) o.caixa(up + s * 0.615f, v + 0.2f, 0.01f, 0.012f, 0.45f, 0.75f, INOX);
  o.caixa(up + s * 0.18f, vm, 0.17f, L, 1.45f, 2.15f, e.movel, true);
  o.caixa(up + s * 0.32f, va + L * 0.55f, 0.2f, 0.26f, 0.905f, 0.92f, INOX); o.caixa(up + s * 0.12f, va + L * 0.55f, 0.02f, 0.02f, 0.92f, 1.2f, INOX); o.caixa(up + s * 0.2f, va + L * 0.55f, 0.09f, 0.015f, 1.17f, 1.2f, INOX);
  const float vo = va + L * 1.5f; o.caixa(up + s * 0.33f, vo, 0.30f, 0.29f, 0.905f, 0.925f, COURO); for (const float a : {-0.13f, 0.13f}) for (const float b : {-0.13f, 0.13f}) o.caixa(up + s * (0.33f + a), vo + b, 0.06f, 0.06f, 0.925f, 0.94f, Color{70, 70, 74, 255}); o.caixa(up + s * 0.62f, vo, 0.012f, 0.24f, 0.25f, 0.7f, COURO);
  o.caixa(up + s * 0.46f, vo - 0.13f, 0.11f, 0.11f, 0.94f, 1.1f, Color{200, 70, 56, 255}); // panela
  o.caixa(up + s * 0.35f, vg, 0.34f, 0.36f, 0.03f, 1.82f, LOUCA, true); o.caixa(up + s * 0.70f, vg, 0.008f, 0.35f, 1.18f, 1.2f, INOX); for (const float y : {0.85f, 1.28f}) o.caixa(up + s * 0.72f, vg - 0.27f, 0.015f, 0.015f, y, y + 0.26f, INOX);
  q.acao(AcaoSala::GELADEIRA, up + s * 1.1f, vg, 1.15f, "[E] abrir a geladeira");
}
void camaCasal(Mestre &q, float up, float s, float v, const Estilo &e) { // cabeceira na parede u = up
  Obra &o = q.o; o.caixa(up + s * 1.02f, v, 1.0f, 0.74f, 0.1f, 0.34f, e.movel, true); o.caixa(up + s * 1.02f, v, 0.98f, 0.72f, 0.34f, 0.52f, LOUCA, true); o.caixa(up + s * 1.3f, v, 0.72f, 0.75f, 0.5f, 0.58f, e.colcha); o.caixa(up + s * 0.05f, v, 0.05f, 0.8f, 0, 1.15f, e.movel, true);
  for (const float a : {-0.36f, 0.36f}) o.caixa(up + s * 0.34f, v + a, 0.2f, 0.29f, 0.52f, 0.66f, a > 0 ? LOUCA : escurecer(e.colcha, 1.0f));
  for (const float a : {-1.f, 1.f}) { o.caixa(up + s * 0.24f, v + a * 1.02f, 0.2f, 0.2f, 0, 0.48f, e.movel, true); } o.caixa(up + s * 0.24f, v + 1.02f, 0.08f, 0.08f, 0.48f, 0.8f, Color{255, 232, 184, 255});
  q.acao(AcaoSala::CAMA, up + s * 1.9f, v, 1.5f, "[E] deitar na cama"); q.posto(Papel::JOGADOR, Planta::DEITADO, up + s * 0.05f, v - 0.34f, s, 0, -1, 0.54f);
}
void guardaRoupa(Mestre &q, float u, float v, float du, float dv, float larg, const Estilo &e) {
  const bool aU = dv != 0; q.o.caixa(u, v, aU ? larg * 0.5f : 0.28f, aU ? 0.28f : larg * 0.5f, 0, 2.15f, e.movel, true);
  for (int k = 0; k < 3; ++k) { const float a = -larg * 0.5f + (float(k) + 0.5f) * larg / 3.f; if (aU) q.o.caixa(u + a, v + dv * 0.285f, larg / 6.f - 0.015f, 0.01f, 0.08f, 2.08f, escurecer(e.movel, 1.08f > 1 ? 0.92f : 1.f)); else q.o.caixa(u + du * 0.285f, v + a, 0.01f, larg / 6.f - 0.015f, 0.08f, 2.08f, escurecer(e.movel, 0.92f)); }
}
/** Banheiro no retângulo: vaso, pia com espelho e box de vidro no fundo. */
void banheiro(Mestre &q, float u0, float u1, float v0, float v1, float ladoPorta) {
  Obra &o = q.o; const float up = ladoPorta > 0 ? u0 : u1, s = ladoPorta; const Color agua{168, 206, 214, 255};
  o.caixa(up + s * 0.35f, v0 + 0.55f, 0.24f, 0.18f, 0, 0.4f, LOUCA, true); o.caixa(up + s * 0.36f, v0 + 0.55f, 0.25f, 0.2f, 0.4f, 0.44f, LOUCA); o.caixa(up + s * 0.1f, v0 + 0.55f, 0.09f, 0.2f, 0.4f, 0.82f, LOUCA, true);
  o.caixa(up + s * 0.24f, v0 + 1.35f, 0.22f, 0.3f, 0.72f, 0.86f, LOUCA, true); o.caixa(up + s * 0.2f, v0 + 1.35f, 0.07f, 0.07f, 0, 0.72f, LOUCA); o.caixa(up + s * 0.09f, v0 + 1.35f, 0.02f, 0.02f, 0.86f, 1.0f, INOX); q.p.m.mat = Mat::LUZ_INTERIOR; o.faceU(up + s * 0.085f, s, v0 + 1.07f, v0 + 1.63f, 1.2f, 1.9f, Color{176, 196, 204, 255}); q.p.m.mat = Mat::INTERIOR;
  const float vb = v1 - 0.95f; o.caixa((u0 + u1) * 0.5f, (vb + v1) * 0.5f, (u1 - u0) * 0.5f - 0.08f, 0.46f, 0, 0.05f, agua); o.caixa(up + s * 0.55f, vb, 0.5f, 0.012f, 0.05f, 1.95f, agua, true); o.caixa(up + s * 0.55f, vb, 0.52f, 0.02f, 1.95f, 1.99f, INOX); o.caixa(up + s * 0.35f, v1 - 0.2f, 0.09f, 0.09f, 2.05f, 2.09f, INOX); o.caixa(up + s * 0.35f, v1 - 0.09f, 0.02f, 0.02f, 1.0f, 2.09f, INOX);
}
void quadro(Mestre &q, float u, float v, float du, float dv, Color a, Color b) { // paisagem na parede
  if (dv != 0) { q.o.caixa(u, v + dv * 0.03f, 0.5f, 0.025f, 1.35f, 2.0f, Color{84, 60, 42, 255}); q.o.faceV(v + dv * 0.058f, dv, u - 0.44f, u + 0.44f, 1.41f, 1.68f, a); q.o.faceV(v + dv * 0.058f, dv, u - 0.44f, u + 0.44f, 1.68f, 1.94f, b); }
  else { q.o.caixa(u + du * 0.03f, v, 0.025f, 0.5f, 1.35f, 2.0f, Color{84, 60, 42, 255}); q.o.faceU(u + du * 0.058f, du, v - 0.44f, v + 0.44f, 1.41f, 1.68f, a); q.o.faceU(u + du * 0.058f, du, v - 0.44f, v + 0.44f, 1.68f, 1.94f, b); }
}
void tapete(Mestre &q, float u, float v, float hu, float hv, Color c, Color d) { q.o.caixa(u, v, hu, hv, 0, 0.012f, c); q.o.caixa(u, v, hu - 0.12f, hv - 0.12f, 0.012f, 0.016f, d); }
void estante(Mestre &q, float u, float v, float larg, float dv, const Estilo &e) { // livros e enfeites, encostada na parede v
  q.o.caixa(u, v + dv * 0.15f, larg * 0.5f, 0.15f, 0, 1.95f, e.movel, true); int k = 0;
  for (const float y : {0.2f, 0.62f, 1.04f, 1.46f}) for (float a = -larg * 0.5f + 0.1f; a < larg * 0.5f - 0.1f; a += 0.085f, ++k) if (k % 7 != 5) q.o.caixa(u + a, v + dv * 0.302f, 0.035f, 0.012f, y, y + 0.2f + 0.02f * float(k % 5), Color{(unsigned char)(90 + k * 47 % 150), (unsigned char)(70 + k * 29 % 120), (unsigned char)(60 + k * 71 % 130), 255});
}
void portaDaRua(Mestre &q, float u, float L, float V) { q.p.vao = {0.55f, Mestre::PORTA_H, L, V, 2.8f, u}; q.p.entrada = q.f.p(u, 1.9f, q.o.y0 + 0.1f); q.p.entradaYaw = q.f.yaw(0, 1); } // a folha é da fachada (game/Ambientes)

/** 1: quatro cômodos em cruz (sala e cozinha na frente, quarto e banheiro atrás). */
void casa1(Mestre &q, const Estilo &e, float s) { // s = −1 espelha
  Obra &o = q.o; const float L = 4.6f, V = 9.f; const auto m = [&](float u) { return u * s; };
  q.chao(-L, L, 0, V, e.piso, LOUCA, 2.75f); o.caixa(m(2.6f), 2.3f, 2.0f, 2.28f, 0, 0.006f, e.pisoFrio); o.caixa(m(3.0f), 6.9f, 1.55f, 2.1f, 0, 0.006f, e.pisoFrio);
  q.parede(-L, 0, L, 0, e.parede, e.faixa, {L + m(-2.f)}, 2.75f, 1.1f); q.parede(-L, V, L, V, e.parede, e.faixa, {}, 2.75f); q.parede(-L, 0, -L, V, e.parede, e.faixa, {}, 2.75f); q.parede(L, 0, L, V, e.parede, e.faixa, {}, 2.75f);
  q.parede(m(0.6f), 0, m(0.6f), 4.6f, e.parede, e.faixa, {3.4f}, 2.75f, 1.6f); q.parede(-L, 4.6f, L, 4.6f, e.parede, e.faixa, {L + m(-0.4f), L + m(2.1f)}, 2.75f, 0.95f); q.parede(m(1.4f), 4.6f, m(1.4f), V, e.parede, e.faixa, {}, 2.75f);
  q.lampadas(std::min(m(-L), m(0.6f)), std::max(m(-L), m(0.6f)), 0, 4.6f, 5.f, 2.75f); q.lampadas(std::min(m(0.6f), m(L)), std::max(m(0.6f), m(L)), 0, 4.6f, 5.f, 2.75f); q.lampadas(std::min(m(-L), m(1.4f)), std::max(m(-L), m(1.4f)), 4.6f, V, 5.f, 2.75f); q.lampadas(std::min(m(1.4f), m(L)), std::max(m(1.4f), m(L)), 4.6f, V, 5.f, 2.75f);
  portaDaRua(q, m(-2.f), L, V);
  tv(q, m(-L + 0.07f), 2.6f, s, 0, e.movel); sofa(q, m(-1.0f), 2.6f, -s, 0, 3, e.sofa); q.sofa(m(-1.0f), 2.6f, -s, 0); tapete(q, m(-2.6f), 2.6f, 0.8f, 1.1f, e.colcha, escurecer(e.colcha, 0.85f)); q.vaso(m(-L + 0.4f), 0.5f); quadro(q, m(0.53f), 1.3f, -s, 0, Color{96, 136, 74, 255}, Color{150, 194, 220, 255});
  cozinhaU(q, m(L - 0.07f), -s, 0.3f, 3.9f, e); mesaJantar(q, m(2.2f), 1.7f, 2, e.movel, e.detalhe);
  camaCasal(q, m(-L + 0.07f), s, 7.0f, e); guardaRoupa(q, m(-0.2f), V - 0.36f, 0, -1, 1.7f, e); q.janela(m(-L + 0.03f), 5.3f, s, 0.4f);
  banheiro(q, std::min(m(1.47f), m(L - 0.07f)), std::max(m(1.47f), m(L - 0.07f)), 4.7f, V - 0.07f, -s);
  const int a = q.no(m(-2.f), 1.4f), b = q.no(m(-0.35f), 3.95f), c = q.no(m(1.6f), 3.6f), d = q.no(m(-0.4f), 5.4f); q.liga(a, b); q.liga(b, c); q.liga(b, d); q.posto(Papel::MORADOR, Planta::EM_PE, m(2.0f), 3.5f, s, 0, c); q.posto(Papel::VISITA, Planta::EM_PE, m(-0.4f), 5.6f, 0, 1, d); q.posto(Papel::VISITA, Planta::EM_PE, m(1.4f), 3.3f, s, 0, c); q.posto(Papel::TELEFONE, Planta::EM_PE, m(3.2f), 3.9f, -s, 0, c);
}
/** 2: apartamento aberto: sala e cozinha americana num salão só, quarto e banheiro de um lado. */
void casa2(Mestre &q, const Estilo &e) {
  Obra &o = q.o; const float L = 5.4f, V = 6.6f; q.chao(-L, L, 0, V, e.piso, LOUCA, 2.7f); o.caixa(-3.9f, 5.2f, 1.45f, 1.35f, 0, 0.006f, e.pisoFrio); o.caixa(3.6f, 5.3f, 1.75f, 1.25f, 0, 0.006f, e.pisoFrio);
  q.parede(-L, 0, L, 0, e.parede, e.faixa, {L + 0.4f}, 2.7f, 1.1f); q.parede(-L, V, L, V, e.parede, e.faixa, {}, 2.7f); q.parede(-L, 0, -L, V, e.parede, e.faixa, {}, 2.7f); q.parede(L, 0, L, V, e.parede, e.faixa, {}, 2.7f);
  q.parede(1.8f, 0, 1.8f, V, e.parede, e.faixa, {2.9f, 5.2f}, 2.7f, 0.95f); q.parede(1.8f, 4.0f, L, 4.0f, e.parede, e.faixa, {}, 2.7f);
  q.lampadas(-L, 1.8f, 0, V, 3.6f, 2.7f); q.lampadas(1.8f, L, 0, 4, 4.f, 2.7f); q.lampadas(1.8f, L, 4, V, 4.f, 2.7f); portaDaRua(q, 0.4f, L, V);
  tv(q, -2.4f, 0.07f, 0, 1, e.movel); sofa(q, -2.4f, 3.0f, 0, -1, 3, e.sofa); q.sofa(-2.4f, 3.0f, 0, -1); tapete(q, -2.4f, 1.7f, 1.2f, 0.7f, e.colcha, e.detalhe); q.vaso(-L + 0.4f, 0.5f); q.vaso(1.4f, 6.2f); q.janela(-L + 0.03f, 1.9f, 1, 1.0f); q.placa(-0.6f, V - 0.09f, 1.7f, 0, -1, 0.3f, e.faixa, "LAR");
  cozinhaU(q, -L + 0.07f, 1, 3.7f, V - 0.1f, e); o.caixa(-2.6f, 5.2f, 0.3f, 0.95f, 0, 1.05f, e.movel, true); o.caixa(-2.55f, 5.2f, 0.4f, 1.0f, 1.05f, 1.1f, Color{84, 86, 92, 255}); for (const float v : {4.7f, 5.6f}) { o.caixa(-1.85f, v, 0.17f, 0.17f, 0.7f, 0.75f, e.detalhe, true); o.caixa(-1.85f, v, 0.03f, 0.03f, 0, 0.7f, INOX); }
  camaCasal(q, L - 0.07f, -1, 1.7f, e); guardaRoupa(q, 3.0f, 3.65f, 0, -1, 1.5f, e); quadro(q, 3.4f, 0.07f, 0, 1, Color{226, 140, 90, 255}, Color{246, 206, 140, 255}); banheiro(q, 1.87f, L - 0.07f, 4.08f, V - 0.07f, -1);
  const int a = q.no(0.4f, 1.4f), b = q.no(0.6f, 3.6f), c = q.no(-1.2f, 4.0f), d = q.no(1.2f, 2.9f), g = q.no(2.6f, 2.9f); q.liga(a, b); q.liga(b, c); q.liga(b, d); q.liga(d, g); q.posto(Papel::MORADOR, Planta::EM_PE, -1.3f, 4.1f, -1, 0, c); q.posto(Papel::VISITA, Planta::EM_PE, 2.7f, 2.7f, 1, 0, g); q.posto(Papel::VISITA, Planta::EM_PE, 0.6f, 4.6f, 0, 1, b); q.posto(Papel::TELEFONE, Planta::EM_PE, 1.1f, 4.0f, -1, 0, b);
}
/** 3: corredor comprido: sala na frente, cômodos em fila de um lado e cozinha com copa no fundo. */
void casa3(Mestre &q, const Estilo &e, bool grande) {
  Obra &o = q.o; const float L = grande ? 5.2f : 4.0f, V = grande ? 14.f : 12.f, S = 4.4f, K = V - 4.2f, C = -L + 1.5f; // S fim da sala, K começo da cozinha, C parede do corredor
  q.chao(-L, L, 0, V, e.piso, LOUCA, 2.85f); o.caixa(0, (K + V) * 0.5f, L, (V - K) * 0.5f, 0, 0.006f, e.pisoFrio);
  q.parede(-L, 0, L, 0, e.parede, e.faixa, {L + 0.6f}, 2.85f, 1.1f); q.parede(-L, V, L, V, e.parede, e.faixa, {}, 2.85f); q.parede(-L, 0, -L, V, e.parede, e.faixa, {}, 2.85f); q.parede(L, 0, L, V, e.parede, e.faixa, {}, 2.85f);
  q.parede(C, S, L, S, e.parede, e.faixa, {}, 2.85f); q.parede(C, K, L, K, e.parede, e.faixa, {}, 2.85f); const float B = K - 2.0f; q.parede(C, B, L, B, e.parede, e.faixa, {}, 2.85f); q.parede(C, S, C, K, e.parede, e.faixa, {(B - S) * 0.5f, (B + K) * 0.5f - S}, 2.85f, 0.95f);
  o.caixa(L - 1.3f, (B + K) * 0.5f, 1.25f, 0.95f, 0, 0.007f, e.pisoFrio);
  q.lampadas(-L, L, 0, S, 4.4f, 2.85f); q.lampadas(-L, C, S, K, 3.2f, 2.85f); q.lampadas(C, L, S, B, 4.f, 2.85f); q.lampadas(C, L, B, K, 4.f, 2.85f); q.lampadas(-L, L, K, V, 4.4f, 2.85f); portaDaRua(q, 0.6f, L, V);
  tv(q, L - 0.07f, 2.3f, -1, 0, e.movel); sofa(q, 1.4f + (grande ? 0.6f : 0.f), 2.5f, 1, 0, 3, e.sofa); q.sofa(1.4f + (grande ? 0.6f : 0.f), 2.5f, 1, 0); if (grande) { sofa(q, 3.5f, 3.85f, 0, -1, 2, e.sofa); o.caixa(3.5f, 2.3f, 0.4f, 0.3f, 0.3f, 0.36f, e.movel, true); o.caixa(3.5f, 2.3f, 0.3f, 0.2f, 0, 0.3f, escurecer(e.movel, 0.7f)); }
  estante(q, -L + 1.1f, 0.07f, 1.6f, 1, e); q.vaso(-L + 0.4f, S - 0.6f); quadro(q, 1.6f, S - 0.07f, 0, -1, Color{70, 110, 80, 255}, Color{236, 190, 130, 255}); tapete(q, 2.6f, 2.4f, 0.8f, 1.0f, e.detalhe, e.colcha);
  camaCasal(q, L - 0.07f, -1, (S + B) * 0.5f, e); guardaRoupa(q, C + 1.6f, S + 0.36f, 0, 1, 1.6f, e); q.janela(L - 0.03f, B - 0.55f, -1, 0.35f);
  { // banheiro estreito: vaso e pia na parede do fundo dele, box no canto
    const float up = L - 0.07f, vm = (B + K) * 0.5f; o.caixa(up - 0.55f, vm, 0.5f, 0.9f, 0, 0.05f, Color{168, 206, 214, 255}); o.caixa(up - 1.08f, vm - 0.45f, 0.012f, 0.45f, 0.05f, 1.95f, Color{168, 206, 214, 255}, true); o.caixa(up - 0.3f, vm - 0.8f, 0.09f, 0.09f, 2.05f, 2.09f, INOX); o.caixa(up - 1.65f, K - 0.36f, 0.18f, 0.24f, 0, 0.42f, LOUCA, true); o.caixa(up - 1.65f, K - 0.16f, 0.2f, 0.09f, 0.4f, 0.82f, LOUCA, true);
    o.caixa(up - 1.75f, B + 0.27f, 0.3f, 0.2f, 0.72f, 0.86f, LOUCA, true); o.caixa(up - 1.75f, B + 0.2f, 0.07f, 0.07f, 0, 0.72f, LOUCA); q.p.m.mat = Mat::LUZ_INTERIOR; o.faceV(B + 0.085f, 1, up - 2.05f, up - 1.45f, 1.2f, 1.9f, Color{176, 196, 204, 255}); q.p.m.mat = Mat::INTERIOR; }
  cozinhaU(q, L - 0.07f, -1, K + 0.2f, V - 0.1f, e); mesaJantar(q, -0.6f, K + 2.2f, grande ? 4 : 2, e.movel, e.sofa); q.janela(-L + 0.03f, K + 2.2f, 1, 0.8f);
  const float cc = (-L + C) * 0.5f; const int a = q.no(0.6f, 1.3f), b = q.no(cc, S - 0.7f), c = q.no(cc, (S + B) * 0.5f), d = q.no(cc, K + 0.7f), g = q.no(1.3f, K + 0.9f); q.liga(a, b); q.liga(b, c); q.liga(c, d); q.liga(d, g);
  q.posto(Papel::MORADOR, Planta::EM_PE, 1.6f, K + 1.3f, 1, 0, g); q.posto(Papel::VISITA, Planta::EM_PE, cc, (S + B) * 0.5f, 1, 0, c); q.posto(Papel::VISITA, Planta::EM_PE, 1.8f, K + 2.4f, 1, 0, g); q.posto(Papel::TELEFONE, Planta::EM_PE, cc, K + 0.9f, 0, -1, d);
}
}

void Plantas::casa(Mestre &q, int i) {
  const Estilo &e = ESTILO[i]; q.p.nome = e.nome; q.p.classe = "Residência";
  switch (i) { case 0: case 6: casa1(q, e, 1); break; case 1: casa3(q, e, false); break; case 2: case 5: casa2(q, e); break; case 3: casa1(q, e, -1); break; default: casa3(q, e, true); break; }
}
