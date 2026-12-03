#pragma once
#include "raylib.h"
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
/**
 * Malha em memória (CPU), montada nas threads de carregamento: posições, normais e cores por vértice
 * (sem índices). A luz do sol é calculada AQUI, uma vez, e fica gravada na cor do vértice — no jogo o
 * shader só aplica a névoa: iluminação de graça por quadro. Vira Mesh do raylib na thread principal.
 */
struct MeshData {
  std::vector<float> pos, nrm;
  std::vector<std::uint8_t> col;
  static constexpr float SUN_X = 0.42f, SUN_Y = 0.78f, SUN_Z = 0.46f; // direção do sol (normalizada ~1)
  std::size_t verts() const { return pos.size() / 3; }
  /** Cor com a luz do sol + céu (ambiente) para a normal n. */
  static Color lit(Color c, float nx, float ny, float nz, float extra = 1.f) {
    const float d = std::fmax(0.f, nx * SUN_X + ny * SUN_Y + nz * SUN_Z);
    const float k = (0.50f + 0.62f * d + 0.08f * ny) * extra;
    auto ch = [&](unsigned char v) { const float f = v * k; return (unsigned char)(f > 255 ? 255 : f < 0 ? 0 : f); };
    return {ch(c.r), ch(c.g), ch(c.b), 255};
  }
  /** Triângulo a → b → c (anti-horário visto de fora); a normal sai do sentido. */
  void tri(Vector3 a, Vector3 b, Vector3 c, Color col0, bool light = true) {
    const float ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z, vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
    float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
    const float l = std::sqrt(nx * nx + ny * ny + nz * nz);
    if (l > 0) { nx /= l; ny /= l; nz /= l; }
    const Color cc = light ? lit(col0, nx, ny, nz) : col0;
    for (const Vector3 &p : {a, b, c}) {
      pos.insert(pos.end(), {p.x, p.y, p.z});
      nrm.insert(nrm.end(), {nx, ny, nz});
      col.insert(col.end(), {cc.r, cc.g, cc.b, 255});
    }
  }
  void quad(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color cc, bool light = true) { tri(a, b, c, cc, light); tri(a, c, d, cc, light); }
  /** Quad com a face virada para FORA de `center` (para sólidos convexos: não depende da ordem dos vértices). */
  void quadOut(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color cc, Vector3 center, bool light = true) {
    const float ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z, vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
    const float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
    const float mx = (a.x + b.x + c.x + d.x) * 0.25f - center.x, my = (a.y + b.y + c.y + d.y) * 0.25f - center.y, mz = (a.z + b.z + c.z + d.z) * 0.25f - center.z;
    if (nx * mx + ny * my + nz * mz >= 0) quad(a, b, c, d, cc, light); else quad(a, d, c, b, cc, light);
  }
  /** Quad visível dos dois lados (paredes finas, como a caçamba por dentro). */
  void quad2(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color cc) { quad(a, b, c, d, cc); quad(a, d, c, b, cc); }
  /** Envia para a GPU (thread principal). A Mesh fica dona de cópias dos dados (o raylib as libera). */
  Mesh upload() const {
    Mesh m{};
    if (pos.empty()) return m;
    m.vertexCount = int(verts());
    m.triangleCount = m.vertexCount / 3;
    m.vertices = (float *)MemAlloc(unsigned(pos.size() * sizeof(float)));
    std::memcpy(m.vertices, pos.data(), pos.size() * sizeof(float));
    m.normals = (float *)MemAlloc(unsigned(nrm.size() * sizeof(float)));
    std::memcpy(m.normals, nrm.data(), nrm.size() * sizeof(float));
    m.colors = (unsigned char *)MemAlloc(unsigned(col.size()));
    std::memcpy(m.colors, col.data(), col.size());
    UploadMesh(&m, false);
    return m;
  }
};
