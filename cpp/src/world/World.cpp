#include "world/World.hpp"
#include "rlgl.h"
#include <cstring>
#include <vector>

// só os nomes do Jolt usados aqui (o Jolt também tem Color/Matrix, que colidem com os do raylib)
using JPH::Vec3;
using JPH::RVec3;

// gerador determinístico (a mesma cidade sempre)
static unsigned rngState = 1234567u;
static float rnd() { rngState = rngState * 1664525u + 1013904223u; return (rngState >> 8) * (1.f / 16777216.f); }

namespace {
struct MeshBuilder { // acumula caixas numa malha só (sem índices: 30 vértices por prédio, sem a base)
  std::vector<float> v, n; std::vector<unsigned char> c;
  void quad(Vector3 a, Vector3 b, Vector3 cc, Vector3 d, Vector3 nn, Color col) {
    const Vector3 t[6] = {a, b, cc, a, cc, d};
    for (const Vector3 &p : t) { v.insert(v.end(), {p.x, p.y, p.z}); n.insert(n.end(), {nn.x, nn.y, nn.z}); c.insert(c.end(), {col.r, col.g, col.b, 255}); }
  }
  void box(float x0, float z0, float x1, float z1, float h, Color wall, Color roof) {
    quad({x0, 0, z1}, {x1, 0, z1}, {x1, h, z1}, {x0, h, z1}, {0, 0, 1}, wall);   // frente (+z)
    quad({x1, 0, z0}, {x0, 0, z0}, {x0, h, z0}, {x1, h, z0}, {0, 0, -1}, wall);  // fundo (−z)
    quad({x1, 0, z1}, {x1, 0, z0}, {x1, h, z0}, {x1, h, z1}, {1, 0, 0}, wall);   // direita
    quad({x0, 0, z0}, {x0, 0, z1}, {x0, h, z1}, {x0, h, z0}, {-1, 0, 0}, wall);  // esquerda
    quad({x0, h, z1}, {x1, h, z1}, {x1, h, z0}, {x0, h, z0}, {0, 1, 0}, roof);   // telhado
  }
  Mesh upload() const {
    Mesh m{};
    m.vertexCount = int(v.size() / 3); m.triangleCount = m.vertexCount / 3;
    m.vertices = (float *)MemAlloc(unsigned(v.size() * sizeof(float))); std::memcpy(m.vertices, v.data(), v.size() * sizeof(float));
    m.normals = (float *)MemAlloc(unsigned(n.size() * sizeof(float))); std::memcpy(m.normals, n.data(), n.size() * sizeof(float));
    m.colors = (unsigned char *)MemAlloc(unsigned(c.size())); std::memcpy(m.colors, c.data(), c.size());
    UploadMesh(&m, false);
    return m;
  }
};
}

void World::build(Physics &phys, int blocks, float bs, float st) {
  const float cell = bs + st;
  half = blocks * cell * 0.5f;
  // chão: caixa estática grande + plano com textura xadrez (asfalto/calçada da fase 1)
  phys.addStaticBox(Vec3(half + 200, 0.5f, half + 200), RVec3(0, -0.5f, 0), true);
  Image img = GenImageChecked(512, 512, 32, 32, Color{78, 80, 84, 255}, Color{92, 94, 98, 255});
  groundTex = LoadTextureFromImage(img); UnloadImage(img);
  ground = LoadModelFromMesh(GenMeshPlane((half + 200) * 2, (half + 200) * 2, 1, 1));
  ground.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = groundTex;
  { // repete a textura (1 quadrado xadrez = ~6 m) em vez de esticar uma só sobre o chão inteiro
    Mesh &gm = ground.meshes[0];
    const float rep = (half + 200) * 2 / 6.f / 16.f; // a imagem tem 16 quadrados por lado
    for (int i = 0; i < gm.vertexCount * 2; ++i) gm.texcoords[i] *= rep;
    UpdateMeshBuffer(gm, 1, gm.texcoords, gm.vertexCount * 2 * sizeof(float), 0);
  }
  SetTextureWrap(groundTex, TEXTURE_WRAP_REPEAT);

  static const Color WALLS[] = {{230, 214, 190, 255}, {214, 196, 168, 255}, {200, 210, 214, 255}, {226, 190, 160, 255}, {190, 200, 180, 255}, {240, 236, 226, 255}};
  MeshBuilder mb;
  for (int bx = 0; bx < blocks; ++bx) for (int bz = 0; bz < blocks; ++bz) {
    if ((bx == blocks / 2 || bx == blocks / 2 - 1) && (bz == blocks / 2 || bz == blocks / 2 - 1)) continue; // praça no meio (início)
    const float ox = -half + bx * cell + st * 0.5f, oz = -half + bz * cell + st * 0.5f;
    const int lots = 2 + int(rnd() * 2); // 2–3 lotes por lado
    const float lot = bs / lots;
    for (int i = 0; i < lots; ++i) for (int k = 0; k < lots; ++k) {
      if (rnd() < 0.12f) continue; // terreno vazio
      const float x0 = ox + i * lot + 1.5f, z0 = oz + k * lot + 1.5f, x1 = x0 + lot - 3, z1 = z0 + lot - 3;
      const float h = rnd() < 0.15f ? 18 + rnd() * 30 : 4 + rnd() * 6; // maioria baixa, alguns prédios
      const Color w = WALLS[int(rnd() * 6) % 6], r = h > 15 ? Color{120, 122, 125, 255} : Color{160, 78, 52, 255};
      mb.box(x0, z0, x1, z1, h, w, r);
      phys.addStaticBox(Vec3((x1 - x0) * 0.5f, h * 0.5f, (z1 - z0) * 0.5f), RVec3((x0 + x1) * 0.5f, h * 0.5f, (z0 + z1) * 0.5f));
    }
  }
  buildings = LoadModelFromMesh(mb.upload());
  phys.sys.OptimizeBroadPhase();
}

void World::draw() const {
  DrawModel(ground, {0, 0, 0}, 1.f, WHITE);
  DrawModel(buildings, {0, 0, 0}, 1.f, WHITE); // todos os prédios: 1 draw call
}

void World::unload() { UnloadModel(buildings); UnloadModel(ground); UnloadTexture(groundTex); }
