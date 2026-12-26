#include "viagem/CityGenerator.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>

namespace {
constexpr int NENHUM = -1;
enum Classe : std::uint8_t { TRUNK, PRIMARIA, SECUNDARIA, TERCIARIA, RESIDENCIAL, N_CLASSES };
constexpr const char *NOME_CLASSE[N_CLASSES] = {"trunk", "primary", "secondary", "tertiary", "residential"};
constexpr float LARGURA[N_CLASSES] = {12, 10, 9, 8, 7}; // as mesmas de map/ChunkBuilder
constexpr float CALCADA = 3.0f;                         // m entre o asfalto e o lote (calçada de 2,4 m e uma folga)
constexpr float JUNTA = 9.f;                            // esquinas mais perto que isto viram uma só
std::uint64_t mistura(std::uint64_t h, std::uint64_t v) { h ^= v + 0x9E3779B97F4A7C15ull + (h << 6) + (h >> 2); return h * 0xBF58476D1CE4E5B9ull; }
float grade03(float v) { return std::round(v / 0.3f) * 0.3f; } // a malha do trânsito junta as pontas numa grade de 0,3 m
float pontoSeg(Vector2 q, Vector2 a, Vector2 b, float *u = nullptr) {
  const float vx = b.x - a.x, vz = b.y - a.y, l2 = vx * vx + vz * vz, t = l2 > 0 ? std::clamp(((q.x - a.x) * vx + (q.y - a.y) * vz) / l2, 0.f, 1.f) : 0.f; if (u) *u = t;
  return std::hypot(q.x - a.x - vx * t, q.y - a.y - vz * t);
}
bool cruza(Vector2 a, Vector2 b, Vector2 c, Vector2 d, float &t, float &u) {
  const float rx = b.x - a.x, ry = b.y - a.y, sx = d.x - c.x, sy = d.y - c.y, k = rx * sy - ry * sx; if (std::fabs(k) < 1e-6f) return false;
  t = ((c.x - a.x) * sy - (c.y - a.y) * sx) / k; u = ((c.x - a.x) * ry - (c.y - a.y) * rx) / k; return t >= 0 && t <= 1 && u >= 0 && u <= 1;
}
float segSeg(Vector2 a, Vector2 b, Vector2 c, Vector2 d) { float t, u; return cruza(a, b, c, d, t, u) ? 0.f : std::min({pontoSeg(a, c, d), pontoSeg(b, c, d), pontoSeg(c, a, b), pontoSeg(d, a, b)}); }
bool noPredio(const CityGenerator::Predio &q, Vector2 v) { bool d = false; for (int i = 0, j = q.n - 1; i < q.n; j = i++) { const Vector2 a = q.p[std::size_t(i)], b = q.p[std::size_t(j)]; if ((a.y > v.y) != (b.y > v.y) && v.x < (b.x - a.x) * (v.y - a.y) / (b.y - a.y) + a.x) d = !d; } return d; }
/** Distância entre um prédio e um trecho de reta (0 se tocam). */
float predioSeg(const CityGenerator::Predio &q, Vector2 a, Vector2 b) { if (noPredio(q, a) || noPredio(q, b)) return 0; float m = 1e9f; for (int i = 0; i < q.n; ++i) m = std::min(m, segSeg(q.p[std::size_t(i)], q.p[std::size_t((i + 1) % q.n)], a, b)); return m; }
float predioPredio(const CityGenerator::Predio &a, const CityGenerator::Predio &b) { if (noPredio(a, b.c) || noPredio(b, a.c)) return 0; float m = 1e9f; for (int i = 0; i < a.n; ++i) m = std::min(m, predioSeg(b, a.p[std::size_t(i)], a.p[std::size_t((i + 1) % a.n)])); return m; }
}

// ---------------------------------------------------------------- ajudantes
void CityGenerator::Grade::por(float x0, float z0, float x1, float z1, int i) {
  for (int a = int(std::floor(x0 / cel)); a <= int(std::floor(x1 / cel)); ++a) for (int b = int(std::floor(z0 / cel)); b <= int(std::floor(z1 / cel)); ++b) m[(std::uint64_t(std::uint32_t(a)) << 32) | std::uint32_t(b)].push_back(i);
}
template <class F> void CityGenerator::Grade::ver(float x0, float z0, float x1, float z1, F &&f) const { // pode repetir o mesmo índice; f devolve falso para parar
  for (int a = int(std::floor(x0 / cel)); a <= int(std::floor(x1 / cel)); ++a) for (int b = int(std::floor(z0 / cel)); b <= int(std::floor(z1 / cel)); ++b)
    if (const auto it = m.find((std::uint64_t(std::uint32_t(a)) << 32) | std::uint32_t(b)); it != m.end()) for (int i : it->second) if (!f(i)) return;
}

CityGenerator::CityGenerator(const Projection &p, const CityRecipe &r, std::uint32_t s) : proj(p), R(r), seed(s ? s : r.seed) {
  float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f; for (const auto &b : R.bairros) { x0 = std::min(x0, b.x - b.raio); x1 = std::max(x1, b.x + b.raio); z0 = std::min(z0, b.z - b.raio); z1 = std::max(z1, b.z + b.raio); }
  ox = grade03(CX - (x0 + x1) * 0.5f); oz = grade03(CZ - (z0 + z1) * 0.5f);
}
const char *CityGenerator::nomeEtapa(int e) { static const char *N[N_ETAPAS + 1] = {"relevo e água", "ruas principais", "ruas dos bairros", "esquinas", "aeroporto", "prédios e lojas", "índice", "checagem", "pronta"}; return N[std::clamp(e, 0, int(N_ETAPAS))]; }
bool CityGenerator::passo() {
  if (feita >= N_ETAPAS) return false;
  rng = std::uint32_t(mistura(seed, std::uint64_t(feita) + 77)) | 1u; // cada etapa tem a sua sequência: mudar uma não muda as outras
  switch (feita) { case E_RELEVO: eRelevo(); break; case E_AVENIDAS: eAvenidas(); break; case E_RUAS: eRuas(); break; case E_MALHA: eMalha(); break; case E_AEROPORTO: eAeroporto(); break; case E_PREDIOS: ePredios(); break; case E_INDICE: eIndice(); break; default: eConferir(); break; }
  ++feita; return true;
}
int CityGenerator::por(const std::string &s) { if (s.empty()) return NENHUM; const auto [it, novo] = ondeTexto.try_emplace(s, int(textos.size())); if (novo) textos.push_back(s); return it->second; }
CityGenerator::Poly CityGenerator::fazer(const std::vector<Vector2> &p, const std::string &nome) {
  Poly q; q.x0 = q.z0 = 1e9f; q.x1 = q.z1 = -1e9f; q.nome = por(nome); for (const Vector2 &v : p) { const Vector2 w = mundo(v.x, v.y); q.p.push_back(w); q.x0 = std::min(q.x0, w.x); q.x1 = std::max(q.x1, w.x); q.z0 = std::min(q.z0, w.y); q.z1 = std::max(q.z1, w.y); } return q;
}
bool CityGenerator::dentroDe(const Poly &q, float x, float z) {
  if (x < q.x0 || x > q.x1 || z < q.z0 || z > q.z1) return false; bool d = false;
  for (std::size_t i = 0, n = q.p.size(), j = n - 1; i < n; j = i++) if ((q.p[i].y > z) != (q.p[j].y > z) && x < (q.p[j].x - q.p[i].x) * (z - q.p[i].y) / (q.p[j].y - q.p[i].y) + q.p[i].x) d = !d;
  return d;
}
float CityGenerator::ateBorda(const Poly &q, float x, float z) { float m = 1e9f; for (std::size_t i = 0, n = q.p.size(); i < n; ++i) m = std::min(m, pontoSeg({x, z}, q.p[i], q.p[(i + 1) % n])); return m; }
bool CityGenerator::naAgua(float x, float z, float folga) const { for (const Poly &q : aguas) { if (x < q.x0 - folga || x > q.x1 + folga || z < q.z0 - folga || z > q.z1 + folga) continue; if (dentroDe(q, x, z) || (folga > 0 && ateBorda(q, x, z) < folga)) return true; } return false; }
bool CityGenerator::proibido(float x, float z, float folga) const {
  if (naAgua(x, z, folga + 14.f)) return true;
  for (const auto *v : {&verdes, &campos}) for (const Poly &q : *v) { if (x < q.x0 - folga || x > q.x1 + folga || z < q.z0 - folga || z > q.z1 + folga) continue; if (dentroDe(q, x, z) || ateBorda(q, x, z) < folga) return true; }
  for (const Predio &q : casas) if (std::hypot(x - q.c.x, z - q.c.y) < q.r + folga) return true; // pontos marcantes (na hora das ruas, só eles existem)
  return false;
}
int CityGenerator::dono(float x, float z) const { // bairro mais perto, em relação ao tamanho dele
  int b = NENHUM; float m = 1.f; for (std::size_t i = 0; i < R.bairros.size(); ++i) { const auto &q = R.bairros[i]; const float d = std::hypot(x - ox - q.x, z - oz - q.z) / q.raio; if (d < m) { m = d; b = int(i); } } return b;
}
const char *CityGenerator::bairro(float x, float z) const { for (const Poly &q : verdes) if (q.nome >= 0 && dentroDe(q, x, z)) return textos[std::size_t(q.nome)].c_str(); for (const Poly &q : campos) if (dentroDe(q, x, z)) return R.aeroportos.empty() ? nullptr : R.aeroportos[0].nome.c_str(); const int b = dono(x, z); return b >= 0 ? R.bairros[std::size_t(b)].nome.c_str() : nullptr; }

// ---------------------------------------------------------------- 1. relevo e água
float CityGenerator::alturaExata(float x, float z) const {
  float h = 0; const float lx = x - ox, lz = z - oz; for (const auto &m : R.morros) { const float d2 = ((lx - m.x) * (lx - m.x) + (lz - m.z) * (lz - m.z)) / (m.raio * m.raio); if (d2 < 9.f) h += m.alt * std::exp(-d2 * 1.4f); }
  const auto suave = [](float k) { k = std::clamp(k, 0.f, 1.f); return k * k * (3 - 2 * k); };
  float k = 1; for (const Poly &q : aguas) k = std::min(k, dentroDe(q, x, z) ? 0.f : suave((ateBorda(q, x, z) - 20.f) / R.margem)); // plano na margem: a água e a orla no mesmo nível
  for (const Poly &q : campos) k = std::min(k, dentroDe(q, x, z) ? 0.f : suave((ateBorda(q, x, z) - 60.f) / 300.f)); // aeroporto plano
  return R.base + h * k;
}
void CityGenerator::eRelevo() {
  for (const auto &a : R.agua) aguas.push_back(fazer(a.p, a.nome)); for (const auto &a : R.parques) verdes.push_back(fazer(a.p, a.nome)); for (const auto &a : R.aeroportos) if (a.area.size() >= 3) campos.push_back(fazer(a.area, a.nome));
  relevo.assign(std::size_t(NG) * NG, 0.f); for (int j = 0; j < NG; ++j) for (int i = 0; i < NG; ++i) relevo[std::size_t(j) * NG + std::size_t(i)] = alturaExata(CX - MEIO + float(i) * PASSO, CZ - MEIO + float(j) * PASSO);
  // pontos marcantes primeiro: as ruas dos bairros desviam deles
  for (const auto &m : R.marcos) { const float c = std::cos(m.giro), s = std::sin(m.giro); bool primeira = true;
    for (const auto &q : m.partes) {
      const Vector2 o = mundo(m.x + q.x * c - q.z * s, m.z + q.x * s + q.z * c); std::vector<Predio> ps;
      if (q.rExt > 0) { constexpr int N = 20; for (int i = 0; i < N; ++i) { Predio w; w.n = 4; const float a0 = 2 * PI * float(i) / N, a1 = 2 * PI * float(i + 1) / N; const auto V = [&](float r, float a) { const float x = r * std::sin(a) * 1.18f, z = r * std::cos(a); return Vector2{o.x + x * c - z * s, o.y + x * s + z * c}; }; w.p = {V(q.rExt, a0), V(q.rExt, a1), V(q.rInt, a1), V(q.rInt, a0)}; ps.push_back(w); } }
      else if (q.r > 0) { Predio w; w.n = 8; for (int i = 0; i < 8; ++i) { const float a = 2 * PI * (float(i) + 0.5f) / 8; w.p[std::size_t(i)] = {o.x + q.r * std::sin(a), o.y + q.r * std::cos(a)}; } ps.push_back(w); }
      else ps.push_back(caixa(o, c, s, q.l, q.p));
      for (Predio &w : ps) { w.alt = q.alt; w.classe = por(q.classe); colocar(w, primeira ? m.nome : std::string(), primeira ? m.tipo : std::string(), true); primeira = false; }
    }
  }
}
float CityGenerator::altura(float x, float z) const {
  if (relevo.empty()) return R.base; const float u = std::clamp((x - CX + MEIO) / PASSO, 0.f, float(NG - 2)), v = std::clamp((z - CZ + MEIO) / PASSO, 0.f, float(NG - 2)); const int i = std::min(NG - 2, int(u)), j = std::min(NG - 2, int(v)); const float a = u - float(i), b = v - float(j);
  const float *q = &relevo[std::size_t(j) * NG + std::size_t(i)]; return (q[0] * (1 - a) + q[1] * a) * (1 - b) + (q[NG] * (1 - a) + q[NG + 1] * a) * b;
}

// ---------------------------------------------------------------- 2. avenidas
void CityGenerator::eAvenidas() {
  for (const auto &v : R.avenidas) { std::uint8_t c = SECUNDARIA; for (int k = 0; k < N_CLASSES; ++k) if (v.classe == NOME_CLASSE[k]) c = std::uint8_t(k); const int n = por(v.nome); for (std::size_t i = 0; i + 1 < v.p.size(); ++i) segs.push_back({mundo(v.p[i].x, v.p[i].y), mundo(v.p[i + 1].x, v.p[i + 1].y), n, c, {}}); }
}

// ---------------------------------------------------------------- 3. ruas dos bairros: duas famílias de retas, cada bairro com o seu ângulo
void CityGenerator::eRuas() {
  static const char *RADICAL[] = {"das Acácias", "dos Jacarandás", "do Minuano", "da Figueira", "dos Ipês", "da Colina", "do Lago", "das Laranjeiras", "do Pampa", "da Estância", "dos Gerânios", "da Alvorada", "do Trapiche", "das Hortênsias", "da Ponte Velha", "do Mirante", "das Oliveiras", "do Bonde", "da Fonte", "dos Plátanos", "da Serra", "do Porto", "das Videiras", "da Querência"};
  const std::size_t nAv = segs.size(), nNomes = R.ruas.empty() ? std::size(RADICAL) : R.ruas.size(); constexpr float PA = 6.f; int serie = 0;
  for (std::size_t b = 0; b < R.bairros.size(); ++b) { const auto &B = R.bairros[b]; const Vector2 c = mundo(B.x, B.z);
    for (int fam = 0; fam < 2; ++fam) {
      const float ang = B.angulo + (fam ? PI * 0.5f : 0.f), dx = std::cos(ang), dz = std::sin(ang), entre = fam ? B.quadraU : B.quadraV, passa = (fam ? B.quadraV : B.quadraU) * 1.1f; const int n = int(B.raio / entre) + 1;
      for (int k = -n; k <= n; ++k) {
        const float off = (float(k) + 0.5f + (sorte() - 0.5f) * 0.22f) * entre; const int M = int(2.f * (B.raio + passa) / PA); std::vector<std::uint8_t> meu(std::size_t(M + 1), 0), livre(std::size_t(M + 1), 0); const auto P = [&](int i) { const float s = float(i) * PA - B.raio - passa; return Vector2{c.x + dx * s - dz * off, c.y + dz * s + dx * off}; };
        for (int i = 0; i <= M; ++i) { const Vector2 q = P(i); meu[std::size_t(i)] = dono(q.x, q.y) == int(b); bool ok = dentro(q.x, q.y) && !proibido(q.x, q.y, 9.f);
          for (std::size_t s = 0; s < nAv && ok; ++s) { const Seg &S = segs[s]; const float L = std::hypot(S.b.x - S.a.x, S.b.y - S.a.y); if (std::fabs((S.b.x - S.a.x) * dx + (S.b.y - S.a.y) * dz) > 0.86f * L && pontoSeg(q, S.a, S.b) < 34.f) ok = false; } // quase paralela e colada numa avenida: a avenida basta
          livre[std::size_t(i)] = ok; }
        const int alcance = int(passa / PA); std::vector<std::uint8_t> usa(std::size_t(M + 1), 0);
        for (int i = 0; i <= M; ++i) if (meu[std::size_t(i)] && livre[std::size_t(i)]) { for (int s : {-1, 1}) for (int j = 0; j <= alcance; ++j) { const int q = i + s * j; if (q < 0 || q > M || !livre[std::size_t(q)]) break; usa[std::size_t(q)] = 1; if (j && meu[std::size_t(q)]) break; } } // entra uma quadra no vizinho, para achar uma rua dele
        const std::size_t qual = std::size_t(serie) % nNomes, volta = std::size_t(serie) / nNomes; const std::string nome = (R.ruas.empty() ? std::string("Rua ") + RADICAL[qual] : R.ruas[qual]) + (volta ? " " + std::to_string(volta + 1) : ""); bool usou = false;
        for (int i = 0; i <= M;) { if (!usa[std::size_t(i)]) { ++i; continue; } int j = i; while (j < M && usa[std::size_t(j + 1)]) ++j; if (j - i >= 8) { segs.push_back({P(i), P(j), por(nome), RESIDENCIAL, {}}); usou = true; } i = j + 1; }
        if (usou) ++serie;
      }
    }
  }
}

// ---------------------------------------------------------------- 4. esquinas: cruza tudo, junta pontas, tira becos e o que não se liga ao aeroporto
void CityGenerator::eMalha() {
  Grade g; g.cel = 80; for (std::size_t i = 0; i < segs.size(); ++i) { const Seg &s = segs[i]; const int n = 1 + int(std::hypot(s.b.x - s.a.x, s.b.y - s.a.y) / 60.f); for (int k = 0; k < n; ++k) { const auto V = [&](float t) { return Vector2{s.a.x + (s.b.x - s.a.x) * t, s.a.y + (s.b.y - s.a.y) * t}; }; const Vector2 p = V(float(k) / float(n)), q = V(float(k + 1) / float(n)); g.por(std::min(p.x, q.x) - 1, std::min(p.y, q.y) - 1, std::max(p.x, q.x) + 1, std::max(p.y, q.y) + 1, int(i)); } }
  std::vector<int> visto(segs.size(), -1);
  for (std::size_t i = 0; i < segs.size(); ++i) { Seg &s = segs[i]; const int n = 1 + int(std::hypot(s.b.x - s.a.x, s.b.y - s.a.y) / 60.f);
    for (int k = 0; k < n; ++k) { const auto V = [&](float t) { return Vector2{s.a.x + (s.b.x - s.a.x) * t, s.a.y + (s.b.y - s.a.y) * t}; }; const Vector2 p = V(float(k) / float(n)), q = V(float(k + 1) / float(n));
      g.ver(std::min(p.x, q.x) - 16, std::min(p.y, q.y) - 16, std::max(p.x, q.x) + 16, std::max(p.y, q.y) + 16, [&](int j) { if (std::size_t(j) <= i || visto[std::size_t(j)] == int(i)) return true; visto[std::size_t(j)] = int(i); Seg &o = segs[std::size_t(j)]; float t, u;
        if (cruza(s.a, s.b, o.a, o.b, t, u)) { const Vector2 x = V(t); s.cortes.push_back({t, x}); o.cortes.push_back({u, x}); return true; }
        for (const Vector2 e : {o.a, o.b}) if (pontoSeg(e, s.a, s.b, &t) < 14.f) s.cortes.push_back({t, e}); // a ponta quase encosta: encosta
        for (const Vector2 e : {s.a, s.b}) if (pontoSeg(e, o.a, o.b, &u) < 14.f) o.cortes.push_back({u, e}); return true; }); } }
  // nós
  std::vector<Vector2> nos; Grade gn; gn.cel = JUNTA; const auto no = [&](Vector2 p) { int r = NENHUM; float m = JUNTA; gn.ver(p.x - JUNTA, p.y - JUNTA, p.x + JUNTA, p.y + JUNTA, [&](int i) { const float d = std::hypot(nos[std::size_t(i)].x - p.x, nos[std::size_t(i)].y - p.y); if (d < m) { m = d; r = i; } return true; }); if (r >= 0) return r; p = {grade03(p.x), grade03(p.y)}; nos.push_back(p); gn.por(p.x, p.y, p.x, p.y, int(nos.size()) - 1); return int(nos.size()) - 1; };
  struct Ar { int a, b, nome; std::uint8_t classe; bool viva; }; std::vector<Ar> ar; std::map<std::pair<int, int>, int> ja;
  for (Seg &s : segs) { s.cortes.push_back({0.f, s.a}); s.cortes.push_back({1.f, s.b}); std::stable_sort(s.cortes.begin(), s.cortes.end(), [](const auto &p, const auto &q) { return p.first < q.first; }); int antes = no(s.cortes[0].second);
    for (std::size_t k = 1; k < s.cortes.size(); ++k) { const int n = no(s.cortes[k].second); if (n == antes) continue; if (ja.emplace(std::pair{std::min(n, antes), std::max(n, antes)}, 1).second) ar.push_back({antes, n, s.nome, s.classe, true}); antes = n; } }
  segs.clear(); segs.shrink_to_fit();
  std::vector<std::vector<int>> lig(nos.size()); for (std::size_t i = 0; i < ar.size(); ++i) { lig[std::size_t(ar[i].a)].push_back(int(i)); lig[std::size_t(ar[i].b)].push_back(int(i)); }
  // duas ruas saindo da mesma esquina quase no mesmo rumo: fica a mais importante
  for (std::size_t n = 0; n < nos.size(); ++n) for (std::size_t i = 0; i < lig[n].size(); ++i) for (std::size_t j = i + 1; j < lig[n].size(); ++j) { Ar &p = ar[std::size_t(lig[n][i])], &q = ar[std::size_t(lig[n][j])]; if (!p.viva || !q.viva) continue; const Vector2 o = nos[n], a = nos[std::size_t(p.a == int(n) ? p.b : p.a)], b = nos[std::size_t(q.a == int(n) ? q.b : q.a)]; const float la = std::hypot(a.x - o.x, a.y - o.y), lb = std::hypot(b.x - o.x, b.y - o.y); if (((a.x - o.x) * (b.x - o.x) + (a.y - o.y) * (b.y - o.y)) > 0.93f * la * lb) (p.classe > q.classe || (p.classe == q.classe && la > lb) ? p : q).viva = false; }
  const auto grau = [&](int n) { int k = 0; for (int e : lig[std::size_t(n)]) k += ar[std::size_t(e)].viva; return k; };
  std::vector<int> fila; for (std::size_t n = 0; n < nos.size(); ++n) if (grau(int(n)) == 1) fila.push_back(int(n));
  while (!fila.empty()) { const int n = fila.back(); fila.pop_back(); if (grau(n) != 1) continue; for (int e : lig[std::size_t(n)]) if (Ar &q = ar[std::size_t(e)]; q.viva) { q.viva = false; const int o = q.a == n ? q.b : q.a; if (grau(o) == 1) fila.push_back(o); } }
  // fica só o que se alcança de carro a partir do acesso do aeroporto (ou, sem aeroporto, do centro)
  Vector2 raiz = mundo(0, 0); if (!R.aeroportos.empty()) raiz = mundo(R.aeroportos[0].tx, R.aeroportos[0].tz); int ini = NENHUM; float m = 1e9f; for (const Ar &q : ar) if (q.viva && q.classe <= SECUNDARIA) if (const float d = pontoSeg(raiz, nos[std::size_t(q.a)], nos[std::size_t(q.b)]); d < m) { m = d; ini = q.a; }
  std::vector<std::uint8_t> chega(nos.size(), 0); if (ini >= 0) { chega[std::size_t(ini)] = 1; fila.assign(1, ini); while (!fila.empty()) { const int n = fila.back(); fila.pop_back(); for (int e : lig[std::size_t(n)]) if (const Ar &q = ar[std::size_t(e)]; q.viva) for (int o : {q.a, q.b}) if (!chega[std::size_t(o)]) { chega[std::size_t(o)] = 1; fila.push_back(o); } } }
  for (const Ar &q : ar) if (q.viva && chega[std::size_t(q.a)]) malha.push_back({nos[std::size_t(q.a)], nos[std::size_t(q.b)], LARGURA[q.classe], q.nome, q.classe});
  std::stable_sort(malha.begin(), malha.end(), [](const Rua &p, const Rua &q) { return p.classe < q.classe; }); // as avenidas escolhem os lotes primeiro
  gRua.cel = 60; for (std::size_t i = 0; i < malha.size(); ++i) { const Rua &r = malha[i]; const int n = 1 + int(std::hypot(r.b.x - r.a.x, r.b.y - r.a.y) / 60.f); for (int k = 0; k < n; ++k) { const auto V = [&](float t) { return Vector2{r.a.x + (r.b.x - r.a.x) * t, r.a.y + (r.b.y - r.a.y) * t}; }; const Vector2 p = V(float(k) / float(n)), q = V(float(k + 1) / float(n)); gRua.por(std::min(p.x, q.x), std::min(p.y, q.y), std::max(p.x, q.x), std::max(p.y, q.y), int(i)); } }
}

// ---------------------------------------------------------------- 5. aeroporto: só o da receita, no lugar dela
void CityGenerator::eAeroporto() {
  if (R.aeroportos.empty()) return; const auto &A = R.aeroportos[0]; term = mundo(A.tx, A.tz); if (A.pista.size() < 2) return;
  const auto W = [&](const std::vector<Vector2> &v) { Aerodromo::Linha l; for (const Vector2 &p : v) l.p.push_back(mundo(p.x, p.y)); return l; };
  aero.a = mundo(A.pista[0].x, A.pista[0].y); aero.b = mundo(A.pista.back().x, A.pista.back().y); if (A.taxi.size() > 1) aero.taxis.push_back(W(A.taxi)); if (A.patio.size() > 2) { auto l = W(A.patio); l.p.push_back(l.p[0]); aero.patios.push_back(std::move(l)); } aero.ok = true;
  Predio t = caixa(term, std::cos(A.giro), std::sin(A.giro), A.tl, A.tp); t.alt = A.ta; t.classe = por("terminal"); t.nome = por(A.nome); colocar(t, A.nome, "airport", true);
}

// ---------------------------------------------------------------- 6. prédios
CityGenerator::Predio CityGenerator::caixa(Vector2 c, float ux, float uz, float l, float p) { Predio q; q.n = 4; const float a = l * 0.5f, b = p * 0.5f; const auto V = [&](float u, float v) { return Vector2{c.x + ux * u - uz * v, c.y + uz * u + ux * v}; }; q.p = {V(-a, -b), V(a, -b), V(a, b), V(-a, b)}; return q; }
bool CityGenerator::pertoDaRua(const Predio &q, float folga) const { bool sim = false; const float r = q.r + 12.f; gRua.ver(q.c.x - r, q.c.y - r, q.c.x + r, q.c.y + r, [&](int i) { const Rua &s = malha[std::size_t(i)]; sim = predioSeg(q, s.a, s.b) < s.w * 0.5f + folga; return !sim; }); return sim; }
bool CityGenerator::cabe(const Predio &q, bool marco) const {
  for (int i = 0; i <= q.n; ++i) { const Vector2 v = i == q.n ? q.c : q.p[std::size_t(i)]; if (naAgua(v.x, v.y, 5.f)) return false; if (marco) continue; for (const auto *l : {&verdes, &campos}) for (const Poly &a : *l) if (dentroDe(a, v.x, v.y) || ateBorda(a, v.x, v.y) < 4.f) return false; }
  if (pertoDaRua(q, CALCADA - 0.05f)) return false;
  bool ok = true; gCasa.ver(q.c.x - q.r - 1, q.c.y - q.r - 1, q.c.x + q.r + 1, q.c.y + q.r + 1, [&](int i) { const Predio &o = casas[std::size_t(i)]; if (std::hypot(o.c.x - q.c.x, o.c.y - q.c.y) < o.r + q.r + 0.4f && predioPredio(o, q) < 0.35f) ok = false; return ok; }); return ok;
}
bool CityGenerator::colocar(Predio q, const std::string &nome, const std::string &cat, bool marco) {
  q.c = {}; for (int i = 0; i < q.n; ++i) { q.c.x += q.p[std::size_t(i)].x / float(q.n); q.c.y += q.p[std::size_t(i)].y / float(q.n); } q.r = 0; for (int i = 0; i < q.n; ++i) q.r = std::max(q.r, std::hypot(q.p[std::size_t(i)].x - q.c.x, q.p[std::size_t(i)].y - q.c.y));
  if (!marco && !cabe(q, false)) return false;
  q.nome = por(nome); q.cat = por(cat); q.id = mistura(mistura(seed, std::uint64_t(casas.size()) + 1), std::uint64_t(std::int64_t(q.c.x * 3.f)) * 7919u ^ std::uint64_t(std::int64_t(q.c.y * 3.f))) | 1u;
  gCasa.por(q.c.x - q.r, q.c.y - q.r, q.c.x + q.r, q.c.y + q.r, int(casas.size())); if (q.nome >= 0) pontos.push_back({q.c.x, q.c.y, q.nome, q.cat}); casas.push_back(q); return true;
}
void CityGenerator::servico(const CityRecipe::Servico &s) { // na rua mais perto do ponto pedido onde couber
  const Vector2 o = mundo(s.x, s.z); std::vector<std::pair<float, int>> perto; for (std::size_t i = 0; i < malha.size(); ++i) if (const float d = pontoSeg(o, malha[i].a, malha[i].b); d < 600.f && malha[i].classe >= PRIMARIA) perto.push_back({d, int(i)}); std::sort(perto.begin(), perto.end());
  for (const auto &[d, i] : perto) { const Rua &r = malha[std::size_t(i)]; const float L = std::hypot(r.b.x - r.a.x, r.b.y - r.a.y), ux = (r.b.x - r.a.x) / L, uz = (r.b.y - r.a.y) / L; if (L < s.l + 18.f) continue;
    for (const float lado : {1.f, -1.f}) for (float u = s.l * 0.5f + 9.f; u <= L - s.l * 0.5f - 9.f; u += 6.f) { const float v = lado * (r.w * 0.5f + CALCADA + 0.6f + s.p * 0.5f); Predio q = caixa({r.a.x + ux * u - uz * v, r.a.y + uz * u + ux * v}, ux, uz, s.l, s.p); q.alt = float(s.andares) * 3.2f + 0.6f; if (colocar(q, s.nome, s.categoria, false)) return; } }
  rel.faltas.push_back(s.nome);
}
void CityGenerator::lote(const Rua &r, int lado) {
  using B = CityRecipe::Bairro; const float L = std::hypot(r.b.x - r.a.x, r.b.y - r.a.y); if (L < 24.f) return; const float ux = (r.b.x - r.a.x) / L, uz = (r.b.y - r.a.y) / L; float u = 7.f + r.w * 0.3f;
  while (u < L - 10.f) {
    const float v0 = float(lado) * (r.w * 0.5f + 14.f); const int b = dono(r.a.x + ux * u - uz * v0, r.a.y + uz * u + ux * v0); if (b < 0) { u += 20.f; continue; } const B &q = R.bairros[std::size_t(b)];
    const bool avenida = r.classe <= TERCIARIA; B::Tipo t = q.tipo; if (t == B::MISTO) { const float k = sorte(); t = k < (avenida ? 0.15f : 0.5f) ? B::CASA : k < 0.75f ? B::SOBRADO : B::PREDIO; }
    float frente, fundo, recuo; int and_ = q.andMin + int(sorte() * float(q.andMax - q.andMin + 1)); and_ = std::min(and_, q.andMax);
    switch (t) { case B::CASA: frente = 8 + sorte() * 5; fundo = 9 + sorte() * 5; recuo = 2.5f + sorte() * 3; and_ = 0; break; case B::SOBRADO: frente = 6.5f + sorte() * 5; fundo = 11 + sorte() * 6; recuo = 0.2f; and_ = 1 + int(sorte() * 2.6f); break; case B::GALPAO: frente = 22 + sorte() * 26; fundo = 22 + sorte() * 18; recuo = 3 + sorte() * 5; and_ = 2; break; case B::TORRE: frente = 15 + sorte() * 8; fundo = 15 + sorte() * 8; recuo = 3 + sorte() * 5; break; default: frente = 11 + sorte() * 9; fundo = 14 + sorte() * 10; recuo = 0.2f; and_ = std::max(and_, 2); break; }
    // comércio no térreo: mais nas avenidas; separado para não abrir interior demais ao mesmo tempo
    const bool loja = !R.comercios.empty() && t != B::GALPAO && sorte() < q.comercio * (avenida ? 0.42f : 0.10f); if (loja) { frente = 11 + sorte() * 5; fundo = 12 + sorte() * 5; recuo = 0.3f; and_ = 1 + int(sorte() * 2.f); }
    if (u + frente > L - 7.f) break; if (!loja && sorte() > q.densidade) { u += frente * (0.5f + sorte()); continue; }
    const float v = float(lado) * (r.w * 0.5f + CALCADA + recuo + fundo * 0.5f); Predio p = caixa({r.a.x + ux * (u + frente * 0.5f) - uz * v, r.a.y + uz * (u + frente * 0.5f) + ux * v}, ux, uz, frente, fundo); p.alt = and_ ? float(and_) * (t == B::GALPAO ? 4.2f : 3.1f) + 0.6f : 0.f; if (t == B::GALPAO) p.classe = por("warehouse");
    int cat = NENHUM; if (loja) { bool longe = true; for (const Vector2 &o : lojas) longe = longe && std::hypot(o.x - p.c.x, o.y - p.c.y) > 1.f; const Vector2 c{r.a.x + ux * (u + frente * 0.5f) - uz * v, r.a.y + uz * (u + frente * 0.5f) + ux * v}; for (const Vector2 &o : lojas) longe = longe && std::hypot(o.x - c.x, o.y - c.y) > 42.f; if (longe) { int soma = 0; for (const auto &w : R.comercios) soma += w.peso; int k = nLoja++ * 7 % soma; for (cat = 0; k >= R.comercios[std::size_t(cat)].peso; ++cat) k -= R.comercios[std::size_t(cat)].peso; lojas.push_back(c); } }
    bool pos; if (cat >= 0) { const auto &w = R.comercios[std::size_t(cat)]; int &vez = vezLoja[std::size_t(cat)]; pos = colocar(p, w.nomes[std::size_t(vez) % w.nomes.size()], w.categoria, false); if (pos) ++vez; else lojas.pop_back(); } else pos = colocar(p, "", "", false);
    u += pos ? frente + (t == B::CASA ? 1.6f + sorte() * 2 : t == B::TORRE ? 5 + sorte() * 6 : t == B::GALPAO ? 4 + sorte() * 5 : 0.5f) : 4.f;
  }
}
void CityGenerator::ePredios() { vezLoja.assign(R.comercios.size(), 0); casas.reserve(9000); for (const auto &s : R.servicos) servico(s); for (const Rua &r : malha) for (const int lado : {1, -1}) lote(r, lado); }
void CityGenerator::eIndice() { lojas.clear(); lojas.shrink_to_fit(); casas.shrink_to_fit(); pontos.shrink_to_fit(); }

// ---------------------------------------------------------------- 7. checagem
void CityGenerator::eConferir() {
  rel.ruas = int(malha.size()); rel.predios = int(casas.size()); rel.lugares = int(pontos.size()); std::map<std::pair<int, int>, int> n; std::vector<int> pai; const auto raiz = [&](int i) { while (pai[std::size_t(i)] != i) i = pai[std::size_t(i)] = pai[std::size_t(pai[std::size_t(i)])]; return i; };
  const auto no = [&](Vector2 p) { const auto [it, novo] = n.try_emplace({int(std::lround(p.x / 0.3f)), int(std::lround(p.y / 0.3f))}, int(pai.size())); if (novo) pai.push_back(int(pai.size())); return it->second; };
  for (const Rua &r : malha) { const int a = raiz(no(r.a)), b = raiz(no(r.b)); if (a != b) pai[std::size_t(a)] = b; rel.km += std::hypot(r.b.x - r.a.x, r.b.y - r.a.y) / 1000.f; for (const Poly &q : campos) for (int k = 0; k <= 8; ++k) if (dentroDe(q, r.a.x + (r.b.x - r.a.x) * float(k) / 8, r.a.y + (r.b.y - r.a.y) * float(k) / 8)) { ++rel.noAeroporto; break; } }
  rel.nos = int(pai.size()); for (std::size_t i = 0; i < pai.size(); ++i) rel.componentes += pai[i] == int(i);
  for (std::size_t i = 0; i < casas.size(); ++i) { const Predio &q = casas[i]; if (pertoDaRua(q, 0.4f)) { ++rel.naRua; if (q.nome >= 0) rel.faltas.push_back("na rua: " + textos[std::size_t(q.nome)]); } for (int k = 0; k <= q.n; ++k) if (const Vector2 v = k == q.n ? q.c : q.p[std::size_t(k)]; naAgua(v.x, v.y)) { ++rel.naAgua; break; }
    if (q.classe < 0 || textos[std::size_t(q.classe)] != "estadio") gCasa.ver(q.c.x, q.c.y, q.c.x, q.c.y, [&](int j) { if (std::size_t(j) != i && noPredio(casas[std::size_t(j)], q.c)) { ++rel.sobrepostos; return false; } return true; }); }
  for (const Lugar &l : pontos) { bool perto = false; gRua.ver(l.x - 60, l.z - 60, l.x + 60, l.z + 60, [&](int i) { perto = pontoSeg({l.x, l.z}, malha[std::size_t(i)].a, malha[std::size_t(i)].b) < 60.f; return !perto; }); rel.semRua += !perto; }
  rel.ok = rel.componentes == 1 && rel.naRua == 0 && rel.naAgua == 0 && rel.noAeroporto == 0 && rel.faltas.empty() && rel.predios > 200;
}
std::uint64_t CityGenerator::impressao() const { std::uint64_t h = seed; const auto f = [&](float v) { std::uint32_t b; std::memcpy(&b, &v, 4); h = mistura(h, b); }; for (const Rua &r : malha) { f(r.a.x); f(r.a.y); f(r.b.x); f(r.b.y); h = mistura(h, std::uint64_t(r.nome)); } for (const Predio &q : casas) { for (int i = 0; i < q.n; ++i) { f(q.p[std::size_t(i)].x); f(q.p[std::size_t(i)].y); } f(q.alt); h = mistura(h, std::uint64_t(q.nome + 1)); } return h; }
Vector2 CityGenerator::chegada() const {
  const Vector2 o = R.aeroportos.empty() ? mundo(0, 0) : term; Vector2 m = o; float d = 1e9f; for (const Rua &r : malha) { float t; const float e = pontoSeg(o, r.a, r.b, &t); if (e >= d) continue; d = e; const Vector2 p{r.a.x + (r.b.x - r.a.x) * t, r.a.y + (r.b.y - r.a.y) * t}; const float k = std::min(1.f, (r.w * 0.5f + 1.6f) / std::max(1.f, e)); m = {p.x + (o.x - p.x) * k, p.y + (o.y - p.y) * k}; } return m;
}
float CityGenerator::ateRua(float x, float z, float raio) const { float m = raio; gRua.ver(x - raio, z - raio, x + raio, z + raio, [&](int i) { const Rua &r = malha[std::size_t(i)]; m = std::min(m, pontoSeg({x, z}, r.a, r.b) - r.w * 0.5f); return true; }); return m; }
bool CityGenerator::maisPerto(const char *cat, float &x, float &z) const { const Lugar *m = nullptr; float d = 1e9f; for (const Lugar &l : pontos) if (l.cat >= 0 && textos[std::size_t(l.cat)] == cat) if (const float e = std::hypot(l.x - x, l.z - z); e < d) { d = e; m = &l; } if (!m) return false; x = m->x; z = m->z; return true; }

// ---------------------------------------------------------------- no formato do mapa
std::shared_ptr<const MVT::Tile> CityGenerator::camada(char qual, float x0, float z0, float x1, float z1, int z, int tx, int ty) const {
  constexpr std::uint32_t E = 1u << 20; auto t = std::make_shared<MVT::Tile>(); const auto cam = [&](const char *n) -> MVT::Layer & { t->layers.push_back({}); t->layers.back().name = n; t->layers.back().extent = E; return t->layers.back(); };
  std::unordered_map<std::string, std::uint32_t> chaves; std::map<std::pair<int, std::string>, std::uint32_t> valores;
  const auto prop = [&](MVT::Layer &L, MVT::Feature &f, const char *k, const std::string *s, double d) { const auto [ik, nk] = chaves.try_emplace(k, std::uint32_t(L.keys.size())); if (nk) L.keys.push_back(k); const auto [iv, nv] = valores.try_emplace({s ? 0 : 1, s ? *s : std::to_string(d)}, std::uint32_t(L.values.size())); if (nv) { MVT::Value v; if (s) { v.kind = MVT::Value::STR; v.s = *s; } else { v.kind = MVT::Value::NUM; v.d = d; } L.values.push_back(std::move(v)); } f.tags.push_back(ik->second); f.tags.push_back(iv->second); };
  const auto txt = [&](MVT::Layer &L, MVT::Feature &f, const char *k, const std::string &s) { prop(L, f, k, &s, 0); };
  const auto P = [&](Vector2 v) { double lon, lat; proj.toLonLat(v.x, v.y, lon, lat); return MVT::Point{int(std::lround((TileMath::lon2x(lon, z) - tx) * E)), int(std::lround((TileMath::lat2y(lat, z) - ty) * E))}; };
  const auto zz = [](int v) { return (std::uint32_t(v) << 1) ^ std::uint32_t(v >> 31); };
  const auto geo = [&](MVT::Feature &f, const Vector2 *v, std::size_t n, int tipo) { std::vector<MVT::Point> q; for (std::size_t i = 0; i < n; ++i) q.push_back(P(v[i])); f.type = tipo; if (tipo == 3) { MVT::Ring r = q; r.push_back(q[0]); if (MVT::ringArea(r) < 0) std::reverse(q.begin(), q.end()); }
    int px = 0, py = 0; f.geom.push_back(1u | (1u << 3)); for (std::size_t i = 0; i < q.size(); ++i) { if (i == 1) f.geom.push_back(2u | (std::uint32_t(q.size() - 1) << 3)); f.geom.push_back(zz(q[i].x - px)); f.geom.push_back(zz(q[i].y - py)); px = q[i].x; py = q[i].y; } if (tipo == 3) f.geom.push_back(7u | (1u << 3)); };
  const auto toca = [&](float a0, float b0, float a1, float b1) { return a1 > x0 && a0 < x1 && b1 > z0 && b0 < z1; };
  if (qual == 't') { MVT::Layer &L = cam("segment"); static const std::string road = "road"; for (const Rua &r : malha) { if (!toca(std::min(r.a.x, r.b.x), std::min(r.a.y, r.b.y), std::max(r.a.x, r.b.x), std::max(r.a.y, r.b.y))) continue; MVT::Feature f; txt(L, f, "subtype", road); txt(L, f, "class", NOME_CLASSE[r.classe]); if (r.nome >= 0) txt(L, f, "@name", textos[std::size_t(r.nome)]); const Vector2 v[2] = {r.a, r.b}; geo(f, v, 2, 2); L.features.push_back(std::move(f)); } }
  else if (qual == 'b') { MVT::Layer &L = cam("building"); std::vector<int> quais; gCasa.ver(x0, z0, x1, z1, [&](int i) { quais.push_back(i); return true; }); std::sort(quais.begin(), quais.end()); quais.erase(std::unique(quais.begin(), quais.end()), quais.end());
    for (int i : quais) { const Predio &q = casas[std::size_t(i)]; MVT::Feature f; f.id = q.id; if (q.alt > 0) prop(L, f, "height", nullptr, q.alt); if (q.classe >= 0 || q.nome >= 0) txt(L, f, "@name", (q.nome >= 0 ? textos[std::size_t(q.nome)] : std::string()) + (q.classe >= 0 ? " (" + textos[std::size_t(q.classe)] + ")" : "")); geo(f, q.p.data(), q.n, 3); L.features.push_back(std::move(f)); } }
  else if (qual == 'p') { MVT::Layer &L = cam("place"); for (const Lugar &l : pontos) if (toca(l.x, l.z, l.x, l.z)) { MVT::Feature f; txt(L, f, "@name", textos[std::size_t(l.nome)]); if (l.cat >= 0) txt(L, f, "basic_category", textos[std::size_t(l.cat)]); prop(L, f, "confidence", nullptr, 1); const Vector2 v{l.x, l.z}; geo(f, &v, 1, 1); L.features.push_back(std::move(f)); } }
  else {
    const auto areas = [&](const char *n, const std::vector<Poly> &v, const char *sub, const char *cls) { chaves.clear(); valores.clear(); MVT::Layer &L = cam(n); for (const Poly &q : v) if (toca(q.x0, q.z0, q.x1, q.z1)) { MVT::Feature f; txt(L, f, "subtype", sub); txt(L, f, "class", cls); if (q.nome >= 0) txt(L, f, "@name", textos[std::size_t(q.nome)]); geo(f, q.p.data(), q.p.size(), 3); L.features.push_back(std::move(f)); } };
    areas("land_use", verdes, "park", "park"); areas("water", aguas, "lake", "lake"); chaves.clear(); valores.clear(); MVT::Layer &L = cam("infrastructure");
    const auto infra = [&](const char *cls, const std::vector<Vector2> &v, int tipo) { MVT::Feature f; txt(L, f, "class", cls); geo(f, v.data(), v.size(), tipo); L.features.push_back(std::move(f)); };
    if (aero.ok) { infra("runway", {aero.a, aero.b}, 2); for (const auto &l : aero.taxis) infra("taxiway", l.p, 2); for (const auto &l : aero.patios) infra("apron", std::vector<Vector2>(l.p.begin(), l.p.end() - 1), 3); }
  }
  return t;
}
