#pragma once
#include "map/ChunkBuilder.hpp"
#include <algorithm>
#include <cmath>
#include <vector>
/**
 * No mapa aberto, o contorno de algumas casas avança sobre o asfalto (as duas camadas vêm de fontes diferentes) e a parede fechava a rua.
 * Aqui só os cantos que invadem voltam para a beira da pista, do lado em que a casa está; o resto do prédio não muda.
 */
namespace RecuoRua {
inline float area2(const std::vector<Vector3> &p) { float a = 0; for (std::size_t i = 0, n = p.size(), j = n - 1; i < n; j = i++) a += p[j].x * p[i].z - p[i].x * p[j].z; return a; }
/** Alguma parede cruza outra? */
inline bool cruzado(const std::vector<Vector3> &p) {
  const std::size_t n = p.size(); const auto lado = [](const Vector3 &a, const Vector3 &b, const Vector3 &c) { return (b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x); };
  for (std::size_t i = 0; i < n; ++i) for (std::size_t k = i + 2; k < n; ++k) {
    if (i == 0 && k == n - 1) continue;
    const Vector3 &a = p[i], &b = p[i + 1], &c = p[k], &d = p[(k + 1) % n];
    if (lado(a, b, c) * lado(a, b, d) < 0 && lado(c, d, a) * lado(c, d, b) < 0) return true;
  }
  return false;
}
constexpr float FOLGA = 0.35f, INVADE = 0.8f, GRANDE = 600.f, SOBRA = 0.35f; // m além do asfalto · m para dentro da pista a partir dos quais a parede é corrigida · m²: acima disto, prédio que passa por cima da rua fica como é · parte da área que tem de restar
/** Alguma parede (cantos e pontos a cada 2 m) fica a menos de `limite` m do eixo de `r`, contados para o lado da casa? */
inline bool alcanca(const std::vector<Vector3> &pts, const RoadPiece &r, float lado, float limite) {
  const float L = std::hypot(r.bx - r.ax, r.bz - r.az); if (L < 0.5f) return false;
  const float ux = (r.bx - r.ax) / L, uz = (r.bz - r.az) / L;
  for (std::size_t i = 0, n = pts.size(); i < n; ++i) {
    const Vector3 &p = pts[i], &q = pts[(i + 1) % n]; const int passos = 1 + int(std::hypot(q.x - p.x, q.z - p.z) / 2.f);
    for (int k = 0; k < passos; ++k) { const float f = float(k) / float(passos), dx = p.x + (q.x - p.x) * f - r.ax, dz = p.z + (q.z - p.z) * f - r.az, s = dx * ux + dz * uz; if (s > 0 && s < L && (dz * ux - dx * uz) * lado < limite) return true; }
  }
  return false;
}
/** A casa cobre uma mão inteira da rua (parede a menos de 1 m do eixo)? */
inline bool tapaMao(const std::vector<Vector3> &pts, const std::vector<RoadPiece> &pistas) {
  float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f, mx = 0, mz = 0; for (const Vector3 &p : pts) { x0 = std::min(x0, p.x); z0 = std::min(z0, p.z); x1 = std::max(x1, p.x); z1 = std::max(z1, p.z); mx += p.x / float(pts.size()); mz += p.z / float(pts.size()); }
  for (const RoadPiece &r : pistas) {
    if (r.w < 6.f || std::max(r.ax, r.bx) + 1.f < x0 || std::min(r.ax, r.bx) - 1.f > x1 || std::max(r.az, r.bz) + 1.f < z0 || std::min(r.az, r.bz) - 1.f > z1) continue;
    if (alcanca(pts, r, (mz - r.az) * (r.bx - r.ax) - (mx - r.ax) * (r.bz - r.az) >= 0 ? 1.f : -1.f, 1.f)) return true;
  }
  return false;
}
constexpr float PASSEIO = 1.7f, SOBRA_PASSEIO = 0.7f; // m de calçada que a casa deixa livre na frente (cabe uma pessoa sem raspar na parede) · parte da área que tem de restar para isso
/** Leva os cantos a `folga` m do asfalto nas ruas em que a parede chega a menos de `gatilho` m dele (negativo: m para dentro da pista). */
inline bool recuar(std::vector<Vector3> &pts, const std::vector<RoadPiece> &pistas, bool aberto, float folga, float gatilho, float sobra) {
  if (pts.size() < 3 || pts.size() > 80) return false;
  float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f, mx = 0, mz = 0; for (const Vector3 &p : pts) { x0 = std::min(x0, p.x); z0 = std::min(z0, p.z); x1 = std::max(x1, p.x); z1 = std::max(z1, p.z); mx += p.x; mz += p.z; }
  mx /= float(pts.size()); mz /= float(pts.size());
  const float antes = area2(pts); std::vector<Vector3> novo = pts; bool mexeu = false;
  for (int volta = 0; volta < 2; ++volta) for (const RoadPiece &r : pistas) {
    if (r.w < 6.f) continue; // acesso de garagem e estacionamento passa mesmo por baixo de prédio
    const float meia = r.w * 0.5f + folga; if (std::max(r.ax, r.bx) + meia < x0 || std::min(r.ax, r.bx) - meia > x1 || std::max(r.az, r.bz) + meia < z0 || std::min(r.az, r.bz) - meia > z1) continue;
    const float L = std::hypot(r.bx - r.ax, r.bz - r.az); if (L < 0.5f) continue;
    const float ux = (r.bx - r.ax) / L, uz = (r.bz - r.az) / L, nx = -uz, nz = ux, lado = (mx - r.ax) * nx + (mz - r.az) * nz >= 0 ? 1.f : -1.f;
    if (std::fabs(antes) * 0.5f > GRANDE) { bool passa = false; for (const Vector3 &p : novo) passa |= ((p.x - r.ax) * nx + (p.z - r.az) * nz) * lado < -meia; if (passa) continue; }
    if (!alcanca(novo, r, lado, aberto ? 0.3f : r.w * 0.5f + gatilho)) continue;
    for (Vector3 &p : novo) {
      const float s = (p.x - r.ax) * ux + (p.z - r.az) * uz, d = ((p.x - r.ax) * nx + (p.z - r.az) * nz) * lado;
      if (s < -meia || s > L + meia || d >= meia - 0.01f) continue;
      p.x += nx * lado * (meia - d); p.z += nz * lado * (meia - d); mexeu = true;
    }
  }
  if (!mexeu) return false;
  std::vector<Vector3> limpo; for (const Vector3 &p : novo) if (limpo.empty() || std::hypot(p.x - limpo.back().x, p.z - limpo.back().z) > 0.08f) limpo.push_back(p);
  while (limpo.size() > 3 && std::hypot(limpo.front().x - limpo.back().x, limpo.front().z - limpo.back().z) <= 0.08f) limpo.pop_back();
  const float depois = area2(limpo); if (limpo.size() < 3 || depois * antes <= 0 || std::fabs(depois) < std::fabs(antes) * sobra || cruzado(limpo)) return false; // não sobraria uma casa: melhor deixar
  pts = std::move(limpo); return true;
}
/** A parede de `novo` fecha alguma rua que `antes` deixava livre? */
inline bool piorou(const std::vector<Vector3> &antes, const std::vector<Vector3> &novo, const std::vector<RoadPiece> &pistas) {
  float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f, mx = 0, mz = 0; for (const Vector3 &p : antes) { x0 = std::min(x0, p.x); z0 = std::min(z0, p.z); x1 = std::max(x1, p.x); z1 = std::max(z1, p.z); mx += p.x / float(antes.size()); mz += p.z / float(antes.size()); }
  for (const RoadPiece &r : pistas) {
    const float m = r.w * 0.5f + 3.f; if (r.w < 4.f || std::max(r.ax, r.bx) + m < x0 || std::min(r.ax, r.bx) - m > x1 || std::max(r.az, r.bz) + m < z0 || std::min(r.az, r.bz) - m > z1) continue;
    const float lado = (mz - r.az) * (r.bx - r.ax) - (mx - r.ax) * (r.bz - r.az) >= 0 ? 1.f : -1.f, limite = r.w * 0.5f;
    if (alcanca(novo, r, lado, limite) && !alcanca(antes, r, lado, limite)) return true;
  }
  return false;
}
/** `aberto`: loja em que se entra, que perderia o salão — só recua se fechar as duas mãos. Devolve true se mexeu em `pts` (contorno sem repetir o primeiro ponto). */
inline bool afastar(std::vector<Vector3> &pts, const std::vector<RoadPiece> &pistas, bool aberto) {
  const bool saiu = recuar(pts, pistas, aberto, FOLGA, -INVADE, SOBRA); // primeiro, fora do asfalto
  if (aberto) return saiu;
  std::vector<Vector3> passeio = pts; // depois, a calçada, se a casa aguenta e nenhuma rua piora
  if (!recuar(passeio, pistas, false, PASSEIO, PASSEIO - 0.1f, SOBRA_PASSEIO) || piorou(pts, passeio, pistas)) return saiu;
  pts = std::move(passeio); return true;
}
inline bool dentro(const std::vector<Vector3> &p, float x, float z) {
  bool d = false; for (std::size_t i = 0, n = p.size(), j = n - 1; i < n; j = i++) if ((p[i].z > z) != (p[j].z > z) && x < (p[j].x - p[i].x) * (z - p[i].z) / (p[j].z - p[i].z) + p[i].x) d = !d;
  return d;
}
/** Trecho [s0, s1] (m) do eixo de `r` que fica embaixo do prédio; false se não entra mais de `ENTRA` m. */
constexpr float ENTRA = 2.f, RECUO_PONTA = 6.f;
inline bool trechoDentro(const std::vector<Vector3> &p, const RoadPiece &r, float &s0, float &s1, float entra = ENTRA) {
  const float L = std::hypot(r.bx - r.ax, r.bz - r.az); if (L < 0.5f) return false;
  bool perto = false; { float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f; for (const Vector3 &q : p) { x0 = std::min(x0, q.x); z0 = std::min(z0, q.z); x1 = std::max(x1, q.x); z1 = std::max(z1, q.z); } perto = std::max(r.ax, r.bx) > x0 && std::min(r.ax, r.bx) < x1 && std::max(r.az, r.bz) > z0 && std::min(r.az, r.bz) < z1; }
  if (!perto) return false;
  s0 = 1e9f; s1 = -1e9f; const int n = 1 + int(L); for (int k = 0; k <= n; ++k) { const float f = float(k) / float(n); if (dentro(p, r.ax + (r.bx - r.ax) * f, r.az + (r.bz - r.az) * f)) { s0 = std::min(s0, f * L); s1 = std::max(s1, f * L); } }
  return s1 - s0 > entra || (s1 > s0 && L <= entra + 1.f);
}
/** Alguma rua (não acesso de serviço) passa por dentro do prédio? */
inline bool fecha(const std::vector<Vector3> &p, const std::vector<RoadPiece> &pistas) {
  float a, b; for (const RoadPiece &r : pistas) if (r.w >= 6.f && trechoDentro(p, r, a, b)) return true;
  return false;
}
/** Tira das ruas o que fica embaixo do prédio: ninguém dirige nem traça caminho até a parede. As sobras curtas somem. */
inline void cortar(const std::vector<Vector3> &p, std::vector<RoadPiece> &ruas) {
  for (std::size_t i = 0, n = ruas.size(); i < n; ++i) {
    RoadPiece &r = ruas[i]; float s0, s1; if (!trechoDentro(p, r, s0, s1, 0.3f)) continue;
    const float L = std::hypot(r.bx - r.ax, r.bz - r.az), a = s0 - RECUO_PONTA, b = s1 + RECUO_PONTA; const RoadPiece antes = r;
    const auto pedaco = [&](float u, float v) { RoadPiece q = antes; q.ax = antes.ax + (antes.bx - antes.ax) * u / L; q.az = antes.az + (antes.bz - antes.az) * u / L; q.bx = antes.ax + (antes.bx - antes.ax) * v / L; q.bz = antes.az + (antes.bz - antes.az) * v / L; return q; };
    const bool temA = a > 2.f, temB = b < L - 2.f;
    if (temA) r = pedaco(0, a); else if (temB) r = pedaco(b, L); else r.bx = r.ax, r.bz = r.az; // comprimento 0: a malha viária ignora
    if (temA && temB) ruas.push_back(pedaco(b, L));
  }
  std::erase_if(ruas, [](const RoadPiece &r) { return r.ax == r.bx && r.az == r.bz; });
}
constexpr float CASA = 260.f; // m²: casa menor que isto, plantada no meio da rua e sem jeito de recuar, é erro de encaixe do mapa: sai
} // namespace RecuoRua
