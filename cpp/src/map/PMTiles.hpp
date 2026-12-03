#pragma once
#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <vector>
/**
 * Leitor de PMTiles v3 (formato dos mapas do Overture) por HTTP Range: lê só o cabeçalho, os diretórios e os
 * tiles da área do jogo — nunca o arquivo inteiro (o de prédios do mundo tem ~180 GB). Porte de PMTiles.js.
 * Tiles e diretórios ficam no cache em disco (Http::cacheDir): uma área já visitada abre sem internet.
 * Seguro para várias threads de carregamento.
 */
class PMTiles {
public:
  PMTiles(std::string url, std::string cacheKey) : url(std::move(url)), key(std::move(cacheKey)) {}
  /** Bytes descomprimidos do tile z/x/y (vazio se não existir ou sem internet e sem cache). */
  bool tile(int z, int x, int y, std::vector<std::uint8_t> &out);
  static std::uint64_t zxyToTileId(int z, std::uint32_t x, std::uint32_t y);
private:
  struct Entry { std::uint64_t tileId, offset, length; std::uint32_t runLength; };
  struct Header { std::uint64_t rootOff, rootLen, leafOff, leafLen, dataOff; std::uint8_t internalComp, tileComp; std::vector<std::uint8_t> first16k; };
  bool header();
  bool range(std::uint64_t off, std::uint64_t len, std::vector<std::uint8_t> &out, const std::string &cacheName);
  const std::vector<Entry> *dir(std::uint64_t off, std::uint64_t len);
  std::string url, key;
  Header h{}; bool hOk = false;
  std::map<std::uint64_t, std::vector<Entry>> dirs; // offset → diretório
  std::mutex m;
};

/** Descomprime gzip (zlib). */
bool gunzip(const std::vector<std::uint8_t> &in, std::vector<std::uint8_t> &out);
