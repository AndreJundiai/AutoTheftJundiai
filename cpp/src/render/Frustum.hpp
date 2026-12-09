#pragma once
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
/**
 * Pirâmide de visão (frustum) para descartar caixas (AABB) fora da câmera. Sem alocação: 6 planos em floats.
 *
 * Os planos saem da matriz vista×projeção em uso (método de Gribb–Hartmann), então servem para QUALQUER câmera
 * do raylib — perspectiva (jogo) ou ortográfica (sombra do sol) — e respeitam os planos perto/longe reais.
 *
 * Uso (dentro de BeginMode3D, depois de a câmera estar ativa):
 * @code
 *   Frustum fr; fr.daCameraAtual();
 *   if (fr.contem(caixa)) DrawMesh(malha, material, MatrixIdentity());
 * @endcode
 * Não é seguro entre threads só se o mesmo objeto for escrito e lido ao mesmo tempo (é um valor simples).
 */
struct Frustum {
  float p[6][4]{}; // (a, b, c, d): a·x + b·y + c·z + d >= 0 é o lado de dentro

  /** Extrai os planos de `vp` = MatrixMultiply(vista, projeção) (convenção do raylib: linha i = m_i, m_{4+i}, m_{8+i}, m_{12+i}). */
  void extrair(const Matrix &vp) {
    const float r0[4] = {vp.m0, vp.m4, vp.m8, vp.m12}, r1[4] = {vp.m1, vp.m5, vp.m9, vp.m13};
    const float r2[4] = {vp.m2, vp.m6, vp.m10, vp.m14}, r3[4] = {vp.m3, vp.m7, vp.m11, vp.m15};
    for (int k = 0; k < 4; ++k) {
      p[0][k] = r3[k] + r0[k]; p[1][k] = r3[k] - r0[k]; // esquerda, direita
      p[2][k] = r3[k] + r1[k]; p[3][k] = r3[k] - r1[k]; // baixo, cima
      p[4][k] = r3[k] + r2[k]; p[5][k] = r3[k] - r2[k]; // perto, longe
    }
  }
  /** Planos da câmera ativa no rlgl (chamar entre BeginMode3D e EndMode3D). */
  void daCameraAtual() { extrair(MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection())); }
  /** A caixa toca a pirâmide? (teste do vértice "mais dentro" de cada plano: conservador, nunca some algo visível). */
  bool contem(const BoundingBox &b) const {
    for (const float *q : p) {
      const float x = q[0] >= 0 ? b.max.x : b.min.x, y = q[1] >= 0 ? b.max.y : b.min.y, z = q[2] >= 0 ? b.max.z : b.min.z;
      if (q[0] * x + q[1] * y + q[2] * z + q[3] < 0) return false;
    }
    return true;
  }
};

/** Distância² de `p` ao ponto mais perto da caixa (0 se `p` está dentro). */
inline float distancia2Caixa(const Vector3 &p, const BoundingBox &b) {
  const float dx = p.x < b.min.x ? b.min.x - p.x : p.x > b.max.x ? p.x - b.max.x : 0.f;
  const float dy = p.y < b.min.y ? b.min.y - p.y : p.y > b.max.y ? p.y - b.max.y : 0.f;
  const float dz = p.z < b.min.z ? b.min.z - p.z : p.z > b.max.z ? p.z - b.max.z : 0.f;
  return dx * dx + dy * dy + dz * dz;
}
