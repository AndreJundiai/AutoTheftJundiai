#include "map/Cenario.hpp"
#include <algorithm>
#include <cmath>

namespace Cenario {
namespace {
constexpr float PI2 = 6.2831853f;
constexpr Color CONCRETO{150, 148, 142, 255}, FERRO{52, 54, 58, 255}, FIO{26, 26, 28, 255};
Color vezes(Color c, float k) { auto f = [k](unsigned char v) { return (unsigned char)std::clamp(v * k, 0.f, 255.f); }; return {f(c.r), f(c.g), f(c.b), 255}; }
Color hsv(float h, float s, float v) { return ColorFromHSV(h, s, v); }

/** Caixa com o eixo x em (ex,ez) e o z em (−ez,ex); `fundo` = desenhar a face de baixo. */
void caixa(MeshData &m, Vector3 c, float ex, float ez, float hx, float hy, float hz, Color cor, bool fundo = false) {
  auto P = [&](float a, float b, float d) { return Vector3{c.x + ex * a * hx - ez * d * hz, c.y + b * hy, c.z + ez * a * hx + ex * d * hz}; };
  const Vector3 v[8] = {P(-1, -1, -1), P(1, -1, -1), P(1, -1, 1), P(-1, -1, 1), P(-1, 1, -1), P(1, 1, -1), P(1, 1, 1), P(-1, 1, 1)};
  const int f[6][4] = {{4, 5, 6, 7}, {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}, {0, 1, 2, 3}};
  for (int k = 0; k < (fundo ? 6 : 5); ++k) m.quadOut(v[f[k][0]], v[f[k][1]], v[f[k][2]], v[f[k][3]], cor, c);
}
/** Prisma vertical de n lados, do raio r0 (embaixo) ao r1 (em cima), com normais lisas. */
void tronco(MeshData &m, Vector3 a, Vector3 b, float r0, float r1, int n, Color cor) {
  for (int k = 0; k < n; ++k) {
    const float p0 = PI2 * k / n, p1 = PI2 * (k + 1) / n;
    const Vector3 n0{std::cos(p0), 0, std::sin(p0)}, n1{std::cos(p1), 0, std::sin(p1)};
    const Vector3 A{a.x + n0.x * r0, a.y, a.z + n0.z * r0}, B{a.x + n1.x * r0, a.y, a.z + n1.z * r0}, C{b.x + n1.x * r1, b.y, b.z + n1.z * r1}, D{b.x + n0.x * r1, b.y, b.z + n0.z * r1};
    const Vector3 t1[3] = {A, C, B}, m1[3] = {n0, n1, n1}, t2[3] = {A, D, C}, m2[3] = {n0, n0, n1};
    const Color c3[3] = {cor, cor, cor}; const float v[3] = {0, 0, 0};
    m.triN(t1, m1, c3, v); m.triN(t2, m2, c3, v);
  }
}
/** Tronco de árvore: o mesmo prisma, com a casca dando a volta (uv em repetições da textura). */
void casco(MeshData &m, Vector3 a, Vector3 b, float r0, float r1, int n, Color cor) {
  const float antes = m.mat, alt = std::hypot(b.x - a.x, b.y - a.y, b.z - a.z) * 0.8f; m.mat = Mat::CASCA;
  for (int k = 0; k < n; ++k) {
    const float p0 = PI2 * k / n, p1 = PI2 * (k + 1) / n, u0 = float(k) / n, u1 = float(k + 1) / n;
    const Vector3 n0{std::cos(p0), 0, std::sin(p0)}, n1{std::cos(p1), 0, std::sin(p1)};
    const Vector3 A{a.x + n0.x * r0, a.y, a.z + n0.z * r0}, B{a.x + n1.x * r0, a.y, a.z + n1.z * r0}, C{b.x + n1.x * r1, b.y, b.z + n1.z * r1}, D{b.x + n0.x * r1, b.y, b.z + n0.z * r1};
    m.vert(A, n0, {u0, 0}, cor); m.vert(C, n1, {u1, alt}, cor); m.vert(B, n1, {u1, 0}, cor); m.vert(A, n0, {u0, 0}, cor); m.vert(D, n0, {u0, alt}, cor); m.vert(C, n1, {u1, alt}, cor);
  }
  m.mat = antes;
}
/** Ramos em volta da copa: `n` cartões com folhas recortadas, espalhados por igual na casca do elipsoide, com a luz de esfera. */
void ramos(MeshData *p, Vector3 c, float rx, float ry, Color cor, float var, int n, bool flor) {
  if (!comRamos || !p) return;
  MeshData &m = *p; m.mat = Mat::RAMO; m.param = flor ? 1.f : 0.f;
  for (int k = 0; k < n; ++k) {
    const float cy = 1.f - 1.72f * (float(k) + 0.5f) / float(n), sr = std::sqrt(std::max(0.f, 1.f - cy * cy)), ph = 2.39996f * float(k) + var * 30.f; // espiral de Fibonacci; o fundo da copa fica aberto
    const auto h = [&](float q) { const float f = std::sin((float(k) + var * 71.f) * q) * 4373.f; return f - std::floor(f); };
    const Vector3 N{std::cos(ph) * sr, cy, std::sin(ph) * sr}; const float t = (0.40f + 0.22f * h(12.9f)) * rx;
    const Vector3 o{c.x + N.x * rx * 0.88f, c.y + N.y * ry * 0.88f, c.z + N.z * rx * 0.88f};
    // plano do cartão: entre deitado na copa e saindo dela, girado ao acaso
    const float g = h(78.2f) * PI2, inc = 0.35f + 0.75f * h(39.4f);
    Vector3 U{-std::sin(ph), 0, std::cos(ph)}, W{-cy * std::cos(ph), sr, -cy * std::sin(ph)}; // tangentes da esfera
    const Vector3 u1{U.x * std::cos(g) + W.x * std::sin(g), W.y * std::sin(g), U.z * std::cos(g) + W.z * std::sin(g)}, w0{W.x * std::cos(g) - U.x * std::sin(g), W.y * std::cos(g), W.z * std::cos(g) - U.z * std::sin(g)};
    const Vector3 w1{w0.x * std::cos(inc) + N.x * std::sin(inc), w0.y * std::cos(inc) + N.y * std::sin(inc), w0.z * std::cos(inc) + N.z * std::sin(inc)};
    const Color cc = vezes(cor, (0.80f + 0.34f * h(54.7f)) * (0.72f + 0.28f * (cy * 0.5f + 0.5f)));
    const auto P = [&](float a, float b) { return Vector3{o.x + (u1.x * a + w1.x * b) * t, o.y + (u1.y * a + w1.y * b) * t, o.z + (u1.z * a + w1.z * b) * t}; };
    const Vector3 q[4] = {P(-1, -1), P(1, -1), P(1, 1), P(-1, 1)}; const Vector2 uv[4] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    for (int i : {0, 1, 2, 0, 2, 3}) m.vert(q[i], N, uv[i], cc); // um lado só: quem desenha as peças de perto não esconde as costas
  }
}
/** Capim em volta do pé: `n` touceiras em pé (textura de lâminas), num anel de raio r. */
void capim(MeshData *p, Vector3 c, float r, float alt, float var, int n) {
  if (!comRamos || !p) return;
  MeshData &m = *p; m.mat = Mat::RAMO; m.param = 2.f;
  for (int k = 0; k < n; ++k) {
    const float a = PI2 * (float(k) + 0.6f * std::sin(var * 40.f + float(k) * 2.1f)) / float(n), g = a + 1.2f + float(k), h = alt * (0.75f + 0.4f * std::fabs(std::sin(float(k) * 3.7f + var * 9.f))), l = h * 0.75f;
    const Vector3 o{c.x + std::cos(a) * r, c.y - 0.03f, c.z + std::sin(a) * r}, u{std::cos(g) * l, 0, std::sin(g) * l}, N{std::cos(a) * 0.25f, 0.95f, std::sin(a) * 0.25f};
    const Vector3 q[4] = {{o.x - u.x, o.y, o.z - u.z}, {o.x + u.x, o.y, o.z + u.z}, {o.x + u.x, o.y + h, o.z + u.z}, {o.x - u.x, o.y + h, o.z - u.z}}; const Vector2 uv[4] = {{0, 0.01f}, {1, 0.01f}, {1, 0.99f}, {0, 0.99f}};
    const Color cc = hsv(76 + 22 * std::fabs(std::sin(var * 31.f + float(k))), 0.40f, 0.50f);
    for (int i : {0, 1, 2, 0, 2, 3}) m.vert(q[i], N, uv[i], i < 2 ? vezes(cc, 0.6f) : cc);
  }
}
/** Tufo de folhas: elipsoide irregular com normais de esfera (a luz corre lisa) e base escura. */
void tufo(MeshData &m, Vector3 c, float rx, float ry, Color cor, float var, int NL, int NG, bool miolo = false) {
  if (miolo && comRamos) { rx *= 0.86f; ry *= 0.86f; cor = vezes(cor, 0.80f); } // os ramos fazem o contorno: a copa lisa vira o miolo escuro
  constexpr int ML = 6, MG = 10;
  Vector3 P[ML + 1][MG], N[ML + 1][MG]; Color C[ML + 1];
  for (int a = 0; a <= NL; ++a) {
    const float t = 3.14159265f * a / NL, cy = std::cos(t), sr = std::sin(t);
    C[a] = vezes(cor, 0.58f + 0.42f * (cy * 0.5f + 0.5f)); // debaixo da copa é escuro
    for (int g = 0; g < NG; ++g) {
      const float ph = PI2 * (float(g) + 0.5f * float(a & 1)) / NG + var * 5.f;
      const float k = 0.9f + 0.18f * std::sin(ph * 3.f + a * 1.7f + var * 9.f);
      P[a][g] = {c.x + std::cos(ph) * sr * rx * k, c.y + cy * ry * (a == 0 || a == NL ? 1.f : k), c.z + std::sin(ph) * sr * rx * k};
      const float nx = std::cos(ph) * sr / rx, ny = cy / ry, nz = std::sin(ph) * sr / rx, l = std::sqrt(nx * nx + ny * ny + nz * nz);
      N[a][g] = {nx / l, ny / l, nz / l};
    }
  }
  auto T = [&](int a0, int g0, int a1, int g1, int a2, int g2) {
    Vector3 p[3] = {P[a0][g0], P[a1][g1], P[a2][g2]}, n[3] = {N[a0][g0], N[a1][g1], N[a2][g2]}; Color cc[3] = {C[a0], C[a1], C[a2]}; const float v[3] = {1, 1, 1};
    const Vector3 u{p[1].x - p[0].x, p[1].y - p[0].y, p[1].z - p[0].z}, w{p[2].x - p[0].x, p[2].y - p[0].y, p[2].z - p[0].z};
    const float d = (u.y * w.z - u.z * w.y) * (n[0].x + n[1].x + n[2].x) + (u.z * w.x - u.x * w.z) * (n[0].y + n[1].y + n[2].y) + (u.x * w.y - u.y * w.x) * (n[0].z + n[1].z + n[2].z);
    if (d < 0) { std::swap(p[1], p[2]); std::swap(n[1], n[2]); std::swap(cc[1], cc[2]); }
    m.triN(p, n, cc, v);
  };
  for (int a = 0; a < NL; ++a) for (int g = 0; g < NG; ++g) {
    const int h = (g + 1) % NG;
    if (a > 0) T(a, g, a, h, a + 1, g);
    if (a < NL - 1) T(a, h, a + 1, h, a + 1, g);
  }
}
}

void palmeira(Dupla d, float x, float y, float z, float esc, float var) {
  const float h = (5.5f + var * 3.f) * esc, incl = 0.35f * std::sin(var * 40.f);
  const Vector3 pe{x, y, z}, meio{x + incl * 0.35f, y + h * 0.5f, z}, topo{x + incl, y + h, z};
  const Color casca{128, 112, 92, 255};
  d.perto.mat = d.longe.mat = Mat::LISO;
  casco(d.perto, pe, meio, 0.20f * esc, 0.14f * esc, 5, casca); casco(d.perto, meio, topo, 0.14f * esc, 0.11f * esc, 5, casca);
  casco(d.longe, pe, topo, 0.18f * esc, 0.12f * esc, 3, casca);
  d.perto.mat = d.longe.mat = Mat::FOLHA;
  const Color verde = hsv(92 + var * 12, 0.52f, 0.38f);
  constexpr int NF = 11;
  for (int k = 0; k < NF; ++k) { // folhas em arco, dobradas em V na nervura: sobem, abrem e pendem
    const float a = PI2 * k / NF + var * 6.f, ca = std::cos(a), sa = std::sin(a), L = (2.2f + 0.5f * std::sin(k * 2.3f)) * esc;
    const float sobe = (k & 1) ? 1.15f : 0.45f, cai = (k & 1) ? 1.9f : 2.2f; // folha nova mais em pé, velha mais caída
    Vector3 ant[3]{}; float vAnt = 0;
    for (int s = 0; s <= 4; ++s) {
      const float t = float(s) / 4, r = L * (t - 0.12f * t * t), yy = topo.y + (sobe * t - cai * t * t) * esc, larg = (s == 4 ? 0.02f : 0.26f * (0.35f + t * (2.2f - 1.9f * t))) * esc;
      const Vector3 q[3] = {{topo.x + ca * r - sa * larg, yy - 0.75f * larg, topo.z + sa * r + ca * larg}, {topo.x + ca * r, yy, topo.z + sa * r}, {topo.x + ca * r + sa * larg, yy - 0.75f * larg, topo.z + sa * r - ca * larg}};
      if (s > 0) for (int l = 0; l < 2; ++l) { // cada lado da nervura tem a sua inclinação: um pega sol, o outro fica na sombra
        const float lado = l == 0 ? -1.f : 1.f;
        const Vector3 n{ca * 0.30f + sa * lado * 0.55f, 0.78f, sa * 0.30f - ca * lado * 0.55f}; const Color cc = vezes(verde, (l == 0 ? 1.06f : 0.90f) - 0.22f * (1.f - t));
        auto dois = [&](MeshData &m) {
          const Vector3 A = ant[l], B = ant[l + 1], C = q[l + 1], D = q[l];
          const Vector3 p1[3] = {A, B, C}, p2[3] = {A, C, D}, q1[3] = {A, C, B}, q2[3] = {A, D, C}, nn[3] = {n, n, n};
          const Color c3[3] = {cc, cc, cc}, b3[3] = {vezes(cc, 0.7f), vezes(cc, 0.7f), vezes(cc, 0.7f)}; const float v1[3] = {vAnt, vAnt, t * 2.f}, v2[3] = {vAnt, t * 2.f, t * 2.f}, w1[3] = {vAnt, t * 2.f, vAnt};
          m.triN(p1, nn, c3, v1); m.triN(p2, nn, c3, v2); m.triN(q1, nn, b3, w1); m.triN(q2, nn, b3, v2);
        };
        dois(d.perto); if (k % 2 == 0) dois(d.longe);
      }
      for (int i = 0; i < 3; ++i) ant[i] = q[i];
      vAnt = t * 2.f;
    }
  }
  d.perto.mat = d.longe.mat = Mat::LISO;
}

void arvore(Dupla d, float x, float y, float z, float esc, float var, bool rua) {
  d.perto.param = d.longe.param = 0;
  const float s = std::fmod(var * 97.f, 1.f); // sorteio da espécie, independente do tom
  if (s < 0.10f) { palmeira(d, x, y, z, esc, var); return; }
  const Color casca{94, 74, 58, 255};
  if (!rua && s > 0.86f) { // cipreste
    d.perto.mat = d.longe.mat = Mat::LISO;
    casco(d.perto, {x, y, z}, {x, y + 1.2f * esc, z}, 0.16f * esc, 0.13f * esc, 5, casca); casco(d.longe, {x, y, z}, {x, y + 1.2f * esc, z}, 0.16f * esc, 0.13f * esc, 3, casca);
    d.perto.mat = d.longe.mat = Mat::FOLHA;
    const Color c = hsv(125 + var * 15, 0.45f, 0.36f);
    tufo(d.perto, {x, y + 3.6f * esc, z}, 0.95f * esc, 3.1f * esc, c, var, 6, 7, true); tufo(d.longe, {x, y + 3.6f * esc, z}, 0.95f * esc, 3.1f * esc, c, var, 3, 5);
    d.perto.mat = d.longe.mat = Mat::LISO;
    return;
  }
  const bool ipe = s > 0.72f;
  Color copa = hsv(84 + var * 28, 0.52f + 0.10f * var, 0.44f + 0.12f * var);
  if (ipe) copa = s < 0.78f ? Color{232, 178, 38, 255} : s < 0.83f ? Color{206, 104, 158, 255} : Color{150, 92, 176, 255}; // amarelo, rosa, roxo
  const float th = 2.35f * esc, r = (ipe ? 1.65f : 2.05f) * esc, a2 = var * 11.f, cy = y + th + 1.05f * esc;
  d.perto.mat = d.longe.mat = Mat::LISO;
  casco(d.perto, {x, y, z}, {x, y + th, z}, 0.21f * esc, 0.12f * esc, 6, casca); casco(d.longe, {x, y, z}, {x, y + th, z}, 0.20f * esc, 0.13f * esc, 3, casca);
  const Vector3 g1{x + std::cos(a2) * r * 0.62f, cy + 0.35f * esc, z + std::sin(a2) * r * 0.62f}, g2{x + std::cos(a2 + 2.3f) * r * 0.58f, cy + 0.05f * esc, z + std::sin(a2 + 2.3f) * r * 0.58f};
  casco(d.perto, {x, y + th * 0.85f, z}, g1, 0.09f * esc, 0.04f * esc, 3, casca); casco(d.perto, {x, y + th * 0.8f, z}, g2, 0.08f * esc, 0.04f * esc, 3, casca); // galhos
  d.perto.mat = d.longe.mat = Mat::FOLHA;
  tufo(d.perto, {x, cy + 0.55f * esc, z}, r * 0.92f, 1.40f * esc, copa, var, 5, 8, true);
  tufo(d.perto, g1, r * 0.68f, 0.98f * esc, vezes(copa, 1.08f), var + 0.3f, 4, 7, true);
  tufo(d.perto, g2, r * 0.66f, 0.92f * esc, vezes(copa, 0.90f), var + 0.6f, 4, 7, true);
  capim(d.ramos, {x, y, z}, 0.34f, 0.42f, var, 7); capim(d.ramos, {x, y, z}, 0.62f, 0.30f, var + 0.4f, 6);
  const int nr = rua ? 26 : 22; ramos(d.ramos, {x, cy + 0.55f * esc, z}, r * 0.92f, 1.40f * esc, copa, var, nr, ipe);
  ramos(d.ramos, g1, r * 0.68f, 0.98f * esc, vezes(copa, 1.08f), var + 0.3f, nr / 2, ipe); ramos(d.ramos, g2, r * 0.66f, 0.92f * esc, vezes(copa, 0.90f), var + 0.6f, nr / 2, ipe);
  tufo(d.longe, {x + (std::cos(a2) + std::cos(a2 + 2.3f)) * r * 0.18f, cy + 0.38f * esc, z + (std::sin(a2) + std::sin(a2 + 2.3f)) * r * 0.18f}, r * 1.20f, 1.50f * esc, vezes(copa, 0.98f), var, 3, 6);
  d.perto.mat = d.longe.mat = Mat::LISO;
}

void arvoreMata(Dupla d, float x, float y, float z, float esc, float var, bool alta) {
  d.perto.param = d.longe.param = 0; d.perto.mat = d.longe.mat = Mat::LISO;
  const float s = std::fmod(var * 53.f, 1.f), th = (alta ? 3.2f : 8.5f) * esc, r = (alta ? 3.1f : 5.6f) * esc, ry = (alta ? 1.7f : 3.4f) * esc, a = var * 19.f, tomba = alta ? 0.9f * esc : 0.5f;
  const Color casca = s < 0.2f ? Color{132, 124, 112, 255} : Color{82, 66, 52, 255};
  const Vector3 pe{x, y - 0.3f, z}, topo{x + std::cos(a) * tomba, y + th, z + std::sin(a) * tomba};
  casco(d.perto, pe, topo, 0.026f * th + 0.06f, 0.08f, 4, casca); casco(d.longe, pe, topo, 0.026f * th + 0.06f, 0.08f, 3, casca);
  // verdes misturados; umas poucas prateadas (como a embaúba) e floridas de amarelo
  const Color copa = s > 0.97f ? Color{204, 168, 52, 255} : s > 0.91f ? hsv(96, 0.16f, 0.60f) : alta ? hsv(74 + var * 26, 0.42f, 0.40f + 0.10f * s) : hsv(92 + var * 34, 0.55f, 0.24f + 0.16f * s);
  d.perto.mat = d.longe.mat = Mat::FOLHA;
  ramos(d.ramos, {topo.x, topo.y + ry * 0.55f, topo.z}, r * 0.95f, ry, copa, var, alta ? 9 : 14, false);
  if (alta) tufo(d.perto, {topo.x, topo.y + ry * 0.55f, topo.z}, r, ry, copa, var, 4, 7, true);
  else { tufo(d.perto, {topo.x, topo.y + ry * 0.75f, topo.z}, r * 0.86f, ry * 0.8f, copa, var, 4, 7, true); tufo(d.perto, {topo.x + std::cos(a * 1.7f) * r * 0.42f, topo.y + ry * 0.15f, topo.z + std::sin(a * 1.7f) * r * 0.42f}, r * 0.72f, ry * 0.6f, vezes(copa, 0.86f), var + 0.4f, 3, 6, true); }
  tufo(d.longe, {topo.x, topo.y + ry * 0.55f, topo.z}, r * 1.06f, ry, copa, var, 3, 5);
  d.perto.mat = d.longe.mat = Mat::LISO;
}

void arbusto(Dupla d, float x, float y, float z, float r, float var) {
  MeshData &perto = d.perto;
  perto.param = 0; perto.mat = Mat::FOLHA;
  tufo(perto, {x, y + r * 0.45f, z}, r, r * 0.75f, hsv(86 + var * 40, 0.50f, 0.22f + 0.14f * var), var, 3, 6, true);
  ramos(d.ramos, {x, y + r * 0.45f, z}, r, r * 0.75f, hsv(86 + var * 40, 0.50f, 0.26f + 0.14f * var), var, 6, false);
  perto.mat = Mat::LISO;
}

void pedra(Dupla d, float x, float y, float z, float r, float var) {
  d.perto.param = d.longe.param = 0; d.perto.mat = d.longe.mat = Mat::LISO;
  const Color c = vezes({122, 118, 108, 255}, 0.8f + 0.3f * var);
  tufo(d.perto, {x, y + r * 0.12f, z}, r, r * 0.55f, c, var, 4, 7); tufo(d.longe, {x, y + r * 0.12f, z}, r, r * 0.55f, c, var, 3, 5);
}

Vector3 poste(Dupla d, float x, float y, float z, float dx, float dz) {
  constexpr float H = 8.2f, HL = 6.6f; // altura do poste e da luminária
  const Vector3 pe{x, y - 0.1f, z}, topo{x, y + H, z}, lamp{x + dx * 2.0f, y + HL + 0.35f, z + dz * 2.0f};
  for (MeshData *m : {&d.perto, &d.longe}) {
    const bool p = m == &d.perto;
    m->mat = Mat::LISO; m->param = 0;
    tronco(*m, pe, topo, 0.15f, 0.09f, p ? 6 : 3, CONCRETO);
    caixa(*m, {x, y + H - 0.35f, z}, -dz, dx, 0.06f, 0.06f, 0.95f, vezes(CONCRETO, 0.85f), true); // cruzeta atravessada à rua
    if (p) {
      caixa(*m, {x + dx * 1.0f, y + HL + 0.30f, z + dz * 1.0f}, dx, dz, 1.0f, 0.035f, 0.035f, FERRO, true); // braço
      caixa(*m, lamp, dx, dz, 0.36f, 0.06f, 0.14f, vezes(CONCRETO, 0.7f));
    }
    m->mat = Mat::POSTE_LUZ;
    const float ly = lamp.y - 0.065f, ax = dx * 0.32f, az = dz * 0.32f, bx = -dz * 0.12f, bz = dx * 0.12f;
    m->quadOut({lamp.x - ax - bx, ly, lamp.z - az - bz}, {lamp.x + ax - bx, ly, lamp.z + az - bz}, {lamp.x + ax + bx, ly, lamp.z + az + bz}, {lamp.x - ax + bx, ly, lamp.z - az + bz},
               Color{255, 240, 210, 255}, {lamp.x, ly + 1.f, lamp.z});
    m->mat = Mat::LISO;
  }
  return lamp;
}

void fios(MeshData &m, Vector3 a, Vector3 b) {
  const float dx = b.x - a.x, dz = b.z - a.z, L = std::hypot(dx, dz) + 1e-4f, px = -dz / L, pz = dx / L;
  constexpr int NS = 4;
  m.mat = Mat::LISO; m.param = 0;
  const float off[4] = {-0.85f, 0.f, 0.85f, 0.1f}, alt[4] = {7.95f, 7.95f, 7.95f, 6.4f}; // 3 de energia na cruzeta + telefone embaixo
  for (int f = 0; f < 4; ++f) {
    const float e = f == 3 ? 0.035f : 0.018f, bar = f == 3 ? 0.75f : 0.5f;
    Vector3 ant{};
    for (int s = 0; s <= NS; ++s) {
      const float t = float(s) / NS;
      const Vector3 p{a.x + dx * t + px * off[f], a.y + (b.y - a.y) * t + alt[f] - bar * 4.f * t * (1 - t), a.z + dz * t + pz * off[f]};
      if (s) { // fita no eixo do fio; quem dá a espessura é o shader do mundo (uv = lado e raio; normal = direção do fio)
        const Vector3 v{p.x - ant.x, p.y - ant.y, p.z - ant.z}; const float c = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z) + 1e-5f; const Vector3 n{v.x / c, v.y / c, v.z / c}; const Vector2 A{999.f, e}, B{1001.f, e};
        for (int l = 0; l < 2; ++l) { const Vector2 &u = l ? B : A, &w = l ? A : B; m.vert(ant, n, u, FIO); m.vert(p, n, u, FIO); m.vert(p, n, w, FIO); m.vert(ant, n, u, FIO); m.vert(p, n, w, FIO); m.vert(ant, n, w, FIO); } // as duas faces
      }
      ant = p;
    }
  }
}

void frente(MeshData &m, Vector3 a, Vector3 b, float nx, float nz, Frente tipo, Color cor) {
  const float L = std::hypot(b.x - a.x, b.z - a.z);
  if (L < 0.2f) return;
  const float ex = (b.x - a.x) / L, ez = (b.z - a.z) / L, e = tipo == Frente::CERCA_VIVA ? 0.30f : 0.08f;
  const float h = tipo == Frente::MURO ? 2.1f : tipo == Frente::GRADE ? 0.7f : tipo == Frente::CERCA_VIVA ? 1.15f : 0.f;
  // painel com duas faces e topo, acompanhando a inclinação da rua
  auto painel = [&](float h0, float h1, float esp, float mat, Color c) {
    m.mat = mat; m.param = h1;
    auto P = [&](const Vector3 &p, float s, float y) { return Vector3{p.x + nx * s, p.y + y, p.z + nz * s}; };
    const Vector2 u0{0, h0}, u1{L, h0}, u2{L, h1}, u3{0, h1};
    const Vector3 f0 = P(a, esp, h0), f1 = P(b, esp, h0), f2 = P(b, esp, h1), f3 = P(a, esp, h1), g0 = P(a, -esp, h0), g1 = P(b, -esp, h0), g2 = P(b, -esp, h1), g3 = P(a, -esp, h1);
    // sentido: a normal de (f0,f1,f2) tem de apontar para (nx,nz)
    const bool dir = ez * nx - ex * nz < 0; // produto vetorial (ex,ez)×cima
    if (dir) { m.quadUV(f0, f1, f2, f3, u0, u1, u2, u3, c); m.quadUV(g1, g0, g3, g2, u1, u0, u3, u2, c); m.quadUV(f3, f2, g2, g3, u3, u2, u2, u3, c); }
    else { m.quadUV(f1, f0, f3, f2, u1, u0, u3, u2, c); m.quadUV(g0, g1, g2, g3, u0, u1, u2, u3, c); m.quadUV(f2, f3, g3, g2, u2, u3, u3, u2, c); }
  };
  if (tipo == Frente::CERCA_VIVA) painel(-0.3f, h, e, Mat::LISO, Color{64, 98, 48, 255});
  else if (h > 0) painel(-0.4f, h, e, Mat::MURO, cor);
  if (tipo == Frente::GRADE || tipo == Frente::PORTAO) { // barras de ferro (no portão, chapa na parte de baixo)
    const Color fe = tipo == Frente::PORTAO ? vezes(cor, 0.42f) : Color{235, 235, 232, 255};
    const float y0 = tipo == Frente::PORTAO ? 0.08f : 0.7f, y1 = tipo == Frente::PORTAO ? 2.2f : 1.75f;
    if (tipo == Frente::PORTAO) painel(0.08f, 1.15f, 0.02f, Mat::LISO, fe);
    painel(y1 - 0.06f, y1, 0.025f, Mat::LISO, fe);
    m.mat = Mat::LISO; m.param = 0;
    const int n = std::max(2, int(L / 0.42f));
    for (int k = 0; k <= n; ++k) {
      const float t = float(k) / n, w = 0.018f; const Vector3 p{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
      m.quad2({p.x - ex * w, p.y + y0, p.z - ez * w}, {p.x + ex * w, p.y + y0, p.z + ez * w}, {p.x + ex * w, p.y + y1, p.z + ez * w}, {p.x - ex * w, p.y + y1, p.z - ez * w}, fe);
    }
  }
  m.mat = Mat::LISO; m.param = 0;
}

void carro(Dupla d, float x, float y, float z, float yaw, Color cor, bool suv) {
  const float fx = std::sin(yaw), fz = std::cos(yaw), rx = fz, rz = -fx, alt = suv ? 1.18f : 1.f;
  auto P = [&](float a, float b, float c) { return Vector3{x + rx * a + fx * c, y + b, z + rz * a + fz * c}; }; // direita, cima, frente
  auto bloco = [&](MeshData &m, float w0, float w1, float y0, float y1, float t0, float f0, float t1, float f1, Color lados, float matLados, Color teto, float matTeto) {
    const Vector3 v[8] = {P(-w0, y0, t0), P(w0, y0, t0), P(w0, y0, f0), P(-w0, y0, f0), P(-w1, y1, t1), P(w1, y1, t1), P(w1, y1, f1), P(-w1, y1, f1)};
    const Vector3 c = P(0, (y0 + y1) * 0.5f, (t0 + f0) * 0.5f);
    m.mat = matLados;
    m.quadOut(v[0], v[1], v[5], v[4], lados, c); m.quadOut(v[1], v[2], v[6], v[5], lados, c); m.quadOut(v[2], v[3], v[7], v[6], lados, c); m.quadOut(v[3], v[0], v[4], v[7], lados, c);
    m.mat = matTeto; m.quadOut(v[4], v[5], v[6], v[7], teto, c);
  };
  for (MeshData *m : {&d.perto, &d.longe}) {
    m->param = 0;
    bloco(*m, 0.86f, 0.90f, 0.28f, 0.62f * alt, -2.10f, 2.10f, -2.15f, 2.15f, cor, Mat::LATARIA, cor, Mat::LATARIA);
    bloco(*m, 0.90f, 0.84f, 0.62f * alt, 0.92f * alt, -2.15f, 2.15f, -2.05f, 1.98f, cor, Mat::LATARIA, cor, Mat::LATARIA);
    bloco(*m, 0.80f, 0.66f, 0.92f * alt, 1.45f * alt, suv ? -1.95f : -1.45f, 0.95f, suv ? -1.80f : -0.95f, 0.35f, Color{36, 46, 58, 255}, Mat::VIDRO_CARRO, cor, Mat::LATARIA);
  }
  MeshData &m = d.perto;
  for (float s : {-1.f, 1.f}) {
    m.mat = Mat::FAROL; m.quadOut(P(s * 0.80f, 0.64f * alt, 2.14f), P(s * 0.52f, 0.64f * alt, 2.14f), P(s * 0.52f, 0.80f * alt, 2.10f), P(s * 0.80f, 0.80f * alt, 2.10f), Color{235, 232, 215, 255}, P(0, 0.7f, 0));
    m.mat = Mat::LISO; // parado: lanterna apagada
    m.quadOut(P(s * 0.80f, 0.66f * alt, -2.15f), P(s * 0.52f, 0.66f * alt, -2.15f), P(s * 0.52f, 0.82f * alt, -2.13f), P(s * 0.80f, 0.82f * alt, -2.13f), Color{150, 18, 20, 255}, P(0, 0.7f, 0));
    for (float t : {-1.32f, 1.35f}) { // rodas: octógono do lado de fora
      const Vector3 c = P(s * 0.92f, 0.32f, t), dentro = P(0, 0.32f, t);
      for (int k = 0; k < 8; ++k) {
        const float a0 = PI2 * k / 8, a1 = PI2 * (k + 1) / 8;
        const Vector3 p0 = P(s * 0.92f, 0.32f + std::sin(a0) * 0.32f, t + std::cos(a0) * 0.32f), p1 = P(s * 0.92f, 0.32f + std::sin(a1) * 0.32f, t + std::cos(a1) * 0.32f);
        const Vector3 q0 = P(s * 0.925f, 0.32f + std::sin(a0) * 0.18f, t + std::cos(a0) * 0.18f), q1 = P(s * 0.925f, 0.32f + std::sin(a1) * 0.18f, t + std::cos(a1) * 0.18f);
        m.quadOut(p0, p1, q1, q0, Color{26, 26, 28, 255}, dentro);
        const Vector3 u{q1.x - c.x, q1.y - c.y, q1.z - c.z}, w{q0.x - c.x, q0.y - c.y, q0.z - c.z};
        const float nd = (u.y * w.z - u.z * w.y) * rx * s + (u.x * w.y - u.y * w.x) * rz * s;
        if (nd > 0) m.tri(c, q1, q0, Color{170, 172, 178, 255}); else m.tri(c, q0, q1, Color{170, 172, 178, 255});
      }
    }
  }
  d.perto.mat = d.longe.mat = Mat::LISO;
}

void pontoOnibus(Dupla d, float x, float y, float z, float dx, float dz) {
  const float ex = -dz, ez = dx; // ao longo da rua
  for (MeshData *m : {&d.perto, &d.longe}) {
    m->mat = Mat::LISO; m->param = 0;
    caixa(*m, {x - dx * 0.1f, y + 2.45f, z - dz * 0.1f}, ex, ez, 1.9f, 0.06f, 0.85f, Color{38, 92, 150, 255}, true);          // cobertura
    for (float s : {-1.f, 1.f}) caixa(*m, {x + ex * s * 1.75f - dx * 0.75f, y + 1.2f, z + ez * s * 1.75f - dz * 0.75f}, ex, ez, 0.05f, 1.2f, 0.05f, FERRO);
    m->mat = Mat::VIDRO_CARRO;
    m->quad2({x - ex * 1.7f - dx * 0.78f, y + 0.45f, z - ez * 1.7f - dz * 0.78f}, {x + ex * 1.7f - dx * 0.78f, y + 0.45f, z + ez * 1.7f - dz * 0.78f}, {x + ex * 1.7f - dx * 0.78f, y + 2.2f, z + ez * 1.7f - dz * 0.78f},
             {x - ex * 1.7f - dx * 0.78f, y + 2.2f, z - ez * 1.7f - dz * 0.78f}, Color{110, 130, 140, 255});
    m->mat = Mat::LISO;
  }
  caixa(d.perto, {x - dx * 0.45f, y + 0.45f, z - dz * 0.45f}, ex, ez, 1.35f, 0.04f, 0.20f, Color{156, 118, 74, 255}, true);     // banco
  for (float s : {-1.f, 1.f}) caixa(d.perto, {x + ex * s * 1.1f - dx * 0.45f, y + 0.21f, z + ez * s * 1.1f - dz * 0.45f}, ex, ez, 0.05f, 0.21f, 0.16f, FERRO);
  caixa(d.perto, {x + ex * 2.4f + dx * 0.3f, y + 1.25f, z + ez * 2.4f + dz * 0.3f}, ex, ez, 0.04f, 1.25f, 0.04f, FERRO);         // totem
  caixa(d.perto, {x + ex * 2.4f + dx * 0.3f, y + 2.6f, z + ez * 2.4f + dz * 0.3f}, ex, ez, 0.04f, 0.28f, 0.28f, Color{38, 92, 150, 255}, true);
}

void terminalModulo(Dupla d, float x, float z, float ex, float ez, float y, float y2, float teto, bool banco) {
  const float nx = -ez, nz = ex, ym = (y + y2) * 0.5f; const Color azul{38, 92, 150, 255}, claro{226, 228, 226, 255};
  const auto P = [&](float a, float b, float h) { return Vector3{x + ex * a + nx * b, h, z + ez * a + nz * b}; };
  for (MeshData *m : {&d.perto, &d.longe}) {
    m->mat = Mat::LISO; m->param = 0;
    m->quadOut(P(-2.5f, -2.4f, y), P(2.5f, -2.4f, y2), P(2.5f, 2.4f, y2), P(-2.5f, 2.4f, y), Color{188, 186, 178, 255}, P(0, 0, ym - 5.f)); // piso da plataforma
    caixa(*m, P(0, 0, teto + 0.12f), ex, ez, 2.52f, 0.12f, 3.0f, claro, true);                                                             // cobertura
    for (float s : {-1.f, 1.f}) caixa(*m, P(0, s * 3.0f, teto + 0.1f), ex, ez, 2.52f, 0.24f, 0.05f, azul, true);                             // testeira
    caixa(*m, P(0, 0, (ym + teto) * 0.5f), ex, ez, 0.12f, (teto - ym) * 0.5f + 0.1f, 0.12f, FERRO);                                         // coluna
  }
  for (float s : {-1.f, 1.f}) d.perto.quad2(P(-2.5f, s * 2.4f, y + 0.012f), P(2.5f, s * 2.4f, y2 + 0.012f), P(2.5f, s * 2.1f, y2 + 0.012f), P(-2.5f, s * 2.1f, y + 0.012f), Color{236, 190, 40, 255}); // faixa amarela
  if (banco) for (float s : {-1.f, 1.f}) caixa(d.perto, P(1.4f, s * 0.45f, ym + 0.45f), ex, ez, 0.85f, 0.04f, 0.2f, azul, true);
}

void lixeira(MeshData &m, float x, float y, float z) {
  m.mat = Mat::LISO; m.param = 0;
  tronco(m, {x, y, z}, {x, y + 0.95f, z}, 0.04f, 0.04f, 4, FERRO);
  tronco(m, {x, y + 0.45f, z}, {x, y + 0.95f, z}, 0.17f, 0.22f, 7, Color{222, 122, 30, 255});
  caixa(m, {x, y + 0.99f, z}, 1, 0, 0.20f, 0.04f, 0.20f, Color{60, 60, 62, 255});
}

void caixaDagua(Dupla d, float x, float y, float z, float r) {
  const Color azul{52, 112, 178, 255};
  for (MeshData *m : {&d.perto, &d.longe}) {
    const int n = m == &d.perto ? 9 : 5;
    m->mat = Mat::LISO; m->param = 0;
    tronco(*m, {x, y, z}, {x, y + r * 1.25f, z}, r * 0.86f, r, n, azul);
    const Vector3 c{x, y + r * 1.55f, z};
    for (int k = 0; k < n; ++k) {
      const float a0 = PI2 * k / n, a1 = PI2 * (k + 1) / n;
      m->tri(c, {x + std::cos(a1) * r * 1.05f, y + r * 1.25f, z + std::sin(a1) * r * 1.05f}, {x + std::cos(a0) * r * 1.05f, y + r * 1.25f, z + std::sin(a0) * r * 1.05f}, vezes(azul, 1.12f));
    }
  }
}

void antena(MeshData &m, float x, float y, float z, float yaw) {
  m.mat = Mat::LISO; m.param = 0;
  tronco(m, {x, y, z}, {x, y + 0.9f, z}, 0.03f, 0.03f, 3, FERRO);
  const float fx = std::sin(yaw), fz = std::cos(yaw), rx = fz, rz = -fx;
  const Vector3 c{x, y + 1.0f, z};
  for (int k = 0; k < 8; ++k) {
    auto P = [&](int i) { const float a = PI2 * i / 8, u = std::cos(a) * 0.42f, v = std::sin(a) * 0.42f; return Vector3{c.x + rx * u + fx * (0.14f - v * 0.4f), c.y + v * 0.9f + 0.1f, c.z + rz * u + fz * (0.14f - v * 0.4f)}; };
    const Vector3 a = P(k), b = P(k + 1);
    m.tri(c, a, b, Color{205, 206, 208, 255}); m.tri(c, b, a, Color{150, 152, 156, 255});
  }
}

void varanda(Dupla d, Vector3 a, Vector3 b, float nx, float nz, float y, Color parede, bool vidro) {
  constexpr float F = 1.15f, G = 1.05f; // quanto sai da fachada; altura do guarda-corpo
  const Vector3 c{(a.x + b.x) * 0.5f, y, (a.z + b.z) * 0.5f};
  auto P = [&](const Vector3 &p, float s, float h) { return Vector3{p.x + nx * s, y + h, p.z + nz * s}; };
  const Color laje = vezes(parede, 0.92f);
  const Color g = vidro ? Color{120, 150, 158, 255} : laje;
  d.longe.mat = Mat::LISO; d.longe.param = 0; // de longe: só a frente da sacada
  d.longe.quadOut(P(a, F, -0.14f), P(b, F, -0.14f), P(b, F, G), P(a, F, G), g, c);
  MeshData &m = d.perto;
  m.mat = Mat::LISO; m.param = 0;
  const Vector3 cL{c.x + nx * F * 0.5f, y - 0.07f, c.z + nz * F * 0.5f};
  m.quadOut(P(a, 0, 0), P(b, 0, 0), P(b, F, 0), P(a, F, 0), laje, cL); m.quadOut(P(a, 0, -0.14f), P(b, 0, -0.14f), P(b, F, -0.14f), P(a, F, -0.14f), vezes(parede, 0.6f), cL);
  m.quadOut(P(a, F, -0.14f), P(b, F, -0.14f), P(b, F, 0), P(a, F, 0), laje, cL);
  m.mat = vidro ? Mat::VIDRO_CARRO : Mat::LISO;
  m.quad2(P(a, F, 0), P(b, F, 0), P(b, F, G), P(a, F, G), g);
  m.quad2(P(a, 0, 0), P(a, F, 0), P(a, F, G), P(a, 0, G), g); m.quad2(P(b, 0, 0), P(b, F, 0), P(b, F, G), P(b, 0, G), g);
  m.mat = Mat::LISO;
}

void arCondicionado(MeshData &m, Vector3 p, float nx, float nz) {
  m.mat = Mat::LISO; m.param = 0;
  caixa(m, {p.x + nx * 0.16f, p.y, p.z + nz * 0.16f}, nz, -nx, 0.40f, 0.27f, 0.15f, Color{214, 214, 210, 255}, true);
}
}
