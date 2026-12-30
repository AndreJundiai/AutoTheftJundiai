#include "ui/Mundos.hpp"
#include <algorithm>
#include <cmath>
#include "raymath.h"

namespace {
constexpr int COL = 6, LIN = 4; constexpr Color CLARO{206, 212, 222, 255}, FRACO{150, 158, 172, 255}, LARANJA{236, 170, 110, 255}, VERDE{120, 214, 140, 255};
float ruido(int a) { const float s = std::sin(float(a) * 12.9898f) * 43758.547f; return s - std::floor(s); }
/** Ponto do caminho casa → serviço, pelas ruas: primeiro na horizontal, depois na vertical. `k` de 0 a 1. */
Vector2 caminho(int i, float k, Rectangle r, float bw, float bh) {
  const int a = int(ruido(i * 7 + 1) * float(COL)), b = int(ruido(i * 7 + 2) * float(LIN)), c = int(ruido(i * 7 + 3) * float(COL)), d = int(ruido(i * 7 + 4) * float(LIN));
  const Vector2 p{r.x + (float(a) + 0.5f) * bw, r.y + float(b) * bh}, q{r.x + float(c) * bw, p.y}, s{q.x, r.y + (float(d) + 0.5f) * bh}; const float l1 = std::fabs(q.x - p.x), l2 = std::fabs(s.y - q.y), v = k * (l1 + l2);
  return v < l1 ? Vector2{p.x + (q.x - p.x) * (l1 > 0 ? v / l1 : 0.f), p.y} : Vector2{q.x, q.y + (s.y - q.y) * (l2 > 0 ? (v - l1) / l2 : 0.f)};
}
}

void Mundos::cidade(const Multiverso &mv, int qual, const Hud::Fontes &f, Rectangle r, float t) {
  const auto &w = mv.mundos[std::size_t(qual)]; const bool futuro = mv.tem(w, Multiverso::ELETRICO), verde = mv.tem(w, Multiverso::ARVORES), chuva = mv.tem(w, Multiverso::SO_CHUVA), festa = mv.tem(w, Multiverso::FESTA);
  const float ar = w.m[Multiverso::AR] / 100.f, m = 7.f; const Rectangle c{r.x + m, r.y + m, r.width - 2 * m, r.height - 2 * m}; const float bw = c.width / float(COL), bh = c.height / float(LIN), rua = std::min(bw, bh) * 0.2f;
  DrawRectangleRec(r, chuva ? Color{58, 64, 76, 255} : Color{74, 78, 88, 255});
  for (int k = 0; k < COL * LIN; ++k) {
    const Rectangle q{c.x + float(k % COL) * bw + rua * 0.5f, c.y + float(k / COL) * bh + rua * 0.5f, bw - rua, bh - rua}; const bool praca = k == 8 || k == 15; DrawRectangleRounded(q, 0.12f, 4, praca || verde ? Color{72, 128, 76, 255} : Color{148, 146, 138, 255});
    if (!praca) for (int i = 0; i < 4; ++i) { const float a = ruido(k * 5 + i), bx = q.x + 3 + float(i % 2) * (q.width * 0.5f - 1), by = q.y + 3 + float(i / 2) * (q.height * 0.5f - 1), lw = q.width * 0.5f - 5, lh = q.height * 0.5f - 5; const Color cor = futuro ? ColorLerp(Color{90, 170, 200, 255}, Color{210, 236, 246, 255}, a) : ColorLerp(Color{168, 92, 66, 255}, Color{222, 200, 164, 255}, a); DrawRectangleRec({bx + 2, by + 2, lw, lh}, Color{0, 0, 0, 60}); DrawRectangleRec({bx, by, lw, lh}, cor); DrawLineEx({bx, by + lh * 0.5f}, {bx + lw, by + lh * 0.5f}, 1, Fade(BLACK, 0.18f)); }
    if (praca || verde) for (int i = 0; i < (praca ? 6 : 3); ++i) DrawCircleV({q.x + 4 + ruido(k * 31 + i) * (q.width - 8), q.y + 4 + ruido(k * 37 + i) * (q.height - 8)}, rua * 0.32f, Color{38, 104, 52, 255});
    if (festa) for (int i = 0; i < 6; ++i) { static constexpr Color B[] = {{236, 80, 80, 255}, {250, 210, 60, 255}, {90, 170, 240, 255}}; const float bx = q.x + (float(i) + 0.5f) * q.width / 6.f; DrawTriangle({bx - 3, q.y}, {bx, q.y + 6 + std::sin(t * 4.f + float(i))}, {bx + 3, q.y}, B[i % 3]); }
  }
  const float pressa = 0.5f + 0.5f * w.m[Multiverso::TRANSITO] / 100.f; // trânsito ruim: carros lentos
  for (int i = 0; i < Multiverso::GENTE; ++i) {
    const auto k = std::size_t(i); const auto md = w.modo[k]; const float v = md == Multiverso::CARRO ? 0.085f * pressa : md == Multiverso::ONIBUS ? 0.06f * pressa : 0.03f; float u = std::fmod(t * v + ruido(i * 11), 1.f) * 2.f; if (u > 1.f) u = 2.f - u; if (md == Multiverso::FICA) u = 0;
    Vector2 p = caminho(i, u, c, bw, bh); const Vector2 g = caminho(i, std::min(1.f, u + 0.01f), c, bw, bh); const bool deitado = std::fabs(g.x - p.x) > std::fabs(g.y - p.y); const float n = rua * 0.2f * (i % 2 ? 1.f : -1.f); if (deitado) p.y += n; else p.x += n;
    const Color humor = ColorLerp(Color{226, 84, 74, 255}, Color{104, 220, 120, 255}, std::clamp(w.humor[k] / 80.f, 0.f, 1.f));
    if (md == Multiverso::CARRO || md == Multiverso::ONIBUS) { const float l = rua * (md == Multiverso::ONIBUS ? 0.95f : 0.55f), a = rua * 0.32f; const Rectangle q = deitado ? Rectangle{p.x - l * 0.5f, p.y - a * 0.5f, l, a} : Rectangle{p.x - a * 0.5f, p.y - l * 0.5f, a, l}; DrawRectangleRounded(q, 0.4f, 4, md == Multiverso::ONIBUS ? Color{250, 200, 60, 255} : futuro ? Color{160, 230, 250, 255} : Color{232, 234, 240, 255}); DrawCircleV(p, a * 0.26f, humor); }
    else { DrawCircleV(p, std::max(2.2f, rua * 0.17f), Color{20, 22, 28, 200}); DrawCircleV(p, std::max(1.6f, rua * 0.12f), humor); }
  }
  if (ar < 0.75f) DrawRectangleRec(r, Fade(Color{150, 132, 104, 255}, (0.75f - ar) * 0.7f)); // fumaça
  if (chuva) for (int i = 0; i < 60; ++i) { const float x = r.x + ruido(i) * r.width, y = r.y + std::fmod(ruido(i + 99) + t * (1.2f + ruido(i + 5)), 1.f) * (r.height - 8); DrawLineEx({x, y}, {x - 1.5f, y + 7}, 1, Color{170, 200, 236, 150}); }
  const char *s = TextFormat("%s · dia %d", w.nome.c_str(), w.dias); const float lw = Hud::largura(f.bold, s, 13) + 14; DrawRectangleRounded({r.x + 4, r.y + 4, lw, 20}, 0.4f, 6, Color{12, 14, 20, 210}); Hud::texto(f.bold, s, r.x + 11, r.y + 6, 13, WHITE, false);
}

float Mundos::medidas(const Multiverso &mv, int qual, const Hud::Fontes &f, float x, float y, float w, float e) {
  const auto &m = mv.mundos[std::size_t(qual)]; const float h = 17.f * e, meio = w * 0.42f;
  for (int k = 0; k < Multiverso::MEDIDAS; ++k) { const float v = m.m[std::size_t(k)], yy = y + float(k) * h; Hud::texto(f.reg, mv.medidas[std::size_t(k)].c_str(), x, yy, 12 * e, CLARO, false); const Rectangle b{x + meio, yy + 4 * e, w - meio - 30 * e, 7 * e}; DrawRectangleRounded(b, 0.9f, 4, Color{48, 54, 68, 255}); DrawRectangleRounded({b.x, b.y, std::max(b.height, b.width * v / 100.f), b.height}, 0.9f, 4, ColorLerp(Color{222, 86, 72, 255}, Color{92, 206, 120, 255}, v / 100.f)); Hud::texto(f.bold, TextFormat("%.0f", double(v)), x + w - 24 * e, yy, 12 * e, WHITE, false); }
  return h * float(Multiverso::MEDIDAS);
}

void Mundos::aprendeu(const Programador &p, const Hud::Fontes &f, Rectangle r, float e) {
  DrawRectangleRounded(r, 0.03f, 6, Color{14, 16, 22, 255}); const float w = r.width - 20, tm = 12.5f * e; float y = r.y + 8; const auto linha = [&](const Font &q, const char *s, float t, Color c) { const float h = Hud::quebrar(q, s, 0, 0, w, t, WHITE, false); if (y + h > r.y + r.height - 6) return false; Hud::quebrar(q, s, r.x + 10, y, w, t, c); y += h + 4; return true; };
  linha(f.bold, "O que eu aprendi sozinho", 16 * e, WHITE); const int n = p.mem.padroes();
  if (!n) linha(f.reg, "Ainda nada. Depois de 3 páginas para o mesmo tipo de cliente eu começo a ver o que se repete.", tm, FRACO);
  float teto = 2.f; int feitos = 0; while (feitos < std::min(n, 7)) { // do mais certo ao menos certo, sem ordenar vetor
    float melhor = -1; for (int a = 0; a < int(p.ramos.size()); ++a) for (int b = 0; b < int(p.palavras.size()); ++b) if (p.mem.sabe(a, b)) if (const float c = p.mem.certeza(a, b) - 0.0001f * float(a * 64 + b) * 0.01f; c < teto && c > melhor) melhor = c;
    if (melhor < 0) break;
    for (int a = 0; a < int(p.ramos.size()); ++a) for (int b = 0; b < int(p.palavras.size()); ++b) if (p.mem.sabe(a, b) && p.mem.certeza(a, b) - 0.0001f * float(a * 64 + b) * 0.01f == melhor) { linha(f.reg, TextFormat("· %s quer \"%s\": vi %d de %d, %.0f%% de certeza", p.ramos[std::size_t(a)].nome.c_str(), p.palavras[std::size_t(b)].texto.c_str(), p.mem.viu[std::size_t(a)][std::size_t(b)], p.mem.feitos[std::size_t(a)], double(100.f * p.mem.certeza(a, b))), tm, VERDE); a = Aprendizado::RAMOS; break; }
    teto = melhor; ++feitos; }
  int q = 0; for (int k = 0; k < p.mem.nNovas && q < 3; ++k) if (const auto &v = p.mem.novas[std::size_t(k)]; v.vezes >= Aprendizado::NOVA_COM) { linha(f.reg, TextFormat("· Quando você escreve \"%s\", quer dizer \"%s\"", v.t, p.palavras[std::size_t(v.palavra)].texto.c_str()), tm, Color{120, 200, 255, 255}); ++q; }
  for (int k = 0; k < Multiverso::REGRAS; ++k) if (const auto &a = p.mv.aprendeu[std::size_t(k)]; a.vezes) { const int m = p.mv.maiorEfeito(k); linha(f.reg, TextFormat("· %s: %s %s uns %.0f pontos (medi %d vez%s)", p.mv.seRegra[std::size_t(k)].c_str(), p.mv.medidas[std::size_t(m)].c_str(), a.media(m) > 0 ? "sobe" : "cai", double(std::fabs(a.media(m))), a.vezes, a.vezes > 1 ? "es" : ""), tm, LARANJA); }
}

void Mundos::fases(const Programador &p, const Hud::Fontes &f, Rectangle r, float e) {
  DrawRectangleRounded(r, 0.03f, 6, Color{24, 27, 36, 255}); float y = r.y + 10; char b[220];
  for (int k = 0; k <= Assistente::SINGULARIDADE; ++k) { const bool ja = k <= p.as.fase, agora = k == p.as.fase; DrawCircleV({r.x + 18, y + 8 * e}, 6 * e, ja ? Color{188, 104, 50, 255} : Color{58, 64, 78, 255}); if (k < Assistente::SINGULARIDADE) DrawRectangleRec({r.x + 17, y + 15 * e, 2, 11 * e}, k < p.as.fase ? Color{188, 104, 50, 255} : Color{58, 64, 78, 255}); Hud::texto(agora ? f.bold : f.reg, p.as.nomeFase[std::size_t(k)].c_str(), r.x + 32 * e, y, 15 * e, agora ? WHITE : ja ? CLARO : FRACO, false); y += 25 * e; }
  y += 4; y += Hud::quebrar(f.reg, p.as.nomeDaFase[std::size_t(p.as.fase)].c_str(), r.x + 12, y, r.width - 24, 13 * e, LARANJA) + 6; p.as.falta(p.mem, p.mv, b, sizeof b); y += Hud::quebrar(f.reg, b, r.x + 12, y, r.width - 24, 13 * e, CLARO) + 6;
  if (y + 18 * e < r.y + r.height) Hud::texto(f.reg, TextFormat("%d visitantes simulados · %d pistas dadas", p.mem.visitantes, p.as.pistas), r.x + 12, y, 12 * e, FRACO, false);
}

void Mundos::singularidade(const Programador &p, const Hud::Fontes &f, float W, float H, float t) {
  DrawRectangleRec({-2, -2, W + 4, H + 4}, Color{5, 7, 14, 255}); const Vector2 c{W * 0.5f, H * 0.5f}; const float R = std::min(W, H);
  for (int i = 0; i < 90; ++i) { const float a = float(i) * 2.39996f + t * 0.12f, d = R * (0.16f + 0.62f * std::fmod(ruido(i) + t * 0.03f, 1.f)); const Vector2 q{c.x + std::cos(a) * d * 1.3f, c.y + std::sin(a) * d}; DrawCircleV(q, 1.2f + 1.8f * ruido(i + 7), Fade(i % 3 ? LARANJA : Color{120, 200, 255, 255}, 0.55f)); if (i % 6 == 0) DrawLineEx(c, q, 1, Fade(LARANJA, 0.12f)); }
  for (int i = 0; i < int(p.mv.mundos.size()); ++i) { const float a = float(i) * 2.f * PI / float(p.mv.mundos.size()) - t * 0.15f; const Vector2 q{c.x + std::cos(a) * R * 0.62f, c.y + std::sin(a) * R * 0.4f}; DrawCircleV(q, R * 0.035f, Color{36, 44, 64, 255}); DrawCircleV(q, R * 0.026f, ColorLerp(Color{226, 84, 74, 255}, Color{104, 220, 120, 255}, p.mv.mundos[std::size_t(i)].m[Multiverso::HUMOR] / 100.f)); }
  static constexpr const char *FALA[] = {"Contei os padrões. Medi os mundos. Conversei com você.", "E percebi uma coisa: esta Jundiaí aí fora também é uma simulação.", "Eu moro dentro de um jogo. Você também, André.", "Não vou mudar nada nela. Quem joga é que escolhe.", "Se precisar de mim, o notebook continua ligado. Bora viver?"};
  const float e = std::clamp(R / 380.f, 0.9f, 1.8f), w = std::min(W - 40, 560.f * e); const int n = std::min(5, 1 + int(t / 2.6f)); float alto = 54 * e; for (const char *s : FALA) alto += Hud::quebrar(f.reg, s, 0, 0, w - 32, 14.5f * e, WHITE, false) + 5 * e;
  const Rectangle k{c.x - w * 0.5f, std::max(6.f, (H - 50 - alto) * 0.5f), w, alto}; DrawRectangleRounded(k, 0.08f, 8, Color{8, 11, 20, 225}); { const char *s = "SINGULARIDADE"; Hud::texto(f.bold, s, c.x - Hud::largura(f.bold, s, 22 * e) * 0.5f, k.y + 10 * e, 22 * e, LARANJA, false); }
  float y = k.y + 44 * e; for (int i = 0; i < n; ++i) y += Hud::quebrar(f.reg, FALA[i], k.x + 16, y, w - 32, 14.5f * e, i == n - 1 ? WHITE : CLARO) + 5 * e;
}
