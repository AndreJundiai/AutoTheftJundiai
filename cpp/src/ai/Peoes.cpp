#include "ai/Peoes.hpp"
#include <algorithm>
#include <cmath>

namespace {
constexpr int LADO[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
constexpr float LONGE = 1e9f, CARO = 260.f; // CARO: caminho que só existe escalando ou atravessando buraco
constexpr std::uint8_t LIVRE = 1, BORDA = 4, BURACO = 40, OBJETO = 60;
}

void Peoes::chao(const float *a, std::uint32_t versao, float cx, float cz) {
  if (!temOriginal || cx != x0 || cz != z0) { std::copy(a, a + N2, original.begin()); temOriginal = true; ver = versao + 1; }
  if (alt != a) ver = versao + 1; // o jogo troca de vetor a cada lote
  alt = a; x0 = cx; z0 = cz;
  if (ver != versao) { ver = versao; custos(); }
}

int Peoes::no(float x, float z) const {
  const int i = std::clamp(int((x - x0) / V + 0.5f), 0, NX - 1), k = std::clamp(int((z - z0) / V + 0.5f), 0, NX - 1); return k * NX + i;
}

bool Peoes::cobre(float x, float z) const { const float m = float(NX - 1) * V; return alt && x >= x0 && z >= z0 && x <= x0 + m && z <= z0 + m; }

float Peoes::altura(float x, float z) const {
  if (!alt) return 0;
  const float a = std::clamp((x - x0) / V, 0.f, float(NX) - 1.001f), b = std::clamp((z - z0) / V, 0.f, float(NX) - 1.001f);
  const int i = int(a), k = int(b); const float u = a - float(i), v = b - float(k); const float *q = alt + k * NX + i;
  return (q[0] * (1 - u) + q[1] * u) * (1 - v) + (q[NX] * (1 - u) + q[NX + 1] * u) * v;
}

bool Peoes::noBuraco(float x, float z) const { if (!cobre(x, z)) return false; const auto q = std::size_t(no(x, z)); return original[q] - alt[q] > ajuste.buraco; }

void Peoes::custos() {
  ++rev; const int B = ajuste.beira;
  for (int k = 0; k < NX; ++k) for (int i = 0; i < NX; ++i) {
    const int q = k * NX + i; auto &c = custo[std::size_t(q)];
    if (i < B || k < B || i >= NX - B || k >= NX - B) { c = 0; continue; }
    float d = 0; bool perto = false;
    for (const auto &l : LADO) { const int w = q + l[1] * NX + l[0]; d = std::max(d, std::fabs(alt[w] - alt[q])); perto |= original[std::size_t(w)] - alt[w] > ajuste.buraco; }
    c = original[std::size_t(q)] - alt[q] > ajuste.buraco ? BURACO : d > 1.5f || perto ? BORDA : LIVRE;
  }
  for (int n = 0; n < nCoisas; ++n) { // objeto caído: os pontos de onde o corpo encostaria nele
    const Coisa &o = coisas[std::size_t(n)]; const float r = o.r + ajuste.folga + V * 0.5f; const int a = int(std::ceil(r / V));
    const int c = no(o.x, o.z), ci = c % NX, ck = c / NX; if (!cobre(o.x, o.z)) continue;
    for (int k = std::max(0, ck - a); k <= std::min(NX - 1, ck + a); ++k) for (int i = std::max(0, ci - a); i <= std::min(NX - 1, ci + a); ++i) {
      const float dx = x0 + float(i) * V - o.x, dz = z0 + float(k) * V - o.z; auto &w = custo[std::size_t(k * NX + i)];
      if (w && dx * dx + dz * dz < r * r) w = std::max(w, OBJETO);
    }
  }
}

void Peoes::update(float dt) {
  livre = true; if (!alt || (espera -= dt) > 0) return;
  espera = ajuste.refaz; std::uint32_t s = std::uint32_t(nCoisas);
  for (int n = 0; n < nCoisas; ++n) { const Coisa &o = coisas[std::size_t(n)]; if (cobre(o.x, o.z)) s += (std::uint32_t(int(o.x * 2.f)) * 73856093u) ^ (std::uint32_t(int(o.z * 2.f)) * 19349663u); }
  if (s != soma) { soma = s; custos(); }
}

void Peoes::sobe(int k) {
  const std::int16_t q = fila[std::size_t(k)];
  while (k > 0) { const int p = (k - 1) / 2; const auto w = fila[std::size_t(p)]; if (f[std::size_t(w)] <= f[std::size_t(q)]) break; fila[std::size_t(k)] = w; lugarNaFila[std::size_t(w)] = std::int16_t(k); k = p; }
  fila[std::size_t(k)] = q; lugarNaFila[std::size_t(q)] = std::int16_t(k);
}

void Peoes::desce(int k) {
  const std::int16_t q = fila[std::size_t(k)];
  for (int c = 2 * k + 1; c < nFila; c = 2 * k + 1) {
    if (c + 1 < nFila && f[std::size_t(fila[std::size_t(c + 1)])] < f[std::size_t(fila[std::size_t(c)])]) ++c;
    const auto w = fila[std::size_t(c)]; if (f[std::size_t(w)] >= f[std::size_t(q)]) break;
    fila[std::size_t(k)] = w; lugarNaFila[std::size_t(w)] = std::int16_t(k); k = c;
  }
  fila[std::size_t(k)] = q; lugarNaFila[std::size_t(q)] = std::int16_t(k);
}

bool Peoes::busca(int a, int b) {
  g.fill(LONGE); lugarNaFila.fill(-1); nFila = 0;
  const auto falta = [&](int q) { const float di = float(std::abs(q % NX - b % NX)), dk = float(std::abs(q / NX - b / NX)); return V * (std::max(di, dk) + 0.414f * std::min(di, dk)); };
  g[std::size_t(a)] = 0; f[std::size_t(a)] = falta(a); de[std::size_t(a)] = -1; fila[0] = std::int16_t(a); lugarNaFila[std::size_t(a)] = 0; nFila = 1;
  while (nFila > 0) {
    const int q = fila[0]; fila[0] = fila[std::size_t(--nFila)]; if (nFila > 0) desce(0);
    lugarNaFila[std::size_t(q)] = -2; if (q == b) return true;
    const int qi = q % NX, qk = q / NX;
    for (const auto &l : LADO) {
      const int i = qi + l[0], k = qk + l[1]; if (i < 0 || k < 0 || i >= NX || k >= NX) continue;
      const int w = k * NX + i; const auto W = std::size_t(w); if (!custo[W] || lugarNaFila[W] == -2) continue;
      const float L = l[0] && l[1] ? V * 1.414f : V, dh = std::fabs(alt[w] - alt[q]), incl = dh / L; if (dh > ajuste.sobe) continue;
      if (l[0] && l[1] && (custo[std::size_t(qk * NX + i)] >= BURACO || custo[std::size_t(k * NX + qi)] >= BURACO) && custo[W] < BURACO && custo[std::size_t(q)] < BURACO) continue; // não corta a quina de um buraco
      const float n = g[std::size_t(q)] + L * float(custo[W]) * (incl < 0.75f ? 1.f + incl : incl < 1.1f ? 6.f : 50.f); // ladeira cansa; barranco, só para escapar
      if (n >= g[W]) continue;
      g[W] = n; f[W] = n + falta(w); de[W] = std::int16_t(q);
      if (lugarNaFila[W] < 0) { fila[std::size_t(nFila)] = std::int16_t(w); lugarNaFila[W] = std::int16_t(nFila); ++nFila; }
      sobe(lugarNaFila[W]);
    }
  }
  return false;
}

bool Peoes::lugar(float &x, float &z) {
  if (!alt) return false;
  for (int t = 0; t < 40; ++t) {
    const int i = int(frand() * NX) % NX, k = int(frand() * NX) % NX, q = k * NX + i; if (custo[std::size_t(q)] != LIVRE) continue;
    x = x0 + float(i) * V; z = z0 + float(k) * V; return true;
  }
  return false;
}

bool Peoes::destino(int k, float x, float z, bool foge, float fx, float fz) {
  if (!alt || !livre) return false;
  livre = false; const int a = no(x, z);
  const auto escolhe = [&](bool alcancado) { // foge: o mais longe do perigo; senão, um a distância boa. `alcancado`: só entre os que a última busca alcançou
    int b = -1; float melhor = -1e9f;
    for (int t = 0; t < (foge || alcancado ? 24 : 12); ++t) {
      float px, pz; if (!lugar(px, pz)) break;
      const int q = no(px, pz); if (q == a || (alcancado && g[std::size_t(q)] > CARO)) continue;
      const float d = std::hypot(px - x, pz - z), nota = foge ? std::hypot(px - fx, pz - fz) - 0.4f * d : d > 8.f && d < 34.f ? 100.f - d * frand() : d * 0.1f;
      if (nota > melhor) { melhor = nota; b = q; }
    }
    return b;
  };
  Caminho &c = cam[std::size_t(k)]; c.n = 0; int b = escolhe(false); if (b < 0) return false;
  const bool preso = custo[std::size_t(a)] >= BURACO;
  if (!busca(a, b) || (!preso && g[std::size_t(b)] > CARO)) { // noutra bancada, ou só escalando: fica entre os lugares que a busca alcançou
    ++desistiu; if (b = escolhe(true); b < 0) return false;
  }
  int n = 0; for (int q = b; q >= 0; q = de[std::size_t(q)]) ++n;
  const int pula = std::max(0, n - PASSOS); int j = n - 1; for (int q = b; q >= 0; q = de[std::size_t(q)], --j) if (j < n - pula) c.p[std::size_t(j)] = std::int16_t(q); // longo demais: vai até onde cabe
  c.n = n - pula; c.i = c.n > 1 ? 1 : 0; c.rev = rev; c.parado = 0; ++refeitos;
  return true;
}

bool Peoes::visivel(float x, float z, int b) const {
  const float bx = x0 + float(b % NX) * V, bz = z0 + float(b / NX) * V, d = std::hypot(bx - x, bz - z); const int n = int(d / 0.5f) + 1; float h = altura(x, z);
  for (int s = 1; s <= n; ++s) {
    const float u = float(s) / float(n), px = x + (bx - x) * u, pz = z + (bz - z) * u, h2 = altura(px, pz);
    if (custo[std::size_t(no(px, pz))] != LIVRE || std::fabs(h2 - h) > 0.75f * d / float(n)) return false;
    h = h2;
  }
  return true;
}

bool Peoes::andar(int k, float &x, float &z, float dt, float v) {
  Caminho &c = cam[std::size_t(k)]; if (!alt || c.n == 0) return false;
  if (c.rev != rev) { // o chão mudou: o resto do caminho ainda serve?
    bool ruim = false; for (int j = c.i; j < c.n && !ruim; ++j) { const auto q = std::size_t(c.p[std::size_t(j)]); ruim = !custo[q] || custo[q] >= BURACO || (j > c.i && std::fabs(alt[q] - alt[c.p[std::size_t(j - 1)]]) > 1.5f); }
    if (ruim) { c.n = 0; return false; }
    c.rev = rev;
  }
  if (c.i + 2 < c.n && visivel(x, z, c.p[std::size_t(c.i + 2)])) ++c.i; // corta caminho pelo chão livre: não anda em zigue-zague
  const int q = c.p[std::size_t(c.i)]; const float bx = x0 + float(q % NX) * V, bz = z0 + float(q / NX) * V, dx = bx - x, dz = bz - z, d = std::sqrt(dx * dx + dz * dz) + 1e-4f;
  const float h = altura(x, z), incl = std::fabs(altura(x + dx / d * 0.5f, z + dz / d * 0.5f) - h) * 2.f, m = std::min(d, v * dt / (1.f + incl)); // subindo, vai mais devagar
  const float ax = x, az = z; float nx = x + dx / d * m, nz = z + dz / d * m;
  for (int n = 0; n < nCoisas; ++n) { // objeto que caiu agora mesmo na frente: contorna encostando na folga dele
    const Coisa &o = coisas[std::size_t(n)]; const float ex = nx - o.x, ez = nz - o.z, e = std::sqrt(ex * ex + ez * ez) + 1e-4f, r = o.r + ajuste.folga; if (e >= r) continue;
    const float s = ex * dz - ez * dx >= 0 ? 1.f : -1.f, tx = -ez / e * s, tz = ex / e * s, sai = std::min(r - e, 2.f * dt); // tangente do lado que leva ao destino
    nx = x + tx * m + ex / e * sai; nz = z + tz * m + ez / e * sai;
  }
  x = nx; z = nz;
  c.parado = std::hypot(x - ax, z - az) < v * dt * 0.15f ? c.parado + dt : 0.f; if (c.parado > ajuste.preso) { c.n = 0; return false; }
  if (d < 0.35f || (d < 1.1f && c.i + 1 < c.n && custo[std::size_t(q)] >= OBJETO)) if (++c.i >= c.n) { c.n = 0; return true; }
  return false;
}
