#pragma once
#include <string>
/** Configuração do mapa real (dados em tempo de execução, nada embutido além do ponto de partida). */
namespace MapConfig {
// ponto de partida: Empório da Resenha, Rua do Retiro (o mesmo do jogo web) e o Centro (Catedral) para os testes
constexpr double INICIO_LON = -46.89796, INICIO_LAT = -23.18699;
constexpr double CENTRO_LON = -46.8845, CENTRO_LAT = -23.1866;
// limites do município (o mesmo retângulo do jogo web) — índice dos lugares do Guia
constexpr double SUL = -23.33, NORTE = -23.07, OESTE = -47.05, LESTE = -46.80;
inline const char *OVERTURE_RELEASE = "2026-11-18.0";
inline std::string overtureUrl(const char *theme) {
  return std::string("https://overturemaps-extras-us-west-2.s3.amazonaws.com/tiles/") + OVERTURE_RELEASE + "/" + theme + ".pmtiles";
}
}
