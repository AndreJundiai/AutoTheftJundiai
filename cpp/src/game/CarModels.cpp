#include "game/CarModels.hpp"
#include "render/MeshData.hpp"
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
                         {"ônibus",    1.25f, 5.60f, -0.13f, 0.80f, 2.55f, -5.50f, -5.45f, 5.20f, 5.50f, 0.95f, 0.50f, 1.06f, 3.15f, 11000, 4300, -2.75f},
                         {"caminhão",  1.10f, 3.45f, -0.21f, 0.80f, 2.55f, -3.30f, -3.30f, 3.00f, 3.40f, 0.95f, 0.42f, 0.88f, 2.35f, 7000, 3900, -1.75f, 1.f, 26.f},
                         {"moto",      0.38f, 1.00f, -0.33f, 0.30f, 0.60f, -0.90f, -0.80f, 0.30f, 0.50f, 0.50f, 0.30f, 0.00f, 0.65f, 215, 75},
                         {"trator",    0.95f, 1.75f, -0.21f, 0.60f, 2.06f, -1.30f, -1.30f, 0.25f, 0.30f, 0.65f, 0.42f, 0.72f, 1.10f, 2600, 900, -0.85f, 1.7f, 10.5f},
                         {"Versonão",  0.89f, 2.36f, -0.30f, 0.32f, 0.93f, -1.32f, -0.80f, 0.48f, 1.12f, 0.82f, 0.32f, 0.79f, 1.42f, 1150, 380},
                         {"bicicleta", 0.30f, 0.88f, -0.24f, 0.30f, 0.60f, -0.80f, -0.70f, 0.30f, 0.45f, 0.50f, 0.34f, 0.00f, 0.53f, 90, 14, 0, 1.f, 9.f}};
static_assert(sizeof(SPECS) / sizeof(SPECS[0]) == N_TIPOS_CARRO, "um CarSpec por CarType");
Mesh corpo[N_TIPOS_CARRO][3]{}, vidros[N_TIPOS_CARRO]{}, roda[N_TIPOS_CARRO][2]{}; // [tipo][ModelosCarro::Detalhe]
Mesh rodasFundo[N_TIPOS_CARRO]{};
constexpr const char *ARQUIVO[N_TIPOS_CARRO] = {"sedan", "hatch", "picape", "taxi", "esportivo", "suv", "furgao", "viatura", "ambulancia", "onibus", "caminhao", "moto", "trator", "versonao", "bicicleta"};
Mesh pedivela{};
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
  for (int t = 0; t < N_TIPOS_CARRO; ++t) { // rodas do fundo: prisma de 10 lados, borracha e calota dos dois lados
    const CarSpec &s = carSpec(CarType(t)); const float zt = s.rodaTras != 0 ? s.rodaTras : -s.wheelZ; const bool duas = s.wheelX < 0.1f; MeshData p; p.param = -1;
    constexpr int L = 10; const Color borracha{20, 20, 22, 255}, calota{150, 153, 158, 255};
    for (int k = 0; k < 4; k += duas ? 2 : 1) {
      const float e = k < 2 ? 1.f : s.escalaTras, R = s.wheelR * e, m = duas ? 0.05f : 0.10f * e; const Vector3 c{(k & 1 ? -1.f : 1.f) * s.wheelX, s.bottom + 0.08f + (e - 1.f) * s.wheelR, k < 2 ? s.wheelZ : zt};
      const auto pt = [&](int q, float r, float dx) { const float a = 2 * PI * (float(q) + 0.5f) / float(L); return Vector3{c.x + dx, c.y + r * std::cos(a), c.z + r * std::sin(a)}; };
      for (int q = 0; q < L; ++q) {
        p.quadOut(pt(q, R, -m), pt(q + 1, R, -m), pt(q + 1, R, m), pt(q, R, m), borracha, c, false);
        for (const float l : {-1.f, 1.f}) if (duas || l * c.x > 0) { // no carro, a face de dentro não se vê
          p.quadOut(pt(q, R, l * m), pt(q + 1, R, l * m), pt(q + 1, R * 0.6f, l * m), pt(q, R * 0.6f, l * m), borracha, c, false);
          p.quadOut(pt(q, R * 0.6f, l * m), pt(q + 1, R * 0.6f, l * m), {c.x + l * m, c.y, c.z}, {c.x + l * m, c.y, c.z}, calota, c, false);
        }
      }
    }
    rodasFundo[t] = p.upload();
  }
  { // pedivela: coroa, dois braços opostos e os pedais (o da direita, x < 0, começa para cima)
    MeshData p; const auto caixa = [&](Vector3 c, Vector3 h, Color cor) {
      const Vector3 q[8] = {{c.x - h.x, c.y - h.y, c.z - h.z}, {c.x + h.x, c.y - h.y, c.z - h.z}, {c.x + h.x, c.y + h.y, c.z - h.z}, {c.x - h.x, c.y + h.y, c.z - h.z}, {c.x - h.x, c.y - h.y, c.z + h.z}, {c.x + h.x, c.y - h.y, c.z + h.z}, {c.x + h.x, c.y + h.y, c.z + h.z}, {c.x - h.x, c.y + h.y, c.z + h.z}};
      constexpr int F[6][4] = {{4, 5, 6, 7}, {1, 0, 3, 2}, {5, 1, 2, 6}, {0, 4, 7, 3}, {7, 6, 2, 3}, {0, 1, 5, 4}}; for (const auto &f : F) p.quadOut(q[f[0]], q[f[1]], q[f[2]], q[f[3]], cor, c); };
    constexpr float R = BRACO_PEDAL; const Color aco{176, 180, 186, 255}, preto{34, 34, 38, 255}; p.param = -1; caixa({}, {0.075f, 0.014f, 0.014f}, aco);
    for (const float s : {1.f, -1.f}) { caixa({-0.072f * s, 0.5f * R * s, 0}, {0.008f, 0.5f * R, 0.012f}, aco); caixa({-0.125f * s, R * s, 0}, {0.045f, 0.013f, 0.026f}, preto); }
    constexpr int L = 14; for (int k = 0; k < L; ++k) { const float a = 2 * PI * float(k) / L, b = 2 * PI * float(k + 1) / L; const Vector3 u{-0.052f, 0.085f * std::cos(a), 0.085f * std::sin(a)}, w{-0.052f, 0.085f * std::cos(b), 0.085f * std::sin(b)}, o{-0.052f, 0, 0}; p.tri(o, u, w, aco); p.tri(o, w, u, aco); }
    pedivela = p.upload();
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
  if (pedivela.vboId) UnloadMesh(pedivela); pedivela = Mesh{};
  for (Mesh &v : rodasFundo) { if (v.vboId) UnloadMesh(v); v = Mesh{}; }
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

void ModelosCarro::desenharRodas(CarType t, const Material &mat, const Matrix &M, float rodou, float volante, bool longe) {
  const CarSpec &s = carSpec(t); const Matrix giro = MatrixMultiply(MatrixRotateZ(PI * 0.5f), MatrixRotateX(rodou)), frente = MatrixMultiply(giro, MatrixRotateY(volante));
  const float zt = s.rodaTras != 0 ? s.rodaTras : -s.wheelZ;
  for (int k = 0; k < 4; ++k) {
    if (s.wheelX < 0.1f && (k & 1)) continue; // moto: uma roda por eixo
    const float e = k < 2 ? 1.f : s.escalaTras; Matrix r = k < 2 ? frente : giro; if (e != 1.f) r = MatrixMultiply(MatrixScale(e, e, e), r);
    desenharRoda(t, mat, MatrixMultiply(MatrixMultiply(r, MatrixTranslate((k & 1 ? -1.f : 1.f) * s.wheelX, s.bottom + 0.08f + (e - 1.f) * s.wheelR, k < 2 ? s.wheelZ : zt)), M), longe);
  }
}
void ModelosCarro::desenharRodasFundo(CarType t, const Material &mat, const Matrix &m) { if (rodasFundo[int(t)].vboId) DrawMesh(rodasFundo[int(t)], mat, m); }
void ModelosCarro::desenharPedivela(const Material &mat, const Matrix &m, float giro) { if (pedivela.vboId) DrawMesh(pedivela, mat, MatrixMultiply(MatrixMultiply(MatrixRotateX(giro), MatrixTranslate(PEDAL.x, PEDAL.y, PEDAL.z)), m)); }

void ModelosCarro::desenharParado(CarType t, Color cor, const Material &mat, float x, float y, float z, float yaw, bool longe) {
  const CarSpec &s = carSpec(t); const Matrix M = MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(x, y + s.wheelR - s.bottom - 0.08f, z)), g = MatrixRotateZ(PI * 0.5f); desenharCorpo(t, cor, mat, M, longe);
  if (pedalada(t)) desenharPedivela(mat, M, 0.6f);
  for (int k = 0; k < 4; k += s.wheelX < 0.1f ? 2 : 1) desenharRoda(t, mat, MatrixMultiply(MatrixMultiply(k < 2 || s.escalaTras == 1.f ? g : MatrixMultiply(MatrixScale(s.escalaTras, s.escalaTras, s.escalaTras), g), MatrixTranslate((k & 1 ? -1.f : 1.f) * s.wheelX, s.bottom + 0.08f + (k < 2 ? 0.f : (s.escalaTras - 1.f) * s.wheelR), k < 2 ? s.wheelZ : s.rodaTras != 0 ? s.rodaTras : -s.wheelZ)), M), longe);
}
