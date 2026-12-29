#include "world/GaragemShopping.hpp"
#include "world/Canteiro.hpp"
#include "world/PlantaShopping.hpp"
/**
 *   w: 0 ── rampa ── parede ── cancelas ─────────────── vagas ─────────────── cruzamento ── motos e escada
 *   a=0   ┌───────────┬──────┬──────────────── fila A ──────[elevador]──────────────────────┐
 *   8,4   │ ENTRADA → │  ▌   │ pista 1 →                                                     │
 *         │ (jardim)  │      │  fila B │ fila C (de costas)            │  ↕  │ motos         │
 *   24,6  │ SAÍDA   ← │  ▌   │ pista 2 ←                               │     │ escada        │
 *   29    └───────────┴──────┴───────────────────────────────────────────────────────────────┘
 */
namespace GaragemShopping {
using namespace CoresPatio;
Plano planejar(const Moldura &m, std::array<float, 2> fora, float chao, const PatioShopping::Livre &livre, const PatioShopping::Altura &altura) {
  Plano g; const float parede = std::max(fora[0], fora[1]); g.parede = parede; g.batente = {parede - fora[0], parede - fora[1]}; float perto = 24.f; for (float a = 0; a <= COMP; a += 1.f) for (float d = 1.f; d < perto; d += 0.5f) { const Vector3 q = m.p(parede - d, V0 + a, 0); if (!livre(q.x, q.z)) { perto = d - 0.5f; break; } }
  if (perto < 6.f || perto > 23.f) return g; // sem espaço para a rampa, ou sem rua por perto
  float media = 0, lo = 1e9f, hi = -1e9f; for (const float v : g.porta) { const Vector3 q = m.p(parede - perto, v, 0); const float h = altura(q.x, q.z); media += h * 0.5f; lo = std::min(lo, h); hi = std::max(hi, h); }
  g.piso = std::clamp(media + 0.4f, chao - 12.f, chao - ALTO - 0.7f); g.frente = perto; g.ok = std::max(std::fabs(g.piso - lo), std::fabs(g.piso - hi)) / (perto - 1.f) < 0.3f; return g; // até 30%: o carro sobe
}

void montar(const Plano &g, const Moldura &m, const char *andar, const PatioShopping::Rua &rua, const PatioShopping::Altura &altura, Patio &p, MeshData &dentro) {
  constexpr float L30 = PlantaShopping::L, A = COMP; const float D = g.frente, G = g.piso; const Vector3 o0 = m.p(g.parede, V0, 0);
  p.f = {o0.x, o0.z, m.ix, m.iz, -m.ex, -m.ez}; p.u0 = 0; p.w0 = -D; p.L = A; p.fundo = D + L30 - g.parede - 0.1f; p.coberto = true; p.porta = D; p.cancela = D + 4.2f; p.meio = {g.porta[0] - V0, g.porta[1] - V0}; const float F = p.fundo, E = p.cancela;
  const auto W = [&](float u) { return u - g.parede + D; }; // u da planta → w
  // ---- piso: rampa reta da rua até a porta e plano lá dentro. A mesma grade no desenho e na colisão ----
  const int NA = 14, NW = int(F / 1.5f); const float passo = F / float(NW), fim = D - passo; { auto r = std::make_shared<Terrain::Rampa>(); r->area = {p.f.ox, p.f.oz, p.f.ex, p.f.ez, p.f.ix, p.f.iz, 0, A, -(p.w0 + F), -p.w0, 0}; r->nu = NA; r->nv = NW; r->h.resize(std::size_t((NA + 1) * (NW + 1)));
    for (int i = 0; i <= NA; ++i) { const Vector3 q = p.p(A * float(i) / float(NA), 0); const float h0 = altura(q.x, q.z); for (int j = 0; j <= NW; ++j) r->h[std::size_t(j * (NA + 1) + i)] = h0 + (G - h0) * std::min(1.f, passo * float(j) / fim); } p.piso = std::move(r); }
  p.cortes.push_back({p.f.ox, p.f.oz, p.f.ex, p.f.ez, p.f.ix, p.f.iz, 0, A, -(p.w0 + W(-L30) + 0.1f), -p.w0, 0}); // só a rampa corta o relevo aqui; embaixo do prédio, quem corta é a planta
  Canteiro c{p}; MeshData &s = p.solo, &b = p.obra; constexpr Color CIMENTO{156, 156, 152, 255}, PAREDE{214, 212, 204, 255}, TETO{120, 122, 124, 255}, VIGA{146, 147, 146, 255}, VERDE_A{34, 104, 96, 255}, OURO{214, 176, 104, 255}, CANO{182, 52, 44, 255}, LUZ{255, 246, 226, 255};
  for (int j = 0; j < NW; ++j) for (int i = 0; i < NA; ++i) {
    const auto pt = [&](int x, int y) { return p.p(A * float(x) / float(NA), passo * float(y), p.piso->h[std::size_t(y * (NA + 1) + x)]); }; const Vector3 q[4] = {pt(i, j), pt(i + 1, j), pt(i + 1, j + 1), pt(i, j + 1)}; const bool fora = passo * float(j) < D; MeshData &onde = fora ? s : dentro; onde.mat = fora ? Mat::ASFALTO : Mat::INTERIOR; onde.param = 0; constexpr Vector2 Z{40, 0};
    const auto tri = [&](const Vector3 &x, const Vector3 &y, const Vector3 &z) { const Color cor = fora ? PISO : CIMENTO; if (Vector3CrossProduct(Vector3Subtract(y, x), Vector3Subtract(z, x)).y > 0) onde.triUV(x, y, z, Z, Z, Z, cor); else onde.triUV(x, z, y, Z, Z, Z, cor); const auto k = std::uint32_t(p.cv.size() / 3); for (const Vector3 &v : {x, y, z}) p.cv.insert(p.cv.end(), {v.x, v.y, v.z}); p.ci.insert(p.ci.end(), {k, k + 1, k + 2, k, k + 2, k + 1}); };
    tri(q[0], q[1], q[2]); tri(q[0], q[2], q[3]);
  }
  s.mat = Mat::LISO; s.param = 0;
  // ---- lá fora: ligação com a rua, arrimos dos lados, canteiro no meio, placas ----
  for (int k = 0; k < 2; ++k) { const float a = p.meio[std::size_t(k)]; float d = 0.5f; while (d < 12.f) { const Vector3 q = p.p(a, -d); if (rua(q.x, q.z)) break; d += 0.5f; } d += 0.6f; s.mat = Mat::ASFALTO; constexpr int N = 6; for (int i = 0; i < N; ++i) { const float t0 = -d * float(i) / N, t1 = -d * float(i + 1) / N;
      const auto pt = [&](float x, float w) { const Vector3 q = p.p(x, w); return Vector3{q.x, altura(q.x, q.z) + 0.02f + 0.11f * std::min(1.f, -w / (d - 0.5f)), q.z}; }; const Vector3 q[4] = {pt(a - 3.f, t0), pt(a + 3.f, t0), pt(a + 3.f, t1), pt(a - 3.f, t1)}; s.quadOut(q[0], q[1], q[2], q[3], PISO, {q[0].x, q[0].y - 5, q[0].z}); } s.mat = Mat::LISO; }
  for (const float a : {0.f, A}) for (float w = 0; w < D - 0.1f; w += 1.5f) { const float w1 = std::min(D, w + 1.5f), wm = (w + w1) * 0.5f; const Vector3 q = p.p(a + (a > 0 ? 0.4f : -0.4f), wm); const float h = altura(q.x, q.z) - p.alto(a, wm); c.caixa(a - 0.12f, a + 0.12f, w, w1, std::min(0.f, h) - 1.2f, std::max(0.f, h) + 0.8f, MURO); }
  const float ja = p.meio[0] + 3.4f, jb = p.meio[1] - 3.4f; for (float w = 1.5f; w < D - 1.6f; w += 1.5f) { const float w1 = std::min(D - 1.5f, w + 1.5f); c.caixa(ja, jb, w, w1, -0.9f, 0.22f, MURO); c.caixa(ja + 0.2f, jb - 0.2f, w, w1, 0.2f, 0.27f, Color{74, 118, 58, 255}, false); }
  c.seta(p.meio[0], D * 0.5f, 0, 1); c.seta(p.meio[1], D * 0.5f, 0, -1);
  c.placa((p.meio[0] + p.meio[1]) * 0.5f, D - 0.2f, PORTA_ALTO + 0.75f, true, "ESTACIONAMENTO", 0.8f); c.placa(p.meio[0], D - 0.2f, PORTA_ALTO + 0.12f, true, "ENTRADA", 0.42f); c.placa(p.meio[1], D - 0.2f, PORTA_ALTO + 0.12f, true, "SAÍDA", 0.42f);
  // ---- casca de dentro: paredes com faixa verde, teto com vigas, canos e luminárias ----
  Patio aux; aux = p; aux.solo = {}; aux.obra = {}; aux.cv.clear(); aux.ci.clear(); aux.placas.clear(); // o que é de dentro vai para outra malha, com outro material
  Canteiro d{aux}; const auto K = [&](float a0, float a1, float w0, float w1, float y0, float y1, Color cor, bool solida = true) { d.caixa(a0, a1, w0, w1, y0, y1, cor, solida, Mat::INTERIOR); }; const auto luz = [&](float a0, float a1, float w0, float w1, float y0, float y1, Color cor) { d.caixa(a0, a1, w0, w1, y0, y1, cor, false, Mat::LUZ_INTERIOR); };
  const float poco = W(20.f), po = 23.65f /* a do poço da escada */; const auto parede = [&](float a0, float a1, float w0, float w1) { const float h = 0.02f; K(a0, a1, w0, w1, 0, ALTO, PAREDE); K(a0 - h, a1 + h, w0 - h, w1 + h, 0.9f, 1.35f, VERDE_A, false); K(a0 - h, a1 + h, w0 - h, w1 + h, 1.35f, 1.42f, OURO, false); K(a0 - h, a1 + h, w0 - h, w1 + h, 0, 0.12f, ESCURO, false); };
  parede(-0.15f, 0, D + 0.1f, F); parede(A, A + 0.15f, D + 0.1f, poco); parede(0, po, F - 0.15f, F); { float a = 0; for (const float x : p.meio) { parede(a, x - PORTA_L, D + 0.05f, D + 0.35f); K(x - PORTA_L, x + PORTA_L, D - 0.1f, D + 0.35f, PORTA_ALTO, ALTO, PAREDE); a = x + PORTA_L; } for (int k = 0; k < 2; ++k) if (const float x = p.meio[std::size_t(k)], e = g.batente[std::size_t(k)] + 0.05f; e > 0.1f) { for (const float z : {x - PORTA_L - 0.15f, x + PORTA_L}) K(z, z + 0.15f, D - e, D + 0.1f, 0, PORTA_ALTO, PAREDE); K(x - PORTA_L - 0.15f, x + PORTA_L + 0.15f, D - e, D + 0.1f, PORTA_ALTO, PORTA_ALTO + 0.15f, PAREDE); } /* batentes */ parede(a, A, D + 0.05f, D + 0.35f); }
  K(0, po, D, F, ALTO, ALTO + 0.2f, TETO); K(po, A, D, poco, ALTO, ALTO + 0.2f, TETO); for (float w = W(-22.f); w < F - 1.f; w += 7.8f) K(0, w < poco ? A : po, w - 0.18f, w + 0.18f, ALTO - 0.38f, ALTO, VIGA, false);
  for (const float a : {5.6f, 21.4f}) { K(a - 0.05f, a + 0.05f, D + 0.4f, poco, ALTO - 0.56f, ALTO - 0.46f, CANO, false); K(a + 0.3f, a + 0.55f, D + 0.4f, poco, ALTO - 0.6f, ALTO - 0.4f, Color{168, 172, 176, 255}, false); }
  for (float w = D + 2.f; w < F - 2.f; w += 3.9f) for (const float a : {8.4f, 24.6f}) if (a < 20 || w < poco - 1.f) luz(a - 0.12f, a + 0.12f, w - 0.8f, w + 0.8f, ALTO - 0.3f, ALTO - 0.22f, LUZ); for (float w = W(-18.f); w < W(11.f); w += 7.8f) luz(16.4f, 16.6f, w - 0.8f, w + 0.8f, ALTO - 0.5f, ALTO - 0.42f, LUZ);
  // ---- cancelas: ilha com o muro, passagem de gente na ponta, máquinas ----
  constexpr float V = Patio::VAO; const float e0 = p.meio[0], e1 = p.meio[1]; const auto ilha = [&](float a0, float a1) { K(a0, a1, E - 0.12f, E + 0.12f, 0, 0.75f, MURO); K(a0, a1, E - 0.13f, E + 0.13f, 0.55f, 0.65f, VERDE_A, false); }; ilha(1.2f, e0 - V); ilha(e0 + V, e1 - V); ilha(e1 + V, A - 1.2f); for (const float a : {0.6f, A - 0.6f}) K(a - 0.08f, a + 0.08f, E - 0.08f, E + 0.08f, 0, 0.9f, OURO);
  for (int k = 0; k < 2; ++k) { const float a = p.meio[std::size_t(k)]; for (const float x : {-V, V}) K(a + x - 0.17f, a + x + 0.17f, E - 0.17f, E + 0.17f, 0, 1.05f, AMARELO); d.tinta(a - V, a + V, k ? E + 0.55f : E - 0.85f, k ? E + 0.85f : E - 0.55f, BRANCO); } d.maquinas();
  K(e0 + V + 0.7f, e0 + V + 2.1f, E + 0.5f, E + 2.6f, 0, 1.05f, BRANCO); K(e0 + V + 0.75f, e0 + V + 2.05f, E + 0.55f, E + 2.55f, 1.05f, 2.15f, {120, 168, 184, 255}); K(e0 + V + 0.6f, e0 + V + 2.2f, E + 0.4f, E + 2.7f, 2.15f, 2.4f, VERDE_A, false); // guarita
  const auto ponto = [&](float a, float w) { const Vector3 q = p.p(a, w, p.alto(a, w)); return Patio::Ponto{q.x, q.y, q.z}; }; p.guarita = ponto(e0 + V + 1.4f, E + 1.5f); p.guarda = ponto(e0 + V + 1.4f, E + 3.4f);
  // ---- vagas: fila A na parede da frente, B e C de costas uma para a outra ----
  int quantas[4]{}; constexpr Color FUNDO[Patio::N_TIPOS] = {{0, 0, 0, 0}, {178, 142, 28, 255}, AZUL, VERDE, {0, 0, 0, 0}};
  const auto vaga = [&](float a, float w, Patio::Tipo t, int fila, int para) { // `para` = +1: a frente do carro olha para +a
    const bool moto = t == Patio::MOTO; const float larg = moto ? Patio::MOTO_L : Patio::VAGA, meio = moto ? 1.4f : 2.4f; const Color cor = t && !moto ? AMARELO : BRANCO; for (const float x : {-larg * 0.5f, larg * 0.5f}) d.tinta(a - meio, a + meio, w + x - 0.05f, w + x + 0.05f, cor); if (FUNDO[t].a) d.tinta(a - meio + 1.f, a + meio - 1.f, w - larg * 0.5f + 0.25f, w + larg * 0.5f - 0.25f, FUNDO[t], 0.015f);
    Patio::Vaga q; q.a = a; q.w = w; q.tipo = t; const Vector3 x = p.p(a, w, p.alto(a, w)); q.x = x.x; q.y = x.y; q.z = x.z; q.yaw = p.rumo(float(para), 0); std::snprintf(q.nome, sizeof q.nome, "%.2s-%c%d", andar, "ABCM"[fila], ++quantas[fila]); p.vagas.push_back(q); if (!moto) K(a + float(para) * 2.05f - 0.07f, a + float(para) * 2.05f + 0.07f, w - 0.8f, w + 0.8f, 0, 0.1f, AMARELO, false); }; // batente
  for (float u = -20.5f; u < 28.8f; u += Patio::VAGA) { if (u > 1.9f && u < 11.2f) continue; const Patio::Tipo t = std::fabs(u + 2.3f) < 2.7f ? Patio::PCD : std::fabs(u + 7.5f) < 2.7f ? Patio::IDOSO : u < -17.f ? Patio::ELETRICA : Patio::COMUM; vaga(2.75f, W(u), t, 0, -1); if (t == Patio::ELETRICA) { K(0.05f, 0.3f, W(u) - 0.22f, W(u) + 0.22f, 0.5f, 1.55f, BRANCO, false); luz(0.3f, 0.33f, W(u) - 0.15f, W(u) + 0.15f, 1.0f, 1.4f, VERDE); } }
  for (float u = -20.5f; u < 11.5f; u += Patio::VAGA) { vaga(14.05f, W(u), Patio::COMUM, 1, 1); vaga(19.1f, W(u), Patio::COMUM, 2, -1); }
  for (int k = 0; k < 6; ++k) vaga(13.2f, W(20.4f + Patio::MOTO_L * float(k)), Patio::MOTO, 3, 1);
  for (int k = 0; k < 5; ++k) { const float w = W(-21.8f + 7.8f * float(k)); K(16.28f, 16.87f, w - 0.25f, w + 0.25f, 0, ALTO, PAREDE); K(16.26f, 16.89f, w - 0.27f, w + 0.27f, 0.2f, 1.1f, AMARELO, false); K(16.26f, 16.89f, w - 0.27f, w + 0.27f, 0.45f, 0.65f, ESCURO, false); K(16.26f, 16.89f, w - 0.27f, w + 0.27f, 0.85f, 0.95f, ESCURO, false); if (k < 4) { char t[20]; std::snprintf(t, sizeof t, "%.2s B/C %d-%d", andar, 1 + 3 * k, 3 + 3 * k); c.placa(16.57f, w - 0.3f, 2.1f, true, t, 0.3f); } } // colunas numeradas
  // ---- sentido das pistas ----
  for (float u = -14.f; u < 12.f; u += 10.f) { d.seta(8.4f, W(u), 0, 1); d.seta(24.6f, W(u - 3.f), 0, -1); } d.seta(14.f, W(16.f), 1, 0); d.tinta(20.6f, 20.7f, W(19.2f), F - 0.2f, BRANCO); for (float u = 20.2f; u < 29.f; u += 1.f) d.tinta(5.6f, 11.2f, W(u), W(u) + 0.5f, u > 26.f ? CIMENTO : BRANCO); // travessia da fila A até a escada
  // ---- elevador, totens, manobrista ----
  { const float w = W(8.1f), a = 3.4f - V0; K(a - 1.25f, a + 1.25f, w - 0.85f, w + 0.85f, 0, ALTO, VERDE_A); K(a - 0.8f, a + 0.8f, w - 0.89f, w - 0.85f, 0, 2.2f, METAL, false); K(a - 0.01f, a + 0.01f, w - 0.9f, w - 0.88f, 0, 2.2f, ESCURO, false); luz(a - 0.3f, a + 0.3f, w - 0.9f, w - 0.87f, 2.32f, 2.52f, {255, 190, 90, 255}); p.elevador = ponto(a, w - 1.9f); c.placa(a, w - 0.95f, 2.65f, true, "ELEVADOR", 0.3f); K(0.3f, 5.2f, W(3.4f), W(7.2f), 0, 0.02f, Color{196, 188, 172, 255}, false); }
  const auto totem = [&](float a, float w) { K(a - 0.35f, a + 0.35f, w - 0.28f, w + 0.28f, 0, 1.6f, VERDE_A); luz(a - 0.22f, a + 0.22f, w - 0.31f, w - 0.27f, 0.95f, 1.45f, {214, 240, 226, 255}); K(a - 0.8f, a + 0.8f, w - 0.1f, w + 0.1f, 2.2f, 2.7f, FAIXA_MINI, false); K(a - 0.05f, a + 0.05f, w - 0.05f, w + 0.05f, 1.6f, ALTO, METAL, false); c.placa(a, w - 0.12f, 2.3f, true, "PAGUE AQUI", 0.28f); return ponto(a, w - 0.95f); };
  p.totem = totem(18.2f, W(23.2f)); p.totem2 = totem(0.8f, W(5.2f));
  K(21.6f, 23.2f, W(20.6f), W(21.2f), 0, 1.02f, OURO); K(21.55f, 23.25f, W(20.55f), W(21.25f), 1.02f, 1.07f, BRANCO, false); p.manobrista = ponto(22.4f, W(21.9f)); c.placa(22.4f, W(20.5f), 1.3f, true, "MANOBRISTA", 0.26f); p.entrega = ponto(24.6f, W(15.f));
  // ---- luz de lâmpada gravada na cor, como na planta das lojas ----
  dentro.mat = Mat::INTERIOR; { const auto junta = [](MeshData &x, const MeshData &y) { x.pos.insert(x.pos.end(), y.pos.begin(), y.pos.end()); x.nrm.insert(x.nrm.end(), y.nrm.begin(), y.nrm.end()); x.uv.insert(x.uv.end(), y.uv.begin(), y.uv.end()); x.inf.insert(x.inf.end(), y.inf.begin(), y.inf.end()); x.col.insert(x.col.end(), y.col.begin(), y.col.end()); }; for (std::size_t i = 0; i < aux.solo.verts(); ++i) aux.solo.inf[i * 2] = Mat::INTERIOR; junta(dentro, aux.solo); junta(dentro, aux.obra); }
  for (std::size_t i = 0; i < dentro.verts(); ++i) if (dentro.inf[i * 2] == Mat::INTERIOR) { const float nu = std::fabs(dentro.nrm[i * 3] * m.ex + dentro.nrm[i * 3 + 2] * m.ez), ny = dentro.nrm[i * 3 + 1], h = std::clamp((dentro.pos[i * 3 + 1] - G) / ALTO, 0.f, 1.f), k = ny > 0.5f ? 0.86f : ny < -0.5f ? 0.80f : (0.90f - 0.14f * nu) * (0.76f + 0.24f * std::sqrt(h)); for (int q = 0; q < 3; ++q) dentro.col[i * 4 + std::size_t(q)] = (unsigned char)(float(dentro.col[i * 4 + std::size_t(q)]) * k); }
  { const auto k = std::uint32_t(p.cv.size() / 3); p.cv.insert(p.cv.end(), aux.cv.begin(), aux.cv.end()); for (const std::uint32_t i : aux.ci) p.ci.push_back(i + k); }
  (void)b;
}
}
