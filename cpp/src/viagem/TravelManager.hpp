#pragma once
#include "viagem/CityGenerator.hpp"
#include <atomic>
#include <memory>
#include <string>
#include <thread>
#include <vector>
/** Ajustes do sistema de viagem (TRAVEL_CONFIG): data/viagem.json. */
struct TravelConfig {
  bool debug = false;                  // registra no log cada etapa da viagem
  std::vector<std::string> cidades;    // ids com receita detalhada em data/cidades
  /** A primeira viagem é de graça, ida E volta, para qualquer cidade do mundo, com o traslado; a cobrança começa na segunda. */
  bool primeiraGratis = true, primeiraIdaEVolta = true, primeiraQualquerCidade = true, primeiraTraslado = true;
  float vooMinimoS = 15, vooMaximoS = 60, esperaNaturalS = 10;
  float precoBase = 60, precoPorKm = 0.08f, kmPorHora = 800, horasNoChao = 0.7f; // R$ e tempo de voo no relógio do jogo
  bool carregar(const std::string &arquivo);
};
/**
 * VIAGEM: em que cidade o jogador está, a passagem no bolso, quanto custa, e a geração da cidade de destino durante o voo (numa thread, em etapas).
 * Só uma cidade de viagem existe por vez. Quem vende a passagem e faz a cena do voo é game/Aeroporto; quem troca o mundo de lugar é o laço do jogo:
 *   embarcou() → (voo) → destinoPronto() → chegou()      ou      → cancelou() (o dinheiro volta)
 * Depois de voltar para Jundiaí, `liberar` solta a cidade da memória quando nenhum bloco dela está sendo montado.
 */
class TravelManager {
public:
  static constexpr int JUNDIAI = -1, NENHUMA = -2;
  ~TravelManager() { if (th.joinable()) th.join(); }
  TravelConfig config;
  /** Lê viagem.json e as receitas da pasta. */
  void carregar(const std::string &configuracao, const std::string &pastaCidades);
  bool temCidades() const { return !receitas.empty(); }
  int quantas() const { return int(receitas.size()); }
  /** i = posição na lista; JUNDIAI vale em toda parte. */
  const char *nomeDe(int i) const { return i >= 0 && i < quantas() ? receitas[std::size_t(i)].nome.c_str() : "Jundiaí"; }
  const CityRecipe &receita(int i) const { return receitas[std::size_t(i)]; }
  int acharId(const std::string &id) const { for (int i = 0; i < quantas(); ++i) if (receitas[std::size_t(i)].id == id) return i; return NENHUMA; }

  // ---- onde está, passagem e dinheiro
  int aqui() const { return onde; }
  int bilhete() const { return bolso; } void comprar(int destino) { bolso = destino; } void devolverBilhete() { bolso = NENHUMA; }
  bool gratis(int destino) const { return config.primeiraGratis && (destino >= 0 ? idas == 0 : voltaGratis); }
  float preco(int destino) const;                 // R$; 0 = de graça
  float km(int destino) const { return destino >= 0 ? receitas[std::size_t(destino)].distanciaKm : onde >= 0 ? receitas[std::size_t(onde)].distanciaKm : 0.f; }
  float horas(int destino) const { return config.horasNoChao + km(destino) / config.kmPorHora; }
  /** Diferença de relógio ao desembarcar em `destino` (h). */
  float fusoAte(int destino) const { return fusoDe(destino) - fusoDe(onde); }

  // ---- voo
  int voando() const { return emVoo; }            // destino, ou NENHUMA
  void embarcou(const Projection &p, float pago);
  bool destinoPronto() const { return emVoo == JUNDIAI || (emVoo >= 0 && escolha == emVoo && gerador && gerador->pronta()); }
  float progresso() const { return emVoo >= 0 && gerador && escolha == emVoo ? gerador->progresso() : emVoo == JUNDIAI ? 1.f : 0.f; }
  const char *etapa() const { return gerador && !gerador->pronta() ? CityGenerator::nomeEtapa(gerador->etapa()) : "pronta"; }
  void chegou() { onde = emVoo; emVoo = NENHUMA; pago = 0; }
  /** A viagem não deu certo: tudo volta a ser como antes do embarque. Devolve o que foi pago. */
  float cancelou();

  // ---- a cidade
  /** Põe o jogador direto na cidade `i` (jogo salvo e testes): sem passagem e sem voo. */
  bool comecarEm(const Projection &p, int i); void recomecar() { onde = JUNDIAI; escolha = bolso = emVoo = NENHUMA; idas = 0; voltaGratis = false; pago = 0; }
  /** Uma vez por quadro: começa a geração pedida e recolhe a thread que terminou. Nunca espera. */
  void passo();
  /** A cidade em volta do jogador, ou a que está sendo criada para ele; nula em Jundiaí. */
  const CityGenerator *cidade() const { return escolha >= 0 ? gerador.get() : nullptr; }
  /** Já não há jogador nem bloco usando a cidade: solta a memória. Falso se a thread dela ainda trabalha. */
  bool liberar();
  bool naMemoria() const { return gerador != nullptr; }

  // ---- jogo salvo: "onde,idas,voltaGratis,passagem" (ids; "-" = Jundiaí, "." = nenhuma). No meio do voo vale o que era antes do embarque.
  std::string salvo() const; void abrir(const std::string &s); float pagoNoVoo() const { return pago; }
private:
  float fusoDe(int i) const { return i >= 0 ? receitas[std::size_t(i)].fuso : -3.f; }
  std::string idDe(int i) const { return i >= 0 ? receitas[std::size_t(i)].id : i == JUNDIAI ? "-" : "."; }
  void escolher(const Projection &p, int i);
  std::vector<CityRecipe> receitas; std::unique_ptr<CityGenerator> gerador; int pedida = NENHUMA, escolha = NENHUMA; const Projection *proj = nullptr;
  std::thread th; std::atomic<bool> acabou{false};
  int onde = JUNDIAI, bolso = NENHUMA, emVoo = NENHUMA, idas = 0; bool voltaGratis = false, voltaAntes = false; float pago = 0;
};
