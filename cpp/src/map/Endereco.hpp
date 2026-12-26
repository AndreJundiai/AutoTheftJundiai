#pragma once
#include "map/MapaTiles.hpp"
#include "map/PMTiles.hpp"
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
class Guia; class PlacesIndex; struct Projection;
/**
 * BUSCA DE ENDEREÇO da tela de partida, numa thread própria (rede):
 *  - "pra frente" (texto → lugar): lugares do Guia de Jundiaí, geocodificador do OpenStreetMap (Nominatim, no
 *    máximo 1 pedido por segundo) e o ponto exato do número da casa nos endereços do Overture Maps (tema
 *    addresses, z14: rua, número e CEP de cada imóvel — os mesmos PMTiles e o mesmo cache em disco do mapa);
 *  - "ao contrário" (toque no mapa → endereço): o endereço do Overture mais perto do ponto, senão a rua.
 * A thread principal só copia resultados prontos (versao muda quando chegam novos).
 */
class BuscaEndereco {
public:
  struct Resultado { char titulo[96]; char sub[112]; double lon, lat; bool exato; };
  static constexpr int MAX_RES = 8;
  BuscaEndereco(const EstiloMapa &e, const Guia *g, const PlacesIndex *idx, const Projection *p);
  ~BuscaEndereco();
  void iniciar();
  void parar();
  void mandarParar(); // sem esperar (ver MapaTiles)
  bool parou() const { return acabou; }
  /** Nova busca por texto (substitui a anterior que ainda não começou). */
  void buscar(const char *texto);
  /** Endereço do ponto tocado. */
  void ondeFica(double lon, double lat);
  /** Muda a cada busca concluída. */
  int versao() const { return ver.load(); }
  bool ocupado() const { return trabalhando.load(); }
  /** Copia os resultados da última busca; devolve quantos. */
  int resultados(Resultado *out, int max);
  /** Endereço do último ponto tocado (consome); false se ainda não chegou. */
  bool reverso(Resultado &out);
  /** Para testes: a mesma normalização do nome de rua ("Av. Dr. Fulano" → "avenida doutor fulano"). */
  static std::string normalizarRua(const std::string &s);
  static std::string tituloRua(const std::string &maiusculas);

private:
  struct Endereco { float lon, lat; std::string rua, ruaNorm, numero, cep; };
  const std::vector<Endereco> *tileEnderecos(int x, int y);
  bool acharNumero(const std::string &ruaNorm, int numero, double lon, double lat, Resultado &r);
  void laco();
  void fazerBusca(const std::string &q);
  void fazerReverso(double lon, double lat);
  const EstiloMapa &est;
  const Guia *guia; const PlacesIndex *lugares; const Projection *proj;
  PMTiles pmEnd, pmTrans;
  std::map<std::uint64_t, std::vector<Endereco>> cacheEnd; std::vector<std::uint64_t> ordemEnd;
  std::mutex m; std::condition_variable cv;
  std::string pedidoBusca; bool temBusca = false;
  double revLon = 0, revLat = 0; bool temRev = false;
  Resultado res[MAX_RES]; int nRes = 0;
  Resultado rev{}; bool revPronto = false;
  std::atomic<int> ver{0};
  std::atomic<bool> trabalhando{false}, fim{false}, acabou{true};
  double ultimoPedido = -10;
  std::thread th;
};
