#include "map/Shopping.hpp"
#include "map/Terrain.hpp"
#include <cstdio>

namespace Shopping {
namespace {
using Fachada::Face;
constexpr Color METAL{72, 76, 82, 255}, LUZ{255, 232, 188, 255}, ESCURO{34, 36, 40, 255}, VIDRO_COR[TOTAL] = {{150, 184, 198, 255}, {140, 180, 194, 255}};
constexpr Color FAIXA[TOTAL] = {{22, 74, 72, 255}, {196, 44, 112, 255}}, FRISO[TOTAL] = {{176, 132, 84, 255}, {38, 164, 170, 255}};
constexpr const char *NOME[TOTAL] = {"JundiAQUI Shopping", "Míni Shopping"};

/** Superfície plana a `w` metros da parede, com material próprio e desenho em metros. */
void plano(MeshData &m, const Face &F, float mat, float u0, float u1, float y0, float y1, float w, Color c, float param = 0) {
  m.mat = mat; m.param = param;
  m.quadUV(F.p(u0, w, y0), F.p(u1, w, y0), F.p(u1, w, y1), F.p(u0, w, y1), {u0, 0}, {u1, 0}, {u1, y1 - y0}, {u0, y1 - y0}, c);
  m.mat = Mat::LISO; m.param = 0;
}
/** Bloco solto na frente da parede (pilar, marquise), com colisão. */
void bloco(Cenario::Dupla d, std::vector<float> &cv, std::vector<std::uint32_t> &ci, const Face &F, float u0, float u1, float w0, float w1, float y0, float y1, Color c) {
  const Vector3 q[8] = {F.p(u0, w0, y0), F.p(u1, w0, y0), F.p(u1, w1, y0), F.p(u0, w1, y0), F.p(u0, w0, y1), F.p(u1, w0, y1), F.p(u1, w1, y1), F.p(u0, w1, y1)}, meio = F.p((u0 + u1) * 0.5f, (w0 + w1) * 0.5f, (y0 + y1) * 0.5f);
  constexpr int L[6][4] = {{4, 5, 6, 7}, {0, 1, 2, 3}, {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}};
  for (MeshData *m : {&d.perto, &d.longe}) { m->mat = Mat::LISO; m->param = 0; for (const auto &k : L) m->quadOut(q[k[0]], q[k[1]], q[k[2]], q[k[3]], c, meio); }
  const std::uint32_t b = std::uint32_t(cv.size() / 3); for (const Vector3 &v : q) cv.insert(cv.end(), {v.x, v.y, v.z});
  for (const auto &k : L) ci.insert(ci.end(), {b + std::uint32_t(k[0]), b + std::uint32_t(k[1]), b + std::uint32_t(k[2]), b + std::uint32_t(k[0]), b + std::uint32_t(k[2]), b + std::uint32_t(k[3])});
}
/** Pano de vidro com montantes e travessas; de noite, uma faixa de luz por andar aparece por trás. */
void vidraca(Cenario::Dupla d, const Face &F, int q, float u0, float u1, float y0, float y1) {
  const int n = std::max(1, int((u1 - u0) / 2.6f + 0.5f)); const float passo = (u1 - u0) / float(n);
  for (MeshData *m : {&d.perto, &d.longe}) {
    plano(*m, F, Mat::VIDRO, u0, u1, y0, y1, 0.10f, VIDRO_COR[q], -3.f);
    m->mat = Mat::LISO; m->param = -2; for (float y = y0 + 3.7f; y < y1 - 0.4f; y += 4.2f) F.barra(*m, u0, u1, y, y + 0.16f, 0.16f, LUZ, false); m->param = 0;
    F.barra(*m, u0 - 0.15f, u1 + 0.15f, y1, y1 + 0.28f, 0.34f, METAL, true, true); F.barra(*m, u0 - 0.15f, u1 + 0.15f, y0 - 0.25f, y0, 0.24f, METAL, true, true);
  }
  for (int i = 0; i <= n; ++i) { const float u = u0 + passo * float(i); F.barra(d.perto, u - 0.05f, u + 0.05f, y0, y1, 0.22f, METAL, false, true); }
}
}

int qual(const std::string &id) { return id == "jundiai-shopping" ? AQUI : id == "maxi-shopping" ? MINI : NENHUM; }

Entrada entrada(const std::vector<Vector3> &pts, const std::vector<Fachada::Trecho> &tr, const Rua &rua, Terrain &ter, bool ala) {
  const std::size_t n = pts.size(); Entrada e; float nota = -1e9f; if (ala) return e;
  for (std::size_t i = 0; i < n; ++i) { // a parede da entrada: larga e virada para a rua
    const Vector3 &a = pts[i], &b = pts[(i + 1) % n]; const float L = tr[i].L, mx = (a.x + b.x) * 0.5f, mz = (a.z + b.z) * 0.5f; if (L < 14.f) continue;
    float rx = mx, rz = mz; const float dist = rua(mx, mz, rx, rz), lado = (rx - mx) * -(b.z - a.z) + (rz - mz) * (b.x - a.x); // > 0: a rua fica do lado de fora
    if (const float s = std::min(L, 70.f) - std::min(dist, 120.f) * 0.6f - (lado > 0 ? 0.f : 60.f); s > nota) { nota = s; e.frente = int(i); }
  }
  if (e.frente < 0) return e;
  const Vector3 &a = pts[std::size_t(e.frente)], &b = pts[(std::size_t(e.frente) + 1) % n]; e.L = tr[std::size_t(e.frente)].L; e.meio = e.L * 0.5f; e.meia = std::min(4.2f, e.L * 0.2f); e.alto = 3.9f;
  const Face F = Fachada::face(a, b, e.L); const Vector3 fora = F.p(e.meio, 1.6f, 0), pe = F.p(e.meio, 0, 0); e.chao = std::max(ter.heightRelevo(fora.x, fora.z), ter.heightRelevo(pe.x, pe.z)) + 0.05f; return e;
}

void fachada(Cenario::Dupla d, std::vector<float> &cv, std::vector<std::uint32_t> &ci, const std::vector<Vector3> &pts, const std::vector<Fachada::Trecho> &tr, int q, const Rua &rua, Terrain &ter, float top, const Entrada &e, ChunkData &c) {
  const std::size_t n = pts.size(); const int frente = e.frente;
  for (std::size_t i = 0; i < n; ++i) {
    const Vector3 &a = pts[i], &b = pts[(i + 1) % n]; const float L = tr[i].L; if (L < 1.f) continue;
    const Face F = Fachada::face(a, b, L); const float chao = std::max(a.y, b.y);
    for (MeshData *m : {&d.perto, &d.longe}) { // rufo colorido e fio de luz no alto, em volta do prédio todo
      m->mat = Mat::LISO; m->param = 0; F.barra(*m, 0, L, top - 1.15f, top - 0.25f, 0.14f, FAIXA[q]);
      m->param = -2; F.barra(*m, 0, L, top - 1.32f, top - 1.20f, 0.17f, q == MINI ? FRISO[q] : LUZ, false); m->param = 0;
    }
    if (int(i) == frente || L < 7.f) continue;
    if (q == AQUI) { // garagem: três rasgos na horizontal, com guarda-corpo
      for (int k = 0; k < 3; ++k) { const float y = chao + 1.1f + 3.4f * float(k); if (y + 1.7f > top - 3.f) break;
        for (MeshData *m : {&d.perto, &d.longe}) { m->mat = Mat::LISO; m->quad(F.p(0.9f, 0.03f, y), F.p(L - 0.9f, 0.03f, y), F.p(L - 0.9f, 0.03f, y + 1.55f), F.p(0.9f, 0.03f, y + 1.55f), ESCURO);
          m->param = -2; F.barra(*m, 0.9f, L - 0.9f, y + 1.38f, y + 1.44f, 0.05f, LUZ, false); m->param = 0; }
        F.barra(d.perto, 0.7f, L - 0.7f, y - 0.12f, y + 0.12f, 0.28f, FRISO[q]); F.barra(d.perto, 0.9f, L - 0.9f, y + 0.55f, y + 0.61f, 0.12f, METAL);
        for (float u = 0.9f; u < L; u += 6.f) F.barra(d.perto, u, u + 0.45f, y, y + 1.55f, 0.10f, PAREDE[q], false, true); }
    } else { // prédio comprido e baixo: friso no meio e pilastras
      for (MeshData *m : {&d.perto, &d.longe}) { m->mat = Mat::LISO; F.barra(*m, 0, L, chao + 4.4f, chao + 4.9f, 0.10f, FRISO[q]); }
      for (float u = 4.f; u < L - 1.f; u += 8.f) F.barra(d.perto, u, u + 0.6f, chao - 0.3f, top - 1.35f, 0.16f, Fachada::vezes(PAREDE[q], 0.86f), false, true);
    }
  }
  if (frente < 0) return;
  // ---- frente: pano de vidro, pórtico, portas iluminadas e letreiro ----
  const Vector3 &a = pts[std::size_t(frente)], &b = pts[(std::size_t(frente) + 1) % n]; const float L = tr[std::size_t(frente)].L, meio = e.meio; const Face F = Fachada::face(a, b, L);
  const float chao = e.chao;
  const float baixo = std::max({a.y, b.y, chao}) + 0.5f, sinal = q == AQUI ? 3.0f : 2.7f, meiaPorta = e.meia, altoPorta = 4.6f, yVidro = top - (q == AQUI ? 5.4f : 5.f);
  const float W = std::min(L - 2.f, q == AQUI ? 48.f : 34.f), u0 = q == AQUI ? meio - W * 0.5f : std::max(meio - meiaPorta - 2.f, 1.f), u1 = std::min(u0 + W, L - 1.f); // Míni: a ala nova, de vidro, fica de um lado só
  if (u0 < meio - meiaPorta - 0.6f) vidraca(d, F, q, u0, meio - meiaPorta - 0.5f, baixo, yVidro);
  if (u1 > meio + meiaPorta + 0.6f) vidraca(d, F, q, meio + meiaPorta + 0.5f, u1, baixo, yVidro);
  if (yVidro > chao + altoPorta + 2.f) { // por cima da porta; onde há terraço, o vidro para embaixo dele e recomeça em cima
    const float a0 = meio - meiaPorta - 0.4f, a1 = meio + meiaPorta + 0.4f, y0 = chao + altoPorta + 1.1f, t0 = chao + e.terraco, t1 = t0 + e.alto; if (e.terraco <= 0) vidraca(d, F, q, a0, a1, y0, yVidro);
    else { vidraca(d, F, q, a0, a1, y0, t0 - 0.3f); if (yVidro > t1 + 1.2f) vidraca(d, F, q, a0, a1, t1 + 0.4f, yVidro); for (MeshData *m : {&d.perto, &d.longe}) { m->mat = Mat::LISO; m->param = 0; F.barra(*m, a0, a1, t0 - 0.28f, t0, 0.5f, FRISO[q], true, true); F.barra(*m, a0, a1, t1, t1 + 0.35f, 0.5f, FRISO[q], true, true); for (const float s : {-1.f, 1.f}) F.barra(*m, meio + s * (meiaPorta + 0.2f) - 0.2f, meio + s * (meiaPorta + 0.2f) + 0.2f, t0, t1, 0.3f, METAL, false, true); } }
  }
  if (!e.dentro) for (MeshData *m : {&d.perto, &d.longe}) { // vão aceso com as folhas de vidro
    plano(*m, F, Mat::LISO, meio - meiaPorta, meio + meiaPorta, chao - 0.6f, chao + altoPorta, 0.09f, ESCURO); plano(*m, F, Mat::LISO, meio - meiaPorta, meio + meiaPorta, chao, chao + altoPorta - 0.5f, 0.12f, Color{236, 206, 156, 255}, -2);
  }
  const int folhas = 6; if (!e.dentro) for (int i = 0; i <= folhas; ++i) { const float u = meio - meiaPorta + 2.f * meiaPorta * float(i) / float(folhas); F.barra(d.perto, u - 0.045f, u + 0.045f, chao, chao + altoPorta - 0.5f, 0.2f, METAL, false, true); }
  if (!e.dentro) F.barra(d.perto, meio - meiaPorta, meio + meiaPorta, chao + 2.45f, chao + 2.6f, 0.2f, METAL); if (!e.dentro) F.barra(d.perto, meio - meiaPorta, meio + meiaPorta, chao + 1.0f, chao + 1.05f, 0.18f, METAL);
  const float sai = q == AQUI ? 3.4f : 2.6f; const Color portico = q == AQUI ? Color{238, 232, 220, 255} : FAIXA[q];
  for (const float s : {-1.f, 1.f}) { const float u = meio + s * (meiaPorta + 0.5f); bloco(d, cv, ci, F, u - 0.35f, u + 0.35f, sai - 0.8f, sai, chao - 1.5f, chao + altoPorta, portico); }
  if (e.dentro) { // pilaretes: gente passa, carro não; e o batente do vão
    for (int i = -2; i < 2; ++i) { const float u = meio + 1.7f * (float(i) + 0.5f); bloco(d, cv, ci, F, u - 0.09f, u + 0.09f, sai - 0.35f, sai - 0.17f, chao - 1.f, chao + 0.9f, FRISO[q]); }
    for (MeshData *m : {&d.perto, &d.longe}) { m->mat = Mat::LISO; m->param = 0; F.barra(*m, meio - meiaPorta - 0.12f, meio + meiaPorta + 0.12f, chao + e.alto - 0.02f, chao + e.alto + 0.14f, 0.14f, METAL, true, true); for (const float s : {-1.f, 1.f}) F.barra(*m, meio + s * (meiaPorta + 0.06f) - 0.06f, meio + s * (meiaPorta + 0.06f) + 0.06f, chao, chao + e.alto, 0.14f, METAL, false, true); }
  }
  bloco(d, cv, ci, F, meio - meiaPorta - 1.1f, meio + meiaPorta + 1.1f, 0.05f, sai + 0.3f, chao + altoPorta, chao + altoPorta + 0.75f, portico);
  for (MeshData *m : {&d.perto, &d.longe}) { m->mat = Mat::LISO; m->param = -2; const float y = chao + altoPorta - 0.02f; m->quad(F.p(meio - meiaPorta, 0.3f, y), F.p(meio + meiaPorta, 0.3f, y), F.p(meio + meiaPorta, sai - 0.3f, y), F.p(meio - meiaPorta, sai - 0.3f, y), LUZ); m->param = 0; } // forro aceso
  if (e.dentro) { // quem vem a pé vê a entrada da calçada: letreiro no pórtico e tapete até a porta
    LetreiroInfo l; const Vector3 p = F.p(meio, sai + 0.38f, chao + altoPorta + 0.37f); l.x = p.x; l.y = p.y; l.z = p.z; l.nx = F.nx; l.nz = F.nz; l.alto = 0.52f; l.meia = meiaPorta; l.placa = false; l.cor = std::uint8_t(6 + q); std::snprintf(l.nome, sizeof l.nome, "ENTRADA DE PEDESTRES"); c.letreiros.push_back(l);
    bloco(d, cv, ci, F, meio - meiaPorta - 0.6f, meio + meiaPorta + 0.6f, sai + 0.28f, sai + 0.35f, chao + altoPorta + 0.06f, chao + altoPorta + 0.69f, Fachada::vezes(FAIXA[q], 0.8f));
    // calçada da porta até a rua, por cima da ladeira, com faixa de piso claro de cada lado
    float rx = 0, rz = 0; const Vector3 pe = F.p(meio, 0, 0); const float ate = std::clamp(rua(pe.x, pe.z, rx, rz) + 1.f, sai, 16.f), w = meiaPorta; const int nw = int(ate / 0.8f) + 1, nu = 10; const auto P = [&](int i, int k) { const float u = meio - w + 2.f * w * float(i) / float(nu), v = ate * float(k) / float(nw); Vector3 q = F.p(u, v, 0); q.y = ter.height(q.x, q.z) + 0.045f; if (v < 1.2f) q.y = std::max(q.y, chao + 0.012f); return q; };
    for (MeshData *m : {&d.perto, &d.longe}) { m->mat = Mat::LISO; m->param = 0; for (int k = 0; k < nw; ++k) for (int i = 0; i < nu; ++i) m->quad(P(i, k), P(i, k + 1), P(i + 1, k + 1), P(i + 1, k), i == 0 || i == nu - 1 ? Fachada::vezes(FAIXA[q], 0.8f) : (i + k) % 2 ? Color{188, 182, 170, 255} : Color{174, 168, 156, 255}); }
  }
  if (q == MINI) { // "Entrada do Sol": meio sol de lata em cima do pórtico
    const float y = chao + altoPorta + 0.75f; constexpr int RAIOS = 10; constexpr Color SOL{250, 186, 44, 255}, RAIO{246, 134, 40, 255};
    for (MeshData *m : {&d.perto, &d.longe}) { m->mat = Mat::LISO; m->param = -2;
      for (int i = 0; i < RAIOS; ++i) { const float g0 = PI * float(i) / RAIOS, g1 = PI * float(i + 1) / RAIOS, gm = (g0 + g1) * 0.5f, r = 1.35f, w = sai + 0.05f;
        m->tri(F.p(meio, w, y), F.p(meio + r * std::cos(g0), w, y + r * std::sin(g0)), F.p(meio + r * std::cos(g1), w, y + r * std::sin(g1)), SOL);
        m->tri(F.p(meio + 1.5f * std::cos(gm - 0.1f), w, y + 1.5f * std::sin(gm - 0.1f)), F.p(meio + 2.25f * std::cos(gm), w, y + 2.25f * std::sin(gm)), F.p(meio + 1.5f * std::cos(gm + 0.1f), w, y + 1.5f * std::sin(gm + 0.1f)), RAIO); }
      m->param = 0; }
  }
  // o resto da parede da frente: painéis coloridos em pé, com fio de luz
  constexpr Color PAINEIS[TOTAL][3] = {{{176, 132, 84, 255}, {146, 104, 64, 255}, {198, 158, 108, 255}}, {{38, 164, 170, 255}, {250, 186, 44, 255}, {196, 44, 112, 255}}};
  int k = 0; for (float u = 2.2f; u + 3.f < L; u += 5.2f, ++k) if (u + 3.f < u0 - 0.8f || u > u1 + 0.8f) {
    const float y0 = baixo + 1.2f, y1 = top - 2.4f; if (y1 < y0 + 2.f) break;
    for (MeshData *m : {&d.perto, &d.longe}) { m->mat = Mat::LISO; m->param = 0; F.barra(*m, u, u + 3.f, y0, y1, 0.16f, PAINEIS[q][k % 3], true, true); m->param = -2; F.barra(*m, u, u + 3.f, y0 - 0.14f, y0 - 0.02f, 0.24f, LUZ, false); m->param = 0; }
  }
  // letreiro: placa no alto e letras (render/Letreiros), lidas de longe
  LetreiroInfo l; l.nx = F.nx; l.nz = F.nz; l.alto = sinal; l.meia = std::min(L * 0.46f, sinal * 0.29f * float(std::string(NOME[q]).size()) + 0.8f); l.cor = std::uint8_t(6 + q); l.placa = true;
  const float ys = top - 0.7f, h = sinal * 0.65f + 0.18f; bloco(d, cv, ci, F, meio - l.meia - 0.2f, meio + l.meia + 0.2f, 0.02f, 0.5f, ys - h, ys + h, Fachada::vezes(FAIXA[q], 0.8f));
  const Vector3 pl = F.p(meio, 0.62f, ys); l.x = pl.x; l.y = pl.y; l.z = pl.z; std::snprintf(l.nome, sizeof l.nome, "%s", NOME[q]); c.letreiros.push_back(l);
  const Vector3 porta = F.p(meio, 0.9f, chao); c.shoppings.push_back({porta.x, chao, porta.z, std::atan2(F.nx, F.nz), q, meiaPorta, top, nullptr, {}});
  if (q == AQUI) for (float u = 5.f; u < L - 3.f; u += 7.5f) if (std::fabs(u - meio) > meiaPorta + 3.f) { // palmeiras e jardim na frente, onde há espaço até a rua
    const Vector3 p = F.p(u, 3.6f, 0); float rx, rz; if (rua(p.x, p.z, rx, rz) < 1.6f) continue;
    const float y = ter.height(p.x, p.z); Cenario::palmeira(d, p.x, y, p.z, 1.15f, Fachada::hh(u, 7.f)); c.troncos.push_back({p.x, 0.25f, p.z}); for (const float s : {-1.6f, -0.8f, 0.9f, 1.7f}) { const Vector3 g = F.p(u + s, 3.2f + 0.3f * s, 0); Cenario::arbusto(d, g.x, ter.height(g.x, g.z), g.z, 0.55f, Fachada::hh(u + s, 3.f)); }
  }
  TraceLog(LOG_INFO, "ATJ: %s: entrada em %.0f, %.0f, parede de %.0f m, altura %.0f m", NOME[q], double(porta.x), double(porta.z), double(L), double(top - chao));
}
}
