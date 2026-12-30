#include "game/Sinuca.hpp"
#include <algorithm>
#include <cmath>
namespace {
constexpr float ATRITO = 0.42f, TABELA = 0.78f, CHOQUE = 0.96f, PARA = 0.015f; // m/s² no pano; quanto volta da tabela e da bola; m/s
}

void Sinuca::comecar(unsigned semente, int niv) {
  rng = semente | 1u; for (int k = 0; k < 4; ++k) acaso(); nivel = std::clamp(niv, 0, 2); vx.fill(0); vy.fill(0); fora.fill(false); fase = MIRA; vez = 0; venceu = -1; tacadas = 0; primeira = -1; mortas = 0; sobra = t = 0; bateu = caiu = false;
  x[BRANCA] = 0.5f; y[BRANCA] = L * 0.5f;
  // triângulo de nove com a preta no meio e as cores alternadas
  constexpr int ORDEM[9] = {1, 5, 2, 6, PRETA, 3, 7, 4, 8}; constexpr int FILA[5] = {1, 2, 3, 2, 1}; int n = 0; const float d = R * 2.02f;
  for (int f = 0; f < 5; ++f) for (int k = 0; k < FILA[f]; ++k) { const auto b = std::size_t(ORDEM[n++]); x[b] = 1.42f + float(f) * d * 0.87f + (acaso() - 0.5f) * 0.001f; y[b] = L * 0.5f + (float(k) - float(FILA[f] - 1) * 0.5f) * d + (acaso() - 0.5f) * 0.001f; }
  diz("Você mata as lisas. Boa sorte!");
}
int Sinuca::faltam(int quem) const { int n = 0; for (int b = 1; b < N; ++b) n += lado(b) == quem && !fora[std::size_t(b)]; return n; }
bool Sinuca::parado() const { for (std::size_t b = 0; b < std::size_t(N); ++b) if (!fora[b] && (vx[b] != 0 || vy[b] != 0)) return false; return true; }

void Sinuca::sair(float ang, float forca) {
  const float v = 0.25f + (V_MAX - 0.25f) * std::clamp(forca, 0.f, 1.f); vx[BRANCA] = std::cos(ang) * v; vy[BRANCA] = std::sin(ang) * v; primeira = -1; mortas = 0; ++tacadas; fase = ROLANDO; sobra = 0; bateu = true;
}
bool Sinuca::tacar(float ang, float forca) { if (fase != MIRA || vez != 0 || forca < 0.02f) return false; sair(ang, forca); return true; }

void Sinuca::passo() {
  for (std::size_t b = 0; b < std::size_t(N); ++b) if (!fora[b]) {
    const float v = std::hypot(vx[b], vy[b]); if (v < PARA) { vx[b] = vy[b] = 0; continue; }
    const float k = std::max(0.f, v - ATRITO * DT) / v; vx[b] *= k; vy[b] *= k; x[b] += vx[b] * DT; y[b] += vy[b] * DT;
    bool boca = false; for (int c = 0; c < 6; ++c) { const float d = std::hypot(x[b] - bocaX(c), y[b] - bocaY(c)); if (d < BOCA) { fora[b] = true; vx[b] = vy[b] = 0; mortas |= 1u << b; caiu = true; } boca |= d < BOCA + R; }
    if (!fora[b] && boca && (x[b] < 0 || x[b] > C || y[b] < 0 || y[b] > L)) { fora[b] = true; vx[b] = vy[b] = 0; mortas |= 1u << b; caiu = true; } // passou da beira pela boca: caiu
    if (fora[b] || boca) continue; // na boca não há tabela
    if (x[b] < R) { x[b] = R; vx[b] = std::fabs(vx[b]) * TABELA; } else if (x[b] > C - R) { x[b] = C - R; vx[b] = -std::fabs(vx[b]) * TABELA; }
    if (y[b] < R) { y[b] = R; vy[b] = std::fabs(vy[b]) * TABELA; } else if (y[b] > L - R) { y[b] = L - R; vy[b] = -std::fabs(vy[b]) * TABELA; }
  }
  for (std::size_t a = 0; a < std::size_t(N); ++a) if (!fora[a]) for (std::size_t b = a + 1; b < std::size_t(N); ++b) if (!fora[b]) {
    float dx = x[b] - x[a], dy = y[b] - y[a]; const float d2 = dx * dx + dy * dy; if (d2 >= 4 * R * R || d2 < 1e-10f) continue;
    const float d = std::sqrt(d2), m = (2 * R - d) * 0.5f; dx /= d; dy /= d; x[a] -= dx * m; y[a] -= dy * m; x[b] += dx * m; y[b] += dy * m;
    const float vn = (vx[a] - vx[b]) * dx + (vy[a] - vy[b]) * dy; if (vn <= 0) continue; const float j = vn * (1 + CHOQUE) * 0.5f; vx[a] -= dx * j; vy[a] -= dy * j; vx[b] += dx * j; vy[b] += dy * j;
    if (a == BRANCA && primeira < 0) primeira = int(b); if (vn > 0.15f) bateu = true;
  }
}

void Sinuca::porBranca() { // volta no primeiro lugar livre da cabeceira
  fora[BRANCA] = false; vx[BRANCA] = vy[BRANCA] = 0;
  for (int k = 0; k < 60; ++k) { x[BRANCA] = 0.5f - 0.07f * float(k / 10); y[BRANCA] = L * 0.5f + (k & 1 ? 0.07f : -0.07f) * float((k % 10 + 1) / 2); bool ok = true; for (std::size_t b = 1; b < std::size_t(N); ++b) ok &= fora[b] || std::hypot(x[b] - x[BRANCA], y[b] - y[BRANCA]) > 2.1f * R; if (ok) return; }
}

void Sinuca::decidir() {
  const bool branca = mortas & 1u, preta = mortas >> PRETA & 1u; int minhas = 0; for (int b = 1; b < PRETA; ++b) minhas += (mortas >> b & 1u) && lado(b) == vez;
  if (preta) { const bool vale = faltam(vez) == 0 && minhas == 0 && !branca; venceu = vale ? vez : 1 - vez; fase = ACABOU; diz(vale ? (vez ? "Ele matou a preta e ganhou" : "Matou a preta: você ganhou!") : (vez ? "Ele matou a preta antes da hora: você ganhou!" : "A preta caiu antes da hora: você perdeu")); return; }
  const bool devia = primeira >= 0 && (faltam(vez) + minhas == 0 ? primeira == PRETA : lado(primeira) == vez), falta = branca || !devia; if (branca) porBranca();
  if (falta) { diz(branca ? "A branca caiu: a vez passa" : primeira < 0 ? "Não acertou nada: a vez passa" : "Bateu primeiro na bola errada: a vez passa"); vez = 1 - vez; }
  else if (minhas > 0) diz(vez ? "Ele matou e joga de novo" : faltam(0) ? "Matou! Jogue de novo" : "Só falta a preta!"); else vez = 1 - vez;
  fase = vez ? PENSANDO : MIRA; t = 0;
}

void Sinuca::update(float dt) {
  tRecado = std::max(0.f, tRecado - dt);
  if (fase == ROLANDO) { sobra += std::min(dt, 0.05f); while (sobra >= DT) { passo(); sobra -= DT; if (parado()) { decidir(); break; } } }
  else if (fase == PENSANDO && (t += dt) > 1.3f) pensar();
}

bool Sinuca::livre(float ax, float ay, float bx, float by, int m1, int m2) const {
  const float dx = bx - ax, dy = by - ay, d2 = dx * dx + dy * dy + 1e-9f;
  for (int b = 1; b < N; ++b) if (!fora[std::size_t(b)] && b != m1 && b != m2) { const float u = std::clamp(((x[std::size_t(b)] - ax) * dx + (y[std::size_t(b)] - ay) * dy) / d2, 0.f, 1.f); if (std::hypot(ax + dx * u - x[std::size_t(b)], ay + dy * u - y[std::size_t(b)]) < 2 * R * 0.98f) return false; }
  return true;
}
/** Procura a bola e a caçapa mais fáceis; erra um pouco, conforme o nível. */
void Sinuca::pensar() {
  const bool naPreta = faltam(1) == 0; float melhor = -1e9f, ang = 0, forca = 0.5f; const float bx = x[BRANCA], by = y[BRANCA];
  for (int b = 1; b < N; ++b) { const auto q = std::size_t(b); if (fora[q] || (naPreta ? b != PRETA : lado(b) != 1)) continue;
    for (int c = 0; c < 6; ++c) {
      float px = bocaX(c) - x[q], py = bocaY(c) - y[q]; const float dp = std::hypot(px, py); if (dp < 1e-4f) continue; px /= dp; py /= dp;
      const float gx = x[q] - px * 2 * R, gy = y[q] - py * 2 * R; float mx = gx - bx, my = gy - by; const float dm = std::hypot(mx, my); if (dm < 1e-4f) continue; mx /= dm; my /= dm;
      const float corte = mx * px + my * py; if (corte < 0.25f || gx < R || gx > C - R || gy < R || gy > L - R || !livre(bx, by, gx, gy, b, -1) || !livre(x[q], y[q], bocaX(c), bocaY(c), b, -1)) continue;
      const float nota = corte * 2.f - dp - dm * 0.5f; if (nota > melhor) { melhor = nota; ang = std::atan2(my, mx); forca = std::clamp((std::sqrt(2 * ATRITO * (dp + 0.15f)) / corte + std::sqrt(2 * ATRITO * dm)) * 1.25f / V_MAX, 0.2f, 0.95f); }
    } }
  if (melhor < -1e8f) { // nada na reta: encosta na própria bola mais perto que dá para ver, ou tenta a sorte
    float bd = 1e9f; ang = std::atan2(L * 0.5f - by, C * 0.5f - bx); for (int b = 1; b < N; ++b) { const auto q = std::size_t(b); if (fora[q] || (naPreta ? b != PRETA : lado(b) != 1)) continue; const float d = std::hypot(x[q] - bx, y[q] - by) + (livre(bx, by, x[q], y[q], b, -1) ? 0.f : 5.f); if (d < bd) { bd = d; ang = std::atan2(y[q] - by, x[q] - bx); } } forca = 0.45f;
  }
  constexpr float ERRO[3] = {0.055f, 0.03f, 0.012f}; ang += (acaso() + acaso() - 1.f) * ERRO[nivel]; sair(ang, forca * (0.9f + 0.2f * acaso()));
}

Sinuca::Mira Sinuca::mirar(float ang) const {
  const float dx = std::cos(ang), dy = std::sin(ang), bx = x[BRANCA], by = y[BRANCA]; float s = 1e9f; Mira m;
  if (dx > 1e-5f) s = std::min(s, (C - R - bx) / dx); else if (dx < -1e-5f) s = std::min(s, (R - bx) / dx);
  if (dy > 1e-5f) s = std::min(s, (L - R - by) / dy); else if (dy < -1e-5f) s = std::min(s, (R - by) / dy);
  for (int b = 1; b < N; ++b) if (const auto q = std::size_t(b); !fora[q]) { const float ex = x[q] - bx, ey = y[q] - by, a = ex * dx + ey * dy, h2 = ex * ex + ey * ey - a * a; if (a <= 0 || h2 >= 4 * R * R) continue; const float d = a - std::sqrt(4 * R * R - h2); if (d < s) { s = d; m.bola = b; } }
  s = std::max(0.f, s); m.x = bx + dx * s; m.y = by + dy * s; if (m.bola > 0) { m.dx = (x[std::size_t(m.bola)] - m.x) / (2 * R); m.dy = (y[std::size_t(m.bola)] - m.y) / (2 * R); } return m;
}
