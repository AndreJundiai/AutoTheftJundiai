#pragma once
#include "raylib.h"
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
/**
 * Malha em memória (CPU), montada nas threads de carregamento: posições, normais, cores, UV e o MATERIAL de
 * cada vértice (sem índices). O shader do mundo (render/Fog.hpp) desenha a superfície pelo material:
 *   uv  = coordenadas em METROS (parede: ao longo × altura; rua: através 0..1 × ao longo; telhado: beiral × água)
 *   inf = (material, parâmetro) — ver Mat abaixo. Material 0 = cor lisa (carros, pessoas, árvores).
 * A luz (sol, céu, sombra) é do shader: muda com a hora do dia. Vira Mesh do raylib na thread principal.
 */
namespace Mat { // materiais do shader do mundo (inf.x)
constexpr float LISO = 0, CASA = 1, COMERCIO = 2, INDUSTRIA = 3, TIJOLO = 4, VIDRO = 5, IGREJA = 6, MURO = 7,
                TELHA = 10, LAJE = 11, ASFALTO = 12, CALCADA = 13, GRAMA = 14, AGUA = 15, TRILHO = 16, POSTE_LUZ = 17, MEIO_FIO = 18,
                INTERIOR = 19, LUZ_INTERIOR = 20; // interiores: luz das lâmpadas (sem sol nem sombra do telhado)
}
struct MeshData {
  std::vector<float> pos, nrm, uv, inf;
  std::vector<std::uint8_t> col;
  float mat = Mat::LISO, param = 0; // material dos próximos triângulos
  std::uint8_t alpha = 255;         // canal alfa dos próximos vértices (na rua: largura da pista ×10)
  static constexpr float SUN_X = 0.42f, SUN_Y = 0.78f, SUN_Z = 0.46f; // direção do sol (normalizada ~1)
  std::size_t verts() const { return pos.size() / 3; }
  /** Cor base (albedo). A luz agora é do shader; `extra` escurece (oclusão gravada, ex.: pé da parede). */
  static Color lit(Color c, float, float, float, float extra = 1.f) {
    const float k = extra;
    auto ch = [&](unsigned char v) { const float f = v * k; return (unsigned char)(f > 255 ? 255 : f < 0 ? 0 : f); };
    return {ch(c.r), ch(c.g), ch(c.b), 255};
  }
  /** Triângulo a → b → c (anti-horário visto de fora); a normal sai do sentido. */
  void tri(Vector3 a, Vector3 b, Vector3 c, Color col0, bool light = true) { static const Vector2 z{0, 0}; triUV(a, b, c, z, z, z, col0, light); }
  /** Triângulo com UV (metros) por vértice. */
  void triUV(Vector3 a, Vector3 b, Vector3 c, Vector2 ta, Vector2 tb, Vector2 tc, Color col0, bool light = true) {
    const float ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z, vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
    float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
    const float l = std::sqrt(nx * nx + ny * ny + nz * nz);
    if (l > 0) { nx /= l; ny /= l; nz /= l; }
    const Color cc = light ? lit(col0, nx, ny, nz) : col0;
    for (const Vector2 &t : {ta, tb, tc}) { uv.insert(uv.end(), {t.x, t.y}); inf.insert(inf.end(), {mat, param}); }
    for (const Vector3 &p : {a, b, c}) {
      pos.insert(pos.end(), {p.x, p.y, p.z});
      nrm.insert(nrm.end(), {nx, ny, nz});
      col.insert(col.end(), {cc.r, cc.g, cc.b, alpha});
    }
  }
  void quad(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color cc, bool light = true) { tri(a, b, c, cc, light); tri(a, c, d, cc, light); }
  void quadUV(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Vector2 ta, Vector2 tb, Vector2 tc, Vector2 td, Color cc) { triUV(a, b, c, ta, tb, tc, cc); triUV(a, c, d, ta, tc, td, cc); }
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
    m.texcoords = (float *)MemAlloc(unsigned(uv.size() * sizeof(float)));
    std::memcpy(m.texcoords, uv.data(), uv.size() * sizeof(float));
    m.texcoords2 = (float *)MemAlloc(unsigned(inf.size() * sizeof(float)));
    std::memcpy(m.texcoords2, inf.data(), inf.size() * sizeof(float));
    UploadMesh(&m, false);
    return m;
  }
};
