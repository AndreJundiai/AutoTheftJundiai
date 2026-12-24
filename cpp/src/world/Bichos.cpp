#include "world/Bichos.hpp"
#include "map/Streamer.hpp"
#include "raymath.h"
#include "render/MeshData.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace {
/** Elipsoide com raios (rx, ry, rz) e ponta puxada em z (focinho): 5 anéis de 7 lados. */
void bola(MeshData &m, Vector3 c, float rx, float ry, float rz, Color cor, float barriga = 0.75f) {
  constexpr int A = 5, G = 7; Vector3 P[A + 1][G], N[A + 1][G];
  for (int a = 0; a <= A; ++a) for (int g = 0; g < G; ++g) {
    const float t = PI * float(a) / A, f = 2 * PI * float(g) / G; const Vector3 u{std::sin(t) * std::cos(f), std::cos(t), std::sin(t) * std::sin(f)};
    P[a][g] = {c.x + u.x * rx, c.y + u.y * ry, c.z + u.z * rz}; N[a][g] = Vector3Normalize({u.x / rx, u.y / ry, u.z / rz});
  }
  const auto k = [&](const Vector3 &n) { const float s = n.y < -0.2f ? barriga : 1.f; return Color{(unsigned char)(float(cor.r) * s), (unsigned char)(float(cor.g) * s), (unsigned char)(float(cor.b) * s), 255}; };
  const auto T = [&](Vector3 p0, Vector3 n0, Vector3 p1, Vector3 n1, Vector3 p2, Vector3 n2) { const Vector3 p[3] = {p0, p1, p2}, n[3] = {n0, n1, n2}; const Color cc[3] = {k(n0), k(n1), k(n2)}; const float v[3] = {}; m.triN(p, n, cc, v); };
  for (int a = 0; a < A; ++a) for (int g = 0; g < G; ++g) {
    const int h = (g + 1) % G;
    if (a > 0) T(P[a][g], N[a][g], P[a][h], N[a][h], P[a + 1][g], N[a + 1][g]);
    if (a + 1 < A) T(P[a][h], N[a][h], P[a + 1][h], N[a + 1][h], P[a + 1][g], N[a + 1][g]);
    else if (a == 0) T(P[0][0], N[0][0], P[1][h], N[1][h], P[1][g], N[1][g]);
  }
}
}

void Bichos::criar(const Shader &mundo) {
  mat = LoadMaterialDefault(); mat.shader = mundo; ok = true;
  { // quati: pardo, focinho comprido, máscara escura, rabo anelado
    MeshData c, r, p[2]; const Color pardo{128, 88, 58, 255}, escuro{52, 40, 34, 255}, claro{186, 152, 112, 255};
    bola(c, {0, 0.27f, 0}, 0.10f, 0.11f, 0.25f, pardo); bola(c, {0, 0.32f, 0.27f}, 0.065f, 0.065f, 0.09f, pardo); bola(c, {0, 0.30f, 0.38f}, 0.028f, 0.028f, 0.075f, escuro);
    bola(c, {0.045f, 0.385f, 0.24f}, 0.02f, 0.025f, 0.012f, claro); bola(c, {-0.045f, 0.385f, 0.24f}, 0.02f, 0.025f, 0.012f, claro);
    for (int k = 0; k < 7; ++k) bola(r, {0, 0.05f + 0.085f * float(k), -0.012f * float(k * k) * 0.4f}, 0.036f - 0.003f * float(k), 0.05f, 0.036f - 0.003f * float(k), k % 2 ? escuro : claro);
    for (int s = 0; s < 2; ++s) for (int e = 0; e < 2; ++e) bola(p[s], {(s == e ? 0.06f : -0.06f), 0.10f, e ? 0.15f : -0.15f}, 0.026f, 0.11f, 0.03f, escuro);
    formas[QUATI] = {c.upload(), r.upload(), {p[0].upload(), p[1].upload()}, {0, 0.33f, -0.22f}};
  }
  { // serelepe: castanho-avermelhado, rabo maior que o corpo
    MeshData c, r, p[2]; const Color cast{132, 74, 40, 255}, claro{196, 142, 92, 255};
    bola(c, {0, 0.09f, 0}, 0.04f, 0.048f, 0.09f, cast, 1.35f); bola(c, {0, 0.13f, 0.10f}, 0.03f, 0.03f, 0.04f, cast); bola(c, {0.018f, 0.165f, 0.09f}, 0.008f, 0.014f, 0.006f, claro); bola(c, {-0.018f, 0.165f, 0.09f}, 0.008f, 0.014f, 0.006f, claro);
    for (int k = 0; k < 4; ++k) bola(r, {0, 0.03f + 0.055f * float(k), -0.02f - 0.02f * float(k % 3)}, 0.034f, 0.045f, 0.036f, k % 2 ? cast : claro);
    for (int s = 0; s < 2; ++s) for (int e = 0; e < 2; ++e) bola(p[s], {(s == e ? 0.025f : -0.025f), 0.035f, e ? 0.06f : -0.05f}, 0.011f, 0.036f, 0.016f, cast);
    formas[SERELEPE] = {c.upload(), r.upload(), {p[0].upload(), p[1].upload()}, {0, 0.10f, -0.08f}};
  }
  { // bugio: ruivo-escuro, barbudo, sentado; o rabo pende do galho
    MeshData c, r, p[2]; const Color ruivo{104, 48, 26, 255}, rosto{40, 28, 24, 255};
    bola(c, {0, 0.26f, 0}, 0.15f, 0.24f, 0.14f, ruivo); bola(c, {0, 0.56f, 0.05f}, 0.105f, 0.11f, 0.10f, ruivo); bola(c, {0, 0.57f, 0.13f}, 0.06f, 0.06f, 0.04f, rosto); bola(c, {0, 0.46f, 0.10f}, 0.08f, 0.08f, 0.06f, {126, 60, 32, 255});
    for (int k = 0; k < 6; ++k) bola(r, {0, -0.10f * float(k), -0.02f * float(k)}, 0.03f, 0.065f, 0.03f, ruivo);
    for (int s = 0; s < 2; ++s) { const float e = s ? 1.f : -1.f; bola(p[s], {0.13f * e, 0.12f, 0.10f}, 0.045f, 0.06f, 0.15f, ruivo); bola(p[s], {0.16f * e, 0.30f, 0.06f}, 0.04f, 0.16f, 0.045f, ruivo); }
    formas[BUGIO] = {c.upload(), r.upload(), {p[0].upload(), p[1].upload()}, {0, 0.06f, -0.12f}};
  }
}

void Bichos::update(float dt, float px, float pz, float velJog, bool dirigindo, bool noite, const Streamer &mapa) {
  if (!ok) return;
  int vivos = 0;
  for (std::size_t i = 0; i < std::size_t(N); ++i) {
    if (!act[i]) continue;
    ++vivos;
    const float dx = x[i] - px, dz = z[i] - pz, d = std::hypot(dx, dz);
    if (d > 70.f || (foge[i] > 0 && d > 32.f)) { act[i] = false; continue; } // sumiu na mata
    fase[i] += dt * (4.f + vel[i] * 5.f);
    if (tipo[i] == BUGIO) { rumo[i] += std::clamp(std::remainder(std::atan2(-dx, -dz) - rumo[i], 2 * PI), -0.6f * dt, 0.6f * dt); continue; } // só acompanha com o olhar
    const float susto = dirigindo ? 22.f : velJog > 3.f ? 13.f : velJog > 0.5f ? 8.f : 4.5f; // devagar dá para chegar mais perto
    if (d < susto && foge[i] <= 0) { foge[i] = 6.f; rumo[i] = std::atan2(dx, dz) + (frand() - 0.5f) * 0.9f; }
    if (foge[i] > 0) { foge[i] -= dt; vel[i] += ((tipo[i] == QUATI ? 4.6f : 5.2f) - vel[i]) * std::min(1.f, dt * 6.f); }
    else if ((relogio[i] -= dt) <= 0) { // anda um pouco, para e fuça
      const bool anda = vel[i] < 0.1f; relogio[i] = anda ? 1.f + frand() * 2.5f : 1.5f + frand() * 4.f; vel[i] = anda ? (tipo[i] == QUATI ? 0.7f : 2.4f) : 0.f;
      float alvo = rumo[i] + (frand() - 0.5f) * 2.f;
      if (tipo[i] == QUATI && i > 0 && act[0] && std::hypot(x[0] - x[i], z[0] - z[i]) > 4.f) alvo = std::atan2(x[0] - x[i], z[0] - z[i]); // o bando não se espalha
      rumo[i] = alvo;
    }
    const float nx = x[i] + std::sin(rumo[i]) * vel[i] * dt, nz = z[i] + std::cos(rumo[i]) * vel[i] * dt;
    if (mapa.naMata(nx, nz)) { x[i] = nx; z[i] = nz; y[i] = mapa.height(nx, nz); } else { rumo[i] += 2.2f; vel[i] = std::min(vel[i], 1.f); }
  }
  if (vivos || (espera -= dt) > 0) return;
  espera = 12.f + frand() * 20.f; // o próximo encontro demora
  if (!mapa.naMata(px, pz)) { espera = 3.f; return; }
  static const char *teste = std::getenv("ATJ_BICHO"); // 0 quati, 1 serelepe, 2 bugio: aparece logo, a 7 m, para a foto
  const float an = frand() * 2 * PI, dist = teste ? 7.f : 24.f + frand() * 14.f, cx = px + std::sin(an) * dist, cz = pz + std::cos(an) * dist;
  if (!mapa.naMata(cx, cz)) { espera = 1.f; return; }
  const float s = frand(); const int t = teste ? std::clamp(std::atoi(teste), 0, 2) : noite ? BUGIO : s < 0.5f ? QUATI : s < 0.8f ? SERELEPE : BUGIO, n = t == QUATI ? 4 + int(frand() * 4.f) : t == SERELEPE ? 1 + int(frand() * 2.f) : 2;
  for (int k = 0; k < n && k < N; ++k) {
    const auto i = std::size_t(k);
    act[i] = true; tipo[i] = t; x[i] = cx + (frand() - 0.5f) * 5.f; z[i] = cz + (frand() - 0.5f) * 5.f; y[i] = mapa.height(x[i], z[i]);
    if (Vector3 a; t == BUGIO) { // sentado junto ao tronco, logo abaixo da copa (as árvores do alto da serra são baixas)
      if (!mapa.troncoPerto(x[i], z[i], 12.f, a)) { act[i] = false; continue; }
      const float g = frand() * 2 * PI, chao = mapa.height(a.x, a.z); x[i] = a.x + std::sin(g) * 0.3f; z[i] = a.z + std::cos(g) * 0.3f; y[i] = chao + (chao + mapa.altitudeOrigem() > 1075.f ? 2.2f : 6.0f);
    }
    if (teste) TraceLog(LOG_INFO, "ATJ: bicho %d em %.1f, %.1f, altura %.1f", t, double(x[i]), double(z[i]), double(y[i] - mapa.height(x[i], z[i])));
    rumo[i] = frand() * 2 * PI; vel[i] = 0; relogio[i] = frand() * 2.f; fase[i] = frand() * 6.f; foge[i] = 0;
  }
}

void Bichos::desenhar(const Camera3D &cam) const {
  if (!ok) return;
  for (std::size_t i = 0; i < std::size_t(N); ++i) {
    if (!act[i]) continue;
    const Vector3 v{x[i] - cam.position.x, y[i] - cam.position.y, z[i] - cam.position.z};
    if (Vector3LengthSqr(v) > 60.f * 60.f || Vector3DotProduct(v, Vector3Subtract(cam.target, cam.position)) < 0) continue;
    const Forma &f = formas[std::size_t(tipo[i])]; const bool anda = vel[i] > 0.1f;
    const float pulo = tipo[i] == SERELEPE && anda ? std::fabs(std::sin(fase[i] * 0.5f)) * 0.07f : 0.f, fuca = !anda && tipo[i] == QUATI ? 0.10f + 0.06f * std::sin(fase[i] * 0.7f) : 0.f;
    const Matrix m = MatrixMultiply(MatrixMultiply(MatrixRotateX(fuca), MatrixRotateY(rumo[i])), MatrixTranslate(x[i], y[i] + pulo, z[i]));
    const float a = anda ? std::sin(fase[i]) * 0.5f : 0.f;
    DrawMesh(f.corpo, mat, m);
    DrawMesh(f.rabo, mat, MatrixMultiply(MatrixMultiply(MatrixRotateZ(std::sin(fase[i] * 0.45f) * 0.14f), MatrixTranslate(f.raizRabo.x, f.raizRabo.y, f.raizRabo.z)), m));
    for (int s = 0; s < 2; ++s) DrawMesh(f.pernas[s], mat, MatrixMultiply(MatrixRotateX(tipo[i] == BUGIO ? 0.f : (s ? a : -a) * 0.35f), m));
  }
}

void Bichos::descarregar() {
  if (!ok) return;
  for (Forma &f : formas) { UnloadMesh(f.corpo); UnloadMesh(f.rabo); UnloadMesh(f.pernas[0]); UnloadMesh(f.pernas[1]); }
  ok = false; MemFree(mat.maps); mat = {}; // o shader é o do mundo: quem descarrega é ele
}
