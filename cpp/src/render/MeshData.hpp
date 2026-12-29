#pragma once
#include "raylib.h"
#include "rlgl.h"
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
                CASCA = 8, RAMO = 9 /* cartão de folhas; param 1 = flores */, TELHA = 10, LAJE = 11, ASFALTO = 12, CALCADA = 13, GRAMA = 14, AGUA = 15, TRILHO = 16, POSTE_LUZ = 17, MEIO_FIO = 18,
                INTERIOR = 19, LUZ_INTERIOR = 20,
                FOLHA = 21, LATARIA = 22, VIDRO_CARRO = 23, FAROL = 24, LANTERNA = 25, VIDRO_VAZADO = 26,
                // fachadas modeladas (world/DomOlivio), uv em metros: painel de concreto com juntas, parede de folhas, pedra, piso polido (param = pé-direito), vitrine
                PAINEL = 27, VERDE = 28, PEDRA = 29, POLIDO = 30, VITRINE = 31,
                PEDREIRA = 32; // world/Pedreira: rocha nas paredes e terra solta no chão, conforme a inclinação
                // INTERIOR: luz das lâmpadas, sem sol nem sombra do telhado; param 1 = usa a textura do modelo
                // LISO: param -1 = sem a cor da pintura; -2 = também acende à noite (letreiro)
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
  /** Um vértice avulso (três fazem um triângulo): superfícies curvas com normal e uv próprios. */
  void vert(Vector3 p, Vector3 n, Vector2 t, Color c) {
    pos.insert(pos.end(), {p.x, p.y, p.z}); nrm.insert(nrm.end(), {n.x, n.y, n.z}); uv.insert(uv.end(), {t.x, t.y}); inf.insert(inf.end(), {mat, param}); col.insert(col.end(), {c.r, c.g, c.b, alpha});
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
   * Envia para a GPU (thread principal), num só buffer intercalado e com cada atributo no menor formato que não muda a imagem:
   *   posição 3 float (12) · normal 10-10-10-2 (4) · cor (4) · uv 2 meio-float (4) se couber em 1/512 m, senão 2 float (8) · material idem.
   * São 28 a 36 bytes por vértice em vez de 44 em cinco buffers. Nada fica na memória comum (no navegador, a cidade inteira passava
   * do limite): Mesh::vertices e os outros atributos são nulos, e não dá para usar UpdateMeshBuffer nestas malhas.
   */
  Mesh upload() const {
    Mesh m{};
    if (pos.empty()) return m;
    const std::size_t n = verts();
    m.vertexCount = int(n);
    m.triangleCount = int(idx.empty() ? n : idx.size()) / 3;
    const bool uvMeio = cabeEmMeio(uv, 1.f / 512.f), infMeio = cabeEmMeio(inf, 1.f / 64.f); // material: a peça do carro vem em passos de 1/20
    const int oUv = 20, oInf = oUv + (uvMeio ? 4 : 8), passo = oInf + (infMeio ? 4 : 8);
    static std::vector<std::uint8_t> buf; // reaproveitado: só a thread principal envia
    buf.resize(n * std::size_t(passo));
    for (std::size_t i = 0; i < n; ++i) {
      std::uint8_t *v = buf.data() + i * std::size_t(passo);
      std::memcpy(v, &pos[i * 3], 12);
      const std::uint32_t nn = dez(nrm[i * 3]) | dez(nrm[i * 3 + 1]) << 10 | dez(nrm[i * 3 + 2]) << 20;
      std::memcpy(v + 12, &nn, 4); std::memcpy(v + 16, &col[i * 4], 4);
      par(v + oUv, &uv[i * 2], uvMeio); par(v + oInf, &inf[i * 2], infMeio);
    }
    constexpr int BYTE = 0x1401, FLOAT_ = 0x1406, MEIO = 0x140B, INT_10 = 0x8D9F; // GL_UNSIGNED_BYTE, GL_FLOAT, GL_HALF_FLOAT, GL_INT_2_10_10_10_REV (GL 3.3 e ES 3.0)
    m.vboId = static_cast<unsigned int *>(MemAlloc(9 * sizeof(unsigned int))); // tamanho que o UnloadMesh percorre (MAX_MESH_VERTEX_BUFFERS)
    m.vaoId = rlLoadVertexArray(); rlEnableVertexArray(m.vaoId);
    m.vboId[0] = rlLoadVertexBuffer(buf.data(), int(buf.size()), false);
    const auto atributo = [&](unsigned loc, int comp, int tipo, bool norm, int desl) { rlSetVertexAttribute(loc, comp, tipo, norm, passo, desl); rlEnableVertexAttribute(loc); };
    atributo(RL_DEFAULT_SHADER_ATTRIB_LOCATION_POSITION, 3, FLOAT_, false, 0);
    atributo(RL_DEFAULT_SHADER_ATTRIB_LOCATION_NORMAL, 4, INT_10, true, 12);
    atributo(RL_DEFAULT_SHADER_ATTRIB_LOCATION_COLOR, 4, BYTE, true, 16);
    atributo(RL_DEFAULT_SHADER_ATTRIB_LOCATION_TEXCOORD, 2, uvMeio ? MEIO : FLOAT_, false, oUv);
    atributo(RL_DEFAULT_SHADER_ATTRIB_LOCATION_TEXCOORD2, 2, infMeio ? MEIO : FLOAT_, false, oInf);
    if (!idx.empty()) {
      m.vboId[1] = rlLoadVertexBufferElement(idx.data(), int(idx.size() * sizeof(std::uint16_t)), false);
      m.indices = static_cast<unsigned short *>(MemAlloc(sizeof(std::uint16_t))); // DrawMesh só olha se é nulo (os índices estão no VBO)
    }
    rlDisableVertexArray(); rlDisableVertexBuffer(); rlDisableVertexBufferElement();
    return m;
  }

private:
  /** −1..1 em 10 bits com sinal (complemento de dois). */
  static std::uint32_t dez(float f) { return std::uint32_t(std::int32_t(std::lround((f < -1.f ? -1.f : f > 1.f ? 1.f : f) * 511.f))) & 1023u; }
  /** float → meio-float (arredonda; menor que 2^-14 vira 0). Vale para |f| < 65504. */
  static std::uint16_t meio(float f) {
    std::uint32_t u; std::memcpy(&u, &f, 4);
    const std::uint32_t sinal = u >> 16 & 0x8000u; u &= 0x7fffffffu;
    if (u < 0x38800000u) return std::uint16_t(sinal);
    return std::uint16_t(sinal | ((u - 0x38000000u + 0x1000u) >> 13)); // + 0x1000: ao mais próximo (o vai-um passa certo para o expoente)
  }
  static float inteiro(std::uint16_t h) {
    if (!(h & 0x7fffu)) return 0.f;
    const std::uint32_t u = std::uint32_t(h & 0x8000u) << 16 | ((std::uint32_t(h & 0x7fffu) << 13) + 0x38000000u);
    float f; std::memcpy(&f, &u, 4); return f;
  }
  /** Todos os valores voltam do meio-float com erro de até `erro`? */
  static bool cabeEmMeio(const std::vector<float> &v, float erro) {
    for (float f : v) if (!(std::fabs(f) < 60000.f) || std::fabs(inteiro(meio(f)) - f) > erro) return false;
    return true;
  }
  static void par(std::uint8_t *v, const float *f, bool meioF) {
    if (!meioF) { std::memcpy(v, f, 8); return; }
    const std::uint16_t h[2] = {meio(f[0]), meio(f[1])}; std::memcpy(v, h, 4);
  }
};
