#include "game/CarModels.hpp"
#include "meshoptimizer.h"
#include "raymath.h"
#include "platform/Memoria.hpp"
#include "rlgl.h"
#include <cstdio>
#include <cstring>

namespace {
//                       nome         halfW halfL  bottom belt  roof   cabRB  cabRT  cabFT  cabFB  roofK  wR    wX    wZ    massa torque
const CarSpec SPECS[] = {{"sedã",      0.90f, 2.25f, -0.30f, 0.30f, 0.86f, -1.15f, -0.75f, 0.45f, 1.00f, 0.80f, 0.33f, 0.80f, 1.40f, 1300, 420},
                         {"hatch",     0.85f, 1.95f, -0.30f, 0.30f, 0.90f, -1.80f, -1.55f, 0.35f, 0.95f, 0.82f, 0.31f, 0.76f, 1.25f, 1100, 360},
                         {"picape",    0.95f, 2.55f, -0.25f, 0.40f, 1.00f, -0.25f, -0.20f, 0.70f, 1.20f, 0.84f, 0.38f, 0.85f, 1.65f, 1800, 640},
                         {"táxi",      0.90f, 2.25f, -0.30f, 0.30f, 0.86f, -1.15f, -0.75f, 0.45f, 1.00f, 0.80f, 0.33f, 0.80f, 1.40f, 1300, 420},
                         {"esportivo", 0.95f, 2.20f, -0.30f, 0.18f, 0.62f, -1.10f, -0.45f, 0.25f, 0.95f, 0.72f, 0.34f, 0.84f, 1.35f, 1250, 640},
                         // SUV: alto, cabine longa até a traseira reta; furgão (entregas): teto alto, quase só cabine, capô curto
                         {"SUV",       0.98f, 2.35f, -0.23f, 0.45f, 1.10f, -2.10f, -2.00f, 0.55f, 1.15f, 0.90f, 0.40f, 0.88f, 1.50f, 1900, 600},
                         {"furgão",    0.98f, 2.55f, -0.27f, 0.40f, 1.35f, -2.50f, -2.45f, 1.25f, 1.75f, 0.95f, 0.36f, 0.88f, 1.70f, 2100, 620},
                         {"viatura",   0.90f, 2.25f, -0.30f, 0.30f, 0.86f, -1.15f, -0.75f, 0.45f, 1.00f, 0.80f, 0.33f, 0.80f, 1.40f, 1400, 520},
                         {"ambulância", 0.98f, 2.55f, -0.27f, 0.40f, 1.35f, -2.50f, -2.45f, 1.25f, 1.75f, 0.95f, 0.36f, 0.88f, 1.70f, 2300, 620},
                         {"ônibus",    1.25f, 5.60f, -0.13f, 0.80f, 2.55f, -5.50f, -5.45f, 5.20f, 5.50f, 0.95f, 0.50f, 1.06f, 3.15f, 11000, 1600, -2.75f},
                         {"caminhão",  1.10f, 3.45f, -0.21f, 0.80f, 2.55f, -3.30f, -3.30f, 3.00f, 3.40f, 0.95f, 0.42f, 0.88f, 2.35f, 7000, 1200, -1.75f},
                         {"moto",      0.38f, 1.00f, -0.33f, 0.30f, 0.60f, -0.90f, -0.80f, 0.30f, 0.50f, 0.50f, 0.30f, 0.00f, 0.65f, 215, 75},
                         {"trator",    0.95f, 1.75f, -0.21f, 0.60f, 2.06f, -1.30f, -1.30f, 0.25f, 0.30f, 0.65f, 0.42f, 0.72f, 1.10f, 2600, 700, -0.85f, 1.7f},
                         {"Versonão",  0.89f, 2.36f, -0.30f, 0.32f, 0.93f, -1.32f, -0.80f, 0.48f, 1.12f, 0.82f, 0.32f, 0.79f, 1.42f, 1150, 380}};
static_assert(sizeof(SPECS) / sizeof(SPECS[0]) == N_TIPOS_CARRO, "um CarSpec por CarType");
Mesh corpo[N_TIPOS_CARRO][3]{}, vidros[N_TIPOS_CARRO]{}, roda[N_TIPOS_CARRO][2]{}; // [tipo][ModelosCarro::Detalhe]
constexpr const char *ARQUIVO[N_TIPOS_CARRO] = {"sedan", "hatch", "picape", "taxi", "esportivo", "suv", "furgao", "viatura", "ambulancia", "onibus", "caminhao", "moto", "trator", "versonao"};
struct Juntas { Vector3 dobra, volante, quadril; } juntas[N_TIPOS_CARRO]{};
Shader sh{};
int locPecas = -1, locDobra = -1, locVolante = -1, locLuzes = -1, locDano = -1, locMeia = -1;
constexpr float PORTA_ABERTA = 1.10f, VOLTA_VOLANTE = 1.31f; // rad: porta toda aberta; volante no batente (igual ao clipe "dirigir")

void pecas(CarType t, const Material &mat, const ModelosCarro::Pose &p) {
  if (mat.shader.id != sh.id) return; // passada da sombra
  const float a[4] = {p.portaE * PORTA_ABERTA, p.portaD * PORTA_ABERTA, p.volante * VOLTA_VOLANTE, 0};
  const float l[4] = {p.freio ? 1.f : 0.f, p.setaE ? 1.f : 0.f, p.setaD ? 1.f : 0.f, 0};
  SetShaderValue(sh, locPecas, a, SHADER_UNIFORM_VEC4); SetShaderValue(sh, locLuzes, l, SHADER_UNIFORM_VEC4);
  SetShaderValue(sh, locDobra, &juntas[int(t)].dobra, SHADER_UNIFORM_VEC3); SetShaderValue(sh, locVolante, &juntas[int(t)].volante, SHADER_UNIFORM_VEC3);
}
/** Versão de meia distância: outra lista de índices sobre os vértices de perto, que já estão na placa (só o índice é novo). */
int carregarMeio(const char *arq) {
  int tam = 0, n = 0; unsigned char *d = LoadFileData(arq, &tam); if (!d) return 0;
  unsigned quantos = 0; std::size_t le = 8;
  if (tam > 8 && !std::memcmp(d, "ATJL", 4)) std::memcpy(&quantos, d + 4, 4);
  for (unsigned q = 0; q < quantos && le + 28 <= std::size_t(tam); ++q) {
    char nome[17] = {}; unsigned c[3]; std::memcpy(nome, d + le, 16); std::memcpy(c, d + le + 16, 12); le += 28; // vértices, índices, bytes
    if (le + c[2] > std::size_t(tam)) break;
    for (int t = 0; t < N_TIPOS_CARRO; ++t) if (!std::strcmp(nome, ARQUIVO[t])) {
      const Mesh &p = corpo[t][0]; Mesh &m = corpo[t][2];
      if (!p.vboId || unsigned(p.vertexCount) != c[0]) { TraceLog(LOG_WARNING, "RJ: carros: meio.bin não é deste %s (refaça com compactar --meio)", nome); break; }
      unsigned short *ix = static_cast<unsigned short *>(MemAlloc(c[1] * 2));
      if (meshopt_decodeIndexBuffer(ix, c[1], 2, d + le, c[2])) { MemFree(ix); break; }
      m = Mesh{}; m.vertexCount = p.vertexCount; m.triangleCount = int(c[1] / 3); m.indices = ix; // DrawMesh só olha se é nulo
      m.vboId = static_cast<unsigned int *>(MemAlloc(9 * sizeof(unsigned int))); m.vaoId = rlLoadVertexArray(); rlEnableVertexArray(m.vaoId);
      constexpr struct { int buf, comp, tipo; bool norm; } A[] = {{0, 3, RL_FLOAT, false}, {1, 2, RL_FLOAT, false}, {2, 3, RL_FLOAT, false}, {3, 4, RL_UNSIGNED_BYTE, true}, {5, 2, RL_FLOAT, false}}; // posição, uv, normal, cor, material
      for (const auto &a : A) if (p.vboId[a.buf]) { rlEnableVertexBuffer(p.vboId[a.buf]); rlSetVertexAttribute(unsigned(a.buf), a.comp, a.tipo, a.norm, 0, 0); rlEnableVertexAttribute(unsigned(a.buf)); }
      m.vboId[6] = rlLoadVertexBufferElement(ix, int(c[1] * 2), false);
      rlDisableVertexArray(); rlDisableVertexBuffer(); rlDisableVertexBufferElement(); ++n; break;
    }
    le += (c[2] + 3u) & ~3u;
  }
  UnloadFileData(d); return n;
}
bool amassado(const ModelosCarro::Pose &p) { return p.dano[0] + p.dano[1] + p.dano[2] + p.dano[3] > 0.f; }
/** Desenha com a lataria amassada (o uniform volta a zero: o shader é o mesmo do mundo inteiro). */
void desenharPeca(const Mesh &c, CarType t, const Material &mat, const Matrix &m, const ModelosCarro::Pose &p) {
  const bool d = mat.shader.id == sh.id && amassado(p);
  if (d) { const float meia[2] = {SPECS[int(t)].halfW, SPECS[int(t)].halfL}; SetShaderValue(sh, locMeia, meia, SHADER_UNIFORM_VEC2); SetShaderValue(sh, locDano, p.dano, SHADER_UNIFORM_VEC4); }
  DrawMesh(c, mat, m);
  if (d) { constexpr float zero[4] = {}; SetShaderValue(sh, locDano, zero, SHADER_UNIFORM_VEC4); }
}
}

const CarSpec &carSpec(CarType t) { return SPECS[int(t)]; }

void ModelosCarro::religar() {
  locPecas = GetShaderLocation(sh, "uPecas"); locDobra = GetShaderLocation(sh, "uDobra"); locVolante = GetShaderLocation(sh, "uVolante"); locLuzes = GetShaderLocation(sh, "uLuzes"); locDano = GetShaderLocation(sh, "uDano"); locMeia = GetShaderLocation(sh, "uMeia");
}

bool ModelosCarro::carregar(const char *pasta, const Shader &mundo) {
  sh = mundo;
  religar();
  int prontos = 0;
  for (int t = 0; t < N_TIPOS_CARRO; ++t) {
    char arq[512];
    std::snprintf(arq, sizeof arq, "%s/%s.glb", pasta, ARQUIVO[t]);
    Model m = LoadModel(arq);
    if (m.meshCount == 5) { // ordem gravada por tools/blender/carros.py
      corpo[t][0] = m.meshes[0]; vidros[t] = m.meshes[1]; corpo[t][1] = m.meshes[2]; roda[t][0] = m.meshes[3]; roda[t][1] = m.meshes[4];
      if (Memoria::economia()) { Mesh *const todas[] = {&corpo[t][0], &corpo[t][1], &vidros[t], &roda[t][0], &roda[t][1]}; for (Mesh *k : todas) Memoria::soltarCopia(*k); }
      for (int k = 0; k < 5; ++k) m.meshes[k] = Mesh{}; // as malhas agora são daqui: UnloadModel não pode soltá-las
      ++prontos;
    } else TraceLog(LOG_ERROR, "RJ: carros: %s não abriu (esperava 5 malhas, vieram %d)", arq, m.meshCount);
    UnloadModel(m);
  }
  char arq[512]; std::snprintf(arq, sizeof arq, "%s/carros.txt", pasta); // juntas de cada modelo (mesma origem do .glb)
  if (std::FILE *f = std::fopen(arq, "r")) {
    char linha[256], nome[32]; Juntas j;
    while (std::fgets(linha, sizeof linha, f))
      if (std::sscanf(linha, "%31s %f %f %f %f %f %f %f %f %f", nome, &j.dobra.x, &j.dobra.y, &j.dobra.z, &j.volante.x, &j.volante.y, &j.volante.z, &j.quadril.x, &j.quadril.y, &j.quadril.z) == 10)
        for (int t = 0; t < N_TIPOS_CARRO; ++t) if (std::strcmp(nome, ARQUIVO[t]) == 0) juntas[t] = j;
    std::fclose(f);
  } else TraceLog(LOG_ERROR, "RJ: carros: sem %s", arq);
  std::snprintf(arq, sizeof arq, "%s/meio.bin", pasta); const int meios = carregarMeio(arq);
  TraceLog(LOG_INFO, "RJ: carros: %d de %d modelos (%d de meia distância), sedã com %d, %d e %d triângulos", prontos, N_TIPOS_CARRO, meios, corpo[0][0].triangleCount, corpo[0][2].triangleCount, corpo[0][1].triangleCount);
  return prontos == N_TIPOS_CARRO;
}

Vector3 ModelosCarro::banco(CarType t) { return juntas[int(t)].quadril; }

void ModelosCarro::descarregar() {
  for (Mesh &v : vidros) { if (v.vboId) UnloadMesh(v); v = Mesh{}; }
  for (int t = 0; t < N_TIPOS_CARRO; ++t) if (corpo[t][2].vboId) { UnloadMesh(corpo[t][2]); corpo[t][2] = Mesh{}; } // só o índice é dele: os vértices são de corpo[t][0]
  for (int t = 0; t < N_TIPOS_CARRO; ++t)
    for (int k = 0; k < 2; ++k) {
      if (corpo[t][k].vboId) UnloadMesh(corpo[t][k]);
      if (roda[t][k].vboId) UnloadMesh(roda[t][k]);
      corpo[t][k] = roda[t][k] = Mesh{};
    }
}

void ModelosCarro::desenharCorpo(CarType t, Color cor, const Material &mat, const Matrix &m, int detalhe, const Pose &pose) {
  const Mesh &c = corpo[int(t)][detalhe].vboId ? corpo[int(t)][detalhe] : corpo[int(t)][LONGE];
  if (!c.vboId) return;
  pecas(t, mat, pose);
  Color &d = mat.maps[MATERIAL_MAP_DIFFUSE].color; // o shader só aplica esta cor nas peças pintadas
  const Color antes = d;
  d = cor;
  desenharPeca(c, t, mat, m, pose);
  d = antes;
}

void ModelosCarro::comecarVidros() { rlDrawRenderBatchActive(); rlDisableDepthMask(); }
void ModelosCarro::fimVidros() { rlDrawRenderBatchActive(); rlEnableDepthMask(); }
void ModelosCarro::desenharVidros(CarType t, const Material &mat, const Matrix &m, const Pose &pose) {
  const Mesh &v = vidros[int(t)];
  if (!v.vboId || v.triangleCount < 2) return; // moto não tem vidro
  pecas(t, mat, pose);
  desenharPeca(v, t, mat, m, pose);
}

void ModelosCarro::desenharRoda(CarType t, const Material &mat, const Matrix &m, bool longe) {
  const Mesh &r = roda[int(t)][longe];
  if (r.vboId) DrawMesh(r, mat, m);
}

void ModelosCarro::desenharParado(CarType t, Color cor, const Material &mat, float x, float y, float z, float yaw, bool longe) {
  const CarSpec &s = carSpec(t); const Matrix M = MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(x, y + s.wheelR - s.bottom - 0.08f, z)), g = MatrixRotateZ(PI * 0.5f); desenharCorpo(t, cor, mat, M, longe);
  for (int k = 0; k < 4; ++k) desenharRoda(t, mat, MatrixMultiply(MatrixMultiply(g, MatrixTranslate((k & 1 ? -1.f : 1.f) * s.wheelX, s.bottom + 0.08f, k < 2 ? s.wheelZ : s.rodaTras != 0 ? s.rodaTras : -s.wheelZ)), M), longe);
}
