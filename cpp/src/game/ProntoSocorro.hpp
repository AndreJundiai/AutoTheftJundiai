#pragma once
#include "game/Parede.hpp"
#include "game/Portas.hpp"
#include "game/Salas.hpp"
class PlacesIndex;
/**
 * PRONTO-SOCORRO NA RUA: acha uma parede de verdade perto do hospital do mapa e põe ali a fachada com o vão aberto; a sala (world/Salas) é montada atrás dela
 * pelo jogo quando o jogador chega perto. As regras da internação são de game/Hospital.
 */
class ProntoSocorro {
public:
  static constexpr int PORTA = 0; static constexpr float LONGE = 170.f; // vaga em Portas; m: até onde o lugar escolhido continua valendo
  void criar(const Shader &mundo); void descarregar();
  /** Uma vez por segundo, na rua. `emUso`: a sala está montada, o lugar não muda. */
  void achar(float px, float pz, int tipo, const PlacesIndex &idx, const Streamer &mapa, const RoadGraph &g, const Physics &phys, Portas &portas, bool emUso);
  /** Procura uma parede perto de (x, z), no máximo `vezes` tentativas por chamada; o lugar já achado ali perto serve. */
  bool procurar(float x, float z, int vezes, const Streamer &mapa, const RoadGraph &g, const Physics &phys, const Portas &portas);
  bool desistiu() const { return tentativas > 140; } // nenhuma calçada por perto (serra, rodovia)
  bool achou() const { return l.ok; } const Parede::Lugar &onde() const { return l; }
  Moldura moldura() const { return Salas::moldura(l.x, l.z, l.yaw); } float piso() const { return l.y + 0.05f; }
  float aberta = 0; // portas que correm: 0 fechadas, 1 abertas
  void desenharRua(const Camera3D &cam, const Font &fonte) const;
private:
  Parede::Lugar l; float ax = 0, az = 0; int tentativas = 0; Mesh fachada{}, folha{}; Material mat{};
};
