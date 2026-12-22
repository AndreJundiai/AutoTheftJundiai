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
                INTERIOR = 19, LUZ_INTERIOR = 20,
                FOLHA = 21, LATARIA = 22, VIDRO_CARRO = 23, FAROL = 24, LANTERNA = 25; // interiores: luz das lâmpadas (sem sol nem sombra do telhado)
}
struct MeshData {
  std::vector<float> pos, nrm, uv, inf;
  std::vector<std::uint8_t> col;
  std::vector<std::uint16_t> idx;   // vazio = um vértice por canto de triângulo (ver indexar)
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
  /** Triângulo com normal, cor e uv.y por vértice (copas redondas: a luz corre lisa pela superfície). */
  void triN(const Vector3 p[3], const Vector3 n[3], const Color c[3], const float v[3]) {
    for (int k = 0; k < 3; ++k) {
      pos.insert(pos.end(), {p[k].x, p[k].y, p[k].z}); nrm.insert(nrm.end(), {n[k].x, n[k].y, n[k].z});
      uv.insert(uv.end(), {0.f, v[k]}); inf.insert(inf.end(), {mat, param}); col.insert(col.end(), {c[k].r, c[k].g, c[k].b, alpha});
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
  /**
   * Junta os vértices iguais (mesma posição, normal, cor, UV e material) e passa a desenhar por índices. A normal é
   * arredondada a 1/512 antes de comparar: os dois triângulos de um quad plano diferem só no último bit dela. Chamar na thread de carregamento, com a malha pronta (depois disto não acrescentar triângulos).
   * Se sobrarem mais de 65 535 vértices (limite do índice de 16 bits), deixa como estava.
   */
  void indexar() {
    const std::size_t n = verts();
    if (n == 0 || !idx.empty()) return;
    for (float &f : nrm) f = std::round(f * 512.f) * (1.f / 512.f) + 0.f; // + 0: −0 vira 0
    std::size_t casas = 64; while (casas < n * 2) casas <<= 1;
    std::vector<std::uint32_t> tab(casas, ~0u), novo(n), origem; // tabela aberta: hash → vértice único
    origem.reserve(n);
    auto igual = [&](std::size_t a, std::size_t b) {
      return !std::memcmp(&pos[a * 3], &pos[b * 3], 12) && !std::memcmp(&nrm[a * 3], &nrm[b * 3], 12) && !std::memcmp(&uv[a * 2], &uv[b * 2], 8) &&
             !std::memcmp(&inf[a * 2], &inf[b * 2], 8) && !std::memcmp(&col[a * 4], &col[b * 4], 4);
    };
    for (std::size_t i = 0; i < n; ++i) {
      std::uint64_t h = 1469598103934665603ull;
      auto mistura = [&](const void *p, int palavras) { std::uint32_t u; for (int k = 0; k < palavras; ++k) { std::memcpy(&u, static_cast<const char *>(p) + k * 4, 4); h = (h ^ u) * 1099511628211ull; } };
      mistura(&pos[i * 3], 3); mistura(&nrm[i * 3], 3); mistura(&uv[i * 2], 2); mistura(&inf[i * 2], 2); mistura(&col[i * 4], 1);
      std::size_t c = std::size_t(h ^ (h >> 32)) & (casas - 1);
      while (tab[c] != ~0u && !igual(origem[tab[c]], i)) c = (c + 1) & (casas - 1);
      if (tab[c] == ~0u) {
        if (origem.size() == 65535) return;
        tab[c] = std::uint32_t(origem.size()); origem.push_back(std::uint32_t(i));
      }
      novo[i] = tab[c];
    }
    idx.resize(n);
    for (std::size_t i = 0; i < n; ++i) idx[i] = std::uint16_t(novo[i]);
    // compacta no lugar: o vértice único k veio de origem[k] >= k, então copiar para a frente é seguro
    for (std::size_t k = 0; k < origem.size(); ++k) {
      const std::size_t o = origem[k];
      for (int j = 0; j < 3; ++j) { pos[k * 3 + j] = pos[o * 3 + j]; nrm[k * 3 + j] = nrm[o * 3 + j]; }
      for (int j = 0; j < 2; ++j) { uv[k * 2 + j] = uv[o * 2 + j]; inf[k * 2 + j] = inf[o * 2 + j]; }
      for (int j = 0; j < 4; ++j) col[k * 4 + j] = col[o * 4 + j];
    }
    const std::size_t u = origem.size();
    pos.resize(u * 3); nrm.resize(u * 3); uv.resize(u * 2); inf.resize(u * 2); col.resize(u * 4);
    for (std::vector<float> *v : {&pos, &nrm, &uv, &inf}) v->shrink_to_fit(); // devolve o espaço dos repetidos (o bloco pode esperar na fila)
    col.shrink_to_fit();
  }
  /**
   * Envia para a GPU (thread principal) e solta a cópia que o raylib guardaria na memória comum: com a cidade inteira ela passava de
   * 400 MB e, no navegador, estourava o limite. Depois disto Mesh::vertices e os outros atributos são nulos.
   */
  Mesh upload() const {
    Mesh m{};
    if (pos.empty()) return m;
    m.vertexCount = int(verts());
    m.triangleCount = int(idx.empty() ? verts() : idx.size()) / 3;
    if (!idx.empty()) {
      m.indices = (unsigned short *)MemAlloc(unsigned(idx.size() * sizeof(std::uint16_t)));
      std::memcpy(m.indices, idx.data(), idx.size() * sizeof(std::uint16_t));
    }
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
    for (float **p : {&m.vertices, &m.normals, &m.texcoords, &m.texcoords2}) { MemFree(*p); *p = nullptr; }
    MemFree(m.colors); m.colors = nullptr;
    if (m.indices) m.indices = (unsigned short *)MemRealloc(m.indices, sizeof(std::uint16_t)); // DrawMesh só olha se é nulo (os índices estão no VBO)
    return m;
  }
};
