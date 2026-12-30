#include "map/Lagos.hpp"
#include <algorithm>
#include <cmath>
#include <map>

namespace {
constexpr float ESCALA = 50.f;
std::int64_t chaveDe(int x, int z) { return (std::int64_t(x) << 32) | std::uint32_t(z); }
std::size_t espalhar(std::int64_t k) { std::uint64_t h = std::uint64_t(k) * 0x9E3779B97F4A7C15ull; return std::size_t(h ^ (h >> 31)); }
/** Quanto o relevo pode diferir do nível do lago a `d` m da margem: rampa de 30% que se abre até deixar o relevo natural livre. */
float folga(float d) { // para baixo há antes uma beirada um pouco acima da água: ela nunca fica no ar
  const float k = d / Lagos::RAMPA; return 0.30f * d + 34.f * k * k * k; }
}

float Lagos::Lago::em(float x, float z) const {
  const float gx = (x - x0) / passo, gz = (z - z0) / passo;
  if (gx < 0 || gz < 0 || gx >= float(nx - 1) || gz >= float(nz - 1)) return LONGE;
  const int i = int(gx), j = int(gz); const float a = gx - float(i), b = gz - float(j);
  const auto g = [&](int u, int v) { return float(d[std::size_t(v) * std::size_t(nx) + std::size_t(u)]); };
  return ((g(i, j) * (1 - a) + g(i + 1, j) * a) * (1 - b) + (g(i, j + 1) * (1 - a) + g(i + 1, j + 1) * a) * b) / ESCALA;
}

std::shared_ptr<const Lagos::Lago> Lagos::medir(const Contorno &c) {
  auto l = std::make_shared<Lago>(); l->plano = c.plano; l->piscina = c.piscina; l->nivel = c.nivel;
  float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f;
  for (const Vector2 &p : c.p) { x0 = std::min(x0, p.x); x1 = std::max(x1, p.x); z0 = std::min(z0, p.y); z1 = std::max(z1, p.y); }
  l->passo = std::min(x1 - x0, z1 - z0) < 40.f ? (c.piscina ? 1.f : 2.f) : 4.f; if (c.plano) l->passo = std::max(l->passo, 3.f);
  const float volta = c.plano ? RAMPA + l->passo * 2 : l->passo * 3;
  l->x0 = x0 - volta; l->z0 = z0 - volta; l->nx = int((x1 - x0 + 2 * volta) / l->passo) + 2; l->nz = int((z1 - z0 + 2 * volta) / l->passo) + 2;
  l->d.resize(std::size_t(l->nx) * std::size_t(l->nz));
  const std::size_t n = c.p.size();
  for (int j = 0; j < l->nz; ++j) for (int i = 0; i < l->nx; ++i) {
    const float x = l->x0 + float(i) * l->passo, z = l->z0 + float(j) * l->passo; float d2 = 1e9f; bool dentro = false;
    for (std::size_t k = 0; k < n; ++k) {
      const Vector2 a = c.p[k], b = c.p[(k + 1) % n]; const float vx = b.x - a.x, vz = b.y - a.y;
      if ((a.y > z) != (b.y > z) && x < vx * (z - a.y) / vz + a.x) dentro = !dentro;
      if (c.corte[k]) continue;
      const float u = std::clamp(((x - a.x) * vx + (z - a.y) * vz) / std::max(1e-4f, vx * vx + vz * vz), 0.f, 1.f), ex = a.x + vx * u - x, ez = a.y + vz * u - z;
      d2 = std::min(d2, ex * ex + ez * ez);
    }
    const float d = std::min(std::sqrt(d2), 600.f); l->d[std::size_t(j) * std::size_t(l->nx) + std::size_t(i)] = std::int16_t(std::lround((dentro ? d : -d) * ESCALA));
  }
  return l;
}

void Lagos::juntar(const std::vector<Contorno> &novos) {
  std::vector<std::shared_ptr<const Lago>> feitos; feitos.reserve(novos.size());
  for (const Contorno &c : novos) if (c.p.size() >= 3) feitos.push_back(medir(c));
  if (feitos.empty()) return;
  std::lock_guard<std::mutex> trava(m);
  auto q = std::make_unique<Indice>(); if (const Indice *a = atual.load()) q->lagos = a->lagos;
  q->lagos.insert(q->lagos.end(), feitos.begin(), feitos.end());
  std::map<std::int64_t, std::vector<std::int32_t>> por;
  for (std::size_t k = 0; k < q->lagos.size(); ++k) { const Lago &l = *q->lagos[k];
    const int i0 = int(std::floor(l.x0 / CELULA)), i1 = int(std::floor((l.x0 + float(l.nx) * l.passo) / CELULA)), j0 = int(std::floor(l.z0 / CELULA)), j1 = int(std::floor((l.z0 + float(l.nz) * l.passo) / CELULA));
    for (int j = j0; j <= j1; ++j) for (int i = i0; i <= i1; ++i) por[chaveDe(i, j)].push_back(std::int32_t(k)); }
  std::size_t casas = 64; while (casas < por.size() * 2) casas <<= 1;
  q->casas.resize(casas);
  for (const auto &[k, v] : por) { std::size_t c = espalhar(k) & (casas - 1); while (q->casas[c].de >= 0) c = (c + 1) & (casas - 1);
    q->casas[c] = {k, std::int32_t(q->lista.size()), std::int32_t(v.size())}; q->lista.insert(q->lista.end(), v.begin(), v.end()); }
  donos.push_back(std::move(q)); atual.store(donos.back().get(), std::memory_order_release);
}

const Lagos::Casa *Lagos::casa(const Indice &q, float x, float z) const {
  const std::int64_t k = chaveDe(int(std::floor(x / CELULA)), int(std::floor(z / CELULA)));
  for (std::size_t c = espalhar(k) & (q.casas.size() - 1); q.casas[c].de >= 0; c = (c + 1) & (q.casas.size() - 1)) if (q.casas[c].chave == k) return &q.casas[c];
  return nullptr;
}

float Lagos::margem(float x, float z, bool *piscina) const {
  const Indice *q = atual.load(std::memory_order_acquire); if (!q) return LONGE;
  const Casa *c = casa(*q, x, z); if (!c) return LONGE;
  float melhor = LONGE;
  for (int k = 0; k < c->n; ++k) { const Lago &l = *q->lagos[std::size_t(q->lista[std::size_t(c->de + k)])]; if (const float d = l.em(x, z); d > melhor) { melhor = d; if (piscina) *piscina = l.piscina; } }
  return melhor;
}

float Lagos::fundura(float x, float z) const {
  bool piscina = false; const float d = margem(x, z, &piscina); if (d <= 0) return 0;
  return std::min(FUNDO, piscina ? d * 1.6f : d * 0.38f);
}

float Lagos::nivelar(float x, float z, float h) const {
  const Indice *q = atual.load(std::memory_order_acquire); if (!q) return h;
  const Casa *c = casa(*q, x, z); if (!c) return h;
  float soma = 0, peso = 0; // entre dois lagos de níveis diferentes, manda o mais perto
  for (int k = 0; k < c->n; ++k) {
    const Lago &l = *q->lagos[std::size_t(q->lista[std::size_t(c->de + k)])]; if (!l.plano) continue;
    const float d = l.em(x, z); if (d >= 0) return l.nivel; if (d <= -RAMPA) continue;
    const float f = folga(-d), w = (1.f + d / RAMPA) / (d * d + 0.01f); soma += w * std::clamp(h, l.nivel + std::min(-d * 0.10f, 0.40f) - folga(std::max(0.f, -d - 6.f)), l.nivel + f); peso += w;
  }
  return peso > 0 ? soma / peso : h;
}
