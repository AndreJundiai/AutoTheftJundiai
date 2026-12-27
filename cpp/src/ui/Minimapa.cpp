#include "ui/Minimapa.hpp"
#include "ai/RoadGraph.hpp"
#include "ai/Traffic.hpp"
#include "render/Hud.hpp"
#include "raylib.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace Minimapa {
namespace {
/**
 * MINIMAPA (canto inferior esquerdo): ruas reais carregadas girando com a câmera (frente = para cima), jogador no
 * centro, viaturas piscando vermelho/azul, destino amarelo (preso na borda se longe). Só desenho: sem alocação.
 */
/** Corta o segmento p→q ao círculo (centro c, raio R). false se ficar todo de fora. */
bool cortaCirculo(Vector2 &p, Vector2 &q, Vector2 c, float R) {
  const float dx = q.x - p.x, dy = q.y - p.y, fx = p.x - c.x, fy = p.y - c.y;
  const float A = dx * dx + dy * dy, B = 2 * (fx * dx + fy * dy), C = fx * fx + fy * fy - R * R;
  if (A < 1e-6f) return C <= 0;
  const float disc = B * B - 4 * A * C;
  if (disc <= 0) return false;
  const float sq = std::sqrt(disc), t0 = std::fmax(0.f, (-B - sq) / (2 * A)), t1 = std::fmin(1.f, (-B + sq) / (2 * A));
  if (t0 >= t1) return false;
  const Vector2 a{p.x + dx * t0, p.y + dy * t0}, b{p.x + dx * t1, p.y + dy * t1};
  p = a; q = b; return true;
}
}
void aviao(Vector2 p, float r, Color fundo) {
  DrawCircleV(p, r + 1.6f, WHITE); DrawCircleV(p, r, fundo); const float k = r / 9.f; const auto q = [&](float x, float y) { return Vector2{p.x + x * k, p.y + y * k}; };
  DrawLineEx(q(0, -6.4f), q(0, 5.6f), 2.2f * k, WHITE); Hud::tri(q(0, -2.6f), q(-6.6f, 2.2f), q(0, 1.2f), WHITE); Hud::tri(q(0, -2.6f), q(0, 1.2f), q(6.6f, 2.2f), WHITE); Hud::tri(q(0, 3.4f), q(-2.9f, 6.2f), q(0, 5.6f), WHITE); Hud::tri(q(0, 3.4f), q(0, 5.6f), q(2.9f, 6.2f), WHITE);
}
/** Minimapa REDONDO (como o do jogo JS): ruas reais girando com a câmera, viaturas piscando, alvo e destino. */
void desenhar(const RoadGraph &g, const Traffic &tr, float px, float pz, float yaw, float heading, bool temMarc, float mx, float mz, float simT,
                     float cx, float cy, float R, const Ponto *pontos, int nPontos, const Busca *busca, const Hud::Fontes *fontes) {
  const float k = R / 240.f, cs = std::cos(yaw), sn = std::sin(yaw);
  auto tela = [&](float x, float z) { const float dx = x - px, dz = z - pz; return Vector2{cx + (dx * cs - dz * sn) * k, cy + (dx * sn + dz * cs) * k}; };
  const Vector2 C{cx, cy};
  DrawCircleV({cx + 2, cy + 3}, R + 4, Color{0, 0, 0, 90});
  DrawCircleV(C, R, Color{32, 44, 40, 235});
  for (const RoadGraph::Edge &e : g.edges) {
    const RoadGraph::Node &A = g.nodes[e.a], &B = g.nodes[e.b];
    if (std::fabs(A.x - px) > 340 || std::fabs(A.z - pz) > 340) continue;
    Vector2 p = tela(A.x, A.z), q = tela(B.x, B.z);
    if (!cortaCirculo(p, q, C, R - 2)) continue;
    DrawLineEx(p, q, std::fmax(2.f, e.w * k * 0.9f), e.w >= 9 ? Color{196, 200, 206, 255} : Color{120, 132, 140, 255});
  }
  const bool pisca = int(simT * 4) % 2;
  if (busca) {
    if (busca->ativa) { // última posição conhecida: o jogador precisa sair deste círculo
      const Vector2 p = tela(busca->x, busca->z); const float r = busca->r * k;
      for (int i = 0; i < 40; ++i) { const float a0 = float(i) * PI / 20.f, a1 = a0 + PI / 20.f; Vector2 u{p.x + std::cos(a0) * r, p.y + std::sin(a0) * r}, v{p.x + std::cos(a1) * r, p.y + std::sin(a1) * r}; if (cortaCirculo(u, v, C, R - 3)) DrawLineEx(u, v, 2.5f, i % 2 == int(pisca) ? Color{255, 70, 60, 255} : Color{80, 130, 255, 255}); }
      if (std::hypot(p.x - cx, p.y - cy) < R - 6) { DrawCircleV(p, 3.5f, Color{255, 90, 70, 255}); DrawCircleLinesV(p, 6.f, Color{255, 90, 70, 255}); }
    }
    for (int i = 0; i < busca->n; ++i) if (busca->act[i]) { const Vector2 p = tela(busca->px[i], busca->pz[i]); if (std::hypot(p.x - cx, p.y - cy) < R - 5) DrawCircleV(p, 3.f, Color{90, 150, 255, 255}); }
  }
  for (int i = 0; i < Traffic::N; ++i) if (tr.act[std::size_t(i)] && (tr.cop[std::size_t(i)] || tr.alvo[std::size_t(i)])) {
    const Vector2 p = tela(tr.x[std::size_t(i)], tr.z[std::size_t(i)]);
    if (std::hypot(p.x - cx, p.y - cy) > R - 5) continue;
    DrawCircleV(p, 4.5f, tr.alvo[std::size_t(i)] ? Color{255, 160, 0, 255} : pisca ? Color{255, 50, 50, 255} : Color{60, 100, 255, 255});
  }
  for (int i = 0; i < nPontos; ++i) { // notícias reais: losango piscando devagar, preso na borda
    Vector2 p = tela(pontos[i].x, pontos[i].z);
    const float dx = p.x - cx, dy = p.y - cy, d = std::sqrt(dx * dx + dy * dy), Rm = R - 7;
    if (d > Rm) { p.x = cx + dx / d * Rm; p.y = cy + dy / d * Rm; }
    if (pontos[i].icone == AVIAO) { // aeroporto: sempre no mapa; na borda, com a distância
      aviao(p, 9.f, pontos[i].c); if (const float m = std::hypot(pontos[i].x - px, pontos[i].z - pz); fontes && m > 60.f) { char b[24]; if (m < 950.f) std::snprintf(b, sizeof b, "%.0f m", double(m)); else std::snprintf(b, sizeof b, "%.1f km", double(m) * 0.001);
        const float w = Hud::largura(fontes->bold, b, 12), cxT = p.x + (cx - p.x) * (d > 1.f ? 24.f / std::max(d, 24.f) : 0.f), yT = p.y + (p.y > cy ? -23.f : 10.f); DrawRectangleRounded({cxT - w * 0.5f - 4, yT, w + 8, 15}, 0.5f, 4, Color{12, 30, 56, 225}); Hud::texto(fontes->bold, b, cxT - w * 0.5f, yT + 1.f, 12, WHITE, false); }
      continue;
    }
    const float r = 5.f + (int(simT * 2) % 2 ? 1.f : 0.f);
    DrawPoly(p, 4, r + 1.5f, 0, Color{20, 20, 20, 255});
    DrawPoly(p, 4, r, 0, pontos[i].c);
  }
  if (temMarc) {
    Vector2 p = tela(mx, mz);
    const float dx = p.x - cx, dy = p.y - cy, d = std::sqrt(dx * dx + dy * dy), Rm = R - 9;
    if (d > Rm) { p.x = cx + dx / d * Rm; p.y = cy + dy / d * Rm; }
    DrawCircleV(p, 6.5f, Color{255, 212, 0, 255}); DrawCircleLinesV(p, 6.5f, Color{60, 40, 0, 255});
  }
  // seta do jogador (rumo relativo à câmera)
  const float a = heading - yaw + 3.14159265f, ax = std::sin(a), az = std::cos(a);
  Hud::tri({cx + ax * 10, cy + az * 10}, {cx - az * 6 - ax * 6, cy + ax * 6 - az * 6}, {cx + az * 6 - ax * 6, cy - ax * 6 - az * 6}, WHITE);
  DrawRing(C, R, R + 3.5f, 0, 360, 48, Color{235, 235, 235, 255});
}
}
