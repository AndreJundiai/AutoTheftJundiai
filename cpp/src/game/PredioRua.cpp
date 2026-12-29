#include "game/PredioRua.hpp"
#include "game/PlacesIndex.hpp"
#include "raymath.h"
#include "rlgl.h"
#include "world/Obra.hpp"
#include <algorithm>
#include <cmath>

void PredioRua::criar(const Shader &mundo) {
  mat = LoadMaterialDefault(); mat.shader = mundo; std::vector<float> cv; std::vector<std::uint32_t> ci; const Moldura f{0, 0, 1, 0, 0, 1};
  const bool cadeia = vaga == PRISAO; // paredes de cimento, janelas com grade e porta de ferro
  const Color claro = cadeia ? Color{176, 176, 170, 255} : Color{236, 242, 241, 255}, verde = cadeia ? Color{62, 78, 100, 255} : Color{47, 143, 134, 255}, vidro = cadeia ? Color{84, 96, 106, 255} : Color{120, 176, 190, 255}, metal{150, 160, 164, 255}, piso{176, 180, 180, 255}, folhagem{74, 130, 70, 255};
  { // frente para +z; o vão da porta (2,0 × 2,15 m) é vazado: por ele se vê a recepção (render/Passagem)
    MeshData q; q.mat = Mat::LISO; q.param = -1; Obra o{q, cv, ci, f, 0};
    for (const float s : {-1.f, 1.f}) { o.caixa(s * 2.5f, 0.10f, 1.5f, 0.12f, -0.4f, 4.7f, claro); o.caixa(s * 2.65f, 0.23f, 0.95f, 0.03f, 0.7f, 2.2f, vidro); for (const float u : {-0.95f, 0.f, 0.95f}) o.caixa(s * 2.65f + u, 0.25f, 0.03f, 0.04f, 0.7f, 2.2f, metal); o.caixa(s * 1.04f, 0.24f, 0.04f, 0.05f, 0, 2.35f, metal); o.caixa(s * 3.7f, 1.35f, 0.07f, 0.07f, -0.4f, 2.62f, metal); o.caixa(s * 3.0f, 0.62f, 0.7f, 0.22f, -0.3f, 0.42f, claro); for (int k = 0; k < 4; ++k) o.caixa(s * 3.0f - 0.5f + 0.33f * float(k), 0.62f, 0.16f, 0.17f, 0.42f, 0.68f + 0.06f * float(k % 2), folhagem); }
    o.caixa(0, 0.10f, 1.0f, 0.12f, 2.15f, 4.7f, claro); o.caixa(0, 0.10f, 1.0f, 0.12f, -0.4f, 0.05f, claro); o.caixa(0, 0.6f, 1.9f, 0.5f, -0.3f, 0.05f, piso);
    o.caixa(0, 0.8f, 4.0f, 0.75f, 2.62f, 2.78f, verde); o.caixa(0, 0.22f, 4.0f, 0.05f, 3.0f, 3.95f, verde); o.caixa(0, 0.24f, 1.0f, 0.05f, 2.15f, 2.35f, metal);
    if (cadeia) { for (const float s : {-1.f, 1.f}) for (int k = 0; k < 13; ++k) o.caixa(s * 2.65f - 0.9f + 0.15f * float(k), 0.29f, 0.014f, 0.014f, 0.7f, 2.2f, Color{40, 44, 50, 255}); } // grade nas janelas
    else { o.caixa(0, 0.24f, 0.13f, 0.05f, 4.06f, 4.62f, verde); o.caixa(0, 0.24f, 0.28f, 0.05f, 4.21f, 4.47f, verde); } // cruz verde
    q.param = -2; for (const float s : {-2.6f, 0.f, 2.6f}) o.caixa(s, 0.8f, 0.45f, 0.12f, 2.57f, 2.62f, Color{255, 252, 240, 255}); q.indexar(); fachada = q.upload(); }
  MeshData w; w.mat = Mat::LISO; w.param = -1; Obra b{w, cv, ci, f, 0}; b.caixa(0, 0.34f, 0.49f, 0.02f, 0.05f, 2.2f, vidro); b.caixa(0, 0.345f, 0.49f, 0.022f, 1.0f, 1.12f, verde); for (const float s : {-0.47f, 0.47f}) b.caixa(s, 0.34f, 0.03f, 0.03f, 0.05f, 2.2f, claro); w.indexar(); folha = w.upload();
}
void PredioRua::descarregar() { if (fachada.vertexCount) UnloadMesh(fachada); fachada = Mesh{}; if (folha.vertexCount) UnloadMesh(folha); folha = Mesh{}; }

bool PredioRua::procurar(float x, float z, int vezes, const Streamer &mapa, const RoadGraph &g, const Physics &phys, const Portas &portas) {
  if (l.ok && std::hypot(ax - x, az - z) < 60.f) return true;
  if (l.ok || std::hypot(ax - x, az - z) >= 60.f) { l = {}; ax = x; az = z; tentativas = 0; }
  for (int k = 0; k < vezes && !l.ok; ++k) {
    Parede::Lugar q = Parede::insistir(ax, az, tentativas, 3.8f, mapa, g, phys);
    if (q.ok && tentativas < 90) for (int i = 0; i < Portas::N; ++i) if (const Portas::Porta &o = portas.p[std::size_t(i)]; i != vaga && o.ok && std::hypot(o.x - q.x, o.z - q.z) < 9.f) q.ok = false; // longe das outras portas
    if (q.ok) { l = q; TraceLog(LOG_INFO, "RJ: %s: porta na parede, a %.0f m do lugar do mapa", vaga == HOSPITAL ? "hospital" : "penitenciária", double(std::hypot(l.x - ax, l.z - az))); }
  }
  return l.ok;
}

void PredioRua::achar(float px, float pz, int tipoMapa, const PlacesIndex &idx, const Streamer &mapa, const RoadGraph &g, const Physics &phys, Portas &portas, bool emUso) {
  if (!emUso && !(l.ok && std::hypot(l.x - px, l.z - pz) < LONGE)) if (float hx = px, hz = pz; idx.publico(tipoMapa, hx, hz) && std::hypot(hx - px, hz - pz) < 160.f && mapa.ready(hx, hz)) procurar(vaga == PRISAO ? hx + AFASTA : hx, hz, 4, mapa, g, phys, portas);
  Portas::Porta &p = portas.p[vaga]; p.ok = false;
  if (l.ok && std::hypot(l.x - px, l.z - pz) < 2.f * LONGE) p = {tipo(), l.x + std::sin(l.yaw) * 0.9f, l.y, l.z + std::cos(l.yaw) * 0.9f, l.yaw, "", vaga, true, true};
}

void PredioRua::desenharRua(const Camera3D &cam, const Font &fonte) const {
  if (!l.ok || Vector3Distance(cam.position, {l.x, l.y, l.z}) > 180.f) return;
  const Matrix M = MatrixMultiply(MatrixRotateY(l.yaw), MatrixTranslate(l.x, l.y, l.z)); DrawMesh(fachada, mat, M); for (const float q : {-1.f, 1.f}) DrawMesh(folha, mat, MatrixMultiply(MatrixTranslate(q * (0.5f + 0.96f * aberta), 0, 0), M));
  const float s = std::sin(l.yaw), c = std::cos(l.yaw); if ((cam.position.x - l.x) * s + (cam.position.z - l.z) * c <= 0) return;
  const auto placa = [&](const char *t, float y, float z, float tam) { const Vector2 m = MeasureTextEx(fonte, t, 40, 0); const float e = tam / 40.f; rlPushMatrix(); rlTranslatef(l.x + s * z, l.y + y, l.z + c * z); rlRotatef(l.yaw * RAD2DEG, 0, 1, 0); rlScalef(e, -e, e); DrawTextEx(fonte, t, {-m.x * 0.5f, -m.y * 0.5f}, 40, 0, WHITE); rlPopMatrix(); };
  rlDisableBackfaceCulling(); placa(vaga == HOSPITAL ? "HOSPITAL" : "PENITENCIÁRIA", 3.63f, 0.36f, 0.56f); placa(vaga == HOSPITAL ? "PRONTO-SOCORRO 24 HORAS" : "PORTARIA E VISITAS", 3.17f, 0.36f, 0.33f); rlDrawRenderBatchActive(); rlEnableBackfaceCulling();
}
