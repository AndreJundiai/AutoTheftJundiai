#pragma once
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
/** AJUSTE DOS PNEUS (dados): a partir de quanto deslize o pneu marca, canta e solta fumaça. */
struct AjustePneus {
  float marca = 3.f, cheio = 9.f; // m/s entre a borracha e o chão: começa a marcar · efeito inteiro
  float passo = 0.3f;             // m entre dois pedaços da marca
  float largura = 0.19f, vidaMarca = 25.f, vidaFumo = 1.1f; // m · s · s
  float fumoPorS = 26.f;          // tufos por segundo com o efeito inteiro
  float aguaDe = 2.5f, aguaCheia = 15.f, aguaPorS = 52.f, vidaAgua = 0.60f; // pista molhada: m/s em que começa e em que chega ao máximo · borrifos por segundo e por roda · s
};
inline constexpr AjustePneus AJUSTE_PNEUS{};
/**
 * Marca no asfalto e fumaça da freada ou da derrapagem (fora da rua: poeira, sem marca). Pools fixos, arrays por
 * componente, tudo num lote só com uma textura macia: nada aloca por quadro. A física não muda; aqui só se lê o deslize.
 */
class Pneus {
public:
  static constexpr int M = 220, F = 48, A = 224, RODAS = 4;
  float sobraCapo = 0;
  float canto = 0; // 0..1: quanto o pneu está cantando (som)
  void carregar() {
    Image im = GenImageColor(32, 32, BLANK);
    for (int y = 0; y < 32; ++y) for (int x = 0; x < 32; ++x) {
      const float d = std::min(1.f, std::hypot(float(x) - 15.5f, float(y) - 15.5f) / 15.5f), a = (1.f - d) * (1.f - d) * (1.f + 2.f * d);
      ImageDrawPixel(&im, x, y, Color{255, 255, 255, static_cast<unsigned char>(a * 255.f)});
    }
    tex = LoadTextureFromImage(im); UnloadImage(im); SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
  }
  void soltar() { UnloadTexture(tex); tex = {}; }
  /** Começo do quadro: envelhece as marcas e a fumaça. */
  void update(float dt) {
    for (std::size_t i = 0; i < M; ++i) if (mv[i] > 0) mv[i] -= dt;
    const float freio = std::exp(-1.8f * dt);
    for (std::size_t i = 0; i < F; ++i) if (fv[i] > 0) { fv[i] -= dt; fx[i] += fvx[i] * dt; fz[i] += fvz[i] * dt; fy[i] += 0.65f * dt; fvx[i] *= freio; fvz[i] *= freio; }
    const float ar = std::exp(-2.2f * dt);
    for (std::size_t i = 0; i < A; ++i) if (av[i] > 0) { av[i] -= dt; ax[i] += avx[i] * dt; ay[i] += avy[i] * dt; az[i] += avz[i] * dt; avx[i] *= ar; avz[i] *= ar; avy[i] -= 4.5f * dt; }
    alvo = 0;
  }
  /** Água levantada por uma roda na pista molhada: `p` no chão, `vel` do carro (m/s), `molhado` 0..1. Só visual. */
  void agua(Vector3 p, Vector3 vel, float molhado, float quanto, float dt) {
    const AjustePneus &J = AJUSTE_PNEUS; const float v = std::sqrt(vel.x * vel.x + vel.z * vel.z), q = molhado * std::min(1.f, (v - J.aguaDe) / (J.aguaCheia - J.aguaDe));
    if (q <= 0.f) return;
    for (float n = dt * J.aguaPorS * quanto * (0.35f + 0.65f * q) + sorte(); n >= 1.f; n -= 1.f) { // sorteio em vez de sobra: várias rodas dividem a mesma reserva por igual
      const auto i = std::size_t(pa); pa = (pa + 1) % A; const float lx = -vel.z / v, lz = vel.x / v, e = (sorte() - 0.5f) * (1.2f + 1.6f * q), tras = sorte() * v * dt; // espalhada no caminho do quadro
      ax[i] = p.x + lx * e * 0.12f - vel.x / v * tras; ay[i] = p.y + 0.08f; az[i] = p.z + lz * e * 0.12f - vel.z / v * tras;
      avx[i] = vel.x * 0.38f + lx * e; avz[i] = vel.z * 0.38f + lz * e; avy[i] = (0.9f + 1.9f * sorte()) * (0.5f + 0.7f * q); av[i] = J.vidaAgua * (0.6f + 0.4f * sorte()); aq[i] = 0.35f + 0.65f * q;
    }
  }
  /** Uma roda no chão: ponto (já no piso desenhado), deslize em m/s, velocidade do carro ali. `rua`: asfalto; `molhado` 0..1. */
  void roda(int r, Vector3 p, float deslize, Vector3 vel, bool rua, float molhado, float dt) {
    const auto k = std::size_t(r); const AjustePneus &A = AJUSTE_PNEUS;
    if (deslize < A.marca) { solta(r); return; }
    const float q = std::min(1.f, 0.25f + 0.75f * (deslize - A.marca) / (A.cheio - A.marca));
    if (rua) {
      alvo = std::max(alvo, q * (1.f - 0.6f * molhado));
      if (!tem[k]) { tem[k] = true; ult[k] = p; }
      const float dx = p.x - ult[k].x, dz = p.z - ult[k].z, L = std::sqrt(dx * dx + dz * dz);
      if (L > 3.f) ult[k] = p; // teleporte: não risca o caminho
      else if (L > A.passo) {
        const auto i = std::size_t(pm); pm = (pm + 1) % M; a[i] = ult[k]; b[i] = p; ult[k] = p;
        lx[i] = -dz / L * A.largura * 0.5f; lz[i] = dx / L * A.largura * 0.5f; mv[i] = A.vidaMarca; mf[i] = q * (1.f - 0.7f * molhado);
      }
    } else tem[k] = false;
    sobra[k] += dt * A.fumoPorS * q * (1.f - molhado);
    for (; sobra[k] >= 1.f; sobra[k] -= 1.f) {
      const auto i = std::size_t(pf); pf = (pf + 1) % F;
      fx[i] = p.x + (sorte() - 0.5f) * 0.3f; fy[i] = p.y + 0.15f; fz[i] = p.z + (sorte() - 0.5f) * 0.3f;
      fvx[i] = vel.x * 0.22f + sorte() - 0.5f; fvz[i] = vel.z * 0.22f + sorte() - 0.5f; fv[i] = A.vidaFumo * (0.7f + 0.3f * sorte()); fq[i] = q; terra[i] = !rua;
    }
  }
  /** Vapor do capô de um carro muito batido na frente: `forca` 0..1. Só visual, na mesma reserva da fumaça. */
  void capo(Vector3 p, Vector3 vel, float forca, float dt) {
    for (sobraCapo += dt * 9.f * forca; sobraCapo >= 1.f; sobraCapo -= 1.f) {
      const auto i = std::size_t(pf); pf = (pf + 1) % F;
      fx[i] = p.x + (sorte() - 0.5f) * 0.5f; fy[i] = p.y; fz[i] = p.z + (sorte() - 0.5f) * 0.5f;
      fvx[i] = vel.x * 0.6f + sorte() - 0.5f; fvz[i] = vel.z * 0.6f + sorte() - 0.5f; fv[i] = AJUSTE_PNEUS.vidaFumo; fq[i] = 0.4f + 0.6f * forca; terra[i] = false;
    }
  }
  void solta(int r) { tem[std::size_t(r)] = false; }
  void soltaTodas() { tem.fill(false); alvo = 0; }
  void fimDasRodas(float dt) { canto += (alvo - canto) * std::min(1.f, dt * 12.f); }
  /** `luz` 0..1: claridade da hora (a fumaça não brilha à noite). */
  void desenhar(const Camera3D &cam, float luz) const {
    if (!tex.id) return;
    rlDrawRenderBatchActive(); rlDisableDepthMask(); rlDisableBackfaceCulling(); rlSetTexture(tex.id); rlBegin(RL_QUADS);
    for (std::size_t i = 0; i < M; ++i) if (mv[i] > 0) {
      const auto al = static_cast<unsigned char>(165.f * mf[i] * std::min(1.f, mv[i] / 5.f)); rlColor4ub(12, 12, 13, al);
      const float ex = lx[i], ez = lz[i]; // a borda macia da textura fica só nos lados
      rlTexCoord2f(0.1f, 0.5f); rlVertex3f(a[i].x - ex, a[i].y + 0.03f, a[i].z - ez); rlTexCoord2f(0.9f, 0.5f); rlVertex3f(a[i].x + ex, a[i].y + 0.03f, a[i].z + ez);
      rlTexCoord2f(0.9f, 0.5f); rlVertex3f(b[i].x + ex, b[i].y + 0.03f, b[i].z + ez); rlTexCoord2f(0.1f, 0.5f); rlVertex3f(b[i].x - ex, b[i].y + 0.03f, b[i].z - ez);
    }
    const Vector3 f = Vector3Normalize(Vector3Subtract(cam.target, cam.position)), d = Vector3Normalize(Vector3CrossProduct(f, cam.up)), c = Vector3CrossProduct(d, f);
    for (std::size_t i = 0; i < F; ++i) if (fv[i] > 0) {
      const float u = 1.f - fv[i] / AJUSTE_PNEUS.vidaFumo, t = 0.28f + u * 0.95f; const Vector3 p{fx[i], fy[i] + t * 0.5f, fz[i]};
      const auto al = static_cast<unsigned char>(82.f * fq[i] * std::min(1.f, fv[i] * 2.f)); const float g = 60.f + 165.f * luz;
      if (terra[i]) rlColor4ub(static_cast<unsigned char>(g * 0.80f), static_cast<unsigned char>(g * 0.66f), static_cast<unsigned char>(g * 0.50f), al);
      else rlColor4ub(static_cast<unsigned char>(g), static_cast<unsigned char>(g), static_cast<unsigned char>(g), al);
      const auto v = [&](float s, float h, float tu, float tv) { rlTexCoord2f(tu, tv); rlVertex3f(p.x + (d.x * s + c.x * h) * t, p.y + (d.y * s + c.y * h) * t, p.z + (d.z * s + c.z * h) * t); };
      v(-1, -1, 0, 1); v(1, -1, 1, 1); v(1, 1, 1, 0); v(-1, 1, 0, 0);
    }
    for (std::size_t i = 0; i < A; ++i) if (av[i] > 0) { // borrifo: nasce pequeno e denso, abre e some
      const float u = 1.f - av[i] / AJUSTE_PNEUS.vidaAgua, t = 0.10f + u * 0.62f * (0.6f + 0.4f * aq[i]); const Vector3 p{ax[i], ay[i] + t * 0.3f, az[i]}; const float g = 70.f + 150.f * luz;
      rlColor4ub(static_cast<unsigned char>(g * 0.95f), static_cast<unsigned char>(g * 0.98f), static_cast<unsigned char>(g * 1.02f), static_cast<unsigned char>(170.f * aq[i] * std::min(1.f, av[i] * 5.f) * (1.f - 0.55f * u)));
      const auto v = [&](float s, float h, float tu, float tv) { rlTexCoord2f(tu, tv); rlVertex3f(p.x + (d.x * s + c.x * h) * t, p.y + (d.y * s + c.y * h) * t, p.z + (d.z * s + c.z * h) * t); };
      v(-1, -1, 0, 1); v(1, -1, 1, 1); v(1, 1, 1, 0); v(-1, 1, 0, 0);
    }
    rlEnd(); rlSetTexture(0); rlDrawRenderBatchActive(); rlEnableDepthMask(); rlEnableBackfaceCulling();
  }
private:
  float sorte() { semente = semente * 1664525u + 1013904223u; return float(semente >> 8) * (1.f / 16777216.f); }
  std::array<Vector3, M> a{}, b{}; std::array<float, M> lx{}, lz{}, mv{}, mf{};
  std::array<float, F> fx{}, fy{}, fz{}, fvx{}, fvz{}, fv{}, fq{}; std::array<bool, F> terra{};
  std::array<Vector3, RODAS> ult{}; std::array<bool, RODAS> tem{}; std::array<float, RODAS> sobra{};
  std::array<float, A> ax{}, ay{}, az{}, avx{}, avy{}, avz{}, av{}, aq{}; int pa = 0;
  Texture2D tex{}; float alvo = 0; int pm = 0, pf = 0; unsigned semente = 7;
};
