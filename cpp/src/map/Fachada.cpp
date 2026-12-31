#include "map/Fachada.hpp"
#include <algorithm>
#include <cmath>

namespace Fachada {
namespace {
inline float fr(float x) { return x - std::floor(x); }
constexpr Color TOLDO[5] = {{172, 32, 26, 255}, {28, 82, 158, 255}, {32, 114, 62, 255}, {222, 152, 28, 255}, {60, 60, 66, 255}};
}

float hh(float x, float y) {
  float a = fr(x * 0.1031f), b = fr(y * 0.1130f);
  const float d = a * (b + 33.33f) + b * (a + 33.33f);
  a += d; b += d;
  return fr((a + b) * a);
}
float estilo(Color c) { return hh(float(c.r) * 1.7f + 3.f, float(c.g) * 1.7f + 3.f); }
Janela janela(float est) { return est < 0.4f ? Janela{0.70f, 2.50f, 1.00f, 2.55f} : est < 0.7f ? Janela{0.90f, 2.30f, 0.12f, 2.35f} : Janela{0.45f, 2.75f, 1.05f, 2.45f}; }

void dividir(const std::vector<Vector3> &pts, bool cegas, bool porAresta, float gmin, std::vector<Trecho> &out) {
  out.clear();
  float u = 0;
  for (std::size_t i = 0, n = pts.size(); i < n; ++i) {
    const Vector3 &a = pts[i], &b = pts[(i + 1) % n];
    Trecho t{}; t.L = std::hypot(b.x - a.x, b.z - a.z);
    t.chao = porAresta ? std::min(a.y, b.y) : gmin;
    if (cegas) { t.u0 = u; t.escala = 1.f; u += t.L; }
    else if (t.L < 1.7f) { t.u0 = -t.L; t.escala = 1.f; }
    else { t.n = std::max(1, int(std::lround(t.L / MODULO))); t.u0 = u; t.escala = float(t.n) * MODULO / t.L; u += float(t.n) * MODULO; }
    out.push_back(t);
  }
}

void afastar(const std::vector<Vector3> &pts, float dist, std::vector<Vector3> &out) {
  out.clear();
  const std::size_t n = pts.size();
  for (std::size_t i = 0; i < n; ++i) {
    const Vector3 &a = pts[(i + n - 1) % n], &b = pts[i], &c = pts[(i + 1) % n];
    const float l1 = std::max(std::hypot(b.x - a.x, b.z - a.z), 1e-3f), l2 = std::max(std::hypot(c.x - b.x, c.z - b.z), 1e-3f);
    const float n1x = -(b.z - a.z) / l1, n1z = (b.x - a.x) / l1, n2x = -(c.z - b.z) / l2, n2z = (c.x - b.x) / l2;
    const float k = dist / std::max(1.f + n1x * n2x + n1z * n2z, 0.45f);
    out.push_back({b.x + (n1x + n2x) * k, b.y, b.z + (n1z + n2z) * k});
  }
}

void beiral(MeshData &m, const std::vector<Vector3> &pts, const std::vector<Vector3> &fora, float y) {
  m.mat = Mat::LISO; m.param = 0;
  constexpr Color FORRO{150, 122, 92, 255}, TESTEIRA{206, 200, 190, 255};
  for (std::size_t i = 0, n = pts.size(); i < n; ++i) {
    const std::size_t j = (i + 1) % n;
    const Vector3 a{pts[i].x, y - 0.14f, pts[i].z}, b{pts[j].x, y - 0.14f, pts[j].z}, A{fora[i].x, y - 0.14f, fora[i].z}, B{fora[j].x, y - 0.14f, fora[j].z};
    m.quad(a, b, B, A, FORRO);
    m.quad(A, B, {B.x, y + 0.02f, B.z}, {A.x, y + 0.02f, A.z}, TESTEIRA);
  }
}

void platibanda(Cenario::Dupla d, const std::vector<Vector3> &pts, float mat, float top, Color parede) {
  thread_local std::vector<Vector3> fora, dentro;
  afastar(pts, 0.07f, fora); afastar(pts, -0.14f, dentro);
  constexpr float H = 0.42f;
  const Color tampa = vezes(parede, 0.80f);
  for (std::size_t i = 0, n = pts.size(); i < n; ++i) {
    const std::size_t j = (i + 1) % n;
    const Vector3 &A = fora[i], &B = fora[j], &a = dentro[i], &b = dentro[j];
    const float L = std::hypot(B.x - A.x, B.z - A.z);
    if (L < 0.3f) continue;
    for (MeshData *m : {&d.perto, &d.longe}) {
      m->mat = mat; m->param = 99.f; // mesma massa da parede: u negativo = sem janela; v acima da barra pintada
      m->quadUV({A.x, top - 0.10f, A.z}, {B.x, top - 0.10f, B.z}, {B.x, top + H, B.z}, {A.x, top + H, A.z}, {-L, 2.6f}, {0, 2.6f}, {0, 3.1f}, {-L, 3.1f}, parede);
      m->mat = Mat::LISO; m->param = 0;
      m->quad({A.x, top + H, A.z}, {B.x, top + H, B.z}, {b.x, top + H, b.z}, {a.x, top + H, a.z}, tampa);
    }
    if (!Cenario::comRamos) continue;
    d.perto.quad({b.x, top, b.z}, {a.x, top, a.z}, {a.x, top + H, a.z}, {b.x, top + H, b.z}, vezes(parede, 0.72f));
  }
}

void frontao(Cenario::Dupla d, const Vector3 &a, const Vector3 &b, float L, float mat, float top, Color parede, int tipo, float alto) {
  const Face F = face(a, b, L); constexpr float BASE = 0.42f, FORA = 0.07f, DENTRO = -0.14f; const Color tampa = vezes(parede, 1.12f);
  const auto perfil = [&](float s) { const float k = std::fabs(s * 2.f - 1.f); // 0 no meio, 1 nas pontas
    switch (tipo) { case 0: return k < 0.46f ? 1.f : 0.f; case 1: return k < 0.28f ? 1.f : k < 0.62f ? 0.5f : 0.f; case 2: return 1.f - k; case 3: return k < 0.72f ? std::sqrt(1.f - k * k / 0.5184f) * 0.75f + 0.25f : 0.f;
      default: return k < 0.30f ? 1.f : 0.5f + 0.5f * std::cos((k - 0.30f) / 0.70f * 3.14159265f); } };
  static constexpr float RETO[] = {0.27f, 0.73f}, DEGRAU[] = {0.19f, 0.36f, 0.64f, 0.81f}, PONTA[] = {0.f, 0.5f, 1.f}; float corte[13]; int n = 0;
  if (tipo == 0) for (const float q : RETO) corte[n++] = q; else if (tipo == 1) for (const float q : DEGRAU) corte[n++] = q; else if (tipo == 2) for (const float q : PONTA) corte[n++] = q;
  else { const float de = tipo == 3 ? 0.14f : 0.f; for (int k = 0; k <= 12; ++k) corte[n++] = de + (1.f - 2.f * de) * float(k) / 12.f; }
  for (int k = 0; k + 1 < n; ++k) {
    const float s0 = corte[k], s1 = corte[k + 1], h0 = alto * perfil(s0 + 1e-3f), h1 = alto * perfil(s1 - 1e-3f), u0 = L * s0, u1 = L * s1, y = top + BASE;
    for (MeshData *m : {&d.perto, &d.longe}) {
      m->mat = mat; m->param = 99.f; // mesma massa da parede, sem janela (como a platibanda)
      m->quadUV(F.p(u0, FORA, y), F.p(u1, FORA, y), F.p(u1, FORA, y + h1), F.p(u0, FORA, y + h0), {u0 - L - 1.f, 2.6f}, {u1 - L - 1.f, 2.6f}, {u1 - L - 1.f, 2.6f + h1}, {u0 - L - 1.f, 2.6f + h0}, parede);
      m->mat = Mat::LISO; m->param = 0;
      m->quad(F.p(u0, FORA + 0.05f, y + h0 + 0.07f), F.p(u1, FORA + 0.05f, y + h1 + 0.07f), F.p(u1, DENTRO, y + h1 + 0.07f), F.p(u0, DENTRO, y + h0 + 0.07f), tampa);
      m->quad(F.p(u1, DENTRO, y), F.p(u0, DENTRO, y), F.p(u0, DENTRO, y + h0 + 0.07f), F.p(u1, DENTRO, y + h1 + 0.07f), vezes(parede, 0.72f));
    }
    d.perto.quad(F.p(u0, FORA + 0.05f, y + h0 - 0.05f), F.p(u1, FORA + 0.05f, y + h1 - 0.05f), F.p(u1, FORA + 0.05f, y + h1 + 0.07f), F.p(u0, FORA + 0.05f, y + h0 + 0.07f), tampa); // pingadeira
    const float antes = k ? alto * perfil(s0 - 1e-3f) : 0.f, depois = k + 2 < n ? alto * perfil(s1 + 1e-3f) : 0.f; // lados dos degraus
    if (h0 > antes + 0.05f) d.perto.quad(F.p(u0, DENTRO, y + antes), F.p(u0, FORA, y + antes), F.p(u0, FORA, y + h0), F.p(u0, DENTRO, y + h0), vezes(parede, 0.9f));
    if (h1 > depois + 0.05f) d.perto.quad(F.p(u1, FORA, y + depois), F.p(u1, DENTRO, y + depois), F.p(u1, DENTRO, y + h1), F.p(u1, FORA, y + h1), vezes(parede, 0.9f));
  }
}

void relevo(Cenario::Dupla d, const std::vector<Vector3> &pts, const std::vector<Trecho> &tr, bool loja, int andares, float top, Color parede, Porta porta) {
  if (!Cenario::comRamos) return; // Baixo: só o desenho do shader
  MeshData &m = d.perto; m.mat = Mat::LISO; m.param = 0;
  const float est = estilo(parede); const Janela J = janela(est);
  const Color pedra = vezes({206, 202, 194, 255}, 1.f), ferro{46, 46, 50, 255}, faixa = vezes(parede, 0.88f);
  const int fmax = std::min(andares, 5); // acima disso, da calçada não se vê o relevo
  for (std::size_t i = 0, n = pts.size(); i < n; ++i) {
    const Trecho &t = tr[i];
    if (!t.n || !t.rua) continue;
    const Face F = face(pts[i], pts[(i + 1) % n], t.L);
    const float k = 1.f / t.escala, H = top - t.chao; // metros por unidade de u; altura da parede
    const int id0 = int(std::lround(t.u0 / MODULO));
    const auto naPorta = [&](float u0, float u1, float y) { return int(i) == porta.aresta && u1 > porta.u - 2.2f && u0 < porta.u + 2.2f && y < porta.topo; };
    for (int f = 1; f <= fmax; ++f) if (const float y = ANDAR * float(f); y < H - 1.2f && loja) F.barra(m, 0, t.L, t.chao + y - 0.02f, t.chao + y + 0.12f, 0.05f, faixa, false); // faixa entre andares
    for (int j = 0; j < t.n; ++j) {
      const float u0 = float(j) * MODULO * k; const int id = id0 + j;
      const auto X = [&](float q) { return u0 + q * k; };
      // térreo
      if (!loja) {
        const int mo = id % 3; const float s = hh(float(id / 3), float(parede.g)); // porta, janela, garagem (ou janela)
        if (mo == 0) { if (!naPorta(X(0.8f), X(2.4f), t.chao + 2.4f)) F.barra(m, X(0.85f), X(2.3f), t.chao + 2.30f, t.chao + 2.40f, 0.55f, pedra, true, true); } // marquise da porta
        else if (mo == 1 || s <= 0.45f) { if (!naPorta(X(0.7f), X(2.5f), t.chao + 1.f)) F.barra(m, X(0.7f), X(2.5f), t.chao + 0.92f, t.chao + 0.99f, 0.11f, pedra, false, true); }
        else if (!naPorta(X(0.1f), X(3.1f), t.chao + 2.4f)) F.barra(m, X(0.1f), X(3.1f), t.chao + 2.44f, t.chao + 2.56f, 0.10f, pedra);
      } else {
        const float s = hh(float(id), float(parede.r) + 0.f), s2 = hh(float(id) + 0.f, 13.f + float(parede.g));
        if (s2 >= 0.16f && s < 0.62f && !naPorta(X(0), X(MODULO), t.chao + 2.5f)) { // toldo de lona da loja aberta
          const Color c = TOLDO[s2 < 0.25f ? 0 : s2 < 0.5f ? 1 : s2 < 0.7f ? 2 : s2 < 0.85f ? 3 : 4];
          const float a = X(0.12f), b = X(3.08f), y1 = t.chao + 2.60f, y0 = t.chao + 2.26f, w = 1.05f;
          constexpr int LISTRAS = 5;
          for (int l = 0; l < LISTRAS; ++l) {
            const float p0 = a + (b - a) * float(l) / LISTRAS, p1 = a + (b - a) * float(l + 1) / LISTRAS; const Color cl = l & 1 ? Color{226, 222, 212, 255} : c;
            m.quad(F.p(p0, w, y0), F.p(p1, w, y0), F.p(p1, 0.02f, y1), F.p(p0, 0.02f, y1), cl);
            m.quad(F.p(p0, w, y0 - 0.16f), F.p(p1, w, y0 - 0.16f), F.p(p1, w, y0), F.p(p0, w, y0), vezes(cl, 0.92f)); // babado
          }
          m.quad(F.p(a, 0.02f, y1), F.p(b, 0.02f, y1), F.p(b, w, y0), F.p(a, w, y0), vezes(c, 0.7f)); // por baixo
          for (const float q : {a, b}) { m.tri(F.p(q, 0.02f, y1), F.p(q, 0.02f, y0), F.p(q, w, y0), c); m.tri(F.p(q, 0.02f, y1), F.p(q, w, y0), F.p(q, 0.02f, y0), c); }
        }
      }
      // andares de cima
      for (int f = 1; f <= fmax; ++f) {
        const float y = t.chao + ANDAR * float(f);
        if ((float(f) + 0.82f) * ANDAR >= H - 0.4f) break;
        const float a = X(J.x0 - 0.10f), b = X(J.x1 + 0.10f);
        if (naPorta(a, b, y + J.y0)) continue;
        if (est < 0.4f) F.barra(m, a, b, y + J.y0 - 0.08f, y + J.y0, 0.11f, pedra);
        else if (est < 0.7f) { // porta-janela: laje fina e corrimão
          F.barra(m, a, b, y - 0.02f, y + 0.08f, 0.32f, pedra);
          F.barra(m, a, b, y + 1.00f, y + 1.06f, 0.30f, ferro, false); // as barras em pé são do shader
        } else { // janela larga: marquise fina em cima e peitoril
          F.barra(m, a, b, y + J.y1 + 0.10f, y + J.y1 + 0.18f, 0.34f, pedra, true, true);
          F.barra(m, a, b, y + J.y0 - 0.07f, y + J.y0, 0.08f, pedra);
        }
      }
    }
    // cano de descida da calha numa ponta da parede
    if (t.L > 5.f && (i & 1) && !naPorta(0.f, 0.3f, t.chao)) {
      const Color cano = vezes(parede, 0.78f);
      for (int s = 0; s < 3; ++s) { const float u[4] = {0.10f, 0.10f, 0.19f, 0.19f}, w[4] = {0.f, 0.09f, 0.09f, 0.f}; m.quad(F.p(u[s], w[s], t.chao), F.p(u[s + 1], w[s + 1], t.chao), F.p(u[s + 1], w[s + 1], top - 0.1f), F.p(u[s], w[s], top - 0.1f), cano); }
    }
  }
}
}
