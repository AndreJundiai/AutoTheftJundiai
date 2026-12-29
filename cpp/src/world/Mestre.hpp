#pragma once
#include "world/Obra.hpp"
#include "world/Salas.hpp"
#include <algorithm>
#include <cmath>
#include <initializer_list>
/** Mestre de obras: planta em metros, uma folha só para tudo. */
struct Mestre {
  static constexpr float ALT = 2.95f, PORTA_H = 2.15f; static constexpr Color BRANCO{246, 249, 248, 255};
  Planta &p; Moldura f; Obra o;
  Mestre(Planta &pl, float x, float y, float z) : p(pl), f{x, z, 1, 0, 0, 1}, o{pl.m, pl.cv, pl.ci, f, y} { p.m.mat = Mat::INTERIOR; }
  /** Planta virada para qualquer lado (dentro de um prédio do mapa). */
  Mestre(Planta &pl, const Moldura &m, float y) : p(pl), f(m), o{pl.m, pl.cv, pl.ci, f, y} { p.m.mat = Mat::INTERIOR; }
  float X(float u) const { return f.ox + u; } float Z(float v) const { return f.oz + v; }
  /** Piso e teto de um cômodo. */
  void chao(float u0, float u1, float v0, float v1, Color piso, Color teto, float alt = ALT) {
    const float y = o.y0, cu = (u0 + u1) * 0.5f, cv = (v0 + v1) * 0.5f;
    const Vector3 a = f.p(u0, v0, y), b = f.p(u1, v0, y), c = f.p(u1, v1, y), d = f.p(u0, v1, y);
    p.m.quadOut(a, b, c, d, piso, f.p(cu, cv, y - 1.f), false); o.colTri(a, b, c); o.colTri(a, c, d);
    const Vector3 ta = f.p(u0, v0, y + alt), tb = f.p(u1, v0, y + alt), tc = f.p(u1, v1, y + alt), td = f.p(u0, v1, y + alt);
    p.m.quadOut(ta, tb, tc, td, teto, f.p(cu, cv, y + alt + 1.f), false); o.colTri(ta, tc, tb); o.colTri(ta, td, tc); // o teto segura a câmera
  }
  /** Ladrilhos: juntas escuras a cada `passo` metros. */
  void juntas(float u0, float u1, float v0, float v1, float passo, Color c) {
    for (float u = u0 + passo; u < u1 - 0.1f; u += passo) o.caixa(u, (v0 + v1) * 0.5f, 0.008f, (v1 - v0) * 0.5f, 0, 0.004f, c);
    for (float v = v0 + passo; v < v1 - 0.1f; v += passo) o.caixa((u0 + u1) * 0.5f, v, (u1 - u0) * 0.5f, 0.008f, 0, 0.004f, c);
  }
  void lampadas(float u0, float u1, float v0, float v1, float passo, float alt = ALT) {
    p.m.mat = Mat::LUZ_INTERIOR; const int nu = std::max(1, int((u1 - u0) / passo + 0.5f)), nv = std::max(1, int((v1 - v0) / passo + 0.5f));
    for (int i = 0; i < nu; ++i) for (int k = 0; k < nv; ++k) {
      const float u = u0 + (float(i) + 0.5f) * (u1 - u0) / float(nu), v = v0 + (float(k) + 0.5f) * (v1 - v0) / float(nv), y = o.y0 + alt - 0.02f;
      p.m.quadOut(f.p(u - 0.6f, v - 0.18f, y), f.p(u + 0.6f, v - 0.18f, y), f.p(u + 0.6f, v + 0.18f, y), f.p(u - 0.6f, v + 0.18f, y), Color{255, 250, 236, 255}, f.p(u, v, y + 1.f), false);
    }
    p.m.mat = Mat::INTERIOR;
  }
  /** Parede reta de (u0,v0) a (u1,v1), com vãos de porta (posição ao longo dela, em metros). `faixa` na altura do corrimão. */
  void parede(float u0, float v0, float u1, float v1, Color c, Color faixa, std::initializer_list<float> portas = {}, float alt = ALT, float larg = 1.2f) {
    const bool aoLongoU = std::fabs(u1 - u0) > std::fabs(v1 - v0); const float a0 = aoLongoU ? std::min(u0, u1) : std::min(v0, v1), a1 = aoLongoU ? std::max(u0, u1) : std::max(v0, v1);
    const auto bloco = [&](float a, float b, float ya, float yb, float e, Color k, bool col) { if (b - a < 0.02f) return; const float m = (a + b) * 0.5f, h = (b - a) * 0.5f; if (aoLongoU) o.caixa(m, v0, h, e, ya, yb, k, col); else o.caixa(u0, m, e, h, ya, yb, k, col); };
    float de = a0;
    const auto trecho = [&](float a, float b) { bloco(a, b, 0, alt, 0.07f, c, true); bloco(a, b, 0, 0.1f, 0.08f, escurecer(c, 0.6f), false); bloco(a, b, 0.95f, 1.1f, 0.078f, faixa, false); };
    for (const float d : portas) {
      const float p0 = a0 + d - larg * 0.5f, p1 = p0 + larg; trecho(de, p0); bloco(p0, p1, PORTA_H, alt, 0.07f, c, true);
      for (const float q : {p0, p1}) bloco(q - 0.03f, q + 0.03f, 0, PORTA_H, 0.09f, escurecer(faixa, 0.8f), false);
      de = p1;
    }
    trecho(de, a1);
  }
  /** Luz de lâmpada gravada na cor: cada lado um tom, pé da parede e piso dos cantos mais escuros (o shader do interior não tem direção de luz). */
  void luz(float alt = ALT) {
    MeshData &m = p.m;
    for (std::size_t i = 0; i < m.verts(); ++i) {
      if (m.inf[i * 2] != Mat::INTERIOR) continue;
      const float nx = std::fabs(m.nrm[i * 3]), ny = m.nrm[i * 3 + 1], h = std::clamp((m.pos[i * 3 + 1] - o.y0) / alt, 0.f, 1.f);
      const float k = ny > 0.5f ? 0.90f : ny < -0.5f ? 0.80f : (nx > 0.5f ? 0.80f : 0.94f) * (0.80f + 0.24f * std::sqrt(h));
      for (int c = 0; c < 3; ++c) m.col[i * 4 + std::size_t(c)] = (unsigned char)(std::min(255.f, float(m.col[i * 4 + std::size_t(c)]) * k));
    }
  }
  int no(float u, float v, float y = 0) { const Vector3 q = f.p(u, v, o.y0 + y); p.nos.push_back({q.x, q.z, q.y}); return int(p.nos.size()) - 1; }
  void liga(int a, int b) { p.arestas.push_back(std::uint16_t(a)); p.arestas.push_back(std::uint16_t(b)); }
  void posto(std::uint8_t papel, Planta::Pose pose, float u, float v, float du, float dv, int n, float y = 0) { const Vector3 q = f.p(u, v, o.y0 + y); p.postos.push_back({q.x, q.z, q.y, f.yaw(du, dv), pose, papel, n}); }
  void acao(int id, float u, float v, float raio, const char *t) { const Vector3 q = f.p(u, v, o.y0); p.acoes.push_back({q.x, q.z, raio, id, t, q.y}); }
  void placa(float u, float v, float y, float du, float dv, float tam, Color c, const char *t) { const Vector3 q = f.p(u, v, o.y0 + y); p.placas.push_back({q.x, q.y, q.z, f.yaw(du, dv), tam, c, t}); }
  /** Lugar de sentar do jogador: `u, v` é o assento e (du, dv) para onde ele olha. */
  void sofa(float u, float v, float du, float dv, const char *t = "[E] sentar no sofá") { posto(Papel::ASSENTO, Planta::SENTADO, u, v, du, dv, -1); acao(AcaoSala::SENTAR, u + du * 0.75f, v + dv * 0.75f, 1.0f, t); }
  void cadeira(float u, float v, float du, float dv, Color c) {
    o.caixa(u, v, 0.22f, 0.22f, 0.40f, 0.46f, c); o.caixa(u, v, 0.03f, 0.03f, 0, 0.40f, Color{90, 92, 96, 255});
    o.caixa(u - du * 0.21f, v - dv * 0.21f, dv != 0 ? 0.22f : 0.03f, dv != 0 ? 0.03f : 0.22f, 0.46f, 0.92f, c, true);
  }
  void vaso(float u, float v) { o.caixa(u, v, 0.18f, 0.18f, 0, 0.42f, Color{176, 110, 78, 255}, true); for (int k = 0; k < 5; ++k) o.caixa(u + 0.13f * std::cos(float(k) * 1.26f), v + 0.13f * std::sin(float(k) * 1.26f), 0.11f, 0.11f, 0.42f + 0.1f * float(k % 3), 0.85f + 0.12f * float(k % 2), Color{(unsigned char)(52 + k * 8), (unsigned char)(120 + k * 7), 60, 255}); }
  void janela(float u, float v, float lado, float meia) { // janela fosca na parede de trás dos quartos (luz de fora)
    o.caixa(u, v, 0.05f, meia + 0.06f, 0.95f, 2.2f, BRANCO); p.m.mat = Mat::LUZ_INTERIOR; o.faceU(u + lado * 0.056f, lado, v - meia, v - 0.03f, 1.0f, 2.15f, Color{198, 222, 236, 255}); o.faceU(u + lado * 0.056f, lado, v + 0.03f, v + meia, 1.0f, 2.15f, Color{198, 222, 236, 255}); p.m.mat = Mat::INTERIOR;
  }
};
namespace Plantas { void casa(Mestre &q, int i); void igreja(Mestre &q); void terminal(Mestre &q); } // cada família de plantas no seu arquivo
