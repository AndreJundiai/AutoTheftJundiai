#pragma once
#include <cmath>

// π próprio (ATJ_PI não existe no MSVC sem _USE_MATH_DEFINES)
inline constexpr double ATJ_PI = 3.14159265358979323846;
/**
 * Projeção local: metros em volta de um ponto de origem (lon0, lat0). x = leste, z = SUL (como no jogo web),
 * y = altura. Com a cidade inteira a menos de ~15 km da origem, float tem precisão de milímetros (sem
 * "tremor" de mundo grande); para mapas maiores, troque a origem (rebase) quando o jogador se afastar.
 */
struct Projection {
  double lon0 = 0, lat0 = 0, kx = 1, kz = 1;
  Projection() = default;
  Projection(double lon, double lat) : lon0(lon), lat0(lat) {
    const double R = 6378137.0, k = ATJ_PI / 180.0;
    kz = R * k; kx = R * k * std::cos(lat * k);
  }
  void toXZ(double lon, double lat, float &x, float &z) const { x = float((lon - lon0) * kx); z = float(-(lat - lat0) * kz); }
  void toLonLat(double x, double z, double &lon, double &lat) const { lon = lon0 + x / kx; lat = lat0 - z / kz; }
};

/** Tile Web Mercator z/x/y ↔ longitude/latitude. */
namespace TileMath {
inline double lon2x(double lon, int z) { return (lon + 180.0) / 360.0 * double(1 << z); }
inline double lat2y(double lat, int z) { const double r = lat * ATJ_PI / 180.0; return (1.0 - std::log(std::tan(r) + 1.0 / std::cos(r)) / ATJ_PI) / 2.0 * double(1 << z); }
inline double x2lon(double x, int z) { return x / double(1 << z) * 360.0 - 180.0; }
inline double y2lat(double y, int z) { const double n = ATJ_PI - 2.0 * ATJ_PI * y / double(1 << z); return 180.0 / ATJ_PI * std::atan(0.5 * (std::exp(n) - std::exp(-n))); }
}
