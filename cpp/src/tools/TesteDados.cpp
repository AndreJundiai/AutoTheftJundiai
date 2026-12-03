// Teste dos dados do mapa SEM janela: baixa/decodifica o tile do Centro de Jundiaí (Overture) e o relevo e
// confere quantidades mínimas. Uso: atj --teste-dados
#include "map/MVT.hpp"
#include "map/PMTiles.hpp"
#include "map/Projection.hpp"
#include "map/Terrain.hpp"
#include "map/MapConfig.hpp"
#include <cstdio>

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
  std::printf("%s\n", falhas ? "REPROVADO" : "APROVADO");
  return falhas ? 1 : 0;
}
