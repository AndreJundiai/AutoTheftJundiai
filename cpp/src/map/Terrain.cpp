#include "map/Terrain.hpp"
#include "viagem/CityGenerator.hpp"
#include "net/Http.hpp"
#include "raylib.h"
#include <algorithm>
#include <cmath>
#include <mutex>
#include <string>

static std::int64_t keyOf(int x, int y) { return (std::int64_t(x) << 32) | std::uint32_t(y); }

/** O relevo aberto tem degraus (casa e muro medidos como chão) que viravam ladeira de 40 a 50% no meio da rua. Só onde a rampa entre vizinhos
 *  passa de `DE` a amostra vai para a média em volta (3x3, `VOLTAS` vezes); o resto da cidade fica exatamente como era. `mpp`: m por amostra. */
static void amaciar(std::vector<float> &h, int w, int a, float mpp) {
  constexpr float DE = 0.22f, ATE = 0.34f; constexpr int VOLTAS = 4; std::vector<float> antes;
  for (int volta = 0; volta < VOLTAS; ++volta) {
    antes = h;
    for (int y = 1; y + 1 < a; ++y) for (int x = 1; x + 1 < w; ++x) {
      const auto q = [&](int dx, int dy) { return antes[std::size_t(y + dy) * std::size_t(w) + std::size_t(x + dx)]; };
      const float c = q(0, 0), rampa = std::max({std::fabs(q(1, 0) - c), std::fabs(q(-1, 0) - c), std::fabs(q(0, 1) - c), std::fabs(q(0, -1) - c)}) / mpp;
      if (rampa <= DE) continue;
      const float k = std::min(1.f, (rampa - DE) / (ATE - DE)), media = (4.f * c + 2.f * (q(1, 0) + q(-1, 0) + q(0, 1) + q(0, -1)) + q(1, 1) + q(-1, 1) + q(1, -1) + q(-1, -1)) / 16.f;
      h[std::size_t(y) * std::size_t(w) + std::size_t(x)] = c + (media - c) * k;
    }
  }
}

bool Terrain::loadTile(int x, int y) {
  { std::shared_lock lk(m); if (tiles.count(keyOf(x, y))) return true; }
  const std::string name = std::to_string(Z) + "-" + std::to_string(x) + "-" + std::to_string(y) + ".png";
  const std::string path = Http::cacheDir() + "/relevo/" + name;
  std::vector<std::uint8_t> png;
  if (!Http::readFile(path, png)) {
    const std::string url = "https://s3.amazonaws.com/elevation-tiles-prod/terrarium/" + std::to_string(Z) + "/" + std::to_string(x) + "/" + std::to_string(y) + ".png";
    if (Http::get(url, png) != 200 || png.empty()) return false;
    Http::writeFile(path, png);
  }
  Image img = LoadImageFromMemory(".png", png.data(), int(png.size()));
  if (!img.data) return false;
  ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
  auto h = std::make_shared<std::vector<float>>(std::size_t(img.width) * img.height);
  const unsigned char *px = static_cast<const unsigned char *>(img.data);
  for (std::size_t i = 0; i < h->size(); ++i) (*h)[i] = semCopa(px[i * 4] * 256.f + px[i * 4 + 1] + px[i * 4 + 2] / 256.f - 32768.f);
  const int larg = img.width, alt = img.height; UnloadImage(img);
  double lon, lat; proj.toLonLat(0, 0, lon, lat);
  amaciar(*h, larg, alt, float(156543.034 * std::cos(lat * 3.14159265358979 / 180.0) / double(1 << Z)));
  std::unique_lock lk(m);
  tiles[keyOf(x, y)] = std::move(h);
  return true;
}

bool Terrain::ensure(float x0, float z0, float x1, float z1) {
  if (const CityGenerator *c = cidade.load(); c && c->dentro(x0, z0) && c->dentro(x1, z1)) return true;
  double lonA, latA, lonB, latB;
  proj.toLonLat(x0, z0, lonA, latA); proj.toLonLat(x1, z1, lonB, latB);
  const int tx0 = int(TileMath::lon2x(std::min(lonA, lonB), Z)), tx1 = int(TileMath::lon2x(std::max(lonA, lonB), Z));
  const int ty0 = int(TileMath::lat2y(std::max(latA, latB), Z)), ty1 = int(TileMath::lat2y(std::min(latA, latB), Z));
  bool ok = true;
  for (int x = tx0; x <= tx1; ++x) for (int y = ty0; y <= ty1; ++y) ok &= loadTile(x, y);
  return ok;
}

float Terrain::height(float x, float z) const {
  if (const int m_ = platos.load(std::memory_order_acquire)) for (int k = 0; k < 8; ++k) if ((m_ >> k & 1) && plato[std::size_t(k)].dentro(x, z)) return plato[std::size_t(k)].y;
  for (const auto &r : rampa) if (const Rampa *q = r.load(std::memory_order_acquire); q && q->area.dentro(x, z)) { const Plato &a = q->area; const float dx = x - a.x, dz = z - a.z; return q->em((dx * a.ex + dz * a.ez - a.u0) / (a.u1 - a.u0), (a.v1 - (dx * a.ix + dz * a.iz)) / (a.v1 - a.v0)); }
  return heightRelevo(x, z);
}

float Terrain::heightRelevo(float x, float z) const {
  float h = lagos.nivelar(x, z, heightNatural(x, z));
  if (const Cava *c = cavado(); c && c->dentro(x, z) > 0) h = c->altura(x, z, h);
  if (!planoOn.load(std::memory_order_relaxed)) return h;
  const float d = plano.foraDaArea(x, z);
  if (d >= 14.f) return h;
  const float k = d / 14.f, s = k * k * (3 - 2 * k); // suave
  return plano.y + (h - plano.y) * s;
}

float Terrain::heightNatural(float x, float z) const {
  if (const CityGenerator *c = cidade.load(std::memory_order_acquire); c && c->dentro(x, z)) return c->altura(x, z);
  double lon, lat; proj.toLonLat(x, z, lon, lat);
  const double fx = TileMath::lon2x(lon, Z) * 256.0 - 0.5, fy = TileMath::lat2y(lat, Z) * 256.0 - 0.5;
  const int ix = int(std::floor(fx)), iy = int(std::floor(fy));
  const float ax = float(fx - ix), ay = float(fy - iy);
  std::shared_lock lk(m);
  auto sample = [&](int px, int py) -> float {
    const int tx = px >> 8, ty = py >> 8;
    auto it = tiles.find(keyOf(tx, ty));
    if (it == tiles.end()) return h0; // sem dado ainda: plano na altura da origem
    return (*it->second)[std::size_t(py & 255) * 256 + std::size_t(px & 255)];
  };
  const float a = sample(ix, iy), b = sample(ix + 1, iy), c = sample(ix, iy + 1), d = sample(ix + 1, iy + 1);
  return (a + (b - a) * ax) * (1 - ay) + (c + (d - c) * ax) * ay - h0;
}
