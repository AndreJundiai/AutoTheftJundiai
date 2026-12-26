#pragma once
#include "viagem/CityGenerator.hpp"
#include <memory>
#include <string>
#include <vector>
/** Ajustes do sistema de viagem (TRAVEL_CONFIG): data/viagem.json. */
struct TravelConfig {
  bool debug = false;                  // mostra as opções de teste (escolher a cidade na tela de título)
  std::vector<std::string> cidades;    // ids com receita detalhada em data/cidades
  /** A primeira viagem é de graça, ida E volta, para qualquer cidade do mundo, com o traslado; a cobrança começa na segunda. */
  bool primeiraGratis = true, primeiraIdaEVolta = true, primeiraQualquerCidade = true, primeiraTraslado = true;
  float vooMinimoS = 15, vooMaximoS = 60, esperaNaturalS = 10;
  bool carregar(const std::string &arquivo);
};
/**
 * VIAGEM: qual cidade está escolhida e a geração dela em etapas. Só uma cidade existe por vez. Nesta etapa a escolha é feita na tela de título
 * (modo de teste); o voo, a passagem e o save entram depois por aqui.
 */
class TravelManager {
public:
  TravelConfig config;
  /** Lê viagem.json e as receitas; `pasta(nome)` devolve o caminho de um arquivo de dados. */
  void carregar(const std::string &configuracao, const std::string &pastaCidades);
  bool temCidades() const { return !receitas.empty(); }
  int quantas() const { return int(receitas.size()); }
  const char *nomeDe(int i) const { return receitas[std::size_t(i)].nome.c_str(); }
  bool escolherPorId(const Projection &p, const std::string &id);
  /** i = posição na lista; -1 = Jundiaí. */
  void escolher(const Projection &p, int i);
  /** Uma etapa da geração por chamada (uma por quadro na tela de título). */
  void passo();
  const CityGenerator *cidade() const { return escolha >= 0 ? gerador.get() : nullptr; }
  const char *nome() const { return escolha >= 0 ? receitas[std::size_t(escolha)].nome.c_str() : "JUNDIAÍ"; }
private:
  std::vector<CityRecipe> receitas; std::unique_ptr<CityGenerator> gerador; int escolha = -1; double inicio = 0;
};
