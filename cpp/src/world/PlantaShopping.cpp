#include "world/PlantaShopping.hpp"
#include "world/Mestre.hpp"
#include <array>
/**
 * CADA ANDAR DO SHOPPING (60 × 30 m), montado com as lojas de data/shoppings.json, um em cima do outro. As vagas são fixas; o que cada loja tem dentro vem do tipo dela.
 *   v=30 ┌─────┬─────┬─────┬─────┬─────┬─────┐
 *        │  0  │  1  │  2  │  3  │  4  │  5  │   lojas do fundo (10 × 8 m)
 *   v=22 ├─────┴─────┴─────┴─────┴─────┴─────┤
 *        │ corredor  ┌─ vão central ─┐       │   ala velha à esquerda, ala nova (mais alta) à direita
 *        │ (praça)   │ escada│ponte  │       │   no Piso 2 a esquerda é a praça de alimentação; o vão é aberto de verdade
 *   v=7  ├───┬───┬───┤    saguão     ├───┬───┼
 *        │ 6 │ 7 │ 8 │  porta  elev. │ 9 │10 │11
 *   v=0  └───┴───┴───┴──── ▯ ────────┴───┴───┘
 */
char PlantaShopping::senha[24] = "";

namespace {
using namespace PlantaShopping; // L, SOBE, U0, U1, V…
constexpr float FRENTE = 7.f, CORR = 22.f, V3 = 30.f, VAO_U = 13.f, VAO_0 = 11.f, VAO_1 = 18.f, SAGUAO = 9.f, H_LOJA = 3.2f, ESC_V = 24.3f /* onde começa o vão da escada da garagem */;
constexpr Color METAL{158, 164, 170, 255}, PRETO{30, 32, 36, 255}, MADEIRA{172, 126, 82, 255}, CLARO{244, 246, 246, 255}, CEU{196, 222, 240, 255}, QUENTE{255, 244, 222, 255};
constexpr Color PROD[8] = {{146, 62, 128, 255}, {232, 176, 60, 255}, {70, 140, 96, 255}, {206, 84, 70, 255}, {88, 128, 190, 255}, {238, 228, 206, 255}, {52, 60, 74, 255}, {226, 128, 52, 255}};
Color mistura(Color a, Color b, float k) { return {(unsigned char)(float(a.r) + (float(b.r) - float(a.r)) * k), (unsigned char)(float(a.g) + (float(b.g) - float(a.g)) * k), (unsigned char)(float(a.b) + (float(b.b) - float(a.b)) * k), 255}; }

/** Onde ficam as mesas de sinuca: duas nas lojas largas, uma nas estreitas. */
std::vector<float> fundo2(float W) { return W > 4.f ? std::vector<float>{-2.4f, 2.4f} : std::vector<float>{0.f}; }

/** O andar sendo montado. */
struct Piso {
  Mestre &q; Obra &o; Planta &p; const DadosShopping::Andar &an; const bool baixo, ultimo, chique, comSala; const float garagem /* m até o piso da garagem; 0 = não há */; const int andar; const int centro; const bool ala /* ala nova */, comAla /* o prédio tem lugar para ela */; // baixo: tem a porta da rua; ultimo: tem o teto do vão
  Color par, chao, teto; float hVelha, hNova, hMeio;
  int fimGaleria = -1, corr[2][8]{}, nAlto = -1, escada = -1, meioAla = -1; // nós dos dois corredores: [0] frente, [1] fundo; o da boca da escada
  void quad(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color cor, Vector3 dentro, bool col = false) { p.m.quadOut(a, b, c, d, cor, dentro, false); if (col) { o.colTri(a, b, c); o.colTri(a, c, d); } }
  Vector3 P(float u, float y, float v) const { return q.f.p(u, v, o.y0 + y); }
  void piso(float u0, float u1, float v0, float v1, Color c, float y = 0, bool col = true) { if (u1 > u0 && v1 > v0) quad(P(u0, y, v0), P(u1, y, v0), P(u1, y, v1), P(u0, y, v1), c, P((u0 + u1) * 0.5f, y - 1, (v0 + v1) * 0.5f), col); }
  void forro(float u0, float u1, float v0, float v1, float y, Color c, bool col = true) { quad(P(u0, y, v0), P(u0, y, v1), P(u1, y, v1), P(u1, y, v0), c, P((u0 + u1) * 0.5f, y + 1, (v0 + v1) * 0.5f), col); }
  /** Parede que ninguém vê (vidro, corrimão): só colisão. */
  void barra(float u, float v, float hu, float hv, float ya, float yb) {
    const Vector3 a = P(u - hu, ya, v - hv), b = P(u + hu, ya, v - hv), c = P(u + hu, ya, v + hv), d = P(u - hu, ya, v + hv); const auto lado = [&](Vector3 m, Vector3 n) { Vector3 m1 = m, n1 = n; m1.y = n1.y = o.y0 + yb; o.colTri(m, n, n1); o.colTri(m, n1, m1); o.colTri(m, n1, n); o.colTri(m, m1, n1); };
    lado(a, b); lado(b, c); lado(c, d); lado(d, a);
  }
  void luzes(float u, float v, float hu, float hv, float y, Color c = QUENTE) { p.m.mat = Mat::LUZ_INTERIOR; quad(P(u - hu, y, v - hv), P(u + hu, y, v - hv), P(u + hu, y, v + hv), P(u - hu, y, v + hv), c, P(u, y + 1, v)); p.m.mat = Mat::INTERIOR; }
  void aceso(float u, float v, float hu, float hv, float ya, float yb, Color c) { p.m.mat = Mat::LUZ_INTERIOR; o.caixa(u, v, hu, hv, ya, yb, c); p.m.mat = Mat::INTERIOR; }
  /** Corrimão de vidro: postes, vidro claro embaixo e tubo em cima. */
  void corrimao(float u0, float v0, float u1, float v1, float y, bool col) {
    const float c = std::hypot(u1 - u0, v1 - v0); const int n = std::max(1, int(c / 1.6f)); const bool aoU = std::fabs(u1 - u0) > 0.1f;
    for (int i = 0; i <= n; ++i) { const float t = float(i) / float(n); o.caixa(u0 + (u1 - u0) * t, v0 + (v1 - v0) * t, 0.025f, 0.025f, y, y + 1.02f, METAL); }
    const float u = (u0 + u1) * 0.5f, v = (v0 + v1) * 0.5f, hu = aoU ? c * 0.5f : 0.03f, hv = aoU ? 0.03f : c * 0.5f; o.caixa(u, v, hu, hv, y + 1.02f, y + 1.08f, METAL); for (const float h : {0.18f, 0.46f, 0.74f}) o.caixa(u, v, aoU ? hu : 0.008f, aoU ? 0.008f : hv, y + h, y + h + 0.018f, Color{188, 216, 222, 255});
    if (col) barra(u, v, hu + 0.04f, hv + 0.04f, y, y + 1.12f);
  }
  void palma(float u, float v, float y = 0) { o.caixa(u, v, 0.34f, 0.34f, y, y + 0.5f, chique ? Color{236, 234, 228, 255} : Color{176, 110, 78, 255}, y == 0); for (int k = 0; k < 9; ++k) { const float a = float(k) * 0.7f, r = 0.16f + 0.05f * float(k % 3); o.caixa(u + r * std::cos(a), v + r * std::sin(a), 0.17f, 0.17f, y + 0.5f + 0.16f * float(k % 4), y + 0.95f + 0.2f * float(k % 5), Color{(unsigned char)(44 + k * 5), (unsigned char)(104 + (k % 4) * 14), (unsigned char)(52 + k * 3), 255}); } }
  void banco(float u, float v, float dv, int n) { // de costas para a planta: dois lugares do público e um do jogador
    o.caixa(u, v, 1.05f, 0.24f, 0.38f, 0.46f, MADEIRA, true); for (const float s : {-0.85f, 0.85f}) o.caixa(u + s, v, 0.05f, 0.2f, 0, 0.38f, PRETO); o.caixa(u, v - dv * 0.27f, 1.05f, 0.03f, 0.5f, 0.86f, MADEIRA, true);
    q.posto(Papel::BANCO, Planta::SENTADO, u - 0.62f, v, 0, dv, n); q.sofa(u + 0.5f, v, 0, dv, "[E] sentar no banco");
  }
  void lixeira(float u, float v) { o.caixa(u, v, 0.2f, 0.2f, 0, 0.82f, Color{70, 76, 84, 255}, true); o.caixa(u, v, 0.14f, 0.14f, 0.82f, 0.85f, PRETO); }
  void extintor(float u, float v, float s) { o.caixa(u, v + s * 0.1f, 0.075f, 0.075f, 0.75f, 1.2f, Color{196, 40, 34, 255}); o.caixa(u, v + s * 0.1f, 0.03f, 0.03f, 1.2f, 1.28f, PRETO); o.caixa(u, v + s * 0.02f, 0.14f, 0.01f, 1.4f, 1.68f, Color{196, 40, 34, 255}); }
  void casca(); void meio(); void saguao(); void corredores(); void eventos(); void praca(); void loja(const DadosShopping::Loja &l, int gente); void cinema(const DadosShopping::Loja &l, const std::array<DadosShopping::Centro::Cartaz, 3> &filmes); void escadaria(float cu); void boliche(const DadosShopping::Loja &j); void fliperama(const DadosShopping::Loja &j); void parque(); void escadaRolante(int lance); void saguaoDaAla(); void terraco(); void galeria(); void show(float u, float v); bool abre(const DadosShopping::Loja &l) const { return l.aberta && (l.tipo != DadosShopping::CINEMA || comSala) && (l.tipo != DadosShopping::ESCADA || garagem > 0) && (l.tipo != DadosShopping::GALERIA || comAla); }
  bool ligaDireita() const { return comAla && centro == 1 && !ala; } bool ligaEsquerda() const { return centro == 1 && ala; } float vao0() const { return andar == 1 ? U1 : LANCE[1][1]; } // até onde o vão da esquerda vai
  void recheio(const DadosShopping::Loja &l, float cu, float vf, float s, float W, float D);
};

/** Paredes de fora, pisos e forros, com o vão central aberto. */
void Piso::casca() {
  const float topo = std::max(hNova, hMeio); (void)topo;
  piso(-L, L, 0, VAO_0, chao); { float vao = 0; for (const auto &l : an.lojas) if (l.tipo == DadosShopping::ESCADA && abre(l)) vao = -25.f + 10.f * float(l.vaga); if (vao != 0) { piso(-L, L, VAO_1, ESC_V, chao); piso(-L, vao - 5.f, ESC_V, V3, chao); piso(vao + 5.f, L, ESC_V, V3, chao); } else piso(-L, L, VAO_1, V3, chao); } piso(-L, -VAO_U, VAO_0, VAO_1, chao); piso(VAO_U, L, VAO_0, VAO_1, chao); if (baixo) piso(-VAO_U, VAO_U, VAO_0, VAO_1, chao); else if (andar == 1) piso(U1, PONTE, VAO_0, VAO_1, chao); else piso(LANCE[1][1], VAO_U, VAO_0, VAO_1, chao);
  // desenho do piso: faixa escura ao longo dos corredores e placas claras (só onde se anda)
  const Color junta = escurecer(chao, 0.84f), faixa = chique ? Color{206, 188, 160, 255} : Color{198, 120, 74, 255};
  for (const float v : {FRENTE + 0.35f, CORR - 0.35f}) o.caixa(0, v, L, 0.12f, 0, 0.004f, faixa); for (float u = -L + 2.f; u < L; u += 2.f) { o.caixa(u, (FRENTE + VAO_0) * 0.5f, 0.01f, 2.f, 0, 0.003f, junta); o.caixa(u, (VAO_1 + CORR) * 0.5f, 0.01f, 2.f, 0, 0.003f, junta); }
  // forro: ala velha baixa, meio, ala nova alta
  forro(-L, -VAO_U, FRENTE, CORR, hVelha, teto); forro(VAO_U, L, FRENTE, CORR, hNova, teto); forro(-VAO_U, VAO_U, FRENTE, VAO_0, hMeio, teto); forro(-VAO_U, VAO_U, VAO_1, CORR, hMeio, teto); forro(-SAGUAO, SAGUAO, 0, FRENTE, hMeio, teto);
  o.caixa(-VAO_U, (FRENTE + CORR) * 0.5f, 0.12f, (CORR - FRENTE) * 0.5f, std::min(hVelha, hMeio), std::max(hVelha, hMeio) + 0.02f, par, true); o.caixa(VAO_U, (FRENTE + CORR) * 0.5f, 0.12f, (CORR - FRENTE) * 0.5f, std::min(hNova, hMeio), std::max(hNova, hMeio) + 0.02f, par, true);
  for (const float s : {-1.f, 1.f}) { const float h = s < 0 ? hVelha : hNova; if (s > 0 ? ligaDireita() : ligaEsquerda()) { const float a = LIGA_V0 - (ala ? ALA[1].v : 0.f), b = LIGA_V1 - (ala ? ALA[1].v : 0.f); if (a > FRENTE + 0.1f) q.parede(s * L, FRENTE, s * L, a, par, par, {}, h); if (b < CORR - 0.1f) q.parede(s * L, b, s * L, CORR, par, par, {}, h); o.caixa(s * L, (a + b) * 0.5f, 0.07f, (b - a) * 0.5f, 3.4f, h, par, true); aceso(s * (L - 0.1f), (a + b) * 0.5f, 0.03f, 1.9f, 3.5f, 3.95f, Color{46, 88, 62, 255}); q.placa(s * (L - 0.15f), (a + b) * 0.5f, 3.72f, -s, 0, 0.3f, Color{255, 236, 190, 255}, ala ? "CINEMA E BOLICHE" : "ALA NOVA"); }
    else q.parede(s * L, FRENTE, s * L, CORR, par, par, {}, h); }
  for (float u = -L + 3.f; u < -VAO_U; u += 4.f) for (const float v : {9.f, 14.5f, 20.f}) luzes(u, v, 0.6f, 0.6f, hVelha - 0.02f);
  for (float u = VAO_U + 3.f; u < L; u += 4.f) { luzes(u + 0.5f, 14.5f, 0.12f, 6.4f, hNova - 0.02f, CLARO); }
  for (float u = -10.5f; u < 11.f; u += 4.2f) for (const float v : {9.f, 20.f}) luzes(u, v, 0.5f, 0.5f, hMeio - 0.02f);
  for (const float u : {-5.f, 0.f, 5.f}) luzes(u, 3.6f, 0.5f, 1.2f, hMeio - 0.02f);
}

/** Uma escada rolante de ida e volta deste andar para o de cima (os degraus andam em game/CentroCompras). */
void Piso::escadaRolante(int lance) {
  const float E0 = LANCE[lance][0], E1 = LANCE[lance][1]; const Color vidro{170, 200, 208, 255};
  const auto lado = [&](float v, float h0, float h1, float e, Color c) { // tira inclinada, dos dois lados
    const auto pt = [&](float u, float y, float dv) { return P(u, y, v + dv); }; const float a = E0 - 0.7f, b = E1 + 0.7f;
    for (const float s : {-1.f, 1.f}) { quad(pt(E0, h0, s * e), pt(E1, SOBE + h0, s * e), pt(E1, SOBE + h1, s * e), pt(E0, h1, s * e), c, P((E0 + E1) * 0.5f, SOBE * 0.5f, v)); quad(pt(a, h0, s * e), pt(E0, h0, s * e), pt(E0, h1, s * e), pt(a, h1, s * e), c, P(E0, 0, v)); quad(pt(E1, SOBE + h0, s * e), pt(b, SOBE + h0, s * e), pt(b, SOBE + h1, s * e), pt(E1, SOBE + h1, s * e), c, P(E1, SOBE, v)); }
    quad(pt(E0, h1, -e), pt(E1, SOBE + h1, -e), pt(E1, SOBE + h1, e), pt(E0, h1, e), c, P((E0 + E1) * 0.5f, -5.f, v)); quad(pt(a, h1, -e), pt(E0, h1, -e), pt(E0, h1, e), pt(a, h1, e), c, P(E0, -5.f, v)); quad(pt(E1, SOBE + h1, -e), pt(b, SOBE + h1, -e), pt(b, SOBE + h1, e), pt(E1, SOBE + h1, e), c, P(E1, -5.f, v));
  };
  for (const float v : V) { for (const float s : {-1.f, 1.f}) { lado(v + s * (MEIA + 0.08f), -0.30f, 0.12f, 0.06f, METAL); lado(v + s * (MEIA + 0.08f), 0.12f, 0.80f, 0.015f, vidro); lado(v + s * (MEIA + 0.08f), 0.80f, 0.90f, 0.05f, PRETO); }
    const auto pt = [&](float u, float y, float dv) { return P(u, y, v + dv); }; quad(pt(E0, -0.3f, -MEIA), pt(E1, SOBE - 0.3f, -MEIA), pt(E1, SOBE - 0.3f, MEIA), pt(E0, -0.3f, MEIA), Color{206, 210, 214, 255}, P((E0 + E1) * 0.5f, SOBE + 4.f, v)); // por baixo
    o.caixa(E0 - 0.45f, v, 0.45f, MEIA, 0, 0.012f, METAL); o.caixa(E1 + 0.45f, v, 0.45f, MEIA, SOBE, SOBE + 0.012f, METAL); }
  // rampa em que se pisa (os degraus são desenho), paredes dos lados e o fundo fechado: ninguém passa por baixo
  const auto inclinada = [&](float v, float h0, float h1) { const Vector3 e[4] = {P(E0, h0, v), P(E1, SOBE + h0, v), P(E1, SOBE + h1, v), P(E0, h1, v)}; o.colTri(e[0], e[1], e[2]); o.colTri(e[0], e[2], e[3]); o.colTri(e[0], e[2], e[1]); o.colTri(e[0], e[3], e[2]); };
  for (const float v : V) { const float k = MEIA + 0.06f; const Vector3 e[4] = {P(E0, 0, v - k), P(E1, SOBE, v - k), P(E1, SOBE, v + k), P(E0, 0, v + k)}; o.colTri(e[0], e[2], e[1]); o.colTri(e[0], e[3], e[2]);
    for (const float s : {-1.f, 1.f}) { inclinada(v + s * k, 0, 1.05f); const float w = v + s * k; if (baixo) for (int g = 0; g < 2; ++g) { const Vector3 a = P(E0, 0, w), b_ = P(E1, 0, w), c = P(E1, SOBE, w); if (g) o.colTri(a, b_, c); else o.colTri(a, c, b_); } } }
  barra(E0 + 0.02f, 14.5f, 0.03f, 0.4f, 0, 1.1f);
  if (baixo) { barra(E1 - 0.05f, 14.5f, 0.05f, 1.62f, 0, SOBE - 0.2f); o.caixa(-4.6f, 14.5f, 2.0f, 1.3f, 0, 0.45f, MADEIRA); for (const float u : {-6.0f, -4.6f, -3.2f}) palma(u, 14.5f, 0.45f); }
}

/** O vão: escadas rolantes, ponte e um pedaço do outro andar, com gente. */
void Piso::meio() {
  if (!ultimo) escadaRolante(andar);
  if (!baixo) { // beiral do vão, corrimões e a ponte onde a escada chega
    const float y1 = -ESPESSURA, fim = vao0(); const bool ponte = andar == 1; for (const float v : {VAO_0, VAO_1}) { o.caixa(0, v + (v < 14.f ? -0.1f : 0.1f), VAO_U + 0.2f, 0.1f, y1, 0.f, par, true); corrimao(-VAO_U, v, fim, v, 0, true); if (ponte) corrimao(PONTE, v, VAO_U, v, 0, true); } for (const float u : {-VAO_U, VAO_U}) if (u < 0 || ponte) { o.caixa(u + (u < 0 ? -0.1f : 0.1f), 14.5f, 0.1f, 3.5f, y1, 0.f, par, true); corrimao(u, VAO_0, u, VAO_1, 0, true); }
    const auto comPassagem = [&](float u) { corrimao(u, VAO_0, u, V[0] - MEIA - 0.1f, 0, true); corrimao(u, V[1] + MEIA + 0.1f, u, VAO_1, 0, true); corrimao(u, V[0] + MEIA + 0.1f, u, V[1] - MEIA - 0.1f, 0, true); }; // com as duas faixas da escada livres
    o.caixa(fim + 0.06f, 14.5f, 0.06f, 3.5f, y1, 0, par, true); comPassagem(fim); if (ponte) { o.caixa(PONTE - 0.06f, 14.5f, 0.06f, 3.5f, y1, 0, par, true); forro(U1, PONTE, VAO_0, VAO_1, y1, teto); if (ultimo) corrimao(PONTE, VAO_0, PONTE, VAO_1, 0, true); else comPassagem(PONTE); } else forro(fim, VAO_U, VAO_0, VAO_1, y1, teto);
  }
  if (ultimo) { // claraboia
    const float t = hMeio + 1.6f; for (const float v : {VAO_0, VAO_1}) o.caixa(0, v + (v < 14.f ? -0.08f : 0.08f), VAO_U + 0.16f, 0.08f, hMeio, t, par, true); for (const float u : {-VAO_U, VAO_U}) o.caixa(u + (u < 0 ? -0.08f : 0.08f), 14.5f, 0.08f, 3.5f, hMeio, t, par, true); forro(-VAO_U, VAO_U, VAO_0, VAO_1, t, teto); for (int k = 0; k < 5; ++k) luzes(-10.f + 5.f * float(k), 14.5f, 1.9f, 2.8f, t - 0.03f, CEU);
  }
}

/** Saguão da frente: porta da rua (ou janela para a serra), elevador, banheiros, bebedouro, caixas eletrônicos e o mapa. */
void Piso::saguao() {
  if (ala) { saguaoDaAla(); return; }
  const float h = hMeio; q.parede(-SAGUAO, 0, -SAGUAO, FRENTE, par, par, {}, h); q.parede(SAGUAO, 0, SAGUAO, FRENTE, par, par, {}, h);
  if (baixo) {
    // vestíbulo: da fachada (v = -RECUO) ao saguão, sem parede no caminho
    const float hp = PORTA_ALTO; for (const float s : {-1.f, 1.f}) { o.caixa(s * (PORTA + SAGUAO) * 0.5f, 0, (SAGUAO - PORTA) * 0.5f, 0.07f, 0, h, par, true); o.caixa(s * (PORTA + 0.07f), -RECUO * 0.5f, 0.07f, RECUO * 0.5f, 0, hp, par, true); }
    o.caixa(0, 0, PORTA, 0.07f, hp, h, par, true); piso(-PORTA, PORTA, -RECUO, 0, chao); forro(-PORTA, PORTA, -RECUO, 0, hp, teto); luzes(0, -RECUO * 0.5f, 3.2f, 0.35f, hp - 0.02f); o.caixa(0, 1.2f, 2.2f, 1.0f, 0, 0.012f, Color{74, 72, 70, 255}); // tapete
    for (const float s : {-1.f, 1.f}) { const float a = s * (PORTA - FOLHA * 0.5f); for (const float k : {-1.f, 1.f}) o.caixa(a + k * (FOLHA * 0.5f - 0.03f), -RECUO + 0.12f, 0.03f, 0.03f, 0, hp, METAL); for (const float y : {0.04f, 1.0f, 2.5f, hp - 0.06f}) o.caixa(a, -RECUO + 0.12f, FOLHA * 0.5f, 0.025f, y, y + 0.05f, METAL); barra(a, -RECUO + 0.12f, FOLHA * 0.5f, 0.05f, 0, hp); } // folhas fixas; as do meio correm (game/CentroCompras)
    aceso(0, 0.1f, 2.9f, 0.03f, hp + 0.02f, h - 0.02f, chique ? CLARO : Color{255, 214, 96, 255}); q.placa(0, 0.15f, (hp + h) * 0.5f, 0, 1, 0.3f, chique ? Color{74, 60, 44, 255} : Color{122, 44, 20, 255}, an.letreiro.empty() ? an.nome.c_str() : an.letreiro.c_str());
  } else if (andar == 2 && PlantaShopping::temTerraco(andar + 1)) terraco();
  else { // painel aceso com a serra
    p.m.mat = Mat::LUZ_INTERIOR; o.faceV(0.02f, 1, -6.5f, 5.5f, 0.9f, 3.4f, Color{178, 212, 236, 255}); for (int k = 0; k < 24; ++k) { const float u = -6.5f + 0.5f * float(k), a = 1.5f + 0.42f * std::sin(float(k) * 0.42f) + 0.2f * std::sin(float(k) * 1.1f + 1.f); o.faceV(0.03f, 1, u, u + 0.5f, 0.9f, a, Color{72, 112, 92, 255}); o.faceV(0.04f, 1, u, u + 0.5f, 0.9f, a * 0.62f + 0.12f, Color{54, 92, 62, 255}); } p.m.mat = Mat::INTERIOR;
    q.parede(-SAGUAO, -0.05f, SAGUAO, -0.05f, par, par, {}, h); for (float u = -6.5f; u < 5.6f; u += 2.f) o.caixa(u, 0.06f, 0.04f, 0.04f, 0.9f, 3.4f, METAL); q.placa(-0.5f, 0.12f, 3.75f, 0, 1, 0.34f, Color{58, 78, 66, 255}, "Mural da Serra do Japi"); banco(-4.4f, 2.0f, 1, corr[0][3]); banco(1.4f, 2.0f, 1, corr[0][4]);
  }
  // elevador
  o.caixa(8.1f, 3.4f, 0.85f, 1.25f, 0, h, escurecer(par, 0.9f), true); o.caixa(7.24f, 3.4f, 0.03f, 0.8f, 0, 2.2f, METAL); o.caixa(7.2f, 3.4f, 0.015f, 0.008f, 0, 2.2f, PRETO); aceso(7.22f, 3.4f, 0.02f, 0.3f, 2.32f, 2.52f, Color{255, 190, 90, 255}); o.caixa(7.22f, 4.45f, 0.02f, 0.07f, 1.0f, 1.25f, METAL); q.placa(7.16f, 3.4f, 2.78f, -1, 0, 0.24f, Color{60, 66, 74, 255}, "ELEVADOR"); q.acao(AcaoSala::ELEVADOR, 6.3f, 3.4f, 1.25f, "[E] chamar o elevador");
  // banheiros e bebedouro na parede da esquerda
  for (int k = 0; k < 2; ++k) { const float v = 1.6f + 1.7f * float(k); o.caixa(-SAGUAO + 0.1f, v, 0.03f, 0.5f, 0, 2.1f, k ? Color{58, 98, 150, 255} : Color{164, 70, 104, 255}); o.caixa(-SAGUAO + 0.14f, v + 0.36f, 0.02f, 0.03f, 0.95f, 1.1f, METAL); q.placa(-SAGUAO + 0.15f, v, 1.75f, 1, 0, 0.13f, WHITE, k ? "MASCULINO" : "FEMININO"); } q.placa(-SAGUAO + 0.1f, 2.45f, 2.6f, 1, 0, 0.26f, Color{60, 66, 74, 255}, "BANHEIROS");
  o.caixa(-SAGUAO + 0.28f, 5.0f, 0.2f, 0.3f, 0.6f, 1.0f, METAL, true); o.caixa(-SAGUAO + 0.36f, 5.0f, 0.02f, 0.02f, 1.0f, 1.12f, PRETO); q.placa(-SAGUAO + 0.1f, 5.0f, 1.55f, 1, 0, 0.15f, Color{58, 98, 150, 255}, "BEBEDOURO"); q.acao(AcaoSala::BEBEDOURO, -SAGUAO + 1.0f, 5.0f, 0.9f, "[E] beber água");
  // mapa "você está aqui"
  o.caixa(-3.6f, 5.6f, 0.62f, 0.08f, 0, 2.05f, PRETO, true); aceso(-3.6f, 5.51f, 0.52f, 0.01f, 0.85f, 1.95f, Color{232, 238, 242, 255}); for (int k = 0; k < 6; ++k) { p.m.mat = Mat::LUZ_INTERIOR; o.faceV(5.49f, -1, -4.06f + 0.155f * float(k), -3.93f + 0.155f * float(k), 1.5f, 1.72f, PROD[std::size_t(k)]); o.faceV(5.49f, -1, -4.06f + 0.155f * float(k), -3.93f + 0.155f * float(k), 1.05f, 1.22f, PROD[std::size_t(k + 2)]); p.m.mat = Mat::INTERIOR; }
  q.placa(-3.6f, 5.48f, 1.82f, 0, -1, 0.1f, Color{180, 40, 36, 255}, "VOCÊ ESTÁ AQUI"); q.acao(AcaoSala::MAPA, -3.6f, 4.7f, 1.1f, "[E] ver o mapa do shopping");
  if (baixo) for (int k = 0; k < 2; ++k) { const float u = 3.4f + 0.95f * float(k); o.caixa(u, 6.1f, 0.36f, 0.3f, 0, 1.75f, k ? Color{34, 96, 150, 255} : Color{122, 60, 134, 255}, true); aceso(u, 5.79f, 0.24f, 0.01f, 1.1f, 1.45f, Color{190, 224, 236, 255}); q.placa(u, 5.78f, 1.6f, 0, -1, 0.1f, WHITE, "CAIXA 24 H"); } if (baixo) q.acao(AcaoSala::CAIXA, 3.9f, 5.0f, 1.0f, "[E] usar o caixa eletrônico");
  extintor(5.4f, baixo ? 0.05f : 0.f, 1); lixeira(-6.4f, 6.4f);
}

/** Quiosques, bancos e plantas dos corredores; no andar da comida, as mesas. */
void Piso::corredores() {
  constexpr float UF[8] = {-26.5f, -19.5f, -12.5f, -4.f, 4.f, 12.5f, 19.5f, 26.5f}, UB[8] = {-25.f, -15.f, -9.f, -5.f, 5.f, 9.f, 15.f, 25.f};
  for (int k = 0; k < 8; ++k) { corr[0][k] = q.no(UF[k], 9.1f); corr[1][k] = q.no(UB[k], 19.9f); if (k) { q.liga(corr[0][k - 1], corr[0][k]); q.liga(corr[1][k - 1], corr[1][k]); } }
  const int e0 = q.no(-13.7f, 12.f), e1 = q.no(-13.7f, 17.f), d0 = q.no(14.f, 12.f), d1 = q.no(14.f, 17.f), x0 = q.no(-29.f, 9.4f), x1 = q.no(-29.f, 19.6f); q.liga(corr[0][2], e0); q.liga(e0, e1); q.liga(e1, corr[1][1]); q.liga(corr[0][5], d0); q.liga(d0, d1); q.liga(d1, corr[1][6]); q.liga(x0, corr[0][0]); q.liga(x0, x1); q.liga(x1, corr[1][0]);
  if (andar == 2) { const int a = q.no(11.4f, 9.6f), b = q.no(11.4f, 14.5f), c = q.no(11.4f, 19.4f); q.liga(a, corr[0][5]); q.liga(a, b); q.liga(b, c); q.liga(c, corr[1][5]); nAlto = b; } else if (!baixo) { const int a = q.no(-0.2f, 9.6f), b = q.no(-0.2f, 14.5f), c = q.no(-0.2f, 19.4f); q.liga(a, corr[0][3]); q.liga(a, corr[0][4]); q.liga(a, b); q.liga(b, c); q.liga(c, corr[1][3]); q.liga(c, corr[1][4]); nAlto = b; }
  // entrada e saída do público: porta da rua e escada rolante
  if (ala) { meioAla = q.no(0, 4.6f); q.liga(meioAla, corr[0][3]); q.liga(meioAla, corr[0][4]); if (baixo) { const int e = q.no(U0 - 1.6f, 14.5f); q.liga(e, e0); q.liga(e, e1); escada = e; } else escada = nAlto; }
  else if (baixo) { const int n = q.no(0, 1.8f), m = q.no(0, 6.6f), r = q.no(0, 2.2f - RECUO), e = q.no(U0 - 1.6f, 14.5f); q.liga(r, n); q.liga(n, m); q.liga(m, corr[0][3]); q.liga(m, corr[0][4]); q.liga(e, e0); q.liga(e, e1); escada = e; for (const float u : {-0.9f, 0.9f}) q.posto(Papel::PORTA_LOJAS, Planta::EM_PE, u, 0.8f - RECUO, 0, 1, r); }
  else escada = nAlto;
  // vigia e limpeza passam por aqui
  for (const int k : {0, 3, 5, 7}) q.posto(Papel::GUARDA, Planta::EM_PE, UF[k], 10.f, 0, 1, corr[0][k]); for (const int k : {1, 4, 6}) q.posto(Papel::GUARDA, Planta::EM_PE, UB[k], 19.f, 0, -1, corr[1][k]);
  for (const int k : {1, 6}) q.posto(Papel::FAXINA, Planta::EM_PE, UF[k] + 1.6f, 10.2f, 1, 0, corr[0][k]); for (const int k : {0, 3, 7}) q.posto(Papel::FAXINA, Planta::EM_PE, UB[k] + 1.6f, 18.8f, -1, 0, corr[1][k]);
  const auto quiosque = [&](float u, float v, Color c, const char *t) { o.caixa(u, v, 1.2f, 0.8f, 0, 1.0f, c, true); o.caixa(u, v, 1.26f, 0.86f, 1.0f, 1.05f, CLARO); o.caixa(u, v, 0.8f, 0.4f, 0.9f, 1.06f, PRETO); for (const float a : {-1.1f, 1.1f}) for (const float b : {-0.7f, 0.7f}) o.caixa(u + a, v + b, 0.035f, 0.035f, 1.05f, 2.2f, METAL); aceso(u, v, 1.3f, 0.9f, 2.2f, 2.55f, mistura(c, QUENTE, 0.35f)); for (const float s : {-1.f, 1.f}) q.placa(u, v + s * 0.93f, 2.37f, 0, s, 0.22f, WHITE, t); for (int k = 0; k < 8; ++k) o.caixa(u - 0.98f + 0.28f * float(k), v - 0.62f, 0.07f, 0.05f, 1.05f, 1.2f + 0.05f * float(k % 3), PROD[std::size_t(k)]); };
  const auto ilha = [&](float u, int n0, int n1) { o.caixa(u, 14.5f, 1.2f, 0.7f, 0, 0.42f, chique ? Color{232, 228, 220, 255} : MADEIRA, true); palma(u - 0.6f, 14.5f, 0.3f); palma(u + 0.6f, 14.5f, 0.3f); banco(u, 13.35f, -1, n0); banco(u, 15.65f, 1, n1); };
  if (ala) { if (baixo) { quiosque(-18.2f, 14.5f, chique ? Color{120, 78, 96, 255} : Color{44, 110, 150, 255}, chique ? "SABONETE DE UVA" : "CONSERTA CELULAR"); quiosque(26.f, 14.5f, chique ? Color{70, 92, 66, 255} : Color{206, 120, 40, 255}, chique ? "CHÁ DA SERRA" : "CHURROS DA VILA"); ilha(-22.2f, x0, x1); ilha(18.5f, d0, d1); show(6.2f, 14.5f); palma(12.f, 12.2f); palma(12.f, 16.8f); } else { ilha(18.5f, d0, d1); ilha(24.8f, corr[0][7], corr[1][7]); }
    lixeira(L - 0.6f, 8.f); lixeira(14.2f, 10.2f); extintor(10.f, CORR - 0.1f, -1); return; }
  if (baixo) { quiosque(-18.2f, 14.5f, chique ? Color{54, 74, 92, 255} : Color{196, 84, 60, 255}, chique ? "CAPINHA DE GRIFE" : "CAPINHAS E CIA"); quiosque(-26.2f, 14.5f, chique ? Color{118, 92, 58, 255} : Color{58, 116, 84, 255}, chique ? "MASSAGEM RELÂMPAGO" : "CHAVEIRO DO JAPI"); ilha(-22.2f, x0, x1); quiosque(26.f, 14.5f, chique ? Color{150, 104, 112, 255} : Color{122, 60, 134, 255}, chique ? "MACARON DE UVA" : "ÓCULOS DA HORA"); }
  ilha(18.5f, d0, d1); if (!baixo) { ilha(24.8f, corr[0][7], corr[1][7]); }
  if (baixo) { if (chique) ilha(22.3f, corr[0][6], corr[1][6]); else parque(); { // época: quem atende na festa e a fila (game/Festas chama)
      using namespace PlantaShopping; for (int k = 0; k < 4; ++k) q.posto(Papel::FILA_FESTA, Planta::EM_PE, Festa::U - 1.1f - 0.85f * float(k), 10.7f - 0.06f * float(k % 2), 1, 0.1f, corr[0][4]); q.acao(AcaoSala::FESTA, Festa::U, 11.05f, 0.95f, ""); } palma(12.f, 12.2f); palma(12.f, 16.8f); if (chique) eventos(); else quiosque(6.2f, 14.5f, Color{226, 128, 52, 255}, "PIPOCA DOCE"); banco(6.2f, 12.6f, -1, corr[0][4]); banco(6.2f, 16.4f, 1, corr[1][4]); }
  lixeira(-L + 0.6f, 8.f); lixeira(L - 0.6f, ligaDireita() ? 8.f : 21.f); lixeira(14.2f, 10.2f); extintor(-14.5f, CORR - 0.1f, -1); extintor(10.f, CORR - 0.1f, -1);
}

/** Palco da ala nova: banda ao vivo e bancos para quem para e assiste. */
void Piso::show(float u, float v) {
  o.caixa(u, v, 2.6f, 1.3f, 0, 0.35f, Color{92, 62, 44, 255}, true); o.caixa(u, v, 2.66f, 1.36f, 0.14f, 0.19f, QUENTE); o.caixa(u + 0.9f, v + 0.2f, 0.28f, 0.28f, 0.35f, 0.85f, Color{150, 40, 44, 255}); o.caixa(u + 0.35f, v + 0.35f, 0.17f, 0.17f, 0.35f, 0.95f, Color{150, 40, 44, 255}); o.caixa(u + 1.4f, v + 0.35f, 0.24f, 0.24f, 1.2f, 1.22f, Color{226, 190, 90, 255}); // bateria
  for (const float s : {-1.f, 1.f}) { o.caixa(u + s * 2.25f, v + 0.9f, 0.24f, 0.22f, 0.35f, 1.55f, PRETO, true); o.caixa(u + s * 2.45f, v + 1.2f, 0.05f, 0.05f, 0.35f, 3.0f, METAL); } aceso(u, v + 1.2f, 2.45f, 0.03f, 2.5f, 3.0f, Color{96, 34, 70, 255}); for (const float s : {-1.f, 1.f}) q.placa(u, v + 1.2f + s * 0.06f, 2.74f, 0, s, 0.3f, Color{255, 226, 170, 255}, "MÚSICA AO VIVO");
  o.caixa(u - 1.0f, v - 0.55f, 0.02f, 0.02f, 0.35f, 1.7f, METAL); q.posto(Papel::ARTISTA, Planta::EM_PE, u - 1.0f, v - 0.25f, 0, -1, -1, 0.35f); q.posto(Papel::ARTISTA, Planta::EM_PE, u + 0.2f, v - 0.45f, 0, -1, -1, 0.35f);
  for (const float a : {-1.3f, 1.3f}) banco(u + a, 11.75f, 1, corr[0][4]); // virados para o palco
}
/** Entrada da ala nova: no JundiAQUI chega-se pela galeria; no Míni é um canto de descanso. */
void Piso::saguaoDaAla() {
  const float h = hMeio; for (const float s : {-1.f, 1.f}) q.parede(s * SAGUAO, 0, s * SAGUAO, FRENTE, par, par, {}, h);
  if (centro == 0) { for (const float s : {-1.f, 1.f}) o.caixa(s * 7.f, 0, 2.f, 0.07f, 0, h, par, true); o.caixa(0, 0, 5.f, 0.07f, H_LOJA, h, par, true); aceso(0, 0.1f, 2.6f, 0.03f, H_LOJA + 0.08f, h - 0.08f, CLARO); q.placa(0, 0.15f, (H_LOJA + h) * 0.5f, 0, 1, 0.28f, Color{74, 60, 44, 255}, "GALERIA  ·  SAÍDA PARA A RUA"); }
  else { q.parede(-SAGUAO, 0, SAGUAO, 0, par, par, {}, h); aceso(0, 0.1f, 5.4f, 0.03f, 1.0f, 3.1f, baixo ? Color{250, 204, 96, 255} : Color{178, 212, 236, 255}); q.placa(0, 0.16f, 2.3f, 0, 1, 0.5f, baixo ? Color{122, 44, 20, 255} : Color{40, 70, 96, 255}, baixo ? "ALA NOVA" : "DESCANSE UM POUCO"); q.placa(0, 0.16f, 1.6f, 0, 1, 0.22f, PRETO, baixo ? "MAIS LOJAS, MENOS DESCULPA" : "CONSUMIR É OPCIONAL. QUASE."); }
  for (const float s : {-1.f, 1.f}) { palma(s * 7.9f, 1.f); banco(s * 6.8f, 2.6f, 1, meioAla); banco(s * 6.8f, 5.9f, -1, meioAla); }
}
/** Terraço do último andar, por cima da porta da rua: a fachada tem o vão de verdade, então a vista é a da cidade. */
void Piso::terraco() {
  const float hp = PORTA_ALTO; for (const float s : {-1.f, 1.f}) { o.caixa(s * (PORTA + SAGUAO) * 0.5f, 0, (SAGUAO - PORTA) * 0.5f, 0.07f, 0, hMeio, par, true); o.caixa(s * (PORTA + 0.07f), -RECUO * 0.5f, 0.07f, RECUO * 0.5f, 0, hp, par, true); } o.caixa(0, 0, PORTA, 0.07f, hp, hMeio, par, true);
  piso(-PORTA, PORTA, -RECUO, 0, MADEIRA); forro(-PORTA, PORTA, -RECUO, 0, hp, teto); luzes(0, -RECUO * 0.5f, 3.2f, 0.2f, hp - 0.02f); corrimao(-PORTA, -RECUO + 0.2f, PORTA, -RECUO + 0.2f, 0, false); barra(0, -RECUO + 0.2f, PORTA, 0.05f, 0, hp); aceso(0, 0.1f, 2.4f, 0.03f, hp + 0.02f, hMeio - 0.02f, CLARO); q.placa(0, 0.15f, (hp + hMeio) * 0.5f, 0, 1, 0.3f, Color{74, 60, 44, 255}, "MIRANTE DO TERRAÇO");
  const int n = q.no(0, 1.6f); q.liga(n, corr[0][3]); q.liga(n, corr[0][4]);
  for (const float s : {-1.f, 1.f}) { const float u = s * 2.5f, v = -1.75f; o.caixa(u, v, 0.4f, 0.4f, 0.71f, 0.75f, CLARO, true); o.caixa(u, v, 0.05f, 0.05f, 0, 0.71f, METAL); q.cadeira(u - 0.8f, v, 1, 0, MADEIRA); q.cadeira(u + 0.8f, v, -1, 0, MADEIRA); q.posto(Papel::MESA, Planta::SENTADO, u - 0.8f, v, 1, 0, n); q.sofa(u + 0.8f, v, -1, 0, "[E] sentar e olhar a vista"); palma(s * 3.8f, -0.5f); }
  q.posto(Papel::BANCO, Planta::EM_PE, -0.5f, -2.9f, 0, -1, n); q.posto(Papel::BANCO, Planta::EM_PE, 0.6f, -2.9f, 0.2f, -1, n);
}
/** Galeria de arte: passagem larga da vaga 3 até a ala nova, com quadros dos dois lados e bancos. */
void Piso::galeria() {
  constexpr float A = PlantaShopping::GAL_U0, B = PlantaShopping::GAL_U1, FIM = PlantaShopping::GAL_V1, H = H_LOJA; piso(A, B, CORR, FIM, mistura(chao, MADEIRA, 0.18f)); forro(A, B, CORR, FIM, H, Color{240, 238, 232, 255}); for (const float u : {A + 0.02f, B - 0.02f}) q.parede(u, CORR, u, FIM, par, par, {}, H);
  const int n0 = q.no(5.f, 30.f), n1 = q.no(5.f, 43.f); q.liga(corr[1][4], n0); q.liga(n0, n1); fimGaleria = n1; for (float v = 24.f; v < FIM; v += 4.f) luzes(5.f, v, 2.2f, 0.12f, H - 0.02f);
  constexpr Color FUNDO[6] = {{178, 212, 236, 255}, {244, 196, 120, 255}, {40, 52, 84, 255}, {226, 218, 196, 255}, {150, 196, 168, 255}, {236, 170, 150, 255}};
  for (int k = 0; k < 12; ++k) { // seis de cada lado: cada quadro é um desenho de blocos
    const bool esq = k < 6; const float v = 26.5f + 5.f * float(k % 6), u = esq ? A + 0.1f : B - 0.1f, s = esq ? 1.f : -1.f; const unsigned r = hashU(unsigned(k * 7 + andar * 31 + 5)); const auto f = [&](float d, float a, float b, float y0, float y1, Color c) { o.faceU(u + s * (0.05f + d), s, v + a, v + b, y0, y1, c); };
    o.caixa(u, v, 0.04f, 1.25f, 0.95f, 2.45f, MADEIRA); p.m.mat = Mat::LUZ_INTERIOR; f(0, -1.15f, 1.15f, 1.05f, 2.35f, FUNDO[(r >> 3) % 6]); const Color c1 = PROD[r % 8], c2 = PROD[(r >> 5) % 8], c3 = PROD[(r >> 9) % 8];
    switch ((k + andar) % 4) {
    case 0: for (int i = 0; i < 9; ++i) f(0.004f, -1.15f + 0.2555f * float(i), -1.15f + 0.2555f * float(i + 1), 1.05f, 1.4f + 0.28f * std::fabs(std::sin(float(i) * 0.7f + float(r % 7))), Color{72, 112, 92, 255}); f(0.008f, -1.15f, 1.15f, 1.05f, 1.28f, Color{54, 92, 62, 255}); f(0.004f, 0.45f, 0.8f, 1.95f, 2.2f, Color{255, 226, 120, 255}); break; // serra e sol
    case 1: for (int i = 0; i < 5; ++i) f(0.004f, -1.0f + 0.42f * float(i), -0.68f + 0.42f * float(i), 1.05f, 1.45f + 0.16f * float((r >> i) % 5u), i % 2 ? c1 : c2); break; // prédios
    case 2: for (int i = 0; i < 10; ++i) f(0.004f, -0.2f + 0.13f * float(i % 4) - 0.05f * float(i / 4), -0.09f + 0.13f * float(i % 4) - 0.05f * float(i / 4), 1.85f - 0.16f * float(i / 4), 1.98f - 0.16f * float(i / 4), Color{112, 52, 108, 255}); f(0.004f, -0.05f, 0.3f, 2.0f, 2.12f, Color{84, 140, 70, 255}); break; // cacho de uva
    default: f(0.004f, -0.9f, 0.1f, 1.2f, 2.0f, c1); f(0.008f, -0.2f, 0.8f, 1.5f, 2.25f, c2); f(0.012f, -0.4f, 0.3f, 1.1f, 1.7f, c3); break; } // só cor
    p.m.mat = Mat::INTERIOR; o.caixa(u, v + 1.5f, 0.03f, 0.12f, 1.4f, 1.55f, CLARO); if (k % 3 == 0) q.acao(AcaoSala::QUADRO, u + s * 1.3f, v, 1.1f, "[E] olhar o quadro"); if (k % 2 == 0) q.posto(Papel::VITRINE, Planta::EM_PE, u + s * 1.5f, v + 0.5f, -s, 0, v < 36.f ? n0 : n1);
  }
  for (const float v : {34.f, 46.f}) { o.caixa(5.f, v, 0.3f, 1.2f, 0.36f, 0.44f, MADEIRA, true); for (const float a : {-0.9f, 0.9f}) o.caixa(5.f, v + a, 0.25f, 0.06f, 0, 0.36f, PRETO); }
}
/** Praça de eventos no meio do vão: palco baixo, piano e faixa. */
void Piso::eventos() {
  constexpr float u = 6.2f, v = 14.5f; o.caixa(u, v, 2.9f, 1.2f, 0, 0.3f, Color{176, 132, 84, 255}, true); o.caixa(u, v, 2.96f, 1.26f, 0.12f, 0.16f, QUENTE); // piano de cauda, banquinho e microfone
  o.caixa(u + 0.4f, v + 0.1f, 0.85f, 0.62f, 1.0f, 1.3f, PRETO, true); o.caixa(u + 0.9f, v + 0.35f, 0.5f, 0.3f, 1.3f, 1.34f, Color{46, 48, 54, 255}); o.caixa(u - 0.55f, v + 0.1f, 0.16f, 0.6f, 0.98f, 1.03f, CLARO); for (int k = 0; k < 8; ++k) o.caixa(u - 0.5f, v - 0.42f + 0.15f * float(k), 0.09f, 0.03f, 1.03f, 1.05f, PRETO); for (const float a : {-0.35f, 1.1f}) for (const float b : {-0.4f, 0.6f}) o.caixa(u + a, v + b, 0.05f, 0.05f, 0.3f, 1.0f, PRETO); o.caixa(u - 1.15f, v + 0.1f, 0.2f, 0.34f, 0.3f, 0.78f, PRETO); o.caixa(u - 2.3f, v - 0.7f, 0.02f, 0.02f, 0.3f, 1.65f, METAL); o.caixa(u - 2.3f, v - 0.7f, 0.05f, 0.05f, 1.62f, 1.74f, PRETO);
  for (const float a : {-2.7f, 2.7f}) o.caixa(u + a, v + 1.0f, 0.05f, 0.05f, 0.3f, 3.0f, METAL); aceso(u, v + 1.0f, 2.7f, 0.03f, 2.45f, 3.0f, Color{22, 74, 72, 255}); for (const float s : {-1.f, 1.f}) q.placa(u, v + 1.0f + s * 0.06f, 2.72f, 0, s, 0.32f, Color{255, 226, 170, 255}, "PRAÇA DE EVENTOS");
}
/** Boliche: três pistas atravessadas na loja, a do meio é a do jogador (os pinos dela são de game/Brincadeiras). */
void Piso::boliche(const DadosShopping::Loja &j) {
  using namespace PlantaShopping::Jogos; const Color tabua{206, 160, 104, 255}, junta{176, 130, 80, 255}, escuro{34, 40, 52, 255};
  const float u0 = LINHA, u1 = LINHA + PISTA, m = (u0 + u1) * 0.5f, h = PISTA * 0.5f; Obra::Anel pino[7]; for (int i = 0; i < 7; ++i) pino[i] = {PINO_R[i], PINO_Y[i], i == 4 ? Color{206, 44, 40, 255} : Color{246, 244, 238, 255}};
  for (int k = 0; k < 3; ++k) { const float v = PISTA_V[k]; o.caixa(m, v, h, MEIA_PISTA, 0, 0.03f, tabua); for (int i = 1; i < 8; ++i) o.caixa(m, v - MEIA_PISTA + 0.125f * float(i), h, 0.004f, 0.03f, 0.031f, junta); for (const float s : {-1.f, 1.f}) o.caixa(m, v + s * (MEIA_PISTA + CALHA * 0.5f), h, CALHA * 0.5f, 0, 0.008f, escuro);
    o.caixa(u0 - 0.03f, v, 0.03f, MEIA_PISTA + CALHA, 0, 0.034f, Color{196, 40, 40, 255}); for (int i = 0; i < 5; ++i) o.caixa(u0 + 1.7f + 0.16f * float(i < 3 ? i : 4 - i), v - 0.3f + 0.15f * float(i), 0.09f, 0.018f, 0.03f, 0.032f, Color{60, 70, 90, 255}); // linha e setas de mira
    o.caixa(u0 - 1.0f, v + 0.62f, 0.3f, 0.09f, 0, 0.62f, escuro, true); for (int i = 0; i < 3; ++i) o.esfera(u0 - 1.2f + 0.21f * float(i), v + 0.62f, 0.71f, 0.1f, PROD[std::size_t((k * 3 + i) % 8)], 8); // bolas
    if (k != 1) for (int i = 0, r = 0; r < 4; ++r) for (int c = 0; c <= r; ++c, ++i) { Obra q2{p.m, p.cv, p.ci, q.f, o.y0 + 0.03f}; q2.torno(u0 + PINO1 + FILA_PINO * float(r), v + ENTRE_PINOS * (float(c) - float(r) * 0.5f), pino, 7, 7); } }
  o.caixa(29.72f, 27.25f, 0.06f, 2.3f, 0, 3.1f, escuro); aceso(u1 - 0.35f, 27.25f, 0.04f, 2.25f, 0.95f, 1.75f, mistura(j.cor, QUENTE, 0.18f)); o.caixa(u1 - 0.3f, 27.25f, 0.1f, 2.28f, 0.88f, 0.95f, j.cor2); q.placa(u1 - 0.42f, 27.25f, 1.36f, -1, 0, 0.42f, j.cor2, "CANALETA"); luzes(u1 - 0.15f, 27.25f, 0.1f, 2.1f, 0.9f, QUENTE);
  barra(u0 + 0.05f, 27.4f, 0.04f, 2.5f, 0, 1.4f); o.caixa(m + 0.1f, 24.98f, h, 0.05f, 0, 0.42f, j.cor, true); barra(m + 0.1f, 24.98f, h, 0.05f, 0, 1.4f);
  for (int k = 0; k < 2; ++k) { q.cadeira(23.2f + 0.7f * float(k), 24.5f, 0, -1, j.cor2); } aceso(24.4f, 29.93f, 2.0f, 0.03f, 1.5f, 2.5f, mistura(j.cor, PRETO, 0.2f)); q.placa(24.4f, 29.86f, 2.0f, 0, -1, 0.3f, j.cor2, "PISTA CURTA, SONHO GRANDE"); q.acao(AcaoSala::BOLICHE, u0 - 0.75f, PISTA_V[1], 1.2f, "[E] jogar boliche");
}
/** Quentura Park: basquete, máquina de pelúcia e fliperamas de enfeite. */
void Piso::fliperama(const DadosShopping::Loja &j) {
  using namespace PlantaShopping::Jogos; const Color escuro{40, 34, 52, 255}, aco{150, 154, 162, 255};
  { // basquete: rampa, laterais, tabela (o aro e as bolas são de game/Brincadeiras)
    const float u = CESTA_U, a = LANCE_V + 0.55f, b = CESTA_V + 0.55f, m = (a + b) * 0.5f, h = (b - a) * 0.5f; o.caixa(u, m, CAGE, h, 0, 0.5f, j.cor, true); o.caixa(u, a, CAGE + 0.05f, 0.05f, 0.5f, 0.82f, j.cor2, true); for (const float s : {-1.f, 1.f}) { o.caixa(u + s * (CAGE + 0.04f), m, 0.04f, h, 0, 1.1f, escuro, true); for (int k = 0; k < 6; ++k) o.caixa(u + s * (CAGE + 0.04f), a + 0.1f + (b - a - 0.2f) * float(k) / 5.f, 0.015f, 0.015f, 1.1f, 2.95f, aco); o.caixa(u + s * (CAGE + 0.04f), m, 0.02f, h, 2.92f, 2.96f, aco); barra(u + s * (CAGE + 0.04f), m, 0.04f, h, 1.1f, 2.95f); }
    o.caixa(u, b, CAGE + 0.08f, 0.05f, 0, 3.1f, escuro, true); aceso(u, b - 0.07f, 0.78f, 0.02f, 2.62f, 2.98f, mistura(j.cor, QUENTE, 0.2f)); q.placa(u, b - 0.11f, 2.8f, 0, -1, 0.22f, j.cor2, "ENTERRA AQUI"); q.acao(AcaoSala::BASQUETE, u, LANCE_V, 1.0f, "[E] basquete (1 ficha)"); }
  { // garra: gabinete, colunas e teto; o vidro só barra o corpo
    const float u = GARRA_U, v = GARRA_V, l = GARRA_L; o.caixa(u, v, l + 0.06f, l + 0.06f, 0, GARRA_PISO - 0.12f, Color{178, 40, 92, 255}, true); barra(u, v, l + 0.06f, l + 0.06f, 0.7f, 2.4f); o.caixa(u + CALHA_G, v, l - CALHA_G, l, GARRA_PISO - 0.12f, GARRA_PISO, Color{116, 190, 214, 255}); o.caixa(u - l + CALHA_G, v + CALHA_G, CALHA_G, l - CALHA_G, GARRA_PISO - 0.12f, GARRA_PISO, Color{116, 190, 214, 255});
    for (const float a : {-1.f, 1.f}) for (const float b : {-1.f, 1.f}) o.caixa(u + a * (l + 0.03f), v + b * (l + 0.03f), 0.03f, 0.03f, 0.6f, 2.25f, aco); aceso(u, v, l + 0.06f, l + 0.06f, 2.25f, 2.62f, Color{236, 92, 140, 255}); luzes(u, v, l * 0.8f, l * 0.8f, 2.24f, CLARO); o.caixa(u, v + l + 0.02f, l, 0.01f, GARRA_PISO, 2.25f, Color{250, 214, 226, 255});
    q.placa(u, v - l - 0.08f, 2.44f, 0, -1, 0.17f, WHITE, "GARRA HONESTA (JURA)"); o.caixa(u, v - l - 0.16f, 0.34f, 0.1f, 0.72f, 0.82f, escuro); o.caixa(u - 0.1f, v - l - 0.16f, 0.02f, 0.02f, 0.82f, 0.95f, aco); o.caixa(u - 0.1f, v - l - 0.16f, 0.035f, 0.035f, 0.93f, 1.0f, Color{210, 40, 40, 255}); o.caixa(u + 0.14f, v - l - 0.16f, 0.04f, 0.04f, 0.82f, 0.85f, Color{255, 220, 80, 255}); o.caixa(u - l + CALHA_G, v - l - 0.065f, CALHA_G - 0.04f, 0.01f, 0.2f, 0.55f, PRETO); q.acao(AcaoSala::GARRA, u, v - l - 0.75f, 1.0f, "[E] máquina de pelúcia (1 ficha)"); }
  for (int k = 0; k < 4; ++k) { // fliperamas na parede da direita
    const float v = 25.6f + 1.15f * float(k); const Color c = PROD[std::size_t((k * 3 + 1) % 8)]; o.caixa(29.35f, v, 0.45f, 0.4f, 0, 1.0f, c, true); o.caixa(29.6f, v, 0.22f, 0.4f, 1.0f, 1.95f, c, true); aceso(29.36f, v, 0.02f, 0.32f, 1.1f, 1.62f, mistura(PROD[std::size_t((k * 5) % 8)], CEU, 0.35f)); aceso(29.36f, v, 0.03f, 0.38f, 1.7f, 1.92f, j.cor2); o.caixa(29.1f, v - 0.12f, 0.02f, 0.02f, 1.0f, 1.12f, PRETO); for (int i = 0; i < 3; ++i) o.caixa(29.1f, v + 0.05f + 0.08f * float(i), 0.025f, 0.025f, 1.0f, 1.02f, PROD[std::size_t(i + 1)]); }
  aceso(27.6f, 29.93f, 1.3f, 0.03f, 1.3f, 2.6f, mistura(j.cor, QUENTE, 0.35f)); q.placa(27.6f, 29.86f, 1.95f, 0, -1, 0.34f, Color{92, 34, 12, 255}, "FICHA NA MÃO");
}
/** Paçoca Park: brinquedo de gente grande no corredor do Piso 1. O prato com as capivaras gira em game/Festas. */
void Piso::parque() {
  constexpr float U = PlantaShopping::Parque::U, V = PlantaShopping::Parque::V, RAIO = PlantaShopping::Parque::RAIO; const Obra::Anel base[4] = {{RAIO + 0.2f, 0, Color{196, 70, 66, 255}}, {RAIO + 0.2f, 0.1f, Color{250, 226, 170, 255}}, {RAIO + 0.02f, 0.12f, METAL}, {RAIO + 0.02f, 0.16f, METAL}}; o.torno(U, V, base, 4, 24); barra(U, V, RAIO * 0.8f, RAIO * 0.8f, 0, 2.f);
  for (const float s : {-1.f, 1.f}) { o.caixa(U + s * 2.05f, V - 1.9f, 0.05f, 0.05f, 0, 1.0f, METAL); o.caixa(U + s * 2.05f, V + 1.9f, 0.05f, 0.05f, 0, 1.0f, METAL); }
  o.caixa(U - 2.1f, V, 0.06f, 0.55f, 0, 1.5f, Color{122, 60, 34, 255}, true); q.placa(U - 2.18f, V, 1.25f, -1, 0, 0.17f, Color{255, 226, 150, 255}, "PAÇOCA PARK"); q.placa(U - 2.18f, V, 0.95f, -1, 0, 0.09f, WHITE, "SÓ PARA MAIORES DE 18");
  for (int k = 0; k < 3; ++k) { const float a = 2.0943951f * float(k); q.posto(Papel::CARROSSEL, Planta::SENTADO, U + 1.15f * std::cos(a), V + 1.15f * std::sin(a), 1, 0, -1); }
}
/** Escada da garagem: dois lances de ida e volta dentro da vaga da loja, do corredor até a porta lá embaixo. */
void Piso::escadaria(float cu) {
  const float H = garagem, M = H * 0.5f, A0 = ESC_V, A1 = 26.7f, B0 = 27.1f, B1 = 29.45f, X = 3.4f, F = 4.95f; const Color par2 = mistura(par, METAL, 0.18f), deg = Color{176, 176, 172, 255}, borda{236, 196, 60, 255};
  piso(cu - 5.f, cu + 5.f, CORR, ESC_V, chao, 0.004f, false); piso(cu + X, cu + F, A0, A1, chao); piso(cu - F, cu - X, A0, B1, deg, -M); // patamares de cima e do meio
  const auto lance = [&](float de, float ate, float ya, float yb, float va, float vb) { // desce de (de, ya) a (ate, yb)
    const int n = int(std::ceil((ya - yb) / 0.18f)); const float du = (ate - de) / float(n), dy = (ya - yb) / float(n), vm = (va + vb) * 0.5f, hv = (vb - va) * 0.5f; for (int k = 0; k < n; ++k) { const float u = cu + de + du * (float(k) + 0.5f), y = ya - dy * float(k + 1) + dy * 0.5f; o.caixa(u, vm, std::fabs(du) * 0.5f, hv, y - dy - 0.12f, y, deg); o.caixa(u + du * 0.42f, vm, 0.025f, hv, y, y + 0.006f, borda); }
    const Vector3 e[4] = {P(cu + de, ya, va), P(cu + ate, yb, va), P(cu + ate, yb, vb), P(cu + de, ya, vb)}; for (int g = 0; g < 2; ++g) { o.colTri(e[0], g ? e[2] : e[1], g ? e[1] : e[2]); o.colTri(e[0], g ? e[3] : e[2], g ? e[2] : e[3]); }
    quad(P(cu + de, ya - 0.32f, va), P(cu + ate, yb - 0.32f, va), P(cu + ate, yb - 0.32f, vb), P(cu + de, ya - 0.32f, vb), par2, P(cu, ya + 6.f, vm)); // por baixo
  };
  lance(X, -X, 0, -M, A0, A1); lance(-X, X, -M, -H, B0, B1);
  const auto muro = [&](float u0, float u1, float v0, float v1, float ya, float yb, Color c) { o.caixa(cu + (u0 + u1) * 0.5f, (v0 + v1) * 0.5f, (u1 - u0) * 0.5f, (v1 - v0) * 0.5f, ya, yb, c, true); };
  muro(-X, X, A1, B0, -H, 1.0f, par2); o.caixa(cu, (A1 + B0) * 0.5f, X, 0.24f, 1.0f, 1.06f, METAL); // miolo entre os lances
  muro(-F - 0.1f, -F, A0, B1, -H, 0, par2); muro(F, F + 0.1f, A0, B1, -H, 0, par2); muro(-F, F, B1, B1 + 0.1f, -H, 0, par2); muro(-F, X, A0 - 0.15f, A0, -H, -0.02f, par2); muro(X, F, A0 - 0.15f, A0, -H + 2.6f, -0.02f, par2); muro(X - 0.1f, X, A0, A1, -H, -0.34f, par2); // poço, com a porta embaixo
  corrimao(cu - F, A0 - 0.06f, cu + X, A0 - 0.06f, 0, true); corrimao(cu + X, A1 + 0.1f, cu + F, A1 + 0.1f, 0, true);
  luzes(cu - 4.2f, 26.9f, 0.4f, 1.6f, H_LOJA - 0.03f); for (const float y : {-M + 2.2f, -H + 2.3f}) aceso(cu + (y > -M ? -F + 0.03f : F - 0.03f), 27.f, 0.03f, 1.2f, y, y + 0.14f, CLARO); // lâmpadas de parede nos patamares
  q.placa(cu, B1 - 0.05f, 2.3f, 0, -1, 0.42f, Color{58, 66, 74, 255}, "G1  GARAGEM"); q.placa(cu + F - 0.04f, 27.6f, -H + 1.7f, -1, 0, 0.3f, Color{58, 66, 74, 255}, "PISO NOVE");
  { const Vector3 e = P(cu + (X + F) * 0.5f, -H, A0 - 0.08f); p.portaBaixo = e; p.garagem = H; }
}

/** Praça de alimentação: doze mesas, gente comendo e lugares para o jogador. */
void Piso::praca() {
  constexpr float U[4] = {-27.4f, -24.4f, -18.6f, -15.8f}; const Color tom[3] = {{206, 84, 60, 255}, {64, 122, 92, 255}, {216, 164, 64, 255}};
  int n[4]; for (int r = 0; r < 4; ++r) { n[r] = q.no(-21.5f, 9.6f + 3.25f * float(r)); if (r) q.liga(n[r - 1], n[r]); } q.liga(n[0], corr[0][1]); q.liga(n[0], corr[0][0]); q.liga(n[3], corr[1][0]); q.liga(n[3], corr[1][1]);
  for (int c = 0; c < 4; ++c) for (int r = 0; r < 3; ++r) {
    const float u = U[c], v = 11.2f + 3.25f * float(r); const Color k = tom[(c + r) % 3]; o.caixa(u, v, 0.45f, 0.4f, 0.71f, 0.75f, CLARO, true); o.caixa(u, v, 0.05f, 0.05f, 0.02f, 0.71f, METAL); o.caixa(u, v, 0.25f, 0.25f, 0, 0.02f, METAL); q.cadeira(u, v - 0.8f, 0, 1, k); q.cadeira(u, v + 0.8f, 0, -1, k);
    if ((c + r) % 3 != 1) { o.caixa(u, v - 0.12f, 0.2f, 0.14f, 0.75f, 0.765f, Color{120, 72, 48, 255}); o.caixa(u - 0.06f, v - 0.12f, 0.06f, 0.06f, 0.765f, 0.83f, PROD[std::size_t((c * 3 + r) % 8)]); o.caixa(u + 0.11f, v - 0.1f, 0.035f, 0.035f, 0.765f, 0.9f, Color{232, 236, 238, 255}); }
    if ((c == 1 || c == 2) && r < 3) { q.sofa(u, v + 0.8f, 0, -1, "[E] sentar à mesa"); } else q.posto(Papel::MESA, Planta::SENTADO, u, v + 0.8f, 0, -1, n[r + 1]);
    q.posto(Papel::MESA, Planta::SENTADO, u, v - 0.8f, 0, 1, n[r]);
  }
  o.caixa(-21.5f, 14.5f, 1.25f, 0.06f, 2.55f, 3.15f, PRETO); for (const float s : {-1.f, 1.f}) o.caixa(-21.5f + s, 14.5f, 0.015f, 0.015f, 3.15f, hVelha, METAL); for (const float s : {-1.f, 1.f}) q.placa(-21.5f, 14.5f + s * 0.08f, 2.85f, 0, s, 0.36f, Color{255, 120, 60, 255}, PlantaShopping::senha);
  o.caixa(-21.5f, FRENTE + 0.4f, 3.4f, 0.05f, 2.75f, 3.3f, Color{46, 88, 62, 255}); q.placa(-21.5f, FRENTE + 0.47f, 3.03f, 0, 1, 0.36f, Color{255, 236, 190, 255}, an.letreiro.empty() ? "PRAÇA DE ALIMENTAÇÃO" : an.letreiro.c_str());
}

/** O que cada tipo de loja tem dentro. (l, d): de lado a partir do meio da vitrine e para dentro. */
void Piso::recheio(const DadosShopping::Loja &j, float cu, float vf, float s, float W, float D) {
  const auto B = [&](float l, float d, float hl, float hd, float ya, float yb, Color c, bool col = false) { o.caixa(cu + l, vf + s * d, hl, hd, ya, yb, c, col); };
  const auto brilha = [&](float l, float d, float hl, float hd, float ya, float yb, Color c) { aceso(cu + l, vf + s * d, hl, hd, ya, yb, c); };
  const auto escrito = [&](float l, float d, float y, float t, Color c, const char *x) { q.placa(cu + l, vf + s * d, y, 0, -s, t, c, x); };
  const auto balcao = [&](float d, float hl, Color c) { B(0, d, hl, 0.32f, 0, 1.0f, c, true); B(0, d, hl + 0.05f, 0.38f, 1.0f, 1.05f, CLARO); B(hl * 0.55f, d, 0.17f, 0.14f, 1.05f, 1.32f, PRETO); q.posto(Papel::VENDEDOR, Planta::EM_PE, cu, vf + s * (d + 0.85f), 0, -s, -1); q.acao(AcaoSala::BALCAO + numero(andar, j.vaga), cu, vf + s * (d - 1.05f), std::min(1.7f, hl), j.dica.c_str()); };
  const auto estante = [&](float l, float d, float hl, float hd, int fileiras, unsigned sem) { // prateleira com produtos
    for (int r = 0; r < fileiras; ++r) { const float y = 0.25f + 0.48f * float(r); B(l, d, hl, hd, y - 0.03f, y, mistura(MADEIRA, CLARO, 0.4f)); const int n = std::max(1, int(std::max(hl, hd) * 2.f / 0.34f)); for (int k = 0; k < n; ++k) { const unsigned h = hashU(sem * 97u + unsigned(r * 31 + k)); const float t = -1.f + (2.f * float(k) + 1.f) / float(n); const bool ao = hl > hd; B(l + (ao ? t * hl : 0), d + (ao ? 0 : t * hd), ao ? 0.12f : hl * 0.8f, ao ? hd * 0.8f : 0.12f, y, y + 0.18f + 0.03f * float(h % 5u), PROD[h >> 4 & 7u]); } }
    B(l, d, hl + 0.02f, hd + 0.02f, 0, 0.08f, escurecer(MADEIRA, 0.7f)); barra(cu + l, vf + s * d, hl, hd, 0, 1.9f);
  };
  const auto manequim = [&](float l, float d, Color a, Color b) { B(l, d, 0.2f, 0.2f, 0, 0.05f, METAL); B(l, d, 0.13f, 0.09f, 0.1f, 0.85f, b); B(l, d, 0.2f, 0.11f, 0.85f, 1.42f, a); for (const float k : {-0.26f, 0.26f}) B(l + k, d, 0.05f, 0.06f, 0.82f, 1.4f, a); B(l, d, 0.08f, 0.09f, 1.48f, 1.72f, Color{226, 210, 194, 255}); };
  const auto arara = [&](float l, float d, float hl, unsigned sem) { B(l, d, hl, 0.015f, 1.32f, 1.35f, METAL); for (const float k : {-1.f, 1.f}) B(l + k * hl, d, 0.02f, 0.02f, 0, 1.35f, METAL); const int n = int(hl * 2.f / 0.13f); for (int k = 0; k < n; ++k) { const unsigned h = hashU(sem * 53u + unsigned(k)); B(l - hl + 0.09f + 0.13f * float(k), d, 0.035f, 0.2f, 0.55f + 0.05f * float(h % 4u), 1.3f, mistura(PROD[h >> 5 & 7u], CLARO, 0.08f * float(h % 5u))); } barra(cu + l, vf + s * d, hl, 0.2f, 0, 1.4f); };
  const int emFrente = corr[s > 0][s > 0 ? (cu < -20 ? 0 : cu < -10 ? 1 : cu < 0 ? 3 : cu < 10 ? 4 : cu < 20 ? 6 : 7) : (cu < -23 ? 0 : cu < -16 ? 1 : cu < 0 ? 2 : cu < 16 ? 5 : cu < 23 ? 6 : 7)];
  const unsigned sem = unsigned(j.vaga) * 7u + (baixo ? 1u : 50u);
  if (j.tipo == DadosShopping::SERVICO || j.tipo == DadosShopping::JOIA) for (const auto &i : j.itens) if (i.tempo > 0) { const float l = W - 1.0f; q.cadeira(cu + l, vf + s * 4.6f, -1, 0, j.cor); q.posto(Papel::ATIVIDADE, Planta::SENTADO, cu + l, vf + s * 4.6f, -1, 0, -1); break; }
  switch (j.tipo) {
  case DadosShopping::LANCHE: {
    balcao(3.5f, W - 0.7f, j.cor); B(0, 3.17f, W - 0.7f, 0.02f, 0.3f, 0.6f, j.cor2); B(0, 3.6f, 0.3f, 0.2f, 1.05f, 1.35f, METAL);
    const int n = std::min(3, int(j.itens.size())); const float w = (W - 0.6f) * 2.f / float(std::max(1, n)); for (int k = 0; k < n; ++k) { const float l = -(W - 0.6f) + w * (float(k) + 0.5f); brilha(l, 4.0f, w * 0.47f, 0.03f, 2.2f, 2.82f, mistura(j.cor, PRETO, 0.35f)); escrito(l, 3.95f, 2.52f, std::min(0.17f, w * 0.055f), j.cor2, j.itens[std::size_t(k)].cartaz.c_str()); }
    escrito(0, 3.95f, 2.02f, 0.2f, Color{255, 120, 60, 255}, PlantaShopping::senha);
    B(-W * 0.5f, D - 0.5f, W * 0.4f, 0.35f, 0, 0.9f, METAL, true); brilha(-W * 0.5f, D - 0.5f, W * 0.3f, 0.25f, 0.9f, 0.93f, Color{255, 150, 80, 255}); B(-W * 0.5f, D - 0.4f, W * 0.42f, 0.4f, 2.0f, 2.5f, METAL); B(W * 0.5f, D - 0.4f, W * 0.35f, 0.3f, 0, 1.9f, METAL, true); B(W * 0.5f, D - 0.72f, W * 0.32f, 0.01f, 0.2f, 1.8f, Color{206, 224, 230, 255});
    if (j.simbolo == "chapeu") { B(-W + 1.0f, 3.5f, 0.3f, 0.3f, 1.05f, 1.09f, Color{226, 190, 110, 255}); B(-W + 1.0f, 3.5f, 0.16f, 0.16f, 1.09f, 1.27f, Color{226, 190, 110, 255}); B(-W + 1.0f, 3.5f, 0.165f, 0.165f, 1.09f, 1.13f, j.cor); }
    if (j.simbolo == "galo") { const float l = -W + 1.0f; B(l, 3.5f, 0.12f, 0.16f, 1.05f, 1.35f, j.cor2); B(l, 3.38f, 0.07f, 0.07f, 1.35f, 1.5f, j.cor2); B(l, 3.28f, 0.02f, 0.04f, 1.4f, 1.44f, Color{226, 120, 40, 255}); for (const float k : {-0.05f, 0.f, 0.05f}) B(l + k, 3.38f, 0.015f, 0.06f, 1.5f, 1.6f, Color{255, 226, 110, 255}); B(l, 3.7f, 0.03f, 0.1f, 1.25f, 1.6f, j.cor); }
    for (int k = 0; k < 2; ++k) q.posto(Papel::PEDIDO, Planta::EM_PE, cu + (W - 1.4f), vf + s * (2.5f - 1.0f * float(k)), 0, s, emFrente);
    break; }
  case DadosShopping::RESTAURANTE:
    balcao(D - 2.0f, W - 1.2f, j.cor); for (const float l : {-W + 1.3f, W - 1.3f}) { B(l, 2.2f, 0.42f, 0.42f, 0.72f, 0.76f, Color{178, 60, 48, 255}, true); B(l, 2.2f, 0.05f, 0.05f, 0, 0.72f, PRETO); B(l, 2.2f, 0.12f, 0.12f, 0.76f, 0.775f, CLARO); q.cadeira(cu + l, vf + s * 1.35f, 0, s, j.cor); q.cadeira(cu + l, vf + s * 3.05f, 0, -s, j.cor); }
    q.sofa(cu + W - 1.3f, vf + s * 1.35f, 0, s, "[E] sentar à mesa"); q.posto(Papel::GARCOM, Planta::EM_PE, cu + W - 2.2f, vf + s * 2.3f, 1, 0, -1); for (int k = 0; k < 3; ++k) { brilha(-W * 0.5f + W * 0.5f * float(k), 2.2f, 0.12f, 0.12f, 2.35f, 2.55f, Color{255, 206, 130, 255}); } estante(0, D - 0.25f, W - 1.f, 0.16f, 3, sem); break;
  case DadosShopping::MERCADO:
    for (const float l : {-3.6f, -1.6f}) estante(l, 4.9f, 0.34f, 2.2f, 4, sem + unsigned(l < -2.f)); estante(4.5f, 4.6f, 0.3f, 2.8f, 4, sem + 3); estante(0, D - 0.3f, W - 0.6f, 0.2f, 4, sem + 4); for (int k = 0; k < 4; ++k) { B(1.1f + 0.62f * float(k), 5.6f, 0.28f, 0.4f, 0, 0.7f, MADEIRA, true); for (int m = 0; m < 4; ++m) B(0.98f + 0.62f * float(k) + 0.2f * float(m % 2), 5.4f + 0.36f * float(m / 2), 0.09f, 0.12f, 0.7f, 0.82f, PROD[std::size_t((k * 2 + 1) % 8)]); }
    balcao(2.6f, 1.6f, j.cor); break;
  case DadosShopping::FARMACIA:
    for (const float l : {-W + 0.45f, W - 0.45f}) estante(l, 4.0f, 0.25f, 2.8f, 4, sem + unsigned(l > 0)); estante(0, D - 0.3f, W - 1.f, 0.2f, 4, sem + 5); balcao(D - 1.9f, W - 1.6f, j.cor); estante(-1.3f, 2.8f, 0.3f, 1.0f, 3, sem + 6); brilha(0, D - 0.52f, 0.5f, 0.02f, 2.35f, 2.55f, j.cor); brilha(0, D - 0.53f, 0.1f, 0.02f, 2.0f, 2.9f, j.cor); break;
  case DadosShopping::MOVEIS:
    B(-3.0f, 2.2f, 1.0f, 0.42f, 0.18f, 0.45f, Color{120, 78, 60, 255}, true); B(-3.0f, 2.6f, 1.0f, 0.12f, 0.45f, 0.9f, Color{120, 78, 60, 255}, true); B(-3.0f, 5.6f, 1.0f, 0.95f, 0.2f, 0.52f, CLARO, true); B(-3.0f, 6.6f, 1.05f, 0.05f, 0.2f, 1.1f, MADEIRA, true); B(-3.0f, 5.3f, 1.02f, 0.65f, 0.52f, 0.56f, j.cor);
    for (int k = 0; k < 6; ++k) { const float l = 1.1f + 1.25f * float(k % 3), y = 0.9f + 0.95f * float(k / 3); B(l, D - 0.18f, 0.56f, 0.05f, y, y + 0.72f, PRETO); brilha(l, D - 0.24f, 0.52f, 0.01f, y + 0.04f, y + 0.68f, mistura(PROD[std::size_t(k)], CEU, 0.45f)); } B(2.4f, D - 0.3f, 2.0f, 0.2f, 0, 0.6f, MADEIRA, true); for (int k = 0; k < 3; ++k) { B(W - 0.6f, 1.6f + 1.3f * float(k), 0.38f, 0.42f, 0, 1.75f, k % 2 ? Color{196, 200, 206, 255} : CLARO, true); } balcao(3.8f, 1.3f, j.cor); break;
  case DadosShopping::ROUPA:
    for (int k = 0; k < 2; ++k) { arara(-W + 1.5f, 2.2f + 1.9f * float(k), 0.9f, sem + unsigned(k)); arara(W - 1.5f, 2.2f + 1.9f * float(k), 0.9f, sem + 5u + unsigned(k)); } balcao(D - 1.8f, std::min(1.6f, W - 1.9f), j.cor); estante(0, D - 0.25f, W - 0.8f, 0.16f, 4, sem + 9); for (const float l : {-W + 0.8f, W - 0.8f}) manequim(l, 0.9f, j.cor, j.cor2); break;
  case DadosShopping::ESPORTE:
    for (const float l : {-W + 0.4f, W - 0.4f}) for (int r = 0; r < 4; ++r) { const float y = 0.55f + 0.5f * float(r); B(l, 3.4f, 0.22f, 2.0f, y - 0.03f, y, CLARO); for (int k = 0; k < 7; ++k) { const float d = 1.7f + 0.56f * float(k); B(l, d, 0.15f, 0.07f, y, y + 0.04f, CLARO); B(l + (l < 0 ? -0.04f : 0.04f), d, 0.1f, 0.06f, y + 0.04f, y + 0.12f, PROD[std::size_t((k * 3 + r) % 8)]); } } for (const float l : {-W + 0.4f, W - 0.4f}) barra(cu + l, vf + s * 3.4f, 0.22f, 2.0f, 0, 2.f);
    B(-0.6f, 2.6f, 0.5f, 0.5f, 0, 0.35f, MADEIRA, true); for (int k = 0; k < 4; ++k) B(-0.85f + 0.5f * float(k % 2), 2.36f + 0.48f * float(k / 2), 0.13f, 0.13f, 0.35f, 0.6f, k % 2 ? Color{226, 118, 52, 255} : CLARO); balcao(D - 1.8f, W - 2.2f, j.cor); manequim(W - 1.4f, 0.9f, j.cor2, j.cor); break;
  case DadosShopping::DOCE:
    balcao(3.4f, W - 0.9f, j.cor); brilha(0, 3.07f, W - 1.1f, 0.01f, 0.35f, 0.9f, Color{255, 232, 196, 255}); for (int k = 0; k < 10; ++k) B(-W + 1.3f + 0.5f * float(k), 3.04f, 0.13f, 0.02f, 0.4f + 0.22f * float(k % 2), 0.55f + 0.22f * float(k % 2), k % 3 ? j.cor : PROD[std::size_t(k % 8)]); estante(0, D - 0.3f, W - 0.6f, 0.2f, 4, sem); B(-W + 1.2f, 1.6f, 0.35f, 0.35f, 0, 0.75f, j.cor2, true); for (int k = 0; k < 3; ++k) B(-W + 1.2f, 1.6f, 0.28f - 0.07f * float(k), 0.28f - 0.07f * float(k), 0.75f + 0.16f * float(k), 0.9f + 0.16f * float(k), k % 2 ? j.cor2 : j.cor); break;
  case DadosShopping::JOIA: // vitrines acesas, uma no meio, e o balcão de vidro
    for (int k = 0; k < 6; ++k) { const float l = (k % 2 ? 1.f : -1.f) * (W - 0.7f), d = 1.9f + 1.7f * float(k / 2); B(l, d, 0.36f, 0.6f, 0, 0.85f, j.cor, true); brilha(l, d, 0.34f, 0.58f, 0.85f, 0.88f, QUENTE); barra(cu + l, vf + s * d, 0.36f, 0.6f, 0.85f, 1.3f); B(l, d, 0.37f, 0.61f, 1.28f, 1.3f, j.cor2); for (int m = 0; m < 4; ++m) { B(l, d - 0.42f + 0.28f * float(m), 0.05f, 0.05f, 0.88f, 1.02f, PRETO); B(l, d - 0.42f + 0.28f * float(m), 0.03f, 0.03f, 1.02f, 1.08f, m % 2 ? Color{255, 214, 110, 255} : Color{206, 236, 255, 255}); } }
    B(0, 2.6f, 0.5f, 0.5f, 0, 0.95f, PRETO, true); brilha(0, 2.6f, 0.46f, 0.46f, 0.95f, 0.98f, CLARO); B(0, 2.6f, 0.09f, 0.09f, 0.98f, 1.2f, j.cor); brilha(0, 2.6f, 0.05f, 0.05f, 1.2f, 1.3f, Color{190, 232, 255, 255}); barra(cu, vf + s * 2.6f, 0.5f, 0.5f, 0.95f, 1.5f); balcao(D - 2.0f, W - 2.2f, j.cor); brilha(0, D - 0.12f, W - 1.f, 0.03f, 1.4f, 2.4f, mistura(j.cor, QUENTE, 0.6f)); break;
  case DadosShopping::ACADEMIA:
    for (int k = 0; k < 3; ++k) { const float l = -W + 1.2f + 1.25f * float(k); B(l, 4.6f, 0.38f, 0.85f, 0, 0.18f, PRETO, true); B(l, 5.4f, 0.36f, 0.05f, 0.18f, 1.25f, METAL, true); brilha(l, 5.32f, 0.22f, 0.02f, 1.1f, 1.3f, Color{120, 220, 190, 255}); } B(W - 0.6f, 4.6f, 0.25f, 1.6f, 0, 0.5f, METAL, true); for (int k = 0; k < 6; ++k) B(W - 0.6f, 3.3f + 0.5f * float(k), 0.2f, 0.1f, 0.5f, 0.68f, PRETO); q.posto(Papel::ATIVIDADE, Planta::EM_PE, cu - W + 2.45f, vf + s * 4.7f, 0, s, -1, 0.18f); q.posto(Papel::ATIVIDADE, Planta::EM_PE, cu + W - 1.9f, vf + s * 4.7f, 0, s, -1); balcao(2.6f, 1.0f, j.cor); B(0, D - 0.08f, W - 0.4f, 0.02f, 0.4f, 2.4f, Color{202, 222, 228, 255}); break;
  case DadosShopping::BOLICHE: case DadosShopping::FLIPERAMA: { // balcão de lado, na parede da direita; o resto da loja é dos jogos
    const float u = cu + 3.7f, v = vf + 1.45f; o.caixa(u, v, 0.3f, 1.0f, 0, 1.0f, j.cor, true); o.caixa(u, v, 0.35f, 1.05f, 1.0f, 1.05f, CLARO); o.caixa(u, v + 0.5f, 0.14f, 0.17f, 1.05f, 1.32f, PRETO); q.posto(Papel::VENDEDOR, Planta::EM_PE, cu + 4.45f, v, -1, 0, -1); q.acao(AcaoSala::BALCAO + numero(andar, j.vaga), cu + 2.65f, v, 1.2f, j.dica.c_str()); if (j.tipo == DadosShopping::BOLICHE) boliche(j); else fliperama(j); break; }
  case DadosShopping::LIVRARIA:
    for (const float l : {-W + 0.4f, W - 0.4f}) estante(l, 4.2f, 0.25f, 3.0f, 5, sem + unsigned(l > 0)); estante(0, D - 0.3f, W - 1.f, 0.2f, 5, sem + 4); estante(-1.8f, 4.6f, 0.3f, 1.3f, 3, sem + 7); balcao(2.4f, 1.3f, j.cor); B(1.6f, 5.6f, 0.42f, 0.4f, 0.18f, 0.46f, j.cor, true); B(1.6f, 6.0f, 0.42f, 0.08f, 0.46f, 1.05f, j.cor, true); q.posto(Papel::ATIVIDADE, Planta::SENTADO, cu + 1.6f, vf + s * 5.6f, 0, -s, -1); break;
  case DadosShopping::BARBEARIA:
    for (int m = 0; m < 3; ++m) { const float l = -W + 1.4f + (W * 2.f - 2.8f) * 0.5f * float(m), d = D - 1.6f; brilha(l, D - 0.12f, 0.62f, 0.03f, 1.0f, 2.3f, Color{206, 224, 232, 255}); B(l, D - 0.35f, 0.7f, 0.2f, 0.82f, 0.88f, MADEIRA, true); B(l, d, 0.3f, 0.28f, 0.38f, 0.47f, j.cor); B(l, d - 0.3f, 0.28f, 0.05f, 0.47f, 1.15f, j.cor); B(l, d, 0.06f, 0.06f, 0, 0.38f, METAL); q.posto(m == 1 ? Papel::ATIVIDADE : Papel::MESA, Planta::SENTADO, cu + l, vf + s * d, 0, s, emFrente); if (m != 1) q.posto(Papel::VENDEDOR, Planta::EM_PE, cu + l + 0.75f, vf + s * (d - 0.2f), -1, 0, -1); }
    balcao(2.4f, 1.2f, j.cor); for (int m = 0; m < 6; ++m) B(-W + 0.5f, 1.2f, 0.09f, 0.09f, 0.9f + 0.18f * float(m), 1.08f + 0.18f * float(m), m % 3 == 0 ? Color{206, 48, 52, 255} : m % 3 == 1 ? CLARO : Color{44, 82, 160, 255}); break;
  case DadosShopping::KARAOKE:
    for (const float l : {-W + 0.1f, W - 0.1f}) { B(l, D * 0.5f, 0.03f, D * 0.5f - 0.3f, 0, 2.9f, escurecer(j.cor, 0.8f)); for (int m = 0; m < 4; ++m) brilha(l * 0.985f, 1.4f + 1.6f * float(m), 0.03f, 0.12f, 0.5f, 2.5f, PROD[std::size_t((m * 3 + (l > 0)) % 8)]); } o.esfera(cu, vf + s * 4.2f, 2.95f, 0.17f, Color{214, 222, 232, 255}, 10); for (const float l : {-W + 1.1f, W - 1.1f}) { B(l, D - 2.0f, 0.3f, 0.28f, 0.3f, 1.7f, PRETO); }
    B(0, D - 1.3f, W - 0.9f, 1.1f, 0, 0.3f, Color{72, 40, 88, 255}, true); brilha(0, D - 0.14f, W - 1.3f, 0.03f, 1.1f, 2.7f, mistura(j.cor, CEU, 0.25f)); escrito(0, D - 0.2f, 2.0f, 0.28f, CLARO, "SOLTA A VOZ, VIZINHO"); for (int m = 0; m < 7; ++m) brilha(-W + 1.2f + (W * 2.f - 2.4f) / 6.f * float(m), D - 2.42f, 0.1f, 0.02f, 0.1f, 0.22f, PROD[std::size_t(m)]); B(0, D - 1.9f, 0.02f, 0.02f, 0.3f, 1.65f, METAL); q.posto(Papel::ATIVIDADE, Planta::EM_PE, cu, vf + s * (D - 1.5f), 0, -s, -1, 0.3f);
    for (int m = 0; m < 4; ++m) { const float l = -1.8f + 1.2f * float(m); q.cadeira(cu + l, vf + s * 3.9f, 0, s, j.cor); q.posto(Papel::BANCO, Planta::SENTADO, cu + l, vf + s * 3.9f, 0, s, emFrente); } balcao(2.2f, 1.2f, j.cor); break;
  case DadosShopping::MASSAGEM:
    for (int m = 0; m < 4; ++m) { const float l = -W + 1.2f + (W * 2.f - 2.4f) / 3.f * float(m), d = D - 1.7f; B(l, d, 0.4f, 0.42f, 0.12f, 0.47f, j.cor, true); B(l, d + 0.42f, 0.4f, 0.12f, 0.47f, 1.25f, j.cor, true); for (const float a : {-0.42f, 0.42f}) B(l + a, d, 0.08f, 0.4f, 0.12f, 0.66f, PRETO); q.posto(m == 1 ? Papel::ATIVIDADE : Papel::MESA, Planta::SENTADO, cu + l, vf + s * d, 0, -s, emFrente); } balcao(2.6f, 1.3f, j.cor); brilha(0, D - 0.1f, W - 1.f, 0.03f, 1.6f, 2.5f, Color{160, 206, 196, 255}); break;
  case DadosShopping::FOTO:
    B(0, D - 0.15f, W - 0.8f, 0.05f, 0, 2.7f, Color{104, 170, 206, 255}); B(0, D - 1.2f, W - 0.8f, 1.1f, 0, 0.012f, Color{104, 170, 206, 255}); for (const float l : {-1.7f, 1.7f}) { B(l, D - 2.9f, 0.03f, 0.03f, 0, 2.0f, METAL); brilha(l, D - 2.85f, 0.35f, 0.08f, 1.8f, 2.4f, CLARO); } B(0, D - 3.4f, 0.03f, 0.03f, 0, 1.4f, PRETO); B(0, D - 3.4f, 0.14f, 0.12f, 1.4f, 1.6f, PRETO); q.posto(Papel::ATIVIDADE, Planta::EM_PE, cu, vf + s * (D - 1.2f), 0, -s, -1); balcao(2.2f, 1.1f, j.cor); break;
  case DadosShopping::SINUCA:
    for (const float l : fundo2(W)) { B(l, 5.4f, 0.65f, 1.15f, 0.72f, 0.82f, MADEIRA, true); B(l, 5.4f, 0.55f, 1.05f, 0.82f, 0.83f, Color{36, 116, 74, 255}); for (const float a : {-0.5f, 0.5f}) for (const float b : {-0.95f, 0.95f}) B(l + a, 5.4f + b, 0.07f, 0.07f, 0, 0.72f, MADEIRA); for (int m = 0; m < 7; ++m) o.esfera(cu + l - 0.3f + 0.1f * float(m), vf + s * (5.0f + 0.13f * float((m * 3) % 7)), 0.86f, 0.03f, PROD[std::size_t(m)], 6); brilha(l, 5.4f, 0.4f, 0.9f, 2.2f, 2.3f, QUENTE); }
    q.posto(Papel::ATIVIDADE, Planta::EM_PE, cu + fundo2(W)[0], vf + s * 3.9f, 0, s, -1); balcao(2.0f, 1.2f, j.cor); break;
  case DadosShopping::DANCA:
    B(0, D - 0.08f, W - 0.4f, 0.02f, 0.3f, 2.5f, Color{202, 222, 228, 255}); B(0, 5.2f, W - 0.5f, 2.4f, 0, 0.012f, MADEIRA); B(0, D - 0.3f, W - 0.6f, 0.03f, 0.95f, 1.0f, MADEIRA); q.posto(Papel::VENDEDOR, Planta::EM_PE, cu, vf + s * (D - 1.1f), 0, -s, -1); for (const float l : {-2.f, 2.f}) q.posto(Papel::ARTISTA, Planta::EM_PE, cu + l, vf + s * 5.0f, 0, s, -1); q.posto(Papel::ATIVIDADE, Planta::EM_PE, cu, vf + s * 5.4f, 0, s, -1); balcao(2.2f, 1.1f, j.cor); break;
  default: // serviço: banco, correio, lotérica, SAC
    balcao(3.6f, W - 0.8f, j.cor); for (float l = -W + 1.4f; l < W - 1.f; l += 1.6f) B(l, 3.6f, 0.02f, 0.3f, 1.05f, 1.75f, METAL); brilha(0, D - 0.1f, W - 1.0f, 0.03f, 1.2f, 2.5f, mistura(j.cor, QUENTE, 0.55f)); for (int k = 0; k < 3; ++k) q.cadeira(cu - W + 0.9f + 0.7f * float(k), vf + s * 1.2f, 0, s, j.cor); break;
  }
}

/** Vitrine, letreiro e o interior (raso nas lojas que não abrem). */
void Piso::loja(const DadosShopping::Loja &j, int gente) {
  const bool aberta = abre(j); const int k = j.vaga % DadosShopping::POR_ALA; const bool fundo = k < 6; const float cu = fundo ? -25.f + 10.f * float(k) : k < 9 ? -26.5f + 7.f * float(k - 6) : 12.5f + 7.f * float(k - 9), vf = fundo ? CORR : FRENTE, s = fundo ? 1.f : -1.f, W = fundo ? 5.f : 3.5f, D = fundo ? 8.f : 7.f;
  // loja na divisa de dois forros: a testeira vai até o mais alto
  const float lado = cu < 0 ? hVelha : hNova, hc = std::fabs(cu) + W <= VAO_U ? hMeio : std::fabs(cu) - W >= VAO_U ? lado : std::max(hMeio, lado); const Color dentro = mistura(j.cor2, CLARO, 0.75f), madeira = mistura(MADEIRA, chao, 0.35f);
  const auto B = [&](float l, float d, float hl, float hd, float ya, float yb, Color c, bool col = false) { o.caixa(cu + l, vf + s * d, hl, hd, ya, yb, c, col); };
  // testeira com o letreiro aceso
  B(0, 0, W, 0.12f, 2.55f, hc, escurecer(j.cor, 0.92f), true); aceso(cu, vf - s * 0.14f, W - 0.5f, 0.03f, 2.68f, 3.22f, mistura(j.cor, QUENTE, 0.12f)); { const float t = std::min(0.46f, (W * 2.f - 1.4f) / (0.52f * float(std::max<std::size_t>(6, j.nome.size())))); q.placa(cu, vf - s * 0.19f, 2.95f, 0, -s, t, j.cor2, j.nome.c_str()); }
  const float meia = aberta ? (fundo ? 2.3f : 1.7f) : 0.f; B(-W + 0.12f, 0, 0.12f, 0.14f, 0, 2.55f, j.cor, true); B(W - 0.12f, 0, 0.12f, 0.14f, 0, 2.55f, j.cor, true);
  const float fim = aberta ? D : 1.5f; const float v0 = std::min(vf, vf + s * fim), v1 = std::max(vf, vf + s * fim);
  if (j.tipo == DadosShopping::GALERIA && aberta) { galeria(); return; }
  if (j.tipo == DadosShopping::ESCADA && aberta) escadaria(cu); else piso(cu - W, cu + W, v0, v1, aberta && j.tipo != DadosShopping::LANCHE ? madeira : mistura(chao, j.cor2, 0.25f), 0.004f, false); forro(cu - W, cu + W, v0, v1, std::min(H_LOJA, hc), Color{240, 238, 232, 255}); luzes(cu, vf + s * fim * 0.35f, W * 0.7f, 0.12f, H_LOJA - 0.02f); if (aberta) { luzes(cu, vf + s * fim * 0.72f, W * 0.7f, 0.12f, H_LOJA - 0.02f); }
  const Color fundoCor = aberta ? dentro : mistura(j.cor, CLARO, 0.55f); if (aberta && j.tipo == DadosShopping::CINEMA) q.parede(cu - W, vf + s * fim, cu + W, vf + s * fim, fundoCor, fundoCor, {Sala::PORTA_U - cu + W}, H_LOJA, Sala::PORTA_L); else q.parede(cu - W, vf + s * fim, cu + W, vf + s * fim, fundoCor, fundoCor, {}, H_LOJA); for (const float l : {-W + 0.02f, W - 0.02f}) q.parede(cu + l, vf, cu + l, vf + s * fim, dentro, dentro, {}, H_LOJA);
  // vidro: moldura fina e um risco de reflexo; barra o corpo, não o olhar
  const auto vidro = [&](float a, float b) { if (b - a < 0.3f) return; const float m = (a + b) * 0.5f, h = (b - a) * 0.5f; B(m, 0, h, 0.03f, 0, 0.22f, escurecer(j.cor, 0.7f)); B(m, 0, h, 0.02f, 2.48f, 2.55f, METAL); B(a, 0, 0.02f, 0.03f, 0, 2.55f, METAL); B(b, 0, 0.02f, 0.03f, 0, 2.55f, METAL); barra(cu + m, vf, h, 0.05f, 0, 2.6f); };
  const float a0 = -W + 0.24f; if (aberta) { vidro(a0, -meia); vidro(meia, -a0); } else { vidro(a0, -W * 0.34f); vidro(-W * 0.34f, W * 0.34f); vidro(W * 0.34f, -a0); }
  if (!aberta) { // só vitrine
    if (j.tipo == DadosShopping::CINEMA || j.tipo == DadosShopping::BOLICHE) for (int i = 0; i < 4; ++i) { const float l = -W + 1.3f + (W * 2.f - 2.6f) / 3.f * float(i); aceso(cu + l, vf + s * 1.38f, 0.75f, 0.03f, 0.6f, 2.3f, mistura(PROD[std::size_t((i * 3 + 1) % 8)], PRETO, 0.25f)); B(l, 1.33f, 0.5f, 0.02f, 0.75f, 1.1f, QUENTE); B(l + 0.1f, 1.33f, 0.28f, 0.02f, 1.3f, 2.0f, PROD[std::size_t((i * 5 + 2) % 8)]); }
    else for (int i = 0; i < 5; ++i) { const float l = -W + 1.0f + (W * 2.f - 2.f) / 4.f * float(i); const Color c = PROD[hashU(unsigned(k * 9 + i)) & 7u]; if (j.tipo == DadosShopping::ROUPA) { B(l, 0.75f, 0.13f, 0.09f, 0.1f, 0.85f, j.cor); B(l, 0.75f, 0.2f, 0.11f, 0.85f, 1.42f, c); B(l, 0.75f, 0.08f, 0.09f, 1.48f, 1.72f, Color{226, 210, 194, 255}); } else { B(l, 0.8f, 0.32f, 0.3f, 0, 0.6f + 0.2f * float(i % 2), CLARO); B(l, 0.8f, 0.18f, 0.12f, 0.6f + 0.2f * float(i % 2), 0.95f + 0.2f * float(i % 2), c); } }
    B(0, 1.42f, 1.1f, 0.02f, 1.75f, 2.1f, CLARO); q.placa(cu, vf + s * 1.38f, 1.93f, 0, -s, 0.2f, j.cor, j.tipo == DadosShopping::CINEMA || j.tipo == DadosShopping::BOLICHE ? "EM BREVE" : "VOLTO JÁ");
  } else if (j.tipo != DadosShopping::CINEMA && j.tipo != DadosShopping::ESCADA) recheio(j, cu, vf, s, W, D);
  // público: um olhando a vitrine e, na loja aberta, um lá dentro
  const int n = corr[fundo][fundo ? (k == 0 ? 0 : k == 1 ? 1 : k == 2 ? 3 : k == 3 ? 4 : k == 4 ? 6 : 7) : k - 6 + (k > 8 ? 2 : 0)]; q.posto(Papel::VITRINE, Planta::EM_PE, cu - W + 1.4f, vf - s * 1.1f, 0, s, n); if (gente > 1) q.posto(Papel::VITRINE, Planta::EM_PE, cu + W - 1.4f, vf - s * 1.2f, 0.2f, s, n);
  if (aberta && !j.comida()) { const int m = q.no(cu, vf + s * 0.9f); q.liga(n, m); q.posto(Papel::VITRINE, Planta::EM_PE, cu + meia - 0.5f, vf + s * 1.55f, 1, 0.2f, m); }
}
/** Saguão do cinema (cartazes, bilheteria e pipoca) e a sala atrás dele: tela, corredor em rampa, fileiras e poltronas. */
void Piso::cinema(const DadosShopping::Loja &j, const std::array<DadosShopping::Centro::Cartaz, 3> &filmes) {
  constexpr Color VELUDO{122, 26, 36, 255}, CARPETE{74, 26, 32, 255}, PAREDE{62, 44, 50, 255}, PAINEL{88, 58, 60, 255}, TETO{40, 36, 44, 255}; const float cu = 15.f;
  // ---- saguão: tapete até a porta, cartazes acesos, bilheteria à direita e pipoca no fundo
  o.caixa(11.1f, 26.1f, 0.62f, 3.9f, 0, 0.012f, VELUDO); o.caixa(12.6f, 23.0f, 2.1f, 0.62f, 0, 0.011f, VELUDO);
  struct R { float v0, v1, y0, y1; Color c; }; constexpr Color AZUL{31, 63, 122, 255}, PELE{206, 156, 118, 255}, AREIA{222, 150, 70, 255}, NOITE{24, 26, 44, 255}, VERM{206, 48, 52, 255};
  static const std::pair<const char *, std::vector<R>> FIGURAS[] = { // desenho do cartaz pelo gênero do filme (v a partir do meio, y do chão)
    {"acao", {{-0.24f, 0.24f, 1.15f, 1.62f, AZUL}, {-0.12f, 0.12f, 1.60f, 1.84f, PELE}, {-0.16f, 0.16f, 1.80f, 1.92f, Color{24, 44, 92, 255}}}},
    {"ficcao", {{0.08f, 0.28f, 1.70f, 1.90f, Color{250, 214, 120, 255}}, {-0.4f, 0.4f, 1.15f, 1.27f, AREIA}, {-0.3f, 0.16f, 1.27f, 1.39f, AREIA}, {-0.2f, 0.04f, 1.39f, 1.51f, AREIA}, {-0.11f, -0.05f, 1.51f, 1.68f, NOITE}}},
    {"comedia", {{-0.27f, 0.27f, 1.29f, 1.86f, Color{250, 206, 60, 255}}, {-0.15f, -0.06f, 1.62f, 1.74f, NOITE}, {0.06f, 0.15f, 1.62f, 1.74f, NOITE}, {-0.17f, 0.17f, 1.40f, 1.50f, VERM}}},
    {"terror", {{-0.4f, 0.4f, 1.15f, 2.0f, NOITE}, {-0.2f, -0.07f, 1.58f, 1.66f, VERM}, {0.07f, 0.2f, 1.58f, 1.66f, VERM}}},
    {"animacao", {{-0.3f, -0.02f, 1.2f, 1.48f, VERM}, {0.02f, 0.3f, 1.2f, 1.48f, AZUL}, {-0.14f, 0.14f, 1.5f, 1.78f, Color{70, 160, 90, 255}}}},
    {"romance", {{-0.26f, -0.03f, 1.55f, 1.80f, VERM}, {0.03f, 0.26f, 1.55f, 1.80f, VERM}, {-0.2f, 0.2f, 1.42f, 1.62f, VERM}, {-0.09f, 0.09f, 1.30f, 1.42f, VERM}}},
    {"drama", {{-0.16f, 0.16f, 1.50f, 1.80f, Color{240, 120, 70, 255}}, {-0.4f, 0.4f, 1.15f, 1.52f, Color{52, 110, 140, 255}}}}};
  const auto figura = [&](float v, const std::string &genero) { p.m.mat = Mat::LUZ_INTERIOR; for (const auto &[g, rs] : FIGURAS) if (genero == g) { float d = 10.12f; for (const R &r : rs) o.faceU(d += 0.004f, 1, v + r.v0, v + r.v1, r.y0, r.y1, r.c); } p.m.mat = Mat::INTERIOR; };
  for (int i = 0; i < 3; ++i) { const float v = 23.6f + 2.1f * float(i); const Color c = PROD[std::size_t((i * 3 + 1) % 8)]; p.m.mat = Mat::LUZ_INTERIOR; o.faceU(10.1f, 1, v - 0.62f, v + 0.62f, 0.7f, 2.4f, mistura(c, PRETO, 0.35f)); o.faceU(10.11f, 1, v - 0.4f, v + 0.4f, 1.15f, 2.0f, mistura(c, QUENTE, 0.4f)); p.m.mat = Mat::INTERIOR; o.caixa(10.12f, v, 0.03f, 0.68f, 0.62f, 0.7f, j.cor2); o.caixa(10.12f, v, 0.03f, 0.68f, 2.4f, 2.48f, j.cor2); const auto &t = filmes[std::size_t(i)]; const char *nome = t.nome.empty() ? "EM BREVE" : t.nome.c_str(); figura(v, t.genero); q.placa(10.16f, v, 0.94f, 1, 0, std::min(0.15f, 2.1f / float(std::max<std::size_t>(1, std::strlen(nome)))), WHITE, nome); }
  o.caixa(18.2f, 24.9f, 0.34f, 1.7f, 0, 1.0f, j.cor, true); o.caixa(18.2f, 24.9f, 0.4f, 1.76f, 1.0f, 1.05f, CLARO); aceso(17.84f, 24.9f, 0.01f, 1.5f, 0.3f, 0.6f, j.cor2); o.caixa(18.2f, 25.6f, 0.14f, 0.17f, 1.05f, 1.32f, PRETO); aceso(19.8f, 24.9f, 0.03f, 1.7f, 1.7f, 2.6f, mistura(j.cor, PRETO, 0.3f)); q.placa(19.74f, 24.9f, 2.36f, -1, 0, 0.2f, j.cor2, "INGRESSOS"); q.placa(19.74f, 24.9f, 1.98f, -1, 0, 0.13f, CLARO, "MATINÊ ATÉ 17 H");
  q.posto(Papel::VENDEDOR, Planta::EM_PE, 19.05f, 24.9f, -1, 0, -1); q.acao(AcaoSala::BALCAO + numero(andar, j.vaga), 17.15f, 24.9f, 1.5f, "[E] comprar ingresso");
  o.caixa(16.0f, 28.0f, 2.6f, 0.34f, 0, 1.0f, Color{178, 32, 38, 255}, true); o.caixa(16.0f, 28.0f, 2.66f, 0.4f, 1.0f, 1.05f, CLARO); for (int i = 0; i < 9; ++i) o.caixa(13.7f + 0.57f * float(i), 27.65f, 0.14f, 0.012f, 0.1f, 0.95f, CLARO);
  o.caixa(17.6f, 28.0f, 0.42f, 0.3f, 1.05f, 1.2f, Color{196, 36, 40, 255}); aceso(17.6f, 28.0f, 0.38f, 0.26f, 1.2f, 1.5f, Color{250, 232, 178, 255}); for (const float a : {-0.4f, 0.4f}) o.caixa(17.6f + a, 28.0f, 0.02f, 0.28f, 1.2f, 1.9f, METAL); o.caixa(17.6f, 28.0f, 0.44f, 0.32f, 1.9f, 2.05f, Color{196, 36, 40, 255}); for (int i = 0; i < 4; ++i) o.caixa(14.2f + 0.3f * float(i), 28.0f, 0.07f, 0.07f, 1.05f, 1.27f, i % 2 ? CLARO : Color{196, 36, 40, 255});
  aceso(16.4f, 29.85f, 2.4f, 0.03f, 1.8f, 2.55f, Color{150, 28, 34, 255}); q.placa(16.4f, 29.8f, 2.18f, 0, -1, 0.3f, Color{255, 222, 120, 255}, "PIPOCA"); q.posto(Papel::VENDEDOR, Planta::EM_PE, 15.6f, 28.95f, 0, -1, -1); q.acao(AcaoSala::PIPOCA, 15.6f, 26.95f, 1.5f, "[E] pedir pipoca");
  aceso(Sala::PORTA_U + 0.02f, 29.86f, 0.62f, 0.03f, 2.28f, 2.62f, j.cor2); q.placa(Sala::PORTA_U + 0.02f, 29.8f, 2.45f, 0, -1, 0.22f, j.cor, "SALA 1"); q.posto(Papel::VENDEDOR, Planta::EM_PE, 12.25f, 29.2f, -0.6f, -1, -1); // lanterninha, ao lado da porta
  // ---- sala
  using Sala::U0, Sala::U1, Sala::V0, Sala::V1, Sala::ALTO, Sala::PORTA_U, Sala::PORTA_L, Sala::CORREDOR, Sala::TELA_U, Sala::TELA_W, Sala::TELA_H, Sala::TELA_Y, Sala::FILEIRAS, Sala::POLTRONAS, Sala::FILA0, Sala::PASSO, Sala::SOBE_FILA, Sala::ASSENTO0, Sala::ASSENTO; const float um = (U0 + U1) * 0.5f, alto = float(FILEIRAS - 1) * SOBE_FILA, fim = FILA0 + PASSO * float(FILEIRAS - 1);
  piso(U0, U1, 29.95f, V1, CARPETE, 0.002f); forro(U0, U1, V0, V1, ALTO, TETO); q.parede(U0, V0, U1, V0, PAREDE, PAREDE, {PORTA_U - U0}, ALTO, PORTA_L); q.parede(U0, V1, U1, V1, PAREDE, PAREDE, {}, ALTO); for (const float u : {U0, U1}) q.parede(u, V0, u, V1, PAREDE, PAREDE, {}, ALTO);
  o.caixa(TELA_U, V0 + 0.1f, TELA_W * 0.5f + 0.16f, 0.03f, TELA_Y - 0.16f, TELA_Y + TELA_H + 0.16f, Color{16, 16, 18, 255}); o.caixa(TELA_U, V0 + 0.12f, TELA_W * 0.5f, 0.03f, TELA_Y, TELA_Y + TELA_H, Color{206, 206, 212, 255}); { const Vector3 t = q.f.p(TELA_U, V0 + 0.17f, o.y0 + TELA_Y + TELA_H * 0.5f); p.telas.push_back({t.x, t.y, t.z, q.f.yaw(0, 1), TELA_W, TELA_H}); }
  o.caixa(TELA_U, V0 + 0.55f, TELA_W * 0.5f + 0.3f, 0.45f, 0, 0.5f, escurecer(CARPETE, 0.7f), true); for (const float s : {-1.f, 1.f}) o.caixa(TELA_U + s * (TELA_W * 0.5f + 0.42f), V0 + 0.22f, 0.24f, 0.12f, 0.5f, 6.6f, VELUDO); // palco e cortinas
  for (const float u : {U0 + 0.09f, U1 - 0.09f}) for (int i = 0; i < 6; ++i) { const float v = 32.6f + 2.2f * float(i), y = i >= 2 ? 0.32f * float(i) * 0.9f : 0.f; o.caixa(u, v, 0.05f, 0.85f, 1.0f + y, 5.6f, PAINEL); o.caixa(u + (u < um ? 0.09f : -0.09f), v + 1.1f, 0.05f, 0.09f, 2.3f + y, 2.6f + y, Color{255, 226, 168, 255}); }
  for (int i = 0; i < 3; ++i) for (const float u : {13.4f, 17.4f, 21.4f}) o.caixa(u, 33.5f + 4.6f * float(i), 0.5f, 0.12f, ALTO - 0.06f, ALTO - 0.02f, Color{255, 238, 204, 255});
  { const auto R = [&](float v, float y) { return std::array{P(U0, y, v), P(CORREDOR, y, v)}; }; const auto a = R(FILA0, 0.004f), b = R(fim, alto), c = R(V1, alto); for (const auto &[m, n] : {std::pair{a, b}, std::pair{b, c}}) for (int g = 0; g < 2; ++g) { o.colTri(m[0], g ? n[0] : m[1], g ? m[1] : n[0]); o.colTri(m[1], g ? n[0] : n[1], g ? n[1] : n[0]); } } // rampa em que se pisa; os degraus são desenho
  for (int r = 0; r < FILEIRAS; ++r) {
    const float v = FILA0 + PASSO * float(r), h = SOBE_FILA * float(r), ate = r == FILEIRAS - 1 ? V1 : v + PASSO * 0.5f, de = v - PASSO * 0.5f, cu2 = (CORREDOR + U1) * 0.5f; if (r) o.caixa(cu2, (de + ate) * 0.5f, (U1 - CORREDOR) * 0.5f, (ate - de) * 0.5f, 0, h, CARPETE, true);
    if (r) { const float ca = (U0 + CORREDOR) * 0.5f, l = (CORREDOR - U0) * 0.5f; o.caixa(ca, v - PASSO * 0.25f, l, PASSO * 0.25f, 0, h - 0.08f, CARPETE); o.caixa(ca, (v + ate) * 0.5f, l, (ate - v) * 0.5f, 0, r == FILEIRAS - 1 ? h : h + 0.08f, CARPETE); aceso(ca, de + 0.02f, l * 0.9f, 0.012f, h - 0.1f, h - 0.075f, Color{120, 88, 40, 255}); }
    const float w = ASSENTO * float(POLTRONAS), m = ASSENTO0 + ASSENTO * (float(POLTRONAS) - 1.f) * 0.5f; barra(m, v + 0.12f, w * 0.5f, 0.24f, h, h + 0.98f);
    for (int s = 0; s < POLTRONAS; ++s) { const float u = ASSENTO0 + ASSENTO * float(s); o.caixa(u, v, 0.27f, 0.25f, h + 0.16f, h + 0.45f, VELUDO); o.caixa(u, v + 0.29f, 0.28f, 0.07f, h + 0.2f, h + 1.02f, s % 2 ? VELUDO : escurecer(VELUDO, 0.9f)); o.caixa(u - 0.33f, v + 0.02f, 0.035f, 0.26f, h, h + 0.64f, PRETO); } o.caixa(ASSENTO0 + ASSENTO * (float(POLTRONAS) - 0.54f), v + 0.02f, 0.035f, 0.26f, h, h + 0.64f, PRETO);
    q.placa(ASSENTO0 - 0.38f, v + 0.02f, h + 0.48f, -1, 0, 0.2f, Color{255, 214, 130, 255}, std::array{"A", "B", "C", "D", "E", "F"}[std::size_t(r)]);
  }
  const auto cadeira = [&](int r, int s, std::uint8_t papel) { q.posto(papel, Planta::SENTADO, ASSENTO0 + ASSENTO * float(s), FILA0 + PASSO * float(r), 0, -1, -1, SOBE_FILA * float(r)); };
  for (const int r : {0, 2, 5}) { cadeira(r, 6, Papel::POLTRONA); const Vector3 a = q.f.p(ASSENTO0 + ASSENTO * 6.f, FILA0 + PASSO * float(r) - 0.62f, o.y0 + SOBE_FILA * float(r)); p.acoes.push_back({a.x, a.z, 0.85f, AcaoSala::POLTRONA, "[E] sentar na poltrona", a.y}); } // A7, C7 e F7
  constexpr int QUEM[][2] = {{3, 6}, {1, 4}, {2, 9}, {4, 7}, {1, 8}, {3, 2}, {2, 10}, {4, 4}, {0, 9}, {3, 9}, {5, 9}, {1, 11}, {4, 10}, {3, 5}}; for (const auto &c : QUEM) cadeira(c[0], c[1], Papel::PLATEIA);
  (void)cu;
}
}

bool PlantaShopping::montar(const DadosShopping &d, int centro, const Moldura &f, float y, Planta &p, bool comSala, float garagem, bool comAla) {
  const auto &c = d.centro[std::size_t(centro)]; if (!c.ok()) return false;
  const bool chique = centro == 0; const int n = int(c.andares.size()); p = Planta{}; p.tipo = Planta::SHOPPING; p.nome = c.nome.c_str(); p.classe = c.andares[0].nome.c_str(); p.postos.reserve(1200);
  const Color par = chique ? Color{238, 234, 226, 255} : Color{232, 226, 212, 255}, chao = chique ? Color{226, 220, 208, 255} : Color{214, 206, 190, 255};
  p.ala = comAla; int antes[2] = {-1, -1};
  for (int a = 0; a < n; ++a) { std::array<int, 3> liga{-1, -1, -1}; // nó da primeira ala que encosta na nova, e os dela
    for (int w = 0; w < (comAla ? 2 : 1); ++w) { // a primeira ala e a nova, deslocada
      const auto &an = c.andares[std::size_t(a)]; const bool nova = w == 1; Mestre q(p, nova ? naAla(f, centro) : f, y + SOBE * float(a)); const bool ultimo = a == n - 1; const float forro = SOBE - ESPESSURA; // embaixo de outro andar o forro não passa da laje
      const float hNova = ultimo ? 5.2f : forro, hVelha = nova ? hNova : chique ? std::min(4.4f, forro) : 3.5f;
      Piso s{q, q.o, p, an, a == 0, ultimo, chique, comSala && !nova, a || nova ? 0.f : garagem, a, centro, nova, comAla, par, chao, Color{246, 246, 242, 255}, hVelha, hNova, ultimo ? 4.6f : forro};
      const auto minha = [&](const DadosShopping::Loja &l) { return (l.vaga >= DadosShopping::POR_ALA) == nova; };
      s.casca(); s.corredores(); s.meio(); s.saguao(); bool comida = false; for (const auto &l : an.lojas) comida = comida || (minha(l) && l.tipo == DadosShopping::LANCHE); // andar com lanchonete tem a praça das mesas
      if (comida) s.praca(); for (const auto &l : an.lojas) if (minha(l)) { s.loja(l, l.vaga % 2 ? 1 : 2); if (l.tipo == DadosShopping::CINEMA && s.abre(l)) { s.cinema(l, c.filmes); p.cinema = true; } }
      if (nova) { if (centro == 0) { if (liga[0] >= 0) q.liga(liga[0], s.meioAla); } else q.liga(liga[1], s.corr[0][0]); } else { liga[0] = s.fimGaleria; liga[1] = s.corr[1][7]; }
      if (a) { // as duas faixas da escada, cada uma no seu sentido
        const float E0 = LANCE[a - 1][0], E1 = LANCE[a - 1][1]; const auto vai = [&](int de, int para) { p.idas.push_back(std::uint16_t(de)); p.idas.push_back(std::uint16_t(para)); }; int b[2], t[2];
        for (int k = 0; k < 2; ++k) { b[k] = q.no(E0, V[k], -SOBE); t[k] = q.no(E1, V[k]); q.liga(b[k], antes[w]); q.liga(t[k], s.escada); } vai(b[0], t[0]); vai(t[1], b[1]);
      }
      antes[w] = s.escada;
    }
  }
  { const Vector3 e = f.p(0, 2.2f, y + 0.1f); p.entrada = e; p.entradaYaw = f.yaw(0, 1); }
  // luz de lâmpada gravada na cor: cada lado um tom, pé da parede mais escuro
  MeshData &m = p.m; for (std::size_t i = 0; i < m.verts(); ++i) if (m.inf[i * 2] == Mat::INTERIOR) {
    const float nu = std::fabs(m.nrm[i * 3] * f.ex + m.nrm[i * 3 + 2] * f.ez), ny = m.nrm[i * 3 + 1], r = std::max(0.f, m.pos[i * 3 + 1] - y), h = std::clamp((r - SOBE * std::floor((r + 0.2f) / SOBE)) / 3.6f, 0.f, 1.f), k = ny > 0.5f ? 0.92f : ny < -0.5f ? 0.98f : (0.94f - 0.14f * nu) * (0.80f + 0.24f * std::sqrt(h));
    for (int q = 0; q < 3; ++q) m.col[i * 4 + std::size_t(q)] = (unsigned char)(std::min(255.f, float(m.col[i * 4 + std::size_t(q)]) * k));
  }
  if (int(p.nos.size()) > Planta::MAX_NOS) TraceLog(LOG_WARNING, "RJ: shopping com nós demais: %d", int(p.nos.size()));
  Plantas::caminhos(p); return true;
}
