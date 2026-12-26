#include "map/Fachada.hpp"
#include <algorithm>
#include <cmath>

namespace Fachada {
namespace {
inline float fr(float x) { return x - std::floor(x); }
inline Color vezes(Color c, float k) { const auto f = [&](unsigned char v) { return (unsigned char)std::clamp(float(v) * k, 0.f, 255.f); }; return {f(c.r), f(c.g), f(c.b), 255}; }
/** Uma parede com eixos: u ao longo (metros), w para fora, y para cima. */
struct Face {
  Vector3 a; float ex, ez, nx, nz;
  Vector3 p(float u, float w, float y) const { return {a.x + ex * u + nx * w, y, a.z + ez * u + nz * w}; }
  /** Barra saliente de u0 a u1, de y0 a y1, saindo `w`: frente, tampo e fundo (as pontas só com `pontas`). */
  void barra(MeshData &m, float u0, float u1, float y0, float y1, float w, Color c, bool fundo = true, bool pontas = false) const {
    m.quad(p(u0, w, y0), p(u1, w, y0), p(u1, w, y1), p(u0, w, y1), c);
    m.quad(p(u0, w, y1), p(u1, w, y1), p(u1, 0, y1), p(u0, 0, y1), c);
    if (fundo) m.quad(p(u0, 0, y0), p(u1, 0, y0), p(u1, w, y0), p(u0, w, y0), vezes(c, 0.62f));
    if (pontas) { m.quad(p(u0, 0, y0), p(u0, w, y0), p(u0, w, y1), p(u0, 0, y1), vezes(c, 0.9f)); m.quad(p(u1, w, y0), p(u1, 0, y0), p(u1, 0, y1), p(u1, w, y1), vezes(c, 0.9f)); }
  }
};
Face face(const Vector3 &a, const Vector3 &b, float L) { const float ex = (b.x - a.x) / L, ez = (b.z - a.z) / L; return {a, ex, ez, -ez, ex}; }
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
