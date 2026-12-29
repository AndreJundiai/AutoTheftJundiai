#include "map/Mobiliario.hpp"
#include "raylib.h"
#include <cstdio>
#include <cstring>
#include <nlohmann/json.hpp>

namespace {
constexpr const char *NOMES[Mobiliario::N_PECAS] = {"banco", "lixeira", "orelhao", "hidrante", "placa_pare", "placa_40", "placa_60", "placa_pedestre",
                                                    "bueiro", "boca_lobo", "lombada", "rampa", "jardineira", "bicicletario", "bomba", "totem",
                                                    "caixa_dagua", "antena", "ar_condicionado", "portao",
                                                    "caixa", "barril", "barril_fogo", "cone", "tabua", "caco"};
struct Colisor { float hw = 0, hl = 0, h = 0, dz = 0; };
MeshData malhas[Mobiliario::N_PECAS][2]; // perto, longe (com índices)
Colisor caixas[Mobiliario::N_PECAS];

/** Malha k do .glb gravado por tools/blender/glb.py (atributos separados, índices de 16 bits). */
bool lerMalha(const nlohmann::json &g, const unsigned char *bin, std::size_t tam, std::size_t k, MeshData &m) {
  if (k >= g["meshes"].size()) return false;
  const auto &p = g["meshes"][k]["primitives"][0]; const auto &at = p["attributes"];
  auto dados = [&](int i, std::size_t porItem, std::size_t &n) -> const unsigned char * {
    const auto &a = g["accessors"][std::size_t(i)]; const auto &v = g["bufferViews"][a["bufferView"].get<std::size_t>()];
    n = a["count"].get<std::size_t>();
    const std::size_t ini = v.value("byteOffset", std::size_t(0));
    return ini + n * porItem <= tam ? bin + ini : nullptr;
  };
  std::size_t n = 0, ni = 0, q = 0;
  const unsigned char *P = dados(at.at("POSITION"), 12, n), *N = dados(at.at("NORMAL"), 12, q), *U = dados(at.at("TEXCOORD_0"), 8, q), *I = dados(at.at("TEXCOORD_1"), 8, q),
                      *C = dados(at.at("COLOR_0"), 4, q), *X = dados(p.at("indices"), 2, ni);
  if (!P || !N || !U || !I || !C || !X) return false;
  auto copia = [](auto &v, const unsigned char *b, std::size_t itens) { v.resize(itens); std::memcpy(v.data(), b, itens * sizeof v[0]); };
  copia(m.pos, P, n * 3); copia(m.nrm, N, n * 3); copia(m.uv, U, n * 2); copia(m.inf, I, n * 2); copia(m.col, C, n * 4); copia(m.idx, X, ni);
  return true;
}
}

namespace Mobiliario {
bool lerPeca(const std::string &arq, int k, MeshData &m) {
  int tam = 0; unsigned char *d = LoadFileData(arq.c_str(), &tam); bool foi = false;
  std::uint32_t nj = 0; if (d && tam > 28 && !std::memcmp(d, "glTF", 4)) std::memcpy(&nj, d + 12, 4);
  if (nj > 0 && std::size_t(nj) + 28 <= std::size_t(tam)) {
    const nlohmann::json g = nlohmann::json::parse(d + 20, d + 20 + nj, nullptr, false);
    try { foi = !g.is_discarded() && lerMalha(g, d + 28 + nj, std::size_t(tam) - 28 - nj, std::size_t(k), m); } catch (const nlohmann::json::exception &e) { TraceLog(LOG_WARNING, "ATJ: %s: %s", arq.c_str(), e.what()); }
  }
  if (d) UnloadFileData(d);
  return foi;
}

int carregar(const std::string &pasta, bool simples) {
  int n = 0;
  for (int i = 0; i < N_PECAS; ++i) {
    const std::string arq = pasta + "/" + NOMES[i] + ".glb";
    int tam = 0; unsigned char *d = LoadFileData(arq.c_str(), &tam);
    if (!d) continue;
    std::uint32_t nj = 0;
    if (tam > 28 && !std::memcmp(d, "glTF", 4)) std::memcpy(&nj, d + 12, 4);
    if (nj > 0 && std::size_t(nj) + 28 <= std::size_t(tam)) {
      const nlohmann::json g = nlohmann::json::parse(d + 20, d + 20 + nj, nullptr, false);
      try {
        if (!g.is_discarded() && lerMalha(g, d + 28 + nj, std::size_t(tam) - 28 - nj, 0, malhas[i][0]) && lerMalha(g, d + 28 + nj, std::size_t(tam) - 28 - nj, 1, malhas[i][1])) { ++n; if (simples) malhas[i][0] = malhas[i][1]; }
      } catch (const nlohmann::json::exception &e) { TraceLog(LOG_WARNING, "ATJ: mobiliario: %s: %s", arq.c_str(), e.what()); }
    }
    UnloadFileData(d);
  }
  if (char *t = LoadFileText((pasta + "/colisores.txt").c_str())) {
    for (const char *p = t; p && *p; p = std::strchr(p, '\n'), p = p ? p + 1 : nullptr) {
      char nome[32]; float c[3], h[3];
      if (*p == '#' || std::sscanf(p, "%31s %f %f %f %f %f %f", nome, c, c + 1, c + 2, h, h + 1, h + 2) != 7) continue;
      for (int i = 0; i < N_PECAS; ++i) if (!std::strcmp(nome, NOMES[i])) caixas[i] = {h[0], h[2], c[1] + h[1], c[2]};
    }
    UnloadFileText(t);
  }
  for (int i : {int(PARE), int(PLACA_40), int(PLACA_60), int(PLACA_PEDESTRE)}) if (caixas[i].hw <= 0) caixas[i] = {0.05f, 0.05f, 2.45f, -0.02f}; // o cano da placa
  TraceLog(n == N_PECAS ? LOG_INFO : LOG_WARNING, "ATJ: mobiliario urbano: %d de %d pecas", n, int(N_PECAS));
  return n;
}

bool tem(Peca p) { return !malhas[p][0].idx.empty(); }

static void junta(MeshData &d, const MeshData &s, float x, float y, float z, float fx, float fz, float larg, float subida, float lateral) {
  for (const std::uint16_t i : s.idx) {
    const std::size_t k = i;
    const float px = s.pos[k * 3] * larg, pz = s.pos[k * 3 + 2], nx = s.nrm[k * 3], nz = s.nrm[k * 3 + 2]; // frente local (0,0,1) → (fx,fz)
    d.pos.insert(d.pos.end(), {x + px * fz + pz * fx, y + s.pos[k * 3 + 1] + pz * subida + px * lateral, z - px * fx + pz * fz});
    d.nrm.insert(d.nrm.end(), {nx * fz + nz * fx, s.nrm[k * 3 + 1], -nx * fx + nz * fz});
    d.uv.insert(d.uv.end(), {s.uv[k * 2], s.uv[k * 2 + 1]});
    d.inf.insert(d.inf.end(), {s.inf[k * 2], s.inf[k * 2 + 1]});
    d.col.insert(d.col.end(), {s.col[k * 4], s.col[k * 4 + 1], s.col[k * 4 + 2], 255});
  }
}

void colocar(MeshData &perto, MeshData *longe, Peca p, float x, float y, float z, float fx, float fz, float largura, float subida, float lateral, bool simples) {
  if (!tem(p)) return;
  junta(perto, malhas[p][simples ? 1 : 0], x, y, z, fx, fz, largura, subida, lateral);
  if (longe) junta(*longe, malhas[p][1], x, y, z, fx, fz, largura, subida, lateral);
}

bool colisor(Peca p, float &hw, float &hl, float &h, float &dz) {
  const Colisor &c = caixas[p]; hw = c.hw; hl = c.hl; h = c.h; dz = c.dz;
  return c.hw > 0 && tem(p);
}

Fixacao fixacao(Peca p) {
  switch (p) {
  case LIXEIRA: return {22, 1.2f, 9.f};
  case CAIXA: return {25, 0.6f, 5.5f};
  case BARRIL: return {38, 0.8f}; // vazio: rola longe, mas não quebra
  case BARRIL_FOGO: return {60, 0.8f, 8.f}; // "quebrar" aqui é explodir (world/Explosoes)
  case CONE: return {3, 0.3f};
  case PARE: case PLACA_40: case PLACA_60: case PLACA_PEDESTRE: return {26, 3.5f};
  case BANCO: return {75, 4.f};
  case BICICLETARIO: return {45, 3.5f};
  case JARDINEIRA: return {240, 3.f}; // pesada, mas só apoiada
  case ORELHAO: return {95, 5.f};
  case HIDRANTE: return {80, 6.5f};
  default: return {};
  }
}
}
