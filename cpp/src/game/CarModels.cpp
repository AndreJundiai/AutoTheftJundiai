#include "game/CarModels.hpp"
#include <cstdio>

namespace {
//                       nome         halfW halfL  bottom belt  roof   cabRB  cabRT  cabFT  cabFB  roofK  wR    wX    wZ    massa
const CarSpec SPECS[] = {{"sedã",      0.90f, 2.25f, -0.30f, 0.30f, 0.86f, -1.15f, -0.75f, 0.45f, 1.00f, 0.80f, 0.33f, 0.80f, 1.40f, 1300},
                         {"hatch",     0.85f, 1.95f, -0.30f, 0.30f, 0.90f, -1.80f, -1.55f, 0.35f, 0.95f, 0.82f, 0.31f, 0.76f, 1.25f, 1100},
                         {"picape",    0.95f, 2.55f, -0.25f, 0.40f, 1.00f, -0.25f, -0.20f, 0.70f, 1.20f, 0.84f, 0.38f, 0.85f, 1.65f, 1800},
                         {"táxi",      0.90f, 2.25f, -0.30f, 0.30f, 0.86f, -1.15f, -0.75f, 0.45f, 1.00f, 0.80f, 0.33f, 0.80f, 1.40f, 1300},
                         {"esportivo", 0.95f, 2.20f, -0.30f, 0.18f, 0.62f, -1.10f, -0.45f, 0.25f, 0.95f, 0.72f, 0.34f, 0.84f, 1.35f, 1250},
                         // SUV: alto, cabine longa até a traseira reta; furgão (entregas): teto alto, quase só cabine, capô curto
                         {"SUV",       0.98f, 2.35f, -0.23f, 0.45f, 1.10f, -2.10f, -2.00f, 0.55f, 1.15f, 0.90f, 0.40f, 0.88f, 1.50f, 1900},
                         {"furgão",    0.98f, 2.55f, -0.27f, 0.40f, 1.35f, -2.50f, -2.45f, 1.25f, 1.75f, 0.95f, 0.36f, 0.88f, 1.70f, 2100}};
static_assert(sizeof(SPECS) / sizeof(SPECS[0]) == N_TIPOS_CARRO, "um CarSpec por CarType");
Mesh corpo[N_TIPOS_CARRO][2]{}, roda[N_TIPOS_CARRO][2]{}; // [tipo][0 = perto, 1 = longe]
constexpr const char *ARQUIVO[N_TIPOS_CARRO] = {"sedan", "hatch", "picape", "taxi", "esportivo", "suv", "furgao"};
}

const CarSpec &carSpec(CarType t) { return SPECS[int(t)]; }

bool ModelosCarro::carregar(const char *pasta) {
  int prontos = 0;
  for (int t = 0; t < N_TIPOS_CARRO; ++t) {
    char arq[512];
    std::snprintf(arq, sizeof arq, "%s/%s.glb", pasta, ARQUIVO[t]);
    Model m = LoadModel(arq);
    if (m.meshCount == 4) { // ordem gravada por tools/blender/carros.py
      corpo[t][0] = m.meshes[0]; corpo[t][1] = m.meshes[1]; roda[t][0] = m.meshes[2]; roda[t][1] = m.meshes[3];
      for (int k = 0; k < 4; ++k) m.meshes[k] = Mesh{}; // as malhas agora são daqui: UnloadModel não pode soltá-las
      ++prontos;
    } else TraceLog(LOG_ERROR, "ATJ: carros: %s não abriu (esperava 4 malhas, vieram %d)", arq, m.meshCount);
    UnloadModel(m);
  }
  TraceLog(LOG_INFO, "ATJ: carros: %d de %d modelos, %d triângulos no sedã de perto e %d no de longe", prontos, N_TIPOS_CARRO, corpo[0][0].triangleCount, corpo[0][1].triangleCount);
  return prontos == N_TIPOS_CARRO;
}

Vector3 ModelosCarro::banco(CarType t) { const CarSpec &s = SPECS[int(t)]; return {s.halfW * 0.40f, s.bottom + 0.42f, s.cabFrontBot - 1.05f}; }

void ModelosCarro::descarregar() {
  for (int t = 0; t < N_TIPOS_CARRO; ++t)
    for (int k = 0; k < 2; ++k) {
      if (corpo[t][k].vboId) UnloadMesh(corpo[t][k]);
      if (roda[t][k].vboId) UnloadMesh(roda[t][k]);
      corpo[t][k] = roda[t][k] = Mesh{};
    }
}

void ModelosCarro::desenharCorpo(CarType t, Color cor, const Material &mat, const Matrix &m, bool longe) {
  const Mesh &c = corpo[int(t)][longe];
  if (!c.vboId) return;
  Color &d = mat.maps[MATERIAL_MAP_DIFFUSE].color; // o shader só aplica esta cor nas peças pintadas
  const Color antes = d;
  d = cor;
  DrawMesh(c, mat, m);
  d = antes;
}

void ModelosCarro::desenharRoda(CarType t, const Material &mat, const Matrix &m, bool longe) {
  const Mesh &r = roda[int(t)][longe];
  if (r.vboId) DrawMesh(r, mat, m);
}
