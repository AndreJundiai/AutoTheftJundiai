#include "core/Dinheiro.hpp"
#include "game/Colecao.hpp"
#include "ai/RoadGraph.hpp"
#include "audio/Som.hpp"
#include "game/Guia.hpp"
#include "game/PlacesIndex.hpp"
#include "map/Streamer.hpp"
#include "world/Obra.hpp"
#include "raymath.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <nlohmann/json.hpp>

bool Colecao::carregar(const std::string &arq, const Guia &g) {
  std::ifstream a(arq); if (!a) return false; const auto j = nlohmann::json::parse(a, nullptr, false); if (!j.is_object() || !j.contains("colecao")) return false; const auto &q = j["colecao"]; if (!q.is_object() || !q.contains("lugares") || !q["lugares"].is_array()) return false;
  premio = std::max(0.f, q.value("premio", premio)); premioFinal = std::max(0.f, q.value("premioFinal", premioFinal)); locais.clear(); int n = 0;
  for (const auto &l : q["lugares"]) { Local o; o.id = l.value("id", ""); o.primeiro = n; o.quantos = std::clamp(l.value("n", 1), 0, N - n); for (int i = 0; i < int(g.lugares.size()); ++i) if (g.lugares[std::size_t(i)].id == o.id) o.guia = i; for (int k = 0; k < o.quantos; ++k) dono[std::size_t(n + k)] = int(locais.size()); n += o.quantos; locais.push_back(o); }
  const bool certo = n == N && std::all_of(locais.begin(), locais.end(), [](const Local &l) { return l.guia >= 0; }); if (!certo) { std::printf("colecao: lista errada em economia.json (%d cachos)\n", n); locais.clear(); } return certo;
}
void Colecao::criar(const Shader &mundo) {
  mat = LoadMaterialDefault(); mat.shader = mundo; std::vector<float> cv; std::vector<std::uint32_t> ci; const Moldura f{0, 0, 1, 0, 0, 1}; MeshData q; q.param = -1; q.mat = Mat::LISO; Obra o{q, cv, ci, f, 0};
  constexpr int FILA[5] = {1, 3, 5, 6, 4}; for (int k = 0; k < 5; ++k) for (int i = 0; i < FILA[k]; ++i) { const float a = 6.2831853f * float(i) / float(FILA[k]) + 0.5f * float(k), r = k == 0 ? 0.f : 0.035f + 0.017f * float(FILA[k]); o.esfera(r * std::cos(a), r * std::sin(a), 0.085f * float(k), 0.062f, k % 2 ? Color{255, 196, 40, 255} : Color{244, 172, 24, 255}, 7); }
  o.caixa(0, 0, 0.012f, 0.012f, 0.36f, 0.5f, Color{96, 70, 40, 255}); o.caixa(0.07f, 0, 0.075f, 0.012f, 0.4f, 0.47f, Color{70, 140, 56, 255}); q.indexar(); cacho = q.upload();
}
void Colecao::descarregar() { if (cacho.vertexCount) UnloadMesh(cacho); cacho = Mesh{}; }

int Colecao::update(float dt, Vivo &v, const Streamer &mapa, const RoadGraph &ruas, const PlacesIndex &onde, bool livre) {
  t += dt; if (locais.empty()) return -1; const Vector3 p = v.player.position(); vez = (vez + 1) % N; const auto i = std::size_t(vez);
  if (!pego[i]) { // um cacho por quadro: longe esquece, perto procura o chão
    float lx, lz; if (ok[i]) { if (std::hypot(pos[i].x - p.x, pos[i].z - p.z) > LONGE) { ok[i] = false; tent[i] = 0; } }
    else if (const Local &l = locais[std::size_t(dono[i])]; tent[i] < 40 && !ruas.empty() && mapa.pending() == 0 && onde.get(l.guia, lx, lz) && std::hypot(lx - p.x, lz - p.z) < PERTO) {
      const int k = vez - l.primeiro; const float a = 6.2831853f * float(k) / float(l.quantos) + 2.399963f * float(tent[i]) + 0.7f * float(dono[i]), r = 28.f + 3.f * float(tent[i]++), ax = lx + r * std::cos(a), az = lz + r * std::sin(a); float x, z, rumo;
      if (ruas.naCalcada(ax, az, 45.f, x, z, rumo) || ruas.naBeira(ax, az, 60.f, x, z, rumo)) { bool vale = !mapa.naAgua(x, z); // sem parede, tronco nem outro cacho em cima
        if (vale) mapa.forEachBarreira([&](const Vector4 &b) { if (!vale) return; const float dx = b.z - b.x, dz = b.w - b.y, s = std::clamp(((x - b.x) * dx + (z - b.y) * dz) / (dx * dx + dz * dz + 1e-6f), 0.f, 1.f); vale = std::hypot(b.x + dx * s - x, b.y + dz * s - z) > 0.7f; });
        for (std::size_t o = 0; vale && o < N; ++o) if (o != i && ok[o]) vale = std::hypot(pos[o].x - x, pos[o].z - z) > 14.f;
        if (vale) { pos[i] = {x, mapa.height(x, z) + ruas.elevacao(x, z), z}; ok[i] = true; } } } }
  if (!livre) return -1;
  for (std::size_t o = 0; o < N; ++o) if (ok[o] && !pego[o] && std::hypot(pos[o].x - p.x, pos[o].z - p.z) < PEGA && std::fabs(pos[o].y - p.y) < 2.f) {
    pego[o] = true; const int n = total(); v.dinheiro += premio; Som::dinheiro(false); char b[120]; if (n == N) { v.dinheiro += premioFinal; std::snprintf(b, sizeof b, "Os 50 cachos dourados! Jundiaí agradece: + %s", Hud::reais(premioFinal)); } else std::snprintf(b, sizeof b, "Cacho dourado %d de %d · + %s", n, N, Hud::reais(premio)); v.avisar(b, 4.f); v.salvar = true; return int(o); }
  return -1;
}
void Colecao::desenhar(Vector3 cam) const {
  for (std::size_t i = 0; i < N; ++i) if (ok[i] && !pego[i] && std::hypot(pos[i].x - cam.x, pos[i].z - cam.z) < 130.f) DrawMesh(cacho, mat, MatrixMultiply(MatrixMultiply(MatrixScale(1.25f, 1.25f, 1.25f), MatrixRotateY(t * 1.6f + float(i))), MatrixTranslate(pos[i].x, pos[i].y + 0.75f + 0.08f * std::sin(t * 2.2f + float(i)), pos[i].z)));
}
std::string Colecao::salvo() const { if (!total()) return {}; std::uint64_t b = 0; for (std::size_t i = 0; i < N; ++i) b |= std::uint64_t(pego[i]) << i; char c[24]; std::snprintf(c, sizeof c, "|%llx", static_cast<unsigned long long>(b)); return c; }
void Colecao::abrir(const std::string &s) { const auto k = s.find('|'); unsigned long long b = 0; if (k == std::string::npos || std::sscanf(s.c_str() + k + 1, "%llx", &b) != 1) return; for (std::size_t i = 0; i < N; ++i) pego[i] = b >> i & 1u; }
