#pragma once
#include "raylib.h"
#include "render/Hud.hpp"
#include "raymath.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
/**
 * BALÕES DE FALA das pessoas da rua: texto curto preso a um ponto do mundo (a cabeça de quem fala), desenhado no HUD.
 * Pool fixo e textos em buffers fixos: nada aloca. Quem fala de novo reaproveita o próprio balão (`dono`).
 */
class Baloes {
public:
  static constexpr int N = 6;
  /** Donos dos balões que apareceram na tela neste quadro (todas as listas): a voz de quem ficou de fora ganha legenda no HUD. */
  inline static int vistos[24]{}, nVistos = 0;
  inline static Rectangle caixas[24]{}; // onde cada um de `vistos` ficou: balão não cobre balão, nem o de outra lista
  static bool naTela(int dono) { for (int i = 0; i < nVistos; ++i) if (vistos[i] == dono) return true; return false; }
  /** Mostra `texto` por `seg` segundos na cabeça em (x,y,z). `dono`: número estável de quem fala. */
  void falar(int dono, const char *texto, float x, float y, float z, float seg = 3.2f) {
    int k = -1;
    for (int i = 0; i < N; ++i) if (b[i].t > 0 && b[i].dono == dono) k = i;
    if (k < 0) for (int i = 0; i < N; ++i) if (k < 0 || b[i].t < b[k].t) k = i; // vaga livre ou o que ia sumir antes
    b[k].dono = dono; b[k].t = b[k].total = seg; b[k].p = {x, y, z};
    std::snprintf(b[k].txt, sizeof b[k].txt, "%s", texto);
  }
  bool falando(int dono) const { for (const B &q : b) if (q.t > 0 && q.dono == dono) return true; return false; }
  /** Acompanha quem anda. */
  void mover(int dono, float x, float y, float z) { for (B &q : b) if (q.t > 0 && q.dono == dono) q.p = {x, y, z}; }
  /** Quem falava saiu de cena ou morreu. */
  void calar(int dono) { for (B &q : b) if (q.dono == dono) q.t = 0; }
  void update(float dt) { for (B &q : b) q.t -= dt; }
  void limpar() { for (B &q : b) q.t = 0; }
  /** W×H: espaço lógico do HUD; `escala`: pixels por unidade lógica. */
  void desenhar(const Font &f, const Camera3D &cam, float escala, float W, float H) const {
    const Vector3 fr = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    for (const B &q : b) {
      if (q.t <= 0) continue;
      const Vector3 topo{q.p.x, q.p.y + 2.05f, q.p.z}, v = Vector3Subtract(topo, cam.position);
      const float d = Vector3Length(v);
      if (Vector3DotProduct(v, fr) < 0.5f || d > 28.f) continue;
      const Vector2 s = Vector2Scale(GetWorldToScreen(topo, cam), 1.f / escala);
      if (s.x < 0 || s.x > W || s.y < 0 || s.y > H) continue;
      const float vis = std::clamp(std::min({q.t * 4.f, (q.total - q.t) * 6.f, (28.f - d) * 0.25f}), 0.f, 1.f);
      const float tam = std::clamp(17.f - d * 0.22f, 12.f, 17.f), w = std::min(240.f, Hud::largura(f, q.txt, tam) + 1.f);
      const float h = Hud::quebrar(f, q.txt, 0, 0, w, tam, WHITE, false), x = std::clamp(s.x - w / 2, 8.f, W - w - 8.f), livre = std::max(8.f, s.y - h - 22.f); float y = livre;
      for (int volta = 0; volta < 4; ++volta) for (int i = 0; i < nVistos; ++i) if (const Rectangle &o = caixas[i]; CheckCollisionRecs({x - 10, y - 6, w + 20, h + 12}, o)) y = o.y - h - 9.f; // sobe para cima de quem já está ali
      if (nVistos >= 24 || y < 8.f || livre - y > 130.f) continue; // não cabe perto da cabeça: a voz ganha legenda
      vistos[nVistos] = q.dono; caixas[nVistos++] = {x - 10, y - 6, w + 20, h + 12};
      const auto a = (unsigned char)(235.f * vis);
      const Rectangle r{x - 10, y - 6, w + 20, h + 12};
      DrawRectangleRounded({r.x + 1.5f, r.y + 2.f, r.width, r.height}, 0.45f, 6, Color{0, 0, 0, (unsigned char)(70.f * vis)});
      DrawRectangleRounded(r, 0.45f, 6, Color{252, 250, 244, a});
      const float px = std::clamp(s.x, r.x + 14.f, r.x + r.width - 14.f);
      Hud::tri({px - 6, r.y + r.height - 0.5f}, {px, r.y + r.height + 9}, {px + 6, r.y + r.height - 0.5f}, Color{252, 250, 244, a});
      Hud::quebrar(f, q.txt, x, y, w, tam, Color{28, 30, 34, a});
    }
  }
private:
  struct B { char txt[160] = ""; float t = 0, total = 1; int dono = -1; Vector3 p{}; };
  B b[N];
};
