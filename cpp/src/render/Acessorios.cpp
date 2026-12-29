#include "render/Acessorios.hpp"
#include "map/Mobiliario.hpp"
#include "map/Terrain.hpp"
#include "raymath.h"
#include "render/Multidao.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
constexpr const char *NOMES[Acessorios::N_OBJETOS] = {"", "vassoura", "bengala", "sacola", "maleta", "mochila", "mochila_entrega", "bolsa", "capacete_obra", "violao", "carrinho", "cachorro", "cachorro_pata", "cachorro_rabo", "bone", "oculos", ""};
constexpr Color PELO[5] = {{206, 140, 74, 255}, {206, 140, 74, 255}, {74, 60, 52, 255}, {232, 224, 210, 255}, {150, 118, 88, 255}}; // o caramelo é o mais comum
enum Osso { PEITO = 2, CABECA = 4, MAO_E = 8, MAO_D = 12 };
/** Peça em pé em `p`, virada para `yaw`, com o eixo y inclinado para `y` (unitário). */
Matrix emPeEm(Vector3 p, float yaw, Vector3 eixo = {0, 1, 0}) {
  const Matrix g = MatrixMultiply(MatrixRotateY(yaw), QuaternionToMatrix(QuaternionFromVector3ToVector3({0, 1, 0}, eixo)));
  return MatrixMultiply(g, MatrixTranslate(p.x, p.y, p.z));
}
}

Acessorios::Objeto Acessorios::porNome(const char *nome) {
  for (int i = 1; i <= CACHORRO; ++i) if (!std::strcmp(NOMES[i], nome)) return Objeto(i);
  return NENHUM;
}

int Acessorios::pega(int o) {
  switch (o) {
  case VASSOURA: return Multidao::DUAS_MAOS;
  case BENGALA: return Multidao::APOIO;
  case SACOLA: return Multidao::PESOS;
  case MALETA: return Multidao::PESO;
  case VIOLAO: return Multidao::TOCAR;
  case CARRINHO: return Multidao::EMPURRA;
  case CACHORRO: return Multidao::GUIA;
  default: return Multidao::NADA;
  }
}

bool Acessorios::carregar(const std::string &pasta, const Fog::State &fog) {
  int n = 0;
  for (int i = 1; i < COROA; ++i) for (int k = 0; k < 2; ++k) {
    MeshData m;
    if (!Mobiliario::lerPeca(pasta + "/" + NOMES[i] + ".glb", k, m)) continue;
    malha[i][k] = m.upload(); ++n;
  }
  MeshData g; // guia: um metro de fita ao longo de z
  { constexpr float r = 0.006f; const Vector3 h[4] = {{-r, -r, 0}, {r, -r, 0}, {r, r, 0}, {-r, r, 0}};
    for (int q = 0; q < 4; ++q) { const Vector3 a = h[q], b = h[(q + 1) % 4]; g.quadOut(a, b, {b.x, b.y, 1}, {a.x, a.y, 1}, Color{170, 36, 34, 255}, {0, 0, 0.5f}); } }
  guia = g.upload();
  { MeshData c; constexpr int N = 16; const auto p = [](int i, float y, float r) { const float a = float(i) * 2.f * PI / float(N); return Vector3{std::sin(a) * 0.106f * r, y, 0.008f + std::cos(a) * 0.121f * r}; }; // coroa de papel: tira com oito pontas, dos dois lados
    const Color ouro{246, 200, 62, 255}, roxo{104, 52, 140, 255};
    for (int i = 0; i < N; ++i) { const float y0 = i % 2 ? 0.262f : 0.205f, y1 = i % 2 ? 0.205f : 0.262f; const Vector3 fora = Vector3Scale(p(i, 0.2f, 1), 9.f), centro{0, 0.2f, 0.008f};
      for (const bool d : {false, true}) { c.quadOut(p(i, 0.150f, 1), p(i + 1, 0.150f, 1), p(i + 1, 0.172f, 1), p(i, 0.172f, 1), roxo, d ? fora : centro); c.quadOut(p(i, 0.172f, 1), p(i + 1, 0.172f, 1), p(i + 1, y1, 1.05f), p(i, y0, 1.05f), ouro, d ? fora : centro); } }
    for (int k = 0; k < 2; ++k) malha[COROA][k] = c.upload(); }
  mat = LoadMaterialDefault(); mat.shader = fog.sh;
  ok = n == (COROA - 1) * 2;
  TraceLog(ok ? LOG_INFO : LOG_WARNING, "ATJ: objetos das pessoas: %d de %d malhas", n, (COROA - 1) * 2);
  return ok;
}

void Acessorios::unload() {
  if (guia.vertexCount == 0) return;
  for (auto &p : malha) for (Mesh &m : p) if (m.vertexCount) { UnloadMesh(m); m = {}; }
  UnloadMesh(guia); guia = {}; ok = false;
  mat.shader = Shader{rlGetShaderIdDefault(), rlGetShaderLocsDefault()}; UnloadMaterial(mat); // o shader é o do mundo
}

void Acessorios::vestir(const Multidao &md, int o, int id, float x, float y, float z, float yaw, bool emPe, bool noChao) {
  if (!ok || o <= NENHUM || id < 0 || id >= MAX) return;
  const float dx = x - cam.x, dy = y + 1.f - cam.y, dz = z - cam.z, d2 = dx * dx + dy * dy + dz * dz;
  const auto k = std::size_t(id);
  if (o == CACHORRO) { cachorro(md, id, x, y, z, yaw, emPe, d2); return; }
  if (o == CARRINHO) { // vai com a pessoa; se ela corre ou cai, fica onde estava
    if (emPe && (!tem[k] || std::hypot(bx[k] - x, bz[k] - z) < 1.2f || std::hypot(bx[k] - x, bz[k] - z) > 25.f)) { tem[k] = true; bx[k] = x + std::sin(yaw) * 0.42f; bz[k] = z + std::cos(yaw) * 0.42f; by[k] = y; byaw[k] = yaw; }
    if (tem[k] && d2 < LONGE * LONGE) por(CARRINHO, emPeEm({bx[k], by[k], bz[k]}, byaw[k]), d2);
    return;
  }
  if (d2 > LONGE * LONGE) return;
  switch (o) {
  case MOCHILA: case MOCHILA_ENTREGA: case BOLSA: case VIOLAO: por(o, md.naJunta(PEITO), d2); return;
  case CAPACETE_OBRA: por(o, md.naJunta(CABECA), d2); return;
  default: break;
  }
  if (noChao) return;
  const Vector3 d = md.mao(true), e = md.mao(false);
  if (o == VASSOURA) { // o cabo passa pelas duas mãos; correndo, vai na mão direita
    Vector3 eixo = Vector3Normalize(Vector3Subtract(e, d)); if (!emPe || eixo.y < 0.2f) eixo = Vector3Normalize({eixo.x * 0.3f, 1.f, eixo.z * 0.3f});
    // o cabo do modelo já pende para a frente: (0, 1,28, −0,33) normalizado
    const Matrix g = MatrixMultiply(MatrixRotateY(yaw), QuaternionToMatrix(QuaternionFromVector3ToVector3(Vector3RotateByAxisAngle({0, 0.968f, -0.249f}, {0, 1, 0}, yaw), eixo)));
    const float falta = emPe ? std::clamp((d.y - y - 0.02f) / (1.025f * std::max(0.5f, eixo.y)), 0.8f, 1.2f) : 1.f; // até o chão
    por(o, MatrixMultiply(MatrixMultiply(MatrixScale(1, falta, falta), g), MatrixTranslate(d.x, d.y, d.z)), d2);
  } else if (o == BENGALA) por(o, MatrixMultiply(MatrixScale(1, std::clamp((d.y - y) / 0.87f, 0.8f, 1.25f), 1), emPeEm(d, yaw)), d2);
  else { por(o, emPeEm(d, yaw), d2); if (o == SACOLA) por(o, emPeEm(e, yaw), d2); }
}

Matrix Acessorios::corpoCachorro(Vector3 p, float yaw, float fase, float vel, float d2, int cor, bool alegre) {
  const Color pelo = PELO[cor % 5];
  const float corre = std::clamp(vel / 1.2f, 0.f, 1.f), quique = std::fabs(std::sin(fase)) * 0.018f * corre;
  const Matrix corpo = MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(p.x, p.y + quique, p.z));
  por(CACHORRO, corpo, d2, pelo);
  const bool detalhe = d2 <= PATAS_ATE * PATAS_ATE; // de longe as patas ficam paradas
  for (int q = 0; q < 4; ++q) { // trote: as patas da diagonal vão juntas
    const Matrix pata = MatrixTranslate(q & 1 ? 0.058f : -0.058f, 0.365f, q & 2 ? 0.17f : -0.20f);
    por(PATA, MatrixMultiply(detalhe ? MatrixMultiply(MatrixRotateX(std::sin(fase + ((q == 0 || q == 3) ? 0.f : PI)) * 0.55f * corre), pata) : pata, corpo), d2, pelo);
  }
  if (detalhe) por(RABO, MatrixMultiply(MatrixMultiply(MatrixRotateZ(std::sin(relogio * (alegre ? 22.f : vel > 0.35f ? 9.f : 13.f) + float(cor)) * (alegre ? 0.7f : 0.45f)), MatrixTranslate(0, 0.46f, -0.29f)), corpo), d2, pelo);
  return corpo;
}

void Acessorios::cachorro(const Multidao &md, int id, float x, float y, float z, float yaw, bool emPe, float d2) {
  const auto k = std::size_t(id);
  const float fx = std::sin(yaw), fz = std::cos(yaw), ax = x - fz * 0.50f + fx * 0.55f, az = z + fx * 0.50f + fz * 0.55f; // à direita e um pouco à frente
  float vx = ax - bx[k], vz = az - bz[k], d = std::sqrt(vx * vx + vz * vz);
  if (!tem[k] || d > 9.f) { tem[k] = true; bx[k] = ax; bz[k] = az; byaw[k] = yaw; bvel[k] = 0; d = 0; }
  const float quer = d < 0.22f ? 0.f : std::min(d * 2.6f, 6.f);
  bvel[k] += (quer - bvel[k]) * std::min(1.f, dtQuadro * 7.f);
  const float anda = std::min(d, bvel[k] * dtQuadro);
  if (d > 1e-3f) { bx[k] += vx / d * anda; bz[k] += vz / d * anda; }
  const float rumo = bvel[k] > 0.35f && d > 0.05f ? std::atan2(vx, vz) : yaw;
  byaw[k] += std::remainder(rumo - byaw[k], 2 * PI) * std::min(1.f, dtQuadro * (bvel[k] > 0.35f ? 7.f : 2.f));
  bfase[k] += anda / 0.62f * 2 * PI;
  by[k] = y + (terreno ? terreno->height(bx[k], bz[k]) - terreno->height(x, z) : 0.f);
  maiorGuia = std::max(maiorGuia, std::hypot(bx[k] - x, bz[k] - z));
  if (d2 > LONGE * LONGE) return;
  const Matrix corpo = corpoCachorro({bx[k], by[k], bz[k]}, byaw[k], bfase[k], bvel[k], d2, id * 7 + 1);
  if (d2 > PATAS_ATE * PATAS_ATE) return; // de longe a guia não se vê
  if (!emPe) return; // soltou a guia
  const Vector3 m = md.mao(true), c = Vector3Transform({0, 0.52f, 0.25f}, corpo), v = Vector3Subtract(c, m); const float l = Vector3Length(v);
  if (l < 0.05f || l > 3.f) return;
  por(NENHUM, MatrixMultiply(MatrixMultiply(MatrixScale(1, 1, l), QuaternionToMatrix(QuaternionFromVector3ToVector3({0, 0, 1}, Vector3Scale(v, 1.f / l)))), MatrixTranslate(m.x, m.y, m.z)), d2);
}

void Acessorios::naCabeca(const Multidao &md, Objeto o, Color cor) {
  if (!ok) return;
  mat.maps[MATERIAL_MAP_DIFFUSE].color = cor; DrawMesh(malha[o][0], mat, md.naJunta(CABECA));
}

void Acessorios::desenhar() {
  vestidos = nFila;
  for (int i = 0; i < nFila; ++i) {
    const Item &q = fila[std::size_t(i)];
    mat.maps[MATERIAL_MAP_DIFFUSE].color = q.cor;
    DrawMesh(q.obj == NENHUM ? guia : malha[q.obj][q.perto ? 0 : 1], mat, q.m);
  }
  nFila = 0;
}
