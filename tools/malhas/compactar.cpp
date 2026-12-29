// Compacta os .glb do jogo com o meshoptimizer (formato em cpp/src/platform/Malhas.hpp).
//   compactar <pasta de entrada> <pasta de saída>     todos os .glb da pasta; os outros arquivos são copiados
//   compactar --meio <pasta dos carros>               refaz meio.bin: a versão de MEIA DISTÂNCIA de cada carro (ver meio())
// Posição, normal e uv perdem só as casas que ninguém vê (POSICAO: menos de 0,1 mm num carro). Material, cor, ossos, pesos, animação e
// imagens voltam bit a bit. Cada arquivo é aberto de novo e conferido antes de gravar. Roda no PC e no node (compilado pelo Emscripten).
#include "meshoptimizer.h"
#include "platform/Malhas.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>
#include <string>

namespace fs = std::filesystem;
using Bytes = std::vector<unsigned char>;
constexpr int POSICAO = 16, NORMAL = 9, UV = 14; // bits por eixo

static void trecho(Bytes &s, Malhas::Cabeca c, const Bytes &d, unsigned &n) {
  c.gravados = unsigned(d.size());
  const auto *p = reinterpret_cast<const unsigned char *>(&c); s.insert(s.end(), p, p + sizeof c); s.insert(s.end(), d.begin(), d.end());
  while (s.size() & 3) s.push_back(0);
  ++n;
}
static void cru(Bytes &s, const Bytes &b, std::size_t de, std::size_t ate, unsigned &n) { if (ate > de) trecho(s, {Malhas::CRU, unsigned(ate - de), 1, 0}, Bytes(b.begin() + long(de), b.begin() + long(ate)), n); }

static bool compactar(const Bytes &b, Bytes &s, std::string &erro) {
  if (b.size() < 28 || std::memcmp(b.data(), "glTF", 4)) { erro = "não é .glb"; return false; }
  unsigned nj; std::memcpy(&nj, b.data() + 12, 4);
  const auto g = nlohmann::json::parse(b.data() + 20, b.data() + 20 + nj); const std::size_t bin = 28 + nj;
  // que atributo usa cada bufferView (só os que têm um acessor, sem intercalar: é como tools/blender/glb.py grava)
  struct Uso { std::string nome; std::size_t acessor = 0; int vezes = 0; }; std::vector<Uso> uso(g["bufferViews"].size());
  const auto usa = [&](const std::string &nome, std::size_t a) { const auto &x = g["accessors"][a]; if (!x.contains("bufferView") || x.value("byteOffset", 0)) return; Uso &u = uso[x["bufferView"].get<std::size_t>()]; if (u.vezes && u.acessor == a) return; u.nome = nome; u.acessor = a; ++u.vezes; };
  for (const auto &m : g.value("meshes", nlohmann::json::array())) for (const auto &p : m["primitives"]) { for (const auto &[k, v] : p["attributes"].items()) usa(k, v); usa("indices", p["indices"]); }
  for (const auto &an : g.value("animations", nlohmann::json::array())) for (const auto &sm : an["samplers"]) { usa("animacao", sm["input"]); usa("animacao", sm["output"]); }
  const unsigned total = unsigned(b.size()); s.assign({'A', 'T', 'J', 'M'}); s.resize(12); std::memcpy(s.data() + 4, &total, 4);
  std::vector<std::size_t> ordem(uso.size()); for (std::size_t i = 0; i < ordem.size(); ++i) ordem[i] = i;
  const auto ini = [&](std::size_t i) { return bin + g["bufferViews"][i].value("byteOffset", std::size_t(0)); };
  std::sort(ordem.begin(), ordem.end(), [&](std::size_t i, std::size_t j) { return ini(i) < ini(j); });
  std::size_t pos = 0; unsigned n = 0;
  for (std::size_t i : ordem) {
    const Uso &u = uso[i]; const auto &v = g["bufferViews"][i]; const std::size_t tam = v["byteLength"];
    if (u.vezes != 1 || v.contains("byteStride") || ini(i) < pos) continue;
    const auto &a = g["accessors"][u.acessor]; const std::size_t itens = a["count"]; const std::string tipo = a["type"]; const int ct = a["componentType"];
    const std::size_t comp = tipo == "SCALAR" ? 1 : tipo == "VEC2" ? 2 : tipo == "VEC3" ? 3 : tipo == "VEC4" ? 4 : 16, passo = comp * (ct == 5126 || ct == 5125 ? 4 : ct == 5123 ? 2 : 1);
    if (itens * passo != tam || itens < 8) continue;
    const unsigned char *d = b.data() + ini(i); Malhas::Cabeca c{0, unsigned(itens), unsigned(passo), 0}; Bytes e;
    if (u.nome == "indices") {
      if (ct != 5123 || itens % 3) continue;
      std::vector<unsigned short> ix(itens); std::memcpy(ix.data(), d, tam);
      std::size_t nv = 0; for (unsigned short k : ix) nv = std::max(nv, std::size_t(k) + 1);
      e.resize(meshopt_encodeIndexBufferBound(itens, nv)); e.resize(meshopt_encodeIndexBuffer(e.data(), e.size(), ix.data(), itens)); c.tipo = Malhas::INDICES;
    } else {
      if (passo % 4 || passo > 256) continue;
      const int bits = u.nome == "POSITION" ? POSICAO : u.nome == "NORMAL" ? NORMAL : u.nome == "TEXCOORD_0" ? UV : 0;
      Bytes f(d, d + tam); c.tipo = Malhas::VERTICES;
      if (bits && ct == 5126) { std::vector<float> fl(itens * comp); std::memcpy(fl.data(), d, tam); meshopt_encodeFilterExp(f.data(), itens, passo, bits, fl.data(), meshopt_EncodeExpSharedComponent); c.tipo = Malhas::VERTICES_EXP; }
      e.resize(meshopt_encodeVertexBufferBound(itens, passo)); e.resize(meshopt_encodeVertexBuffer(e.data(), e.size(), f.data(), itens, passo));
    }
    if (e.empty()) { erro = "o meshoptimizer recusou um trecho"; return false; }
    cru(s, b, pos, ini(i), n); trecho(s, c, e, n); pos = ini(i) + tam;
  }
  cru(s, b, pos, b.size(), n); std::memcpy(s.data() + 8, &n, 4);
  // confere: abre de novo e compara cada acessor com o original
  Bytes r(b.size()); if (!Malhas::expandir(s.data(), s.size(), r.data(), r.size())) { erro = "não abre de volta"; return false; }
  for (std::size_t i = 0; i < uso.size(); ++i) {
    const std::size_t o = ini(i), t = g["bufferViews"][i]["byteLength"]; const std::string &nome = uso[i].nome;
    if (nome == "indices") { // o mesmo triângulo pode começar por outro canto
      for (std::size_t k = 0; k + 6 <= t; k += 6) { unsigned short x[3], y[3]; std::memcpy(x, &b[o + k], 6); std::memcpy(y, &r[o + k], 6); bool ok = false; for (int q = 0; q < 3; ++q) ok |= x[0] == y[q] && x[1] == y[(q + 1) % 3] && x[2] == y[(q + 2) % 3]; if (!ok) { erro = "índices diferentes"; return false; } }
    } else if (nome == "POSITION" || nome == "NORMAL" || nome == "TEXCOORD_0") {
      const float tol = nome == "POSITION" ? 2e-4f : nome == "NORMAL" ? 4e-3f : 1e-3f;
      for (std::size_t k = 0; k + 4 <= t; k += 4) { float x, y; std::memcpy(&x, &b[o + k], 4); std::memcpy(&y, &r[o + k], 4); if (!(std::fabs(x - y) <= tol)) { erro = nome + " passou da tolerância"; return false; } }
    } else if (std::memcmp(&b[o], &r[o], t)) { erro = "trecho " + nome + " mudou"; return false; }
  }
  return !std::memcmp(b.data(), r.data(), bin);
}

/**
 * LOD de meia distância: a mesma malha de perto com menos triângulos. O meshopt_simplify só escolhe entre os vértices que já existem, então
 * basta guardar outra lista de índices (o jogo usa os vértices de perto, já na placa). Material e pintura seguram as bordas entre as peças.
 * Arquivo: "ATJL" · nº de carros; cada um: nome (16 letras), vértices, índices, bytes e os índices compactados (alinhados em 4).
 */
static int meio(const fs::path &pasta) {
  constexpr std::size_t ALVO = 4500 * 3; // a versão de perto tem 16 a 21 mil triângulos e a de longe até 2,2 mil
  std::vector<fs::path> arqs; for (const auto &e : fs::directory_iterator(pasta)) if (e.path().extension() == ".glb") arqs.push_back(e.path());
  std::sort(arqs.begin(), arqs.end());
  Bytes s{'A', 'T', 'J', 'L'}; const auto poe = [&](const void *d, std::size_t n) { const auto *p = static_cast<const unsigned char *>(d); s.insert(s.end(), p, p + n); };
  const unsigned quantos = unsigned(arqs.size()); poe(&quantos, 4);
  for (const fs::path &a : arqs) {
    std::ifstream f(a, std::ios::binary); const Bytes b((std::istreambuf_iterator<char>(f)), {});
    unsigned nj; std::memcpy(&nj, b.data() + 12, 4); const auto g = nlohmann::json::parse(b.data() + 20, b.data() + 20 + nj); const auto &p = g["meshes"][0]["primitives"][0];
    const auto ler = [&](std::size_t ac, auto &v, std::size_t comp) { const auto &x = g["accessors"][ac]; v.resize(x["count"].get<std::size_t>() * comp); std::memcpy(v.data(), b.data() + 28 + nj + g["bufferViews"][x["bufferView"].get<std::size_t>()].value("byteOffset", std::size_t(0)), v.size() * sizeof v[0]); };
    std::vector<float> P, N, I; std::vector<unsigned short> ix; ler(p["attributes"]["POSITION"], P, 3); ler(p["attributes"]["NORMAL"], N, 3); ler(p["attributes"]["TEXCOORD_1"], I, 2); ler(p["indices"], ix, 1);
    const std::size_t nv = P.size() / 3; std::vector<float> at(nv * 5); for (std::size_t i = 0; i < nv; ++i) { for (int k = 0; k < 3; ++k) at[i * 5 + std::size_t(k)] = N[i * 3 + std::size_t(k)]; at[i * 5 + 3] = I[i * 2]; at[i * 5 + 4] = I[i * 2 + 1]; }
    const float peso[5] = {0.5f, 0.5f, 0.5f, 1.f, 1.f}; float erro = 0; std::vector<unsigned short> m(ix.size());
    std::size_t n = ix.size() <= ALVO ? ix.size() : meshopt_simplifyWithAttributes(m.data(), ix.data(), ix.size(), P.data(), nv, 12, at.data(), 20, peso, 5, nullptr, ALVO, 0.02f, meshopt_SimplifyPrune, &erro);
    if (n == ix.size()) m = ix;
    meshopt_optimizeVertexCache(m.data(), m.data(), n, nv);
    Bytes e(meshopt_encodeIndexBufferBound(n, nv)); e.resize(meshopt_encodeIndexBuffer(e.data(), e.size(), m.data(), n));
    char nome[16] = {}; std::snprintf(nome, sizeof nome, "%s", a.stem().c_str()); poe(nome, 16); const unsigned c[3] = {unsigned(nv), unsigned(n), unsigned(e.size())}; poe(c, 12); poe(e.data(), e.size()); while (s.size() & 3) s.push_back(0);
    std::printf("%-12s %6zu -> %5zu triângulos (erro %.1f%% do tamanho)\n", nome, ix.size() / 3, n / 3, double(erro) * 100);
  }
  std::ofstream o(pasta / "meio.bin", std::ios::binary); o.write(reinterpret_cast<const char *>(s.data()), long(s.size())); std::printf("meio.bin: %.0f KB\n", double(s.size()) / 1024); return o ? 0 : 1;
}

int main(int argc, char **argv) {
  if (argc == 3 && !std::strcmp(argv[1], "--meio")) return meio(argv[2]);
  if (argc < 3) { std::puts("uso: compactar <pasta de entrada> <pasta de saída>"); return 2; }
  fs::create_directories(argv[2]); std::size_t antes = 0, depois = 0; int n = 0;
  for (const auto &e : fs::directory_iterator(argv[1])) {
    if (!e.is_regular_file()) continue;
    const fs::path sai = fs::path(argv[2]) / e.path().filename();
    std::ifstream f(e.path(), std::ios::binary); Bytes b((std::istreambuf_iterator<char>(f)), {}), s;
    if (e.path().extension() == ".glb") {
      std::string erro = "o JSON mudou"; if (!compactar(b, s, erro)) { std::printf("REPROVADO: %s: %s\n", e.path().c_str(), erro.c_str()); return 1; }
      antes += b.size(); depois += s.size(); ++n; if (s.size() < b.size()) b.swap(s);
    }
    std::ofstream o(sai, std::ios::binary); o.write(reinterpret_cast<const char *>(b.data()), long(b.size())); if (!o) { std::printf("REPROVADO: não gravou %s\n", sai.c_str()); return 1; }
  }
  std::printf("%s: %d modelos, %.2f MB -> %.2f MB\n", argv[1], n, double(antes) / 1048576, double(depois) / 1048576);
  return 0;
}
