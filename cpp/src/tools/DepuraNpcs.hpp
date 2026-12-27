#pragma once
#include "ai/Peds.hpp"
#include "ai/RoadGraph.hpp"
#include "ai/Traffic.hpp"
#include "game/Policia.hpp"
#include "render/Hud.hpp"
#include "rlgl.h"
#include <cmath>
/**
 * MODO DE DEPURAÇÃO DOS NPCs (F6 no PC, ou ATJ_NPC_DEBUG=1): o estado escrito em cima de cada um, a rota no chão, o campo de visão,
 * a caixa e o estado de cada carro, e o círculo de busca da polícia. Só desenha: não muda nada do jogo.
 *   verde = andando · cinza = parado · amarelo = indo ver / na loja · laranja = fugindo · vermelho = brigando · roxo = caído · preto = morto
 */
struct DepuraNpcs {
  bool ligado = false;
  static constexpr float ATE = 45.f; // m da câmera: mais longe, só a caixa
  static const char *nome(const Peds &p, int i) {
    static const char *N[] = {"andando", "fugindo", "caído", "parado", "loja", "alerta", "lutando"};
    const auto q = std::size_t(i); return p.morto[q] ? "morto" : p.fora[q] ? "saindo da rua" : N[int(p.state[q])];
  }
  static Color cor(const Peds &p, int i) {
    static const Color C[] = {{60, 210, 90, 255}, {255, 150, 30, 255}, {170, 90, 220, 255}, {170, 180, 190, 255}, {250, 220, 60, 255}, {250, 220, 60, 255}, {240, 50, 50, 255}};
    return p.morto[std::size_t(i)] ? Color{20, 20, 20, 255} : C[int(p.state[std::size_t(i)])];
  }
  static const char *nomeCarro(const Traffic &t, int i) {
    const auto q = std::size_t(i);
    return t.fis[q] == Traffic::AVARIADO ? "avariado" : t.fis[q] == Traffic::SOLTO ? "bateu" : t.fis[q] == Traffic::VOLTANDO ? "voltando" : t.parado[q] ? "parado" : t.direto[q] ? "vai no jogador" : t.passa[q] > 0 ? "abrindo caminho" :
           t.re[q] > 0 ? "ré" : t.cruzando[q] ? "dá a vez" : t.vermelho[q] ? "sinal" : t.esperaGente[q] > 0.3f ? "espera pedestre" : t.fila[q] ? "fila" : t.travado[q] > 2.f ? "travado" : std::fabs(t.cede[q]) > 0.4f ? "desviando" : "na faixa";
  }
  /** Leque no chão. `cos`: cosseno do meio ângulo. */
  static void leque(Vector3 o, float yaw, float raio, float cos, Color c) {
    const float m = std::acos(cos); rlDisableBackfaceCulling();
    for (int k = 0; k < 10; ++k) { const float a = yaw - m + 2 * m * float(k) / 10.f, b = yaw - m + 2 * m * float(k + 1) / 10.f; DrawTriangle3D(o, {o.x + std::sin(a) * raio, o.y, o.z + std::cos(a) * raio}, {o.x + std::sin(b) * raio, o.y, o.z + std::cos(b) * raio}, c); }
    rlDrawRenderBatchActive(); rlEnableBackfaceCulling();
  }
  static void linha(const Vector3 *q, int n, Color c) { for (int k = 1; k < n; ++k) { DrawLine3D(q[k - 1], q[k], c); DrawLine3D({q[k - 1].x + 0.05f, q[k - 1].y, q[k - 1].z}, {q[k].x + 0.05f, q[k].y, q[k].z}, c); } if (n > 1) DrawSphereEx(q[n - 1], 0.14f, 5, 5, c); }
  /** Dentro do BeginMode3D. */
  void mundo(const Peds &p, const Traffic &t, const RoadGraph &g, const Policia &po, const Wanted &w, Vector3 cam, float noite) const {
    if (!ligado) return;
    Vector3 q[24]; const float ve = NPC_CONFIG.veDia + (NPC_CONFIG.veNoite - NPC_CONFIG.veDia) * noite;
    for (int i = 0; i < Peds::N; ++i) {
      const auto k = std::size_t(i); if (!p.act[k] || std::hypot(p.x[k] - cam.x, p.z[k] - cam.z) > ATE) continue;
      const Color c = cor(p, i); linha(q, p.rota(i, q, 8), c);
      if (p.state[k] != Peds::CAIDO && p.state[k] != Peds::NALOJA) leque({p.x[k], p.y[k] + 0.12f, p.z[k]}, p.yaw[k], ve * 0.2f, NPC_CONFIG.cosVisao, Fade(c, 0.3f)); // a quinto da distância real, para caber na tela
    }
    for (int i = 0; i < Traffic::N; ++i) {
      const auto k = std::size_t(i); if (!t.act[k]) continue;
      const Caixa2D b = t.caixa(i); const float y = t.y[k] + 0.35f, rx = b.fz * b.hw, rz = -b.fx * b.hw, fx = b.fx * b.hl, fz = b.fz * b.hl; const Color c = t.cop[k] ? Color{70, 130, 255, 255} : t.barrado[k] ? RED : t.speed[k] < 0.3f ? ORANGE : Color{60, 210, 90, 255};
      const Vector3 r[5] = {{b.x + fx + rx, y, b.z + fz + rz}, {b.x + fx - rx, y, b.z + fz - rz}, {b.x - fx - rx, y, b.z - fz - rz}, {b.x - fx + rx, y, b.z - fz + rz}, {b.x + fx + rx, y, b.z + fz + rz}};
      for (int n = 1; n < 5; ++n) DrawLine3D(r[n - 1], r[n], c);
      if (t.cop[k] || t.alvo[k] || t.fuga[k] || std::hypot(t.x[k] - cam.x, t.z[k] - cam.z) < ATE) linha(q, t.rota(g, i, q, 24), Fade(c, 0.7f));
    }
    for (int i = 0; i < Policia::N; ++i) {
      const auto k = std::size_t(i); if (!po.act[k]) continue;
      leque({po.x[k], po.y[k] + 0.12f, po.z[k]}, po.yaw[k], NPC_CONFIG.policia.vePe * 0.2f, NPC_CONFIG.cosVisao, Color{70, 130, 255, 80});
      if (!po.vendo()) { const Vector2 a = po.alvo(i); const Vector3 r[2] = {{po.x[k], po.y[k] + 0.2f, po.z[k]}, {a.x, po.y[k] + 0.2f, a.y}}; linha(r, 2, SKYBLUE); }
    }
    if (w.level > 0) { DrawCircle3D({w.ux, cam.y - 1.5f, w.uz}, po.raio(), {1, 0, 0}, 90, po.vendo() ? RED : SKYBLUE); DrawCircle3D({w.ux, cam.y - 1.5f, w.uz}, 0.6f, {1, 0, 0}, 90, RED); } // última posição vista e círculo de busca
  }
  /** Depois do EndMode3D. W, H: espaço lógico; `esc`: pixels por unidade. */
  void tela(const Font &f, const Peds &p, const Traffic &t, const Policia &po, const Wanted &w, const Camera3D &cam, float esc, float W, float H) const {
    if (!ligado) return;
    const Vector3 fr = {cam.target.x - cam.position.x, cam.target.y - cam.position.y, cam.target.z - cam.position.z};
    const auto rotulo = [&](float x, float y, float z, const char *s, Color c) {
      if ((x - cam.position.x) * fr.x + (y - cam.position.y) * fr.y + (z - cam.position.z) * fr.z < 0.5f || std::hypot(x - cam.position.x, z - cam.position.z) > ATE) return;
      const Vector2 v = GetWorldToScreen({x, y, z}, cam); const float sx = v.x / esc, sy = v.y / esc, l = MeasureTextEx(f, s, 13, 0).x; if (sx < 0 || sx > W || sy < 0 || sy > H) return;
      DrawRectangleRec({sx - l * 0.5f - 4, sy - 9, l + 8, 17}, Color{10, 14, 20, 180}); Hud::texto(f, s, sx - l * 0.5f, sy - 8, 13, c, false);
    };
    int vivos = 0, parados = 0; for (int i = 0; i < Peds::N; ++i) if (p.act[std::size_t(i)]) { ++vivos; const auto k = std::size_t(i); rotulo(p.x[k], p.y[k] + (p.state[k] == Peds::CAIDO ? 0.6f : 2.05f), p.z[k], TextFormat("%d %s", i, nome(p, i)), p.morto[k] ? LIGHTGRAY : cor(p, i)); }
    for (int i = 0; i < Traffic::N; ++i) if (t.act[std::size_t(i)]) { const auto k = std::size_t(i); parados += t.speed[k] < 0.3f; rotulo(t.x[k], t.y[k] + 1.9f, t.z[k], TextFormat("%s%d %s %.0f km/h", t.cop[k] ? "viatura " : "carro ", i, nomeCarro(t, i), double(t.speed[k] * 3.6f)), t.cop[k] ? SKYBLUE : WHITE); }
    static const char *A[] = {"indo", "ordem", "cobertura", "atira", "caído", "volta", "algema"};
    for (int i = 0; i < Policia::N; ++i) if (po.act[std::size_t(i)]) { const auto k = std::size_t(i); rotulo(po.x[k], po.y[k] + 2.1f, po.z[k], TextFormat("policial %d %s", i, A[int(po.acao[k])]), SKYBLUE); }
    const float px = W * 0.5f - 185.f, py = H - 62.f; Hud::cartao(px, py, 370, 40, 200); Hud::texto(f, TextFormat("NPCs (F6): %d pessoas · %d carros (%d parados) · %d policiais", vivos, t.active(), parados, po.aPe()), px + 10, py + 5, 13, RAYWHITE, false);
    Hud::texto(f, TextFormat("procurado %d · %s · desiste em %.0f s", w.level, po.vendo() ? "à vista" : w.level ? "procurando na última posição" : "sem busca", double(po.falta())), px + 10, py + 21, 13, LIGHTGRAY, false);
  }
};
