#pragma once
#include "game/Guia.hpp"
#include "world/Interiores.hpp"
#include "map/Aerodromo.hpp"
#include "map/Projection.hpp"
#include <atomic>
#include <mutex>
#include <thread>
#include <vector>
/**
 * Índice dos lugares do Guia no município INTEIRO, montado numa thread em segundo plano: varre os tiles de
 * lugares do Overture (z14) que cobrem Jundiaí — com cache em disco, só baixa na 1ª vez — e escolhe, para cada
 * lugar do Guia, o ponto de nome oficial mais curto dentro da faixa de distância do Centro (a mesma regra do jogo
 * web). Missões, GPS e táxi perguntam aqui a posição de um lugar mesmo antes do bloco dele carregar.
 */
class CityGenerator;
class PlacesIndex {
public:
  PlacesIndex(const Projection &p, const Guia &g) : proj(p), guia(g), pos(g.lugares.size()) {}
  ~PlacesIndex() { stop = true; if (th.joinable()) th.join(); }
  /** Lugares públicos (hospital, delegacia…) que o jogo precisa achar a qualquer hora: guarda os do catálogo de interiores. Antes de `start`. */
  void publicos(const CatalogoInteriores *c) { cat = c; }
  /** O mais perto de (x,z) do tipo de interior `tipo`; false se nenhum foi achado ainda. */
  bool publico(int tipo, float &x, float &z) const;
  /** Outro lugar procurado por nome (sem acento, minúsculas): vale o de nome mais curto. Antes de `start`. Devolve o número dele. */
  int nomear(const std::vector<std::string> &nomes) { nom.push_back({nomes, {}}); return int(nom.size()) - 1; }
  /** Ruas procuradas pelo endereço dos lugares do mapa (nomes em Guia::chaveRua). Antes de `start`. */
  void ruas(const std::vector<std::string> &chaves) { chaveRua = chaves; pontoRua.assign(chaves.size(), P{}); }
  /** Um ponto na rua `i` de `ruas`, se já achado; não muda depois. */ bool rua(int i, float &x, float &z) const;
  /** O lugar `i` de `nomear` é um aeroporto: no fim da varredura busca também a pista dele. */
  void pistaDe(int i) { aeroI = i; } const Aerodromo *pista() const;
  /** Cidade de viagem ligada: hospital, delegacia e aeroporto passam a ser os dela; os lugares do Guia ficam em Jundiaí. */
  void setCidade(const CityGenerator *c) { cidade = c; }
  bool porNome(int i, float &x, float &z) const;
  /** Onde fica o aeroporto (o de Jundiaí ou o da cidade de viagem), para os mapas: vale assim que ele é achado, antes do fim da varredura. */
  bool aeroporto(float &x, float &z) const;
  const Projection &projecao() const { return proj; }
  void start() { th = std::thread([this] { run(); }); }
  /** Posição (metros locais) do lugar `i` do Guia, se já achado. */
  bool get(int i, float &x, float &z) const;
  int found() const;
  /** Meio de um objeto do OpenStreetMap: do cache em disco ou, com `baixar`, da API (uma vez só). Qualquer thread. */
  static bool doOsm(long long way, bool baixar, double &lon, double &lat);
  float progress() const { return done.load() / float(total.load() > 0 ? total.load() : 1); }
  bool finished() const { return fin.load() || cidade.load(); }
private:
  struct P { bool ok = false; float x = 0, z = 0; std::size_t len = 0; float dc = 0; };
  void run();
  const Projection &proj;
  const Guia &guia;
  std::vector<P> pos;
  struct Publico { int tipo; float x, z; }; static constexpr int MAX_PUB = 24; Publico pub[MAX_PUB]{}; int nPub = 0; const CatalogoInteriores *cat = nullptr;
  struct Nomeado { std::vector<std::string> nomes; P p; }; std::vector<Nomeado> nom;
  std::vector<std::string> chaveRua; std::vector<P> pontoRua;
  Aerodromo aero; int aeroI = -1;
  std::atomic<const CityGenerator *> cidade{nullptr};
  mutable std::mutex m;
  std::thread th;
  std::atomic<bool> stop{false}, fin{false};
  std::atomic<int> done{0}, total{0};
};
