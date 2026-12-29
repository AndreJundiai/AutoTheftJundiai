#pragma once
#include "game/Parede.hpp"
#include "game/Portas.hpp"
#include "game/Salas.hpp"
class PlacesIndex;
/**
 * PRÉDIO PÚBLICO NA RUA (pronto-socorro e penitenciária): acha uma parede de verdade perto do lugar do mapa e põe ali a fachada com o vão aberto;
 * a sala (world/Salas) é montada atrás dela pelo jogo quando o jogador chega perto. As regras são de game/Hospital e game/Pena.
 */
class PredioRua {
public:
  enum Vaga : int { HOSPITAL = 0, PRISAO = 9 }; // em Portas
  static constexpr float LONGE = 170.f, AFASTA = 48.f; // m: até onde o lugar escolhido continua valendo; a penitenciária fica a um quarteirão da delegacia
  explicit PredioRua(Vaga v) : vaga(v) {}
  Planta::Tipo tipo() const { return vaga == HOSPITAL ? Planta::HOSPITAL : Planta::PRISAO; }
  void criar(const Shader &mundo); void descarregar();
  /** Uma vez por segundo, na rua. `emUso`: a sala está montada, o lugar não muda. */
  void achar(float px, float pz, int tipoMapa, const PlacesIndex &idx, const Streamer &mapa, const RoadGraph &g, const Physics &phys, Portas &portas, bool emUso);
  /** Procura uma parede perto de (x, z), no máximo `vezes` tentativas por chamada; o lugar já achado ali perto serve. */
  bool procurar(float x, float z, int vezes, const Streamer &mapa, const RoadGraph &g, const Physics &phys, const Portas &portas);
  bool desistiu() const { return tentativas > 140; } // nenhuma calçada por perto (serra, rodovia)
  bool achou() const { return l.ok; } const Parede::Lugar &onde() const { return l; }
  Moldura moldura() const { return Salas::moldura(l.x, l.z, l.yaw); } float piso() const { return l.y + 0.05f; }
  float aberta = 0; // portas que correm: 0 fechadas, 1 abertas
  void desenharRua(const Camera3D &cam, const Font &fonte) const;
private:
  const Vaga vaga;   Parede::Lugar l; float ax = 0, az = 0; int tentativas = 0; Mesh fachada{}, folha{}; Material mat{};
};
