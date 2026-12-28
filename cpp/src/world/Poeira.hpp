#pragma once
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include <cmath>
/**
 * POEIRA NO SOL: grãos que flutuam em volta da câmera e só brilham olhando contra o sol. Sem estado: a posição sai do
 * número do grão e do tempo, repetida num cubo que acompanha a câmera (o grão fica parado no mundo quando ela anda).
 */
namespace Poeira {
struct Ajuste { int n = 70; float lado = 9.f, grao = 0.011f, brilho = 120.f; }; // grãos · m do cubo · m de cada grão · opacidade 0..255
inline constexpr Ajuste AJUSTE{};
inline float resto(float v, float m) { v = std::fmod(v, m); return v < 0 ? v + m : v; }
inline void desenhar(const Camera3D &cam, Vector3 sol, float t, float forca) {
  const Vector3 f = Vector3Normalize(Vector3Subtract(cam.target, cam.position)); const float contra = Vector3DotProduct(f, sol) * forca;
  if (contra < 0.15f || sol.y < 0.03f) return;
  const Vector3 d = Vector3Normalize(Vector3CrossProduct(f, cam.up)), c = Vector3CrossProduct(d, f); const float L = AJUSTE.lado;
  rlDrawRenderBatchActive(); rlDisableDepthMask(); rlSetTexture(rlGetTextureIdDefault()); rlBegin(RL_QUADS);
  for (int i = 0; i < AJUSTE.n; ++i) {
    const float k = float(i), x = resto(k * 5.317f + std::sin(t * 0.21f + k) * 0.5f + t * 0.12f - cam.position.x, L) - L * 0.5f;
    const float y = resto(k * 3.713f + std::sin(t * 0.33f + k * 1.7f) * 0.3f - cam.position.y, L) - L * 0.5f, z = resto(k * 7.919f + std::cos(t * 0.17f + k) * 0.5f - cam.position.z, L) - L * 0.5f;
    const float r = std::sqrt(x * x + y * y + z * z), a = Clamp((L * 0.5f - r) / 1.5f, 0.f, 1.f) * Clamp((r - 0.6f) * 1.5f, 0.f, 1.f) * (0.55f + 0.45f * std::sin(t * 1.3f + k * 2.1f));
    if (a <= 0.02f) continue;
    const Vector3 p{cam.position.x + x, cam.position.y + y, cam.position.z + z}, u = Vector3Scale(d, AJUSTE.grao), v = Vector3Scale(c, AJUSTE.grao);
    rlColor4ub(255, 236, 196, static_cast<unsigned char>(AJUSTE.brilho * a * Clamp(contra * 1.4f, 0.f, 1.f)));
    rlTexCoord2f(0, 0); rlVertex3f(p.x - u.x, p.y - u.y, p.z - u.z); rlVertex3f(p.x - v.x, p.y - v.y, p.z - v.z); rlVertex3f(p.x + u.x, p.y + u.y, p.z + u.z); rlVertex3f(p.x + v.x, p.y + v.y, p.z + v.z);
  }
  rlEnd(); rlSetTexture(0); rlDrawRenderBatchActive(); rlEnableDepthMask();
}
}
