// atj --teste-semente: os números do mundo (map/Semente), sem janela nem mapa: o mundo 1 é neutro, cada número repete o seu desenho, a média de
// verde não muda e a pedreira de todos os 99 mundos tem rampa. atj --teste-mundo: monta blocos do mapa real em mundos diferentes e confere que
// ruas, prédios e relevo são os mesmos, e que as árvores e os detalhes mudam.
#include "map/ChunkBuilder.hpp"
#include "map/MapConfig.hpp"
#include "map/Mobiliario.hpp"
#include "map/Semente.hpp"
#include "net/Http.hpp"
#include "physics/Physics.hpp"
#include "world/Rocha.hpp"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace {
int falhas = 0;
void confere(bool certo, const char *o) { std::printf("%s %s\n", certo ? "  ok  " : "FALHOU", o); falhas += !certo; }
/** Impressão digital de um vetor de dados simples. */
template <class T> void soma(std::uint64_t &h, const std::vector<T> &v) {
  const auto *p = reinterpret_cast<const unsigned char *>(v.data()); for (std::size_t i = 0; i < v.size() * sizeof(T); ++i) h = (h ^ p[i]) * 1099511628211ull;
}

void numeros() {
  const Semente um(1), sete(7), sete2(7), oito(8); bool neutro = true, repete = true; double dif = 0, media = 0, flor = 0; int n = 0; float mn = 9, mx = 0;
  for (float x = -6000; x < 6000; x += 130) for (float z = -6000; z < 6000; z += 130, ++n) {
    neutro &= um.verde(x, z) == 1.f && um.florada(x, z) == 0.f && um.porte(x, z) == 1.f && um.sortear(std::uint64_t(n) * 977) == std::uint64_t(n) * 977;
    repete &= sete.verde(x, z) == sete2.verde(x, z) && sete.florada(x, z) == sete2.florada(x, z) && sete.sortear(std::uint64_t(n)) == sete2.sortear(std::uint64_t(n));
    const float v = sete.verde(x, z); dif += std::fabs(double(v - oito.verde(x, z))); media += double(v); flor += double(sete.florada(x, z)); mn = std::min(mn, v); mx = std::max(mx, v);
  }
  std::printf("mundo 7: verde de %.2f a %.2f, media %.3f; jacarandas %.0f%%; diferenca media para o mundo 8: %.2f\n", double(mn), double(mx), media / n, flor / n * 100, dif / n);
  confere(neutro, "o mundo 1 e a cidade de sempre"); confere(repete, "o mesmo numero repete o mundo"); confere(dif / n > 0.15, "outro numero muda o mundo");
  confere(std::fabs(media / n - 1) < 0.05, "a quantidade de arvores nao muda na media"); confere(mn < 0.5f && mx > 1.5f, "ha bosques e clareiras");
}

void pedreiras() { // o jogador escolhe qualquer número: todos têm que dar para entrar
  Cava c; c.ok = true; c.x = 1200; c.z = -800; c.piso = 20; const auto rel = [](float x, float z) { return 29.f + 0.05f * (x - 1200.f) + 1.5f * std::sin(z * 0.05f); };
  std::vector<float> a(std::size_t(Rocha::NX) * Rocha::NZ); int semRampa = 0;
  for (int s = 1; s <= Semente::MAX; ++s) {
    Rocha r; r.gerar(c, std::uint32_t(s), rel); r.topos(a.data()); bool desce = false;
    for (int k = 8; k < Rocha::CZ - 8 && !desce; ++k) {
      bool vai = true; for (int i = Rocha::CX - 4; i > Rocha::CX / 2 - 6 && vai; --i) vai = std::fabs(a[std::size_t(k * Rocha::NX + i)] - a[std::size_t(k * Rocha::NX + i - 1)]) < 0.8f;
      desce = vai && a[std::size_t(k * Rocha::NX + Rocha::CX / 2 - 6)] < c.piso + 1.5f;
    }
    if (!desce) { ++semRampa; std::printf("       mundo %d sem rampa\n", s); }
  }
  confere(semRampa == 0, "a pedreira dos 99 mundos tem rampa ate o piso");
}

struct Impressao { std::uint64_t ruas = 1469598103934665603ull, predios = ruas, relevo = ruas, verde = ruas, detalhes = ruas; std::size_t arvores = 0, postes = 0; float ms = 0; };
Impressao montar(ChunkBuilder &b, int cx, int cz, std::uint32_t mundo) {
  ChunkData c; c.cx = cx; c.cz = cz; b.setMundo(mundo); const auto t0 = std::chrono::steady_clock::now(); Impressao i; if (!b.build(c)) { confere(false, "bloco do mapa real montado"); return i; }
  i.ms = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t0).count();
  for (const RoadPiece &r : c.roadPieces) soma(i.ruas, std::vector<float>{r.ax, r.az, r.bx, r.bz, r.w}); soma(i.predios, c.macicos); i.predios += std::uint64_t(c.nBuildings); soma(i.ruas, c.luzes);
  for (const PecaMalha &p : c.pecas) if (p.tipo == Peca::SOLO) { soma(i.relevo, p.malha.pos); soma(i.relevo, p.malha.idx); } // chão desenhado: relevo, asfalto, grama e água
  soma(i.verde, c.troncos); soma(i.verde, c.arvoresMata); for (const Solto &s : c.soltos) soma(i.detalhes, std::vector<float>{s.x, s.z, float(s.peca)});
  i.arvores = c.troncos.size() + c.arvoresMata.size() - c.luzes.size(); i.postes = c.luzes.size(); return i;
}

void mapa() {
  Http::init(); Physics fis; Mobiliario::carregar(ATJ_MISSOES "/models/rua", false); Projection proj(MapConfig::INICIO_LON, MapConfig::INICIO_LAT); Terrain ter(proj); ter.ensure(-60, -60, 60, 60); ter.setOrigin(); ChunkBuilder b(proj, ter); b.acharDom(0, 0);
  for (const auto &[cx, cz] : {std::pair{0, 0}, std::pair{-1, 0}}) {
    const Impressao um = montar(b, cx, cz, 1), sete = montar(b, cx, cz, 7), outra = montar(b, cx, cz, 7), vinte = montar(b, cx, cz, 20);
    std::printf("bloco (%d,%d): arvores %zu / %zu / %zu nos mundos 1, 7 e 20; postes %zu; montagem %.0f, %.0f, %.0f ms\n", cx, cz, um.arvores, sete.arvores, vinte.arvores, um.postes, double(um.ms), double(sete.ms), double(vinte.ms));
    confere(um.ruas == sete.ruas && um.ruas == vinte.ruas, "ruas e postes iguais em todo mundo"); confere(um.predios == sete.predios && um.predios == vinte.predios, "predios iguais"); confere(um.relevo == sete.relevo && um.relevo == vinte.relevo, "relevo, asfalto e grama iguais");
    confere(um.verde != sete.verde && sete.verde != vinte.verde, "arvores mudam"); confere(um.detalhes != sete.detalhes, "detalhes da calcada mudam"); confere(sete.verde == outra.verde && sete.detalhes == outra.detalhes, "o mesmo mundo se repete");
  }
  Http::shutdown();
}
}
int testeSemente(bool noMapa) {
  if (noMapa) mapa(); else { numeros(); pedreiras(); }
  std::printf("%s\n", falhas ? "FALHOU" : "mundo: tudo certo"); return falhas ? 1 : 0;
}
