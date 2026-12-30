#include "game/Evolucao.hpp"
#include "audio/Som.hpp"
#include <cstdio>

void Evolucao::update(const Quadro &q) {
  if (q.correu > 0) { usou(FOLEGO, q.correu * 0.004f); if (corpo > 0) corpo = std::max(0.f, corpo - q.correu * 0.00004f); }
  const float roda = q.carro + q.moto; if (roda > 0) { limpo += roda; if (limpo > 150.f) usou(q.moto > 0 ? MOTO : DIRECAO, roda * 0.0016f); } // só conta depois de 150 m sem batida
  corpo = std::min(1.f, corpo + q.sobra * 0.004f); const float h = antes < 0 ? 0.f : q.relogio - antes; antes = q.relogio; if (h <= 0 || h > 1e4f) return;
  if (q.fome <= 0) corpo = std::max(-1.f, corpo - 0.03f * std::min(h, 12.f)); else corpo -= std::clamp(corpo, -0.006f * h, 0.006f * h);
}
int Evolucao::subiu() { for (int k = 0; k < N; ++k) if (const int n = nivel(k); n != visto[std::size_t(k)]) { const bool sobe = n > visto[std::size_t(k)]; visto[std::size_t(k)] = n; if (sobe) return k; } return -1; }
std::string Evolucao::salvo() const { float s = std::fabs(corpo); for (const float x : xp) s += x; if (s < 0.05f) return {}; char b[96]; std::snprintf(b, sizeof b, "%.1f,%.1f,%.1f,%.1f,%.1f,%.2f", double(xp[0]), double(xp[1]), double(xp[2]), double(xp[3]), double(xp[4]), double(corpo)); return b; }
void Evolucao::abrir(const std::string &s) { float a[6]; if (std::sscanf(s.c_str(), "%f,%f,%f,%f,%f,%f", a, a + 1, a + 2, a + 3, a + 4, a + 5) != 6) return; for (int k = 0; k < N; ++k) { xp[std::size_t(k)] = std::isfinite(a[k]) ? std::clamp(a[k], 0.f, 100.f) : 0.f; visto[std::size_t(k)] = nivel(k); } corpo = std::isfinite(a[5]) ? std::clamp(a[5], -1.f, 1.f) : 0.f; }

float Treino::bola() const { return 0.5f - 0.5f * std::cos(t * PI * float(REPS) / DURA * 2.f); } // cada repetição: vai ao fim e volta
void Treino::aperta() { if (!ligado() || usou || rep >= REPS) return; usou = true; boa = std::fabs(bola() - 0.78f) < verde(); pontos += boa; brilho = 0.5f; Som::golpe(boa ? 0.12f : 0.04f); }
void Treino::update(float dt) { if (!ligado()) return; t += dt; brilho = std::max(0.f, brilho - dt); if (const int r = int(t * float(REPS) / DURA); r != rep) { rep = std::min(r, REPS); usou = false; } }
void Treino::hud(const Hud::Fontes &f, float W, float H) const {
  if (!ligado()) return; const float w = std::min(300.f, W * 0.46f), x = (W - w) * 0.5f, y = std::max(H * 0.2f, 134.f) /* abaixo do nome do lugar */; char c[64]; DrawRectangleRounded({x - 12, y - 30, w + 24, 88}, 0.16f, 6, Color{8, 10, 18, 200});
  std::snprintf(c, sizeof c, "%s · %d de %d", tipo ? "Pesos" : "Esteira", std::min(rep + 1, REPS), REPS); Hud::textoCentro(f.bold, c, W * 0.5f, y - 24, 16, Color{255, 204, 84, 255}); DrawRectangleRounded({x, y, w, 22}, 0.5f, 6, Color{70, 78, 96, 255});
  DrawRectangleRec({x + w * (0.78f - verde()), y, w * 2.f * verde(), 22}, Color{70, 190, 100, 255}); DrawCircleV({x + w * bola(), y + 11}, 12, brilho > 0 ? boa ? Color{160, 255, 170, 255} : Color{255, 120, 100, 255} : WHITE);
  std::snprintf(c, sizeof c, "E no verde · %d certas", pontos); Hud::textoCentro(f.reg, c, W * 0.5f, y + 32, 15, WHITE);
}
