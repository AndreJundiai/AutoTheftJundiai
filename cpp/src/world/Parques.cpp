#include "world/Parques.hpp"
#include "map/Terrain.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>

// ---------------------------------------------------------------------------------------------------------------
// Catálogo
// ---------------------------------------------------------------------------------------------------------------
bool CatalogoParques::carregar(const std::string &caminho) {
  std::ifstream f(caminho);
  if (!f) return false;
  const nlohmann::json j = nlohmann::json::parse(f, nullptr, false);
  if (j.is_discarded()) return false;
  raio = j.value("raio_m", raio); areaMin = j.value("area_min_m2", areaMin); recuo = j.value("recuo_pista_m", recuo);
  bancoCada = std::max(6.f, j.value("banco_a_cada_m", bancoCada));
  pessoasDia = j.value("pessoas_dia", pessoasDia); pessoasNoite = j.value("pessoas_noite", pessoasNoite);
  const std::string pc = j.value("pista_cor", "");
  if (pc.size() == 7 && pc[0] == '#') { const unsigned v = unsigned(std::stoul(pc.substr(1), nullptr, 16)); pista = Color{(unsigned char)(v >> 16), (unsigned char)(v >> 8), (unsigned char)v, 255}; }
  especiais.clear();
  for (const auto &e : j.value("especiais", nlohmann::json::array())) {
    ParqueEspecial p;
    p.nome = e.value("nome", ""); p.lugar = e.value("lugar", "");
    for (const auto &w : e.value("palavras", nlohmann::json::array())) p.palavras.push_back(w.get<std::string>());
    p.monumentoUva = e.value("monumento", "") == "uva"; p.pavilhao = e.value("pavilhao", false); p.estufa = e.value("estufa", false); p.raio = e.value("raio_m", 0.f);
    p.pessoasDia = e.value("pessoas_dia", pessoasDia);
    especiais.push_back(std::move(p));
  }
  return true;
}

Vector2 ParqueInfo::naPista(float s, float &yaw) const {
  if (nPista < 2) { yaw = 0; return {cx, cz}; }
  const float L = acum[nPista];
  s = std::fmod(s, L); if (s < 0) s += L;
  int i = 0;
  while (i < nPista - 1 && acum[i + 1] < s) ++i;
  const Vector2 &a = pista[i], &b = pista[(i + 1) % nPista];
  const float seg = acum[i + 1] - acum[i], u = seg > 1e-3f ? (s - acum[i]) / seg : 0.f;
  yaw = std::atan2(b.x - a.x, b.y - a.y);
  return {a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u};
}

bool ParqueInfo::dentro(float x, float z) const {
  if ((x - cx) * (x - cx) + (z - cz) * (z - cz) > raio * raio) return false;
  bool in = false;
  for (std::size_t i = 0, n = contorno.size(), j = n - 1; i < n; j = i++) {
    const Vector2 &a = contorno[i], &b = contorno[j];
    if ((a.y > z) != (b.y > z) && x < (b.x - a.x) * (z - a.y) / (b.y - a.y) + a.x) in = !in;
  }
  return in;
}

// ---------------------------------------------------------------------------------------------------------------
// Geometria
// ---------------------------------------------------------------------------------------------------------------
namespace {
bool dentroPoly(const std::vector<Vector3> &p, float x, float z) {
  bool in = false;
  for (std::size_t i = 0, n = p.size(), j = n - 1; i < n; j = i++)
    if ((p[i].z > z) != (p[j].z > z) && x < (p[j].x - p[i].x) * (z - p[i].z) / (p[j].z - p[i].z) + p[i].x) in = !in;
  return in;
}
float distBorda(const std::vector<Vector3> &p, float x, float z) {
  float d = 1e9f;
  for (std::size_t i = 0, n = p.size(); i < n; ++i) {
    const Vector3 &a = p[i], &b = p[(i + 1) % n];
    const float vx = b.x - a.x, vz = b.z - a.z, l2 = vx * vx + vz * vz;
    const float t = l2 > 0 ? std::clamp(((x - a.x) * vx + (z - a.z) * vz) / l2, 0.f, 1.f) : 0.f;
    d = std::min(d, std::hypot(x - (a.x + vx * t), z - (a.z + vz * t)));
  }
  return d;
}

/** Monta caixas (orientadas por (ux,uz)) iluminadas pelo sol, com colisão opcional. */
struct Obra {
  MeshData &m;
  std::vector<float> &cv;
  std::vector<std::uint32_t> &ci;
  void colTri(Vector3 a, Vector3 b, Vector3 c) {
    const std::uint32_t k = std::uint32_t(cv.size() / 3);
    for (const Vector3 &q : {a, b, c}) cv.insert(cv.end(), {q.x, q.y, q.z});
    ci.insert(ci.end(), {k, k + 1, k + 2});
  }
  /** Caixa centrada em (x,z), meia-largura hu ao longo de (ux,uz) e hv na perpendicular, de y0 a y1. */
  void caixa(float x, float z, float ux, float uz, float hu, float hv, float y0, float y1, Color c, bool col = false) {
    const float vx = -uz, vz = ux;
    auto P = [&](float su, float sv, float y) { return Vector3{x + ux * hu * su + vx * hv * sv, y, z + uz * hu * su + vz * hv * sv}; };
    const Vector3 q[8] = {P(-1, -1, y0), P(1, -1, y0), P(1, 1, y0), P(-1, 1, y0), P(-1, -1, y1), P(1, -1, y1), P(1, 1, y1), P(-1, 1, y1)};
    const Vector3 cen{x, (y0 + y1) * 0.5f, z};
    const int fc[5][4] = {{4, 5, 6, 7}, {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}};
    for (const auto &k : fc) {
      m.quadOut(q[k[0]], q[k[1]], q[k[2]], q[k[3]], c, cen);
      if (col) { colTri(q[k[0]], q[k[1]], q[k[2]]); colTri(q[k[0]], q[k[2]], q[k[3]]); }
    }
  }
};

void banco(Obra &o, float x, float y, float z, float yaw) {
  const float fx = std::sin(yaw), fz = std::cos(yaw), ux = fz, uz = -fx; // frente (para a pista) e lado
  const Color madeira{150, 98, 58, 255}, ferro{52, 56, 60, 255};
  o.caixa(x, z, ux, uz, 0.8f, 0.22f, y + 0.42f, y + 0.48f, madeira, true);                          // assento
  o.caixa(x - fx * 0.22f, z - fz * 0.22f, ux, uz, 0.8f, 0.03f, y + 0.5f, y + 0.95f, madeira);        // encosto
  for (float s : {-0.7f, 0.7f}) o.caixa(x + ux * s, z + uz * s, ux, uz, 0.04f, 0.22f, y, y + 0.42f, ferro);
}

void poste(Obra &o, float x, float y, float z) {
  o.caixa(x, z, 1, 0, 0.06f, 0.06f, y, y + 3.8f, Color{60, 64, 68, 255}, true);
  o.m.mat = Mat::POSTE_LUZ;
  o.caixa(x, z, 1, 0, 0.22f, 0.22f, y + 3.8f, y + 4.1f, Color{250, 236, 200, 255});
  o.m.mat = Mat::LISO;
}

void quiosque(Obra &o, float x, float y, float z, Color teto) {
  o.caixa(x, z, 1, 0, 1.3f, 1.3f, y, y + 1.0f, Color{236, 228, 210, 255}, true);   // balcão
  for (float a : {-1.f, 1.f}) for (float b : {-1.f, 1.f}) o.caixa(x + a * 1.2f, z + b * 1.2f, 1, 0, 0.07f, 0.07f, y + 1.0f, y + 2.4f, Color{90, 70, 50, 255});
  o.caixa(x, z, 1, 0, 1.7f, 1.7f, y + 2.4f, y + 2.6f, teto);                         // telhado
  o.caixa(x, z, 1, 0, 1.0f, 1.0f, y + 2.6f, y + 2.95f, teto);
}

void pavilhao(Obra &o, float x, float y, float z) {
  const Color pilar{232, 226, 214, 255}, teto{168, 52, 46, 255};
  for (float a = -10.f; a <= 10.01f; a += 5.f)
    for (float b : {-6.f, 6.f}) o.caixa(x + a, z + b, 1, 0, 0.25f, 0.25f, y - 0.5f, y + 6.f, pilar, true);
  o.caixa(x, z, 1, 0, 11.f, 7.f, y + 6.f, y + 6.5f, teto);                           // cobertura
  o.caixa(x, z, 1, 0, 9.f, 5.f, y + 6.5f, y + 7.4f, teto);
  o.caixa(x, z, 1, 0, 10.5f, 6.5f, y - 0.4f, y + 0.12f, Color{200, 196, 186, 255}, true); // piso do pavilhão
}

/** Estufa de vidro de 14 × 7 m, aberta nas duas pontas, com bancadas de mudas. */
void estufa(Obra &o, float x, float y, float z) {
  const Color ferro{226, 232, 230, 255}, vidro{150, 190, 180, 255}, terra{92, 64, 44, 255};
  static constexpr Color FOLHA[4] = {{58, 128, 62, 255}, {92, 158, 70, 255}, {44, 104, 66, 255}, {130, 170, 78, 255}};
  o.caixa(x, z, 1, 0, 7.2f, 3.7f, y - 0.4f, y + 0.08f, Color{196, 192, 182, 255}, true);
  for (float a = -7.f; a <= 7.01f; a += 3.5f) { // pórticos
    for (float b : {-3.5f, 3.5f}) o.caixa(x + a, z + b, 1, 0, 0.06f, 0.06f, y, y + 2.6f, ferro, true);
    for (float s : {-1.f, 1.f}) o.m.quad2({x + a - 0.05f, y + 2.55f, z + s * 3.5f}, {x + a + 0.05f, y + 2.55f, z + s * 3.5f}, {x + a + 0.05f, y + 4.1f, z}, {x + a - 0.05f, y + 4.1f, z}, ferro);
  }
  o.caixa(x, z, 1, 0, 7.05f, 0.06f, y + 4.05f, y + 4.17f, ferro);
  int k = 0;
  for (float b : {-2.6f, 2.6f}) { // bancadas junto do vidro; o meio fica livre para andar
    o.caixa(x, z + b, 1, 0, 6.4f, 0.5f, y + 0.55f, y + 0.72f, terra, true);
    for (float a = -6.f; a <= 6.01f; a += 0.8f, ++k) o.caixa(x + a, z + b, 0.8f, 0.6f, 0.24f, 0.24f, y + 0.72f, y + 1.0f + 0.22f * float((k * 7) % 4), FOLHA[k % 4]);
  }
  for (float b : {-3.5f, 3.5f}) for (float s : {-1.f, 1.f}) o.colTri({x + s * 7.f, y, z + b}, {x - s * 7.f, y, z + b}, {x + s * 7.f, y + 2.6f, z + b});
  o.m.mat = Mat::VIDRO_CARRO;
  for (float s : {-1.f, 1.f}) {
    o.m.quad2({x - 7.f, y + 0.1f, z + s * 3.5f}, {x + 7.f, y + 0.1f, z + s * 3.5f}, {x + 7.f, y + 2.55f, z + s * 3.5f}, {x - 7.f, y + 2.55f, z + s * 3.5f}, vidro);
    o.m.quad2({x - 7.f, y + 2.55f, z + s * 3.5f}, {x + 7.f, y + 2.55f, z + s * 3.5f}, {x + 7.f, y + 4.1f, z}, {x - 7.f, y + 4.1f, z}, vidro);
  }
  o.m.mat = Mat::LISO;
}

/** Canteiro baixo de flores, com guia de pedra. */
void canteiro(Obra &o, float x, float y, float z, float ux, float uz, int k) {
  static constexpr Color FLOR[5] = {{222, 62, 74, 255}, {244, 190, 48, 255}, {236, 236, 228, 255}, {170, 84, 184, 255}, {238, 128, 58, 255}};
  o.caixa(x, z, ux, uz, 2.0f, 0.9f, y - 0.3f, y + 0.22f, Color{186, 180, 168, 255}, true);
  o.caixa(x, z, ux, uz, 1.85f, 0.75f, y + 0.22f, y + 0.27f, Color{84, 60, 42, 255});
  for (int i = 0; i < 12; ++i) {
    const float a = (float(i % 6) - 2.5f) * 0.6f, b = i < 6 ? -0.36f : 0.36f, px = x + ux * a - uz * b, pz = z + uz * a + ux * b;
    o.caixa(px, pz, 0.7071f, 0.7071f, 0.17f, 0.17f, y + 0.27f, y + 0.46f, Color{66, 132, 60, 255});
    o.caixa(px, pz, 0.7071f, 0.7071f, 0.14f, 0.14f, y + 0.46f, y + 0.62f, FLOR[(k + i / 3) % 5]);
  }
}

void monumentoUva(Obra &o, float x, float y, float z) {
  o.caixa(x, z, 1, 0, 1.6f, 1.6f, y - 0.4f, y + 1.1f, Color{196, 190, 178, 255}, true); // pedestal
  static constexpr Color UVA[3] = {{104, 38, 116, 255}, {128, 52, 140, 255}, {86, 30, 98, 255}};
  // cacho invertido: 9 bagos em cima, 4 no meio, 1 embaixo (cubos girados 45° para parecerem redondos)
  struct Camada { float y; int n; float d; } cam[3] = {{3.9f, 3, 0.9f}, {3.05f, 2, 0.9f}, {2.2f, 1, 0.f}};
  int k = 0;
  for (const Camada &c : cam)
    for (int a = 0; a < c.n; ++a)
      for (int b = 0; b < c.n; ++b, ++k) {
        const float ox = (float(a) - float(c.n - 1) * 0.5f) * c.d, oz = (float(b) - float(c.n - 1) * 0.5f) * c.d;
        o.caixa(x + ox, z + oz, 0.7071f, 0.7071f, 0.42f, 0.42f, y + c.y - 0.42f, y + c.y + 0.42f, UVA[k % 3]);
      }
  o.caixa(x, z, 1, 0, 0.09f, 0.09f, y + 4.3f, y + 5.1f, Color{110, 76, 44, 255});              // cabo
  o.caixa(x + 0.7f, z, 0.86f, 0.5f, 0.75f, 0.45f, y + 4.75f, y + 4.85f, Color{70, 140, 60, 255}); // folha
}
}

namespace ParqueGeo {
bool montar(const CatalogoParques &cat, const Terrain &ter, const std::vector<Vector3> &pts, int especial, std::uint32_t sem, const std::function<bool(float, float)> &livre,
            MeshData &m, std::vector<float> &cv, std::vector<std::uint32_t> &ci, ParqueInfo &info) {
  const std::size_t n = pts.size();
  if (n < 3) return false;
  float per = 0;
  for (std::size_t i = 0; i < n; ++i) per += std::hypot(pts[(i + 1) % n].x - pts[i].x, pts[(i + 1) % n].z - pts[i].z);
  const float passo = std::max(8.f, per / float(ParqueInfo::MAX_PISTA - 4));
  // ---- pista: pontos ao longo do contorno, recuados para dentro ----
  info.nPista = 0;
  float resto = 0;
  for (std::size_t i = 0; i < n && info.nPista < ParqueInfo::MAX_PISTA; ++i) {
    const Vector3 &a = pts[i], &b = pts[(i + 1) % n];
    const float L = std::hypot(b.x - a.x, b.z - a.z);
    if (L < 0.01f) continue;
    const float ex = (b.x - a.x) / L, ez = (b.z - a.z) / L;
    for (float t = resto; t < L && info.nPista < ParqueInfo::MAX_PISTA; t += passo) {
      const float bx = a.x + ex * t, bz = a.z + ez * t;
      float nx = -ez, nz = ex;
      if (!dentroPoly(pts, bx + nx * 1.f, bz + nz * 1.f)) { nx = -nx; nz = -nz; }
      const float px = bx + nx * cat.recuo, pz = bz + nz * cat.recuo;
      if (!dentroPoly(pts, px, pz) || distBorda(pts, px, pz) < cat.recuo * 0.7f) continue;
      if (info.nPista > 0 && std::hypot(px - info.pista[info.nPista - 1].x, pz - info.pista[info.nPista - 1].y) < passo * 0.5f) continue;
      info.pista[info.nPista++] = {px, pz};
    }
    resto = std::fmod(resto + L, passo);
    resto = resto > 0 ? passo - resto : 0;
  }
  if (info.nPista < 6) return false;
  info.acum[0] = 0;
  for (int i = 0; i < info.nPista; ++i) {
    const Vector2 &a = info.pista[i], &b = info.pista[(i + 1) % info.nPista];
    info.acum[i + 1] = info.acum[i] + std::hypot(b.x - a.x, b.y - a.y);
  }
  // ---- praça: ponto mais longe das bordas (grade de 6 m) ----
  float minx = 1e9f, minz = 1e9f, maxx = -1e9f, maxz = -1e9f;
  for (const Vector3 &p : pts) { minx = std::min(minx, p.x); maxx = std::max(maxx, p.x); minz = std::min(minz, p.z); maxz = std::max(maxz, p.z); }
  float melhor = -1;
  const float gs = std::max(6.f, std::max(maxx - minx, maxz - minz) / 50.f);
  for (float x = minx + gs * 0.5f; x < maxx; x += gs)
    for (float z = minz + gs * 0.5f; z < maxz; z += gs) {
      if (!dentroPoly(pts, x, z) || !livre(x, z)) continue; // praça com igreja no meio: não é dentro da igreja
      const float d = distBorda(pts, x, z);
      if (d > melhor) { melhor = d; info.pracaX = x; info.pracaZ = z; }
    }
  if (melhor < 6.f) return false;

  Obra o{m, cv, ci};
  m.mat = Mat::LISO; m.param = 0;
  // ---- pista (faixa de 2,6 m que segue o relevo) ----
  for (int i = 0; i < info.nPista; ++i) {
    const Vector2 &a = info.pista[i], &b = info.pista[(i + 1) % info.nPista];
    const float L = std::hypot(b.x - a.x, b.y - a.y);
    if (L < 0.01f) continue;
    const float nx = -(b.y - a.y) / L * 1.3f, nz = (b.x - a.x) / L * 1.3f;
    auto P = [&](float x, float z) { return Vector3{x, ter.height(x, z) + 0.11f, z}; };
    const int passos = std::max(1, int(std::ceil(L / 2.5f))); // pedaços curtos: num só, a pista cortava a lombada e sumia debaixo da grama
    for (int k = 0; k < passos; ++k) {
      const float u = float(k) / float(passos), v = float(k + 1) / float(passos), ax = a.x + (b.x - a.x) * u, az = a.y + (b.y - a.y) * u, bx = a.x + (b.x - a.x) * v, bz = a.y + (b.y - a.y) * v;
      const Vector3 q0 = P(ax - nx, az - nz), q1 = P(ax + nx, az + nz), q2 = P(bx + nx, bz + nz), q3 = P(bx - nx, bz - nz);
      m.quadOut(q0, q1, q2, q3, cat.pista, {(q0.x + q2.x) * 0.5f, std::min(q0.y, q2.y) - 5.f, (q0.z + q2.z) * 0.5f});
    }
  }
  // ---- bancos (lado de dentro, virados para a pista) e postes (lado de fora) ----
  info.nBancos = 0;
  const float volta = info.acum[info.nPista];
  int k = 0;
  for (float s = cat.bancoCada * 0.5f; s < volta - 2.f && info.nBancos < ParqueInfo::MAX_BANCOS; s += cat.bancoCada, ++k) {
    float yaw; const Vector2 p = info.naPista(s, yaw);
    float nx = std::cos(yaw), nz = -std::sin(yaw); // perpendicular à pista
    if (nx * (info.pracaX - p.x) + nz * (info.pracaZ - p.y) < 0) { nx = -nx; nz = -nz; } // para o lado da praça
    const float bx = p.x + nx * 2.3f, bz = p.y + nz * 2.3f;
    if (dentroPoly(pts, bx, bz) && livre(bx, bz)) {
      const float by = ter.height(bx, bz), byaw = std::atan2(-nx, -nz); // de frente para a pista
      banco(o, bx, by, bz, byaw);
      info.bancos[info.nBancos++] = {bx - nx * 0.15f, bz - nz * 0.15f, byaw};
    }
    if (k % 2 == 0) { const float lx = p.x - nx * 1.9f, lz = p.y - nz * 1.9f; if (livre(lx, lz)) poste(o, lx, ter.height(lx, lz), lz); }
  }
  // ---- praça: quiosques; no especial, pavilhão e monumento ----
  const ParqueEspecial *esp = especial >= 0 && especial < int(cat.especiais.size()) ? &cat.especiais[std::size_t(especial)] : nullptr;
  const float py = ter.height(info.pracaX, info.pracaZ);
  if (esp && esp->monumentoUva) monumentoUva(o, info.pracaX, py, info.pracaZ);
  const Color tetos[3] = {{214, 72, 52, 255}, {46, 120, 190, 255}, {236, 170, 40, 255}};
  int nq = 0;
  for (float d : {9.f, -9.f}) {
    const float qx = info.pracaX + (esp && esp->estufa ? d * 1.5f : d), qz = info.pracaZ + (esp ? 0 : 3.f);
    if (dentroPoly(pts, qx, qz) && distBorda(pts, qx, qz) > 4.f && livre(qx, qz) && livre(qx + 3.f, qz) && livre(qx - 3.f, qz) && livre(qx, qz + 3.f) && livre(qx, qz - 3.f)) quiosque(o, qx, ter.height(qx, qz), qz, tetos[(sem + std::uint32_t(nq++)) % 3]);
  }
  if (esp && esp->estufa) {
    for (float d : {17.f, -17.f, 26.f, -26.f}) { // a estufa ao lado da praça, onde couber
      const float ex2 = info.pracaX, ez2 = info.pracaZ + d; bool cabe = true;
      for (float a : {-8.f, 0.f, 8.f}) for (float b : {-4.5f, 4.5f}) cabe &= dentroPoly(pts, ex2 + a, ez2 + b) && livre(ex2 + a, ez2 + b);
      if (cabe) { info.temEstufa = true; info.estufaX = ex2; info.estufaZ = ez2; estufa(o, ex2, ter.height(ex2, ez2) + 0.15f, ez2); break; }
    }
    for (int i = 0; i < 8; ++i) { // roda de canteiros, com passagem entre eles
      const float a = 0.3927f + 0.7854f * float(i), kx = info.pracaX + std::cos(a) * 6.5f, kz = info.pracaZ + std::sin(a) * 6.5f;
      if (dentroPoly(pts, kx, kz) && livre(kx, kz)) canteiro(o, kx, ter.height(kx, kz), kz, -std::sin(a), std::cos(a), i);
    }
  }
  if (esp && esp->pavilhao) {
    for (float d : {20.f, -20.f}) {
      const float vx = info.pracaX, vz = info.pracaZ + d;
      if (dentroPoly(pts, vx, vz) && distBorda(pts, vx, vz) > 12.f) { pavilhao(o, vx, ter.height(vx, vz), vz); break; }
    }
  }
  // ---- dados ----
  info.contorno.clear(); info.cx = 0; info.cz = 0;
  for (const Vector3 &p : pts) { info.contorno.push_back({p.x, p.z}); info.cx += p.x; info.cz += p.z; }
  info.cx /= float(n); info.cz /= float(n); info.raio = 0;
  for (const Vector3 &p : pts) info.raio = std::max(info.raio, std::hypot(p.x - info.cx, p.z - info.cz));
  info.especial = esp != nullptr;
  info.pessoasDia = esp ? esp->pessoasDia : cat.pessoasDia;
  info.pessoasNoite = cat.pessoasNoite;
  if (esp) info.nome = esp->nome;
  return true;
}
}
