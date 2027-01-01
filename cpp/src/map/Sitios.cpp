#include "map/Sitios.hpp"
#include "map/Terrain.hpp"
#include <algorithm>
#include <cmath>

namespace Sitios {
namespace {
constexpr Color MADEIRA{112, 84, 58, 255}, ESCURA{78, 58, 42, 255}, ARAME{92, 92, 90, 255}, TERRA{116, 114, 106, 255}, CANTEIRO{84, 62, 46, 255}, CIMENTO{158, 154, 146, 255};
float sorte(std::uint32_t s, std::uint32_t k) { std::uint32_t h = s * 2654435761u ^ k * 40503u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return float(h & 0xffffu) / 65536.f; }

/** Ferramentas no referencial do terreno: u ao longo da estrada, d para dentro. */
struct Obreiro {
  const Terrain &ter; const SitioInfo &s;
  Vector3 chao(float u, float d, float alto = 0) const { const float x = s.px(u, d), z = s.pz(u, d); return {x, ter.height(x, z) + alto, z}; }
  Vector3 em(float u, float y, float d) const { return {s.px(u, d), y, s.pz(u, d)}; }
  void caixa(MeshData &m, float u, float y, float d, float hu, float hy, float hd, Color c) const {
    const Vector3 o = em(u, y, d); const auto P = [&](float a, float b, float e) { return em(u + a * hu, y + b * hy, d + e * hd); };
    m.quadOut(P(-1, -1, 1), P(1, -1, 1), P(1, 1, 1), P(-1, 1, 1), c, o); m.quadOut(P(-1, -1, -1), P(1, -1, -1), P(1, 1, -1), P(-1, 1, -1), c, o);
    m.quadOut(P(1, -1, -1), P(1, -1, 1), P(1, 1, 1), P(1, 1, -1), c, o); m.quadOut(P(-1, -1, -1), P(-1, -1, 1), P(-1, 1, 1), P(-1, 1, -1), c, o);
    m.quadOut(P(-1, 1, -1), P(1, 1, -1), P(1, 1, 1), P(-1, 1, 1), c, o); m.quadOut(P(-1, -1, -1), P(1, -1, -1), P(1, -1, 1), P(-1, -1, 1), c, o);
  }
  /** Água de telhado: beiral de (u0, d0) a (u1, d0) na altura y0, cumeeira em d1 na altura y1; visto por cima e por baixo. */
  void agua(MeshData &m, float u0, float u1, float d0, float y0, float d1, float y1, Color c) const {
    const Vector3 a = em(u0, y0, d0), b = em(u1, y0, d0), e = em(u1, y1, d1), f = em(u0, y1, d1); const float L = std::fabs(u1 - u0), A = std::hypot(d1 - d0, y1 - y0);
    const float cy = (b.z - a.z) * (e.x - a.x) - (b.x - a.x) * (e.z - a.z); // > 0: a, b, e já olham para cima
    m.mat = Mat::TELHA; m.param = 0;
    if (cy > 0) m.quadUV(a, b, e, f, {0, 0}, {L, 0}, {L, A}, {0, A}, c); else m.quadUV(b, a, f, e, {L, 0}, {0, 0}, {0, A}, {L, A}, c);
    m.mat = Mat::LISO; const auto baixo = [](Vector3 v) { v.y -= 0.05f; return v; };
    if (cy > 0) m.quad(baixo(f), baixo(e), baixo(b), baixo(a), ESCURA); else m.quad(baixo(e), baixo(f), baixo(a), baixo(b), ESCURA);
  }
};

/** Cerca de (u0, d0) a (u1, d1): mourões a cada 2,6 m e três fios, acompanhando o chão. De longe, só os mourões. */
void cerca(Cenario::Dupla m, const Obreiro &o, const Solido &solido, float u0, float d0, float u1, float d1) {
  const float L = std::hypot(u1 - u0, d1 - d0); const int n = std::max(1, int(std::lround(L / 2.6f)));
  Vector3 antes{};
  for (int k = 0; k <= n; ++k) {
    const float t = float(k) / float(n), u = u0 + (u1 - u0) * t, d = d0 + (d1 - d0) * t; const Vector3 p = o.chao(u, d);
    o.caixa(m.perto, u, p.y + 0.5f, d, 0.06f, 0.75f, 0.06f, k % 3 ? MADEIRA : ESCURA); if (k % 2 == 0) o.caixa(m.longe, u, p.y + 0.5f, d, 0.07f, 0.75f, 0.07f, MADEIRA);
    if (k) {
      for (const float h : {0.35f, 0.72f, 1.08f}) m.perto.quad2({antes.x, antes.y + h, antes.z}, {p.x, p.y + h, p.z}, {p.x, p.y + h + 0.022f, p.z}, {antes.x, antes.y + h + 0.022f, antes.z}, ARAME);
      const float dx = p.x - antes.x, dz = p.z - antes.z, l = std::hypot(dx, dz); solido((p.x + antes.x) * 0.5f, std::min(p.y, antes.y), (p.z + antes.z) * 0.5f, dx / l, dz / l, 0.07f, l * 0.5f, 1.15f + std::fabs(p.y - antes.y));
    }
    antes = p;
  }
}
}

float pisoDaCasa(const Terrain &ter, const SitioInfo &s) {
  float alto = -1e9f; for (const float a : {-1.f, 0.f, 1.f}) for (const float b : {-1.f, 0.f, 1.f}) alto = std::max(alto, ter.height(s.px(CASA_U + a * CASA_HU, CASA_D + b * CASA_HD), s.pz(CASA_U + a * CASA_HU, CASA_D + b * CASA_HD)));
  for (const float a : {-1.f, 0.f, 1.f}) alto = std::max(alto, ter.height(s.px(CASA_U + a * CASA_HU, CASA_D - CASA_HD - VARANDA), s.pz(CASA_U + a * CASA_HU, CASA_D - CASA_HD - VARANDA)));
  return alto + 0.12f;
}

void erguer(Cenario::Dupla m, const Terrain &ter, const SitioInfo &s, const Solido &solido) {
  const Obreiro o{ter, s}; MeshData &P = m.perto, &L = m.longe; const float mat0 = P.mat, par0 = P.param, mat1 = L.mat, par1 = L.param; P.mat = L.mat = Mat::LISO; P.param = L.param = 0;
  // ---- cerca em volta, com a entrada na frente ----
  const float e0 = PORTEIRA - VAO * 0.5f, e1 = PORTEIRA + VAO * 0.5f;
  cerca(m, o, solido, -MEIA, FRENTE, e0, FRENTE); cerca(m, o, solido, e1, FRENTE, MEIA, FRENTE); cerca(m, o, solido, -MEIA, FRENTE, -MEIA, FUNDO); cerca(m, o, solido, MEIA, FRENTE, MEIA, FUNDO); cerca(m, o, solido, -MEIA, FUNDO, MEIA, FUNDO);
  // ---- porteira: dois esteios, travessão com telhadinho e a folha aberta para dentro ----
  { const float y = std::max(o.chao(e0, FRENTE).y, o.chao(e1, FRENTE).y);
    for (const float u : {e0, e1}) { const Vector3 p = o.chao(u, FRENTE); for (MeshData *q : {&P, &L}) o.caixa(*q, u, (p.y - 0.3f + y + 4.3f) * 0.5f, FRENTE, 0.15f, (y + 4.3f - p.y + 0.3f) * 0.5f, 0.15f, ESCURA); solido(p.x, p.y, p.z, s.ux, s.uz, 0.15f, 0.15f, 4.2f); }
    for (MeshData *q : {&P, &L}) { o.caixa(*q, PORTEIRA, y + 4.1f, FRENTE, VAO * 0.5f + 0.5f, 0.11f, 0.11f, ESCURA); o.agua(*q, e0 - 0.6f, e1 + 0.6f, FRENTE - 0.55f, y + 4.25f, FRENTE, y + 4.55f, {170, 92, 66, 255}); o.agua(*q, e0 - 0.6f, e1 + 0.6f, FRENTE + 0.55f, y + 4.25f, FRENTE, y + 4.55f, {170, 92, 66, 255}); }
    const float g = e0 + 0.25f, y0 = o.chao(g, FRENTE + 2.f).y; for (int k = 0; k < 5; ++k) o.caixa(P, g, y0 + 0.28f + 0.26f * float(k), FRENTE + 2.15f, 0.025f, 0.055f, 1.9f, {206, 200, 186, 255}); // encostada na entrada
    for (const float d : {0.3f, 2.15f, 4.0f}) o.caixa(P, g - 0.04f, y0 + 0.8f, FRENTE + d, 0.03f, 0.66f, 0.06f, {206, 200, 186, 255});
    const Vector3 f = o.chao(g, FRENTE + 2.15f); solido(f.x, f.y, f.z, s.nx, s.nz, 0.07f, 1.9f, 1.4f); }
  // ---- caminho de terra da estrada até a frente da casa ----
  const auto faixa = [&](float u0, float d0, float u1, float d1, float meia) {
    const float comp = std::hypot(u1 - u0, d1 - d0), lu = -(d1 - d0) / comp * meia, ld = (u1 - u0) / comp * meia; const int n = std::max(1, int(comp / 1.6f)); P.mat = L.mat = Mat::PEDREIRA;
    for (int k = 0; k < n; ++k) { const auto V = [&](float t, float l) { return o.chao(u0 + (u1 - u0) * t + lu * l, d0 + (d1 - d0) * t + ld * l, 0.11f); }; const float a = float(k) / float(n), b = float(k + 1) / float(n); const Vector3 A = V(a, 1), B = V(a, -1), C = V(b, -1), D = V(b, 1);
      const float cy = (B.z - A.z) * (C.x - A.x) - (B.x - A.x) * (C.z - A.z); for (MeshData *q : {&P, &L}) { if (cy > 0) q->quad(A, B, C, D, TERRA); else q->quad(A, D, C, B, TERRA); } }
    P.mat = L.mat = Mat::LISO; };
  faixa(PORTEIRA, 1.2f, PORTEIRA, 17.f, 1.4f); faixa(PORTEIRA - 0.6f, 17.6f, CASA_U, 18.6f, 1.2f);
  // ---- casa ----
  constexpr Color PAREDES[6] = {{236, 228, 208, 255}, {214, 226, 232, 255}, {240, 214, 160, 255}, {228, 190, 170, 255}, {206, 220, 190, 255}, {242, 240, 234, 255}}, PORTAS[4] = {{44, 86, 140, 255}, {46, 104, 72, 255}, {122, 50, 40, 255}, {98, 70, 48, 255}};
  const Color parede = PAREDES[int(sorte(s.sem, 1) * 6.f) % 6], porta = PORTAS[int(sorte(s.sem, 2) * 4.f) % 4], telha{(unsigned char)(168 + 30.f * sorte(s.sem, 3)), 100, 74, 255};
  const float y = s.piso, h = 2.9f, frente = CASA_D - CASA_HD, fundo = CASA_D + CASA_HD; constexpr float FUNDA = 2.2f; // m: alicerce enterrado na ladeira
  const Color barra{(unsigned char)(porta.r / 2 + 60), (unsigned char)(porta.g / 2 + 60), (unsigned char)(porta.b / 2 + 60), 255};
  for (MeshData *q : {&P, &L}) {
    o.caixa(*q, CASA_U, y + h * 0.5f, CASA_D, CASA_HU, h * 0.5f, CASA_HD, parede); o.caixa(*q, CASA_U, y - FUNDA * 0.5f + 0.3f, CASA_D, CASA_HU + 0.03f, FUNDA * 0.5f + 0.3f, CASA_HD + 0.03f, barra);
    o.caixa(*q, CASA_U, y - FUNDA * 0.5f, frente - VARANDA * 0.5f, CASA_HU, FUNDA * 0.5f, VARANDA * 0.5f, CIMENTO); // piso da varanda
    const float cum = y + h + 1.7f; o.agua(*q, CASA_U - CASA_HU - 0.5f, CASA_U + CASA_HU + 0.5f, fundo + 0.6f, y + h - 0.15f, CASA_D, cum, telha); o.agua(*q, CASA_U - CASA_HU - 0.5f, CASA_U + CASA_HU + 0.5f, frente - 0.1f, y + h + 0.1f, CASA_D, cum, telha);
    o.agua(*q, CASA_U - CASA_HU - 0.5f, CASA_U + CASA_HU + 0.5f, frente - VARANDA - 0.4f, y + 2.35f, frente - 0.1f, y + h + 0.1f, telha);
    for (const float u : {CASA_U - CASA_HU, CASA_U + CASA_HU}) { const Vector3 a = o.em(u, y + h - 0.02f, frente), b = o.em(u, y + h - 0.02f, fundo), t = o.em(u, cum - 0.06f, CASA_D); q->quad2(a, b, t, t, parede); } // empena
  }
  for (const float u : {-1.f, -0.34f, 0.34f, 1.f}) { const float pu = CASA_U + u * (CASA_HU - 0.15f); o.caixa(P, pu, y + 1.2f, frente - VARANDA + 0.15f, 0.07f, 1.2f, 0.07f, ESCURA); if (std::fabs(u) > 0.9f) o.caixa(L, pu, y + 1.2f, frente - VARANDA + 0.15f, 0.07f, 1.2f, 0.07f, ESCURA); }
  for (MeshData *q : {&P, &L}) { o.caixa(*q, CASA_U, y + 1.05f, frente - 0.03f, 0.46f, 1.05f, 0.03f, porta); for (const float u : {-2.7f, 2.7f}) { o.caixa(*q, CASA_U + u, y + 1.5f, frente - 0.03f, 0.66f, 0.56f, 0.03f, porta); q->param = -2; o.caixa(*q, CASA_U + u, y + 1.5f, frente - 0.06f, 0.50f, 0.42f, 0.012f, {122, 128, 124, 255}); q->param = 0; } }
  for (const float u : {-2.4f, 2.4f}) o.caixa(P, CASA_U + u, y + 1.5f, fundo + 0.03f, 0.6f, 0.5f, 0.03f, porta);
  o.caixa(P, CASA_U + 2.6f, y + 0.44f, frente - 0.45f, 0.95f, 0.035f, 0.2f, MADEIRA); for (const float u : {-0.75f, 0.75f}) o.caixa(P, CASA_U + 2.6f + u, y + 0.2f, frente - 0.45f, 0.05f, 0.2f, 0.17f, ESCURA); // banco da varanda
  { const Vector3 c = o.em(CASA_U, y, CASA_D), v = o.em(CASA_U, y, frente - VARANDA * 0.5f); solido(c.x, y - FUNDA, c.z, s.ux, s.uz, CASA_HD, CASA_HU, FUNDA + h); solido(v.x, y - FUNDA, v.z, s.ux, s.uz, VARANDA * 0.5f, CASA_HU, FUNDA); }
  { const float d = frente - VARANDA, chao = o.chao(CASA_U, d - 0.5f).y; const int n = std::clamp(int(std::ceil((y - chao) / 0.2f)) - 1, 1, 9); // degraus até o chão
    for (int k = 0; k < n; ++k) { const float topo = y - (y - chao) * float(k + 1) / float(n + 1), dd = d - 0.16f - 0.32f * float(k); o.caixa(P, CASA_U, topo - 0.6f, dd, 0.9f, 0.6f, 0.16f, CIMENTO); const Vector3 q = o.em(CASA_U, 0, dd); solido(q.x, topo - 1.2f, q.z, s.ux, s.uz, 0.16f, 0.9f, 1.2f); } }
  // ---- horta ----
  for (int k = 0; k < 4; ++k) for (int q = 0; q < 6; ++q) { const float u = -19.5f + 2.f * float(k), d = 30.f + 1.7f * float(q); const Vector3 c = o.chao(u, d); o.caixa(P, u, c.y, d, 0.55f, 0.16f, 0.86f, CANTEIRO); if (q % 2 == 0) o.caixa(L, u, c.y, d + 0.85f, 0.55f, 0.16f, 1.7f, CANTEIRO);
    for (const float f : {-0.45f, 0.4f}) Cenario::arbusto(m, s.px(u, d + f), c.y + 0.1f, s.pz(u, d + f), 0.24f + 0.10f * sorte(s.sem, std::uint32_t(k * 31 + q)), 0.15f + 0.2f * float(k)); P.mat = L.mat = Mat::LISO; P.param = L.param = 0; }
  // ---- galinheiro, caixa-d'água e cocho ----
  { const float u = 16.5f, d = 38.5f, b = o.chao(u, d).y; for (MeshData *q : {&P, &L}) { o.caixa(*q, u, b + 0.75f, d, 1.7f, 0.95f, 1.2f, MADEIRA); o.agua(*q, u - 2.f, u + 2.f, d - 1.6f, b + 1.65f, d + 1.5f, b + 2.25f, {150, 146, 140, 255}); } o.caixa(P, u, b + 0.45f, d - 1.21f, 0.35f, 0.42f, 0.02f, {34, 28, 24, 255}); const Vector3 c = o.em(u, b, d); solido(c.x, b, c.z, s.ux, s.uz, 1.2f, 1.7f, 1.9f); }
  { const float u = 17.5f, d = 25.f, b = o.chao(u, d).y; for (const float a : {-0.55f, 0.55f}) for (const float e : {-0.55f, 0.55f}) o.caixa(P, u + a, b + 1.5f, d + e, 0.08f, 1.9f, 0.08f, ESCURA); o.caixa(L, u, b + 1.5f, d, 0.55f, 1.9f, 0.55f, ESCURA); for (MeshData *q : {&P, &L}) o.caixa(*q, u, b + 3.45f, d, 0.8f, 0.07f, 0.8f, MADEIRA);
    Cenario::caixaDagua(m, s.px(u, d), b + 3.5f, s.pz(u, d), 0.72f); P.mat = L.mat = Mat::LISO; P.param = L.param = 0; const Vector3 c = o.em(u, b, d); solido(c.x, b, c.z, s.ux, s.uz, 0.63f, 0.63f, 3.4f); }
  { const float u = -16.f, d = 7.5f, b = o.chao(u, d).y; for (const float e : {-0.3f, 0.3f}) o.caixa(P, u, b + 0.42f, d + e, 1.3f, 0.2f, 0.04f, MADEIRA); o.caixa(P, u, b + 0.3f, d, 1.3f, 0.06f, 0.3f, ESCURA); o.caixa(P, u, b + 0.45f, d, 1.24f, 0.06f, 0.26f, {150, 148, 82, 255}); for (const float a : {-1.f, 1.f}) o.caixa(P, u + a, b + 0.12f, d, 0.07f, 0.2f, 0.3f, ESCURA); const Vector3 c = o.em(u, b, d); solido(c.x, b, c.z, s.ux, s.uz, 0.34f, 1.3f, 0.62f); }
  // ---- duas árvores de fruta ----
  for (int k = 0; k < 2; ++k) { const float u = k ? -3.f : 20.f - 1.f, d = k ? 37.f : 11.f; const Vector3 c = o.chao(u, d); Cenario::arvore(m, c.x, c.y, c.z, 0.75f + 0.2f * sorte(s.sem, 50u + std::uint32_t(k)), 0.1f + 0.2f * sorte(s.sem, 60u + std::uint32_t(k)), true); solido(c.x, c.y, c.z, 1, 0, 0.2f, 0.2f, 2.5f); }
  P.mat = mat0; P.param = par0; L.mat = mat1; L.param = par1;
}
}
