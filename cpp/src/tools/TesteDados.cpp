// Teste dos dados do mapa SEM janela: baixa/decodifica o tile do Centro de Jundiaí (Overture) e o relevo e
// confere quantidades mínimas. Uso: atj --teste-dados
#include "ai/RoadGraph.hpp"
#include "core/Ritmo.hpp"
#include "map/MVT.hpp"
#include "map/PMTiles.hpp"
#include "map/Projection.hpp"
#include "map/Terrain.hpp"
#include "map/MapConfig.hpp"
#include "game/Salvo.hpp"
#include "raylib.h"
#include <cstdio>
#include <string>

int testeDados() {
  const int z = 14;
  const int x = int(TileMath::lon2x(MapConfig::CENTRO_LON, z)), y = int(TileMath::lat2y(MapConfig::CENTRO_LAT, z));
  int falhas = 0;
  auto conf = [&](const char *nome, bool ok, long valor) { std::printf("%s  %-46s %ld\n", ok ? "PASSOU" : "FALHOU", nome, valor); falhas += !ok; };
  const char *temas[] = {"buildings", "transportation", "places", "base"};
  const char *camadas[] = {"building", "segment", "place", "land_use"};
  const long minimo[] = {5000, 500, 500, 10};
  for (int i = 0; i < 4; ++i) {
    PMTiles pm(MapConfig::overtureUrl(temas[i]), std::string("overture/") + temas[i]);
    std::vector<std::uint8_t> bytes; MVT::Tile t;
    const int zz = i == 3 ? 13 : z, xx = i == 3 ? x / 2 : x, yy = i == 3 ? y / 2 : y;
    const bool ok = pm.tile(zz, xx, yy, bytes) && MVT::decode(bytes, t);
    const MVT::Layer *L = ok ? t.layer(camadas[i]) : nullptr;
    char nome[96]; std::snprintf(nome, sizeof nome, "Overture %s/%s (tile %d/%d/%d)", temas[i], camadas[i], zz, xx, yy);
    conf(nome, L && long(L->features.size()) >= minimo[i], L ? long(L->features.size()) : -1);
    if (L && i == 0) { // prédios: confere a geometria e uma altura real
      std::vector<MVT::Ring> rings; long comAltura = 0, aneis = 0;
      for (const auto &f : L->features) { MVT::geometry(f, rings); aneis += long(rings.size()); if (L->prop(f, "height") || L->prop(f, "num_floors")) ++comAltura; }
      conf("anéis de polígono dos prédios", aneis >= long(L->features.size()), aneis);
      conf("prédios com altura/andares reais", comAltura > 20, comAltura);
    }
  }
  Projection proj(MapConfig::CENTRO_LON, MapConfig::CENTRO_LAT);
  Terrain ter(proj);
  const bool tok = ter.ensure(-500, -500, 500, 500);
  conf("relevo (AWS Terrarium) carregado", tok, tok);
  const float h = ter.height(0, 0) + 0; // sem setOrigin: altura absoluta
  conf("altura do Centro de Jundiaí em metros (≈ 700)", h > 600 && h < 800, long(h));
  { // malha viária: quadra 3×3 com pontas iguais → 9 nós, 12 arestas; A* de canto a canto = 400 m pelo caminho curto
    std::vector<RoadPiece> r;
    auto rua = [&](float ax, float az, float bx, float bz) { RoadPiece p{}; p.ax = ax; p.az = az; p.bx = bx; p.bz = bz; p.w = 8; r.push_back(p); };
    for (int i = 0; i < 3; ++i) for (int k = 0; k < 2; ++k) { rua(k * 100.f, i * 100.f, k * 100.f + 100, i * 100.f); rua(i * 100.f, k * 100.f, i * 100.f, k * 100.f + 100); }
    RoadGraph g; g.build({&r});
    conf("malha viária: nós", g.nodes.size() == 9, long(g.nodes.size()));
    conf("malha viária: arestas", g.edges.size() == 12, long(g.edges.size()));
    int cam[16]; const int n = g.astar(g.nearestNode(0, 0), g.nearestNode(200, 200), cam, 16);
    conf("A*: nós no caminho curto", n == 5, n);
  }
  { // qualidade automática: desce no aparelho lento, sobe com folga, desiste se não ajuda
    auto rodar = [](Ritmo &q, float dt, float seg) { for (float t = 0; t < seg; t += dt) q.quadro(dt); };
    Ritmo a; rodar(a, 1 / 60.f, 30); conf("ritmo: 60 fps não mexe", a.nivel() == 0, a.nivel());
    Ritmo b; for (float t = 0; t < 30;) { const float dt = b.nivel() >= 2 ? 1 / 45.f : 1 / 30.f; b.quadro(dt); t += dt; }
    conf("ritmo: desce até caber", b.nivel() == 2, b.nivel());
    rodar(b, 1 / 60.f, 60); conf("ritmo: sobe com folga", b.nivel() == 0, b.nivel());
    Ritmo c; rodar(c, 1 / 30.f, 60); conf("ritmo: tela de 30 Hz volta ao cheio", c.nivel() == 0, c.nivel());
  }
  { // jogo salvo: ida e volta, arquivo antigo, arquivo principal estragado
    const std::string arq = std::string(GetApplicationDirectory()) + "teste-salvo.txt";
    Salvo::apagar(arq);
    Salvo::Dados a, b; conf("salvo: sem arquivo", !Salvo::ler(arq, b), 0);
    a.missao = 5; a.dinheiro = 1234.56f; a.visitados = 0x8000000000000001ull; a.id = "corrida";
    conf("salvo: grava", Salvo::gravar(arq, a), 0);
    conf("salvo: volta igual", Salvo::ler(arq, b) && a == b, b.missao);
    conf("salvo: sem sobra", !FileExists((arq + ".novo").c_str()), 0);
    a.dinheiro = 99.f; conf("salvo: por cima", Salvo::gravar(arq, a) && Salvo::ler(arq, b) && a == b, long(b.dinheiro));
    char velho[] = "missao=3 dinheiro=80.00\n"; SaveFileText(arq.c_str(), velho);
    conf("salvo: arquivo antigo", Salvo::ler(arq, b) && b.missao == 3 && b.id.empty(), b.missao);
    char lixo[] = "mis"; SaveFileText(arq.c_str(), lixo); char bom[] = "missao=4 dinheiro=10.00 visitados=0 id=entrega\n"; SaveFileText((arq + ".novo").c_str(), bom);
    conf("salvo: principal estragado usa o outro", Salvo::ler(arq, b) && b.id == "entrega", b.missao);
    Salvo::apagar(arq);
  }
  std::printf("%s\n", falhas ? "REPROVADO" : "APROVADO");
  return falhas ? 1 : 0;
}
