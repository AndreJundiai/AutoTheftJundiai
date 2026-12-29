#include "world/PatioShopping.hpp"
#include "world/Canteiro.hpp"
#include "raymath.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace PatioShopping {
using namespace CoresPatio;

bool montar(const Moldura &f, const Livre &livre, const Rua &rua, const Altura &altura, Patio &p) {
  // ---- onde cabe: grade de 1 m na frente da fachada, com soma acumulada para testar cada retângulo de uma vez ----
  constexpr int U = 90, W = 60, NU = 2 * U + 1; static_assert(NU > 0); std::vector<int> soma(std::size_t((NU + 1) * (W + 1)), 0); std::vector<char> pista(std::size_t(NU * W), 0);
  const auto S = [&](int i, int j) -> int & { return soma[std::size_t(j * (NU + 1) + i)]; };
  for (int j = 0; j < W; ++j) for (int i = 0; i < NU; ++i) { const Vector3 q = f.p(float(i - U), -float(j), 0); pista[std::size_t(j * NU + i)] = rua(q.x, q.z); S(i + 1, j + 1) = S(i, j + 1) + S(i + 1, j) - S(i, j) + (livre(q.x, q.z) ? 0 : 1); }
  const auto temRua = [&](int u, int w0) { for (int d = 1; d <= 9 && w0 - d >= 0; ++d) if (const int i = u + U; i >= 0 && i < NU && pista[std::size_t((w0 - d) * NU + i)]) return d; return 0; }; // m da beira do pátio até o asfalto da rua
  float nota = -1e9f; int mu = 0, mw = 0, ml = 0; const int D = int(Patio::FUNDO);
  for (int l = 68; l >= 38; l -= 2) for (int w = 5; w + D < W; ++w) for (int u = -U; u + l <= U; ++u) {
    const int i = u + U, ocupado = S(i + l + 1, w + D + 1) - S(i, w + D + 1) - S(i + l + 1, w) + S(i, w); if (ocupado) continue;
    if (!temRua(u + 3, w) || !temRua(u + l - 3, w)) continue;
    const float perto = float(std::max({0, u - 2, -(u + l) + 2})), n = float(l) - perto * 1.2f - float(w) * 0.8f; if (n <= nota) continue; // comprido, perto da porta e da fachada
    float lo = 1e9f, hi = -1e9f; for (int a = 0; a <= l; a += 6) for (int b = 0; b <= D; b += 11) { const Vector3 q = f.p(float(u + a), -float(w + b), 0); const float h = altura(q.x, q.z); lo = std::min(lo, h); hi = std::max(hi, h); } if (hi - lo > 4.f) continue; // ladeira
    nota = n; mu = u; mw = w; ml = l;
  }
  if (nota < -1e8f) return false;
  p.f = f; p.fundo = Patio::FUNDO; p.cancela = Patio::CANCELA; p.meio = {3.f, float(ml) - 3.f}; p.u0 = float(mu); p.w0 = float(mw); p.L = float(ml); const float L = p.L, F = Patio::FUNDO, P = Patio::FAIXA;
  // ---- piso: grade de 2 m, igual no desenho e na colisão. Encosta no relevo na frente e no fundo; no meio, rampa reta (o relevo tinha degraus de 20%) ----
  p.cortes.push_back({f.ox, f.oz, f.ex, f.ez, f.ix, f.iz, p.u0, p.u0 + L, -(p.w0 + F), -p.w0, 0});
  const int NA = ml / 2, NW = D / 2; { auto r = std::make_shared<Terrain::Rampa>(); r->area = p.cortes[0]; r->nu = NA; r->nv = NW; r->h.resize(std::size_t((NA + 1) * (NW + 1)));
    for (int i = 0; i <= NA; ++i) { const float a = L * float(i) / float(NA); const Vector3 q0 = p.p(a, 0), q1 = p.p(a, F); const float h0 = altura(q0.x, q0.z), h1 = altura(q1.x, q1.z); for (int j = 0; j <= NW; ++j) r->h[std::size_t(j * (NA + 1) + i)] = h0 + (h1 - h0) * float(j) / float(NW); }
    p.piso = std::move(r); }
  Canteiro o{p}; MeshData &s = p.solo; s.mat = Mat::ASFALTO; s.param = 0;
  for (int j = 0; j < NW; ++j) for (int i = 0; i < NA; ++i) {
    const auto pt = [&](int x, int y) { return p.p(L * float(x) / float(NA), F * float(y) / float(NW), p.piso->h[std::size_t(y * (NA + 1) + x)]); }; const Vector3 a = pt(i, j), b = pt(i + 1, j), c = pt(i + 1, j + 1), d = pt(i, j + 1); constexpr Vector2 Z{40, 0}; // 40: longe das trilhas de pneu da rua
    const auto tri = [&](const Vector3 &x, const Vector3 &y, const Vector3 &z) { if (Vector3CrossProduct(Vector3Subtract(y, x), Vector3Subtract(z, x)).y > 0) s.triUV(x, y, z, Z, Z, Z, PISO); else s.triUV(x, z, y, Z, Z, Z, PISO); const auto k = std::uint32_t(p.cv.size() / 3); for (const Vector3 &v : {x, y, z}) p.cv.insert(p.cv.end(), {v.x, v.y, v.z}); p.ci.insert(p.ci.end(), {k, k + 1, k + 2, k, k + 2, k + 1}); };
    tri(a, b, c); tri(a, c, d);
  }
  s.mat = Mat::LISO;
  for (const float a : {0.f, L}) for (int j = 0; j < NW; ++j) { // lados: arrimo entre o piso e o relevo de fora
    const float w0 = F * float(j) / float(NW), w1 = F * float(j + 1) / float(NW); const Vector3 a0 = p.p(a, w0, p.alto(a, w0)), a1 = p.p(a, w1, p.alto(a, w1)), b0 = p.p(a, w0, altura(a0.x, a0.z)), b1 = p.p(a, w1, altura(a1.x, a1.z)); s.quad2(a0, a1, b1, b0, MURO); }
  // ---- ligação com a rua nas duas cancelas ----
  for (int k = 0; k < 2; ++k) { const float c = p.centroCancela(k), d = float(temRua(mu + int(c), mw)) + 0.6f; s.mat = Mat::ASFALTO; constexpr int N = 5; for (int i = 0; i < N; ++i) { const float t0 = -d * float(i) / N, t1 = -d * float(i + 1) / N;
      const auto pt = [&](float a, float w) { const Vector3 q = p.p(a, w); return Vector3{q.x, altura(q.x, q.z) + 0.02f + 0.11f * std::min(1.f, -w / (d - 0.5f)), q.z}; }; const Vector3 q[4] = {pt(c - 2.8f, t0), pt(c + 2.8f, t0), pt(c + 2.8f, t1), pt(c - 2.8f, t1)}; s.quadOut(q[0], q[1], q[2], q[3], PISO, {q[0].x, q[0].y - 5, q[0].z}); } s.mat = Mat::LISO; }
  // ---- vagas: fila A encostada na ruazinha, fila B no meio, dando para a segunda faixa ----
  const float passeio = std::clamp(std::round(-p.u0), P + 4.f, L - P - 8.f), PM = 1.5f; // corredor de pedestre, na direção da porta
  int na = 0, nb = 0, nm = 0; const auto vaga = [&](float a, float w, Patio::Tipo t, char fila, int n, bool cima) { Patio::Vaga v; v.a = a; v.w = w; v.tipo = t; const Vector3 q = p.p(a, w, p.alto(a, w)); v.x = q.x; v.y = q.y; v.z = q.z; v.yaw = p.rumo(0, cima ? 1.f : -1.f); std::snprintf(v.nome, sizeof v.nome, "%c%d", fila, n); p.vagas.push_back(v); };
  constexpr Color FUNDO[Patio::N_TIPOS] = {{0, 0, 0, 0}, {178, 142, 28, 255}, AZUL, VERDE, {0, 0, 0, 0}}; std::array<float, Patio::N_TIPOS> ondeTipo; ondeTipo.fill(-1);
  const auto pintar = [&](float a, float larg, float w0, float w1, Patio::Tipo t) { const Color c = t ? AMARELO : BRANCO; o.tinta(a - larg * 0.5f - 0.05f, a - larg * 0.5f + 0.05f, w0, w1, c); o.tinta(a + larg * 0.5f - 0.05f, a + larg * 0.5f + 0.05f, w0, w1, c); if (FUNDO[t].a) o.tinta(a - larg * 0.5f + 0.25f, a + larg * 0.5f - 0.25f, w0 + 1.2f, w1 - 1.2f, FUNDO[t], 0.015f); };
  for (int lado = 0; lado < 2; ++lado) { // da passagem para as pontas: as reservadas ficam perto da porta
    const float s0 = lado ? -1.f : 1.f; int k = 0; for (float a = passeio + s0 * (PM + Patio::VAGA * 0.5f); a - Patio::VAGA * 0.5f > P && a + Patio::VAGA * 0.5f < L - P; a += s0 * Patio::VAGA, ++k) {
      const float resta = (lado ? a - P : L - P - a) - Patio::VAGA * 0.5f; const bool motos = !lado ? false : resta < Patio::VAGA; // a ponta da entrada é das motos
      if (motos) { for (const float d : {-0.5f, 0.5f}) { const float am = a + d * Patio::MOTO_L; pintar(am, Patio::MOTO_L, 0.4f, 3.f, Patio::MOTO); vaga(am, 1.7f, Patio::MOTO, 'M', ++nm, false); } ondeTipo[Patio::MOTO] = a; continue; }
      const Patio::Tipo t = k == 0 ? Patio::PCD : k == 1 ? Patio::IDOSO : k == 2 && !lado ? Patio::ELETRICA : Patio::COMUM; if (t) ondeTipo[t] = a; pintar(a, Patio::VAGA, 0.4f, Patio::FILA, t); vaga(a, 2.65f, t, 'A', ++na, false);
      if (t == Patio::ELETRICA) { o.caixa(a - 0.22f, a + 0.22f, 0.2f, 0.5f, 0, 1.45f, BRANCO); o.caixa(a - 0.15f, a + 0.15f, 0.48f, 0.53f, 0.85f, 1.25f, VERDE, false, Mat::POSTE_LUZ); }
    }
  }
  const float lavaA = L - P - 3.f; for (float a = P + Patio::VAGA * 0.5f; a + Patio::VAGA * 0.5f < lavaA - 3.2f; a += Patio::VAGA) { if (std::fabs(a - passeio) < PM + Patio::VAGA * 0.5f) continue; pintar(a, Patio::VAGA, 11.f, 16.f, Patio::COMUM); vaga(a, 13.4f, Patio::COMUM, 'B', ++nb, true); }
  o.tinta(P, lavaA - 3.2f, 10.95f, 11.05f, BRANCO);
  // corredor de pedestre: faixa clara e zebra na frente das vagas
  o.tinta(passeio - PM + 0.1f, passeio + PM - 0.1f, 0.f, Patio::FILA, PASSEIO, 0.015f); for (float w = 5.3f; w < 10.6f; w += 1.f) o.tinta(passeio - PM + 0.2f, passeio + PM - 0.2f, w, w + 0.5f, BRANCO); o.tinta(passeio - PM + 0.1f, passeio + PM - 0.1f, 11.1f, 16.f, PASSEIO, 0.015f);
  // sentido: entra, faixa 1 até o fim; a faixa 2 volta pela ponta e sai
  o.seta(3, 9, 0, 1); for (float a = P + 8; a < L - P; a += 16.f) { if (std::fabs(a - passeio) > 3.f) o.seta(a, 8, 1, 0); o.seta(a, 19, 1, 0); } o.seta(L - 3, 14, 0, -1); o.seta(L - 3, 7.5f, 0, -1);
  // ---- muro em volta, com a passagem de pedestre e as duas cancelas ----
  constexpr float V = Patio::VAO, C = Patio::CANCELA; const float e0 = p.centroCancela(0), e1 = p.centroCancela(1);
  o.muro(P - 0.6f, 0.1f, passeio - PM, 0.1f); o.muro(passeio + PM, 0.1f, L - P + 0.6f, 0.1f); o.muro(0, F - 0.1f, L, F - 0.1f); o.muro(0.1f, 0, 0.1f, F); o.muro(L - 0.1f, 0, L - 0.1f, F);
  o.caixa(passeio - 0.09f, passeio + 0.09f, 0, 0.2f, 0, 0.9f, TEAL); // pilarete no meio da passagem: passa gente, não passa moto
  o.muro(0.1f, C, e0 - V, C); o.muro(e0 + V, C, P - 0.6f, C); o.muro(e1 + V, C, L - 0.1f, C); o.muro(L - P + 0.6f, C, e1 - V, C); o.muro(P - 0.6f, 0.1f, P - 0.6f, C); o.muro(L - P + 0.6f, 0.1f, L - P + 0.6f, C);
  for (int k = 0; k < 2; ++k) { const float c = p.centroCancela(k); for (const float d : {-V, V}) o.caixa(c + d - 0.17f, c + d + 0.17f, C - 0.17f, C + 0.17f, 0, 1.05f, AMARELO); o.tinta(c - V, c + V, k ? C + 0.55f : C - 0.85f, k ? C + 0.85f : C - 0.55f, BRANCO); }
  // máquina do tíquete, ao lado do motorista de quem chega (rumo +w), e o leitor da saída
  o.maquinas(); // na janela do motorista de quem chega e de quem sai
  // ---- guarita entre a faixa de entrada e as vagas ----
  const float ga = P + 0.65f, gw = 8.f; (void)gw; o.caixa(5.0f, 6.3f, 1.4f, 3.4f, 0, 1.05f, BRANCO); o.caixa(5.05f, 6.25f, 1.45f, 3.35f, 1.05f, 2.15f, {120, 168, 184, 255}); o.caixa(4.8f, 6.5f, 1.2f, 3.6f, 2.15f, 2.4f, FAIXA_MINI, false); (void)ga;
  { const Vector3 q = p.p(5.6f, 2.4f, p.alto(5.6f, 2.4f)); p.guarita = {q.x, q.y, q.z}; const Vector3 g = p.p(5.5f, 5.4f, p.alto(5.5f, 5.4f)); p.guarda = {g.x, g.y, g.z}; }
  // ---- totem de pagamento coberto, na passagem ----
  { const float a = passeio + PM - 0.35f, w = 12.6f; o.caixa(a - 0.28f, a + 0.28f, w - 0.35f, w + 0.35f, 0, 1.6f, TEAL); o.caixa(a - 0.31f, a - 0.27f, w - 0.22f, w + 0.22f, 0.95f, 1.45f, {214, 240, 226, 255}, false, Mat::POSTE_LUZ); for (const float d : {-1.1f, 1.1f}) o.caixa(a + 0.05f, a + 0.17f, w + d - 0.06f, w + d + 0.06f, 0, 2.5f, METAL); o.caixa(a - 1.5f, a + 0.4f, w - 1.4f, w + 1.4f, 2.5f, 2.62f, FAIXA_MINI, false);
    const Vector3 q = p.p(a - 0.9f, w, p.alto(a - 0.9f, w)); p.totem = {q.x, q.y, q.z}; o.placa(a - 1.0f, w - 1.42f, 2.72f, false, "PAGUE AQUI", 0.24f); }
  // ---- lava-rápido no fim da fila B: passa-se por dentro ----
  { const float a = lavaA; for (const float d : {-2.6f, 2.6f}) for (const float w : {11.3f, 15.7f}) o.caixa(a + d - 0.12f, a + d + 0.12f, w - 0.12f, w + 0.12f, 0, 3.1f, BRANCO); o.caixa(a - 2.9f, a + 2.9f, 10.9f, 16.1f, 3.1f, 3.6f, AZUL, false); for (const float d : {-2.55f, 2.55f}) o.caixa(a + d - 0.25f, a + d + 0.25f, 12.6f, 14.4f, 0.1f, 2.5f, {60, 130, 210, 255}, true); o.tinta(a - 2.2f, a + 2.2f, 11.3f, 15.7f, {96, 140, 172, 255}, 0.015f);
    const Vector3 q = p.p(a, 13.5f, p.alto(a, 13.5f)); p.lava = {q.x, q.y, q.z}; o.placa(a, 10.86f, 3.2f, false, "BALEIA LIMPA", 0.34f); }
  // ---- ponto de táxi, do lado de fora da passagem ----
  { const float a = std::min(passeio + 3.2f, L - P - 1.f); const Vector3 q = p.p(a, -0.9f), h = {q.x, altura(q.x, q.z), q.z}; p.taxi = {h.x, h.y, h.z}; o.caixa(a - 0.05f, a + 0.05f, 0.25f, 0.35f, 0, 2.6f, METAL); o.caixa(a - 0.6f, a + 0.6f, 0.22f, 0.38f, 2.2f, 2.7f, {240, 196, 40, 255}, false); o.placa(a, 0.2f, 2.32f, false, "TÁXI", 0.26f); }
  // ---- placas e luz ----
  const auto portico = [&](int k, const char *t) { const float c = p.centroCancela(k), w = k ? C + 0.1f : C - 0.1f; for (const float d : {-V - 0.35f, V + 0.35f}) o.caixa(c + d - 0.08f, c + d + 0.08f, w - 0.08f, w + 0.08f, 0, 3.5f, METAL); o.caixa(c - V - 0.45f, c + V + 0.45f, w - 0.1f, w + 0.1f, 2.9f, 3.5f, k ? FAIXA_MINI : TEAL, false); o.placa(c, k ? w + 0.12f : w - 0.12f, 3.05f, k != 0, t, 0.3f); };
  portico(0, "ENTRADA"); portico(1, "SAÍDA");
  constexpr const char *NOMES[Patio::N_TIPOS] = {"", "60+", "PcD", "ELÉTRICO", "MOTOS"}; for (int t = 1; t < Patio::N_TIPOS; ++t) if (const float a = ondeTipo[std::size_t(t)]; a >= 0) { o.caixa(a - 0.75f, a + 0.75f, 0.06f, 0.14f, 0.75f, 1.2f, t == Patio::MOTO ? ESCURO : FUNDO[t], false); o.placa(a, 0.16f, 0.84f, true, NOMES[t], 0.22f); }
  for (const float a : {P + 6.f, passeio + 6.f, L - P - 3.f}) for (const float w : {0.3f, F - 0.35f}) { o.caixa(a - 0.08f, a + 0.08f, w - 0.08f, w + 0.08f, 0, 6.f, METAL); const float d = w < 1 ? 1.2f : -1.2f; o.caixa(a - 0.07f, a + 0.07f, std::min(w, w + d), std::max(w, w + d), 5.85f, 5.97f, METAL, false); o.caixa(a - 0.2f, a + 0.2f, w + d - 0.35f, w + d + 0.35f, 5.76f, 5.86f, {255, 244, 214, 255}, false, Mat::POSTE_LUZ); const Vector3 q = p.p(a, w + d, p.alto(a, w) + 5.7f); p.lampadas.push_back({q.x, q.y, q.z}); }
  return true;
}
}
