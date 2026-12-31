#pragma once
#include "game/Fome.hpp"
#include "game/Pena.hpp"
#include <array>
#include <string>
#include <vector>
/**
 * ECONOMIA (etapa 3): peças da oficina por veículo e negócios que rendem por dia. Só regra e estado: não desenha, não toca som e
 * não conhece a missão nem o painel; quem chama diz quanto dinheiro há, que dia é e se a missão que libera já foi feita.
 * Preços e efeitos vêm de data/economia.json; o estado vai para o jogo salvo como texto (`salvo` / `abrir`).
 */
class Economia {
public:
  static constexpr int NIVEIS = 3, VEICULOS = 11;
  enum Peca { MOTOR, FREIOS, PNEUS, LATARIA, PECAS };
  struct DadosPeca { std::string id, nome, missao; std::array<float, NIVEIS> preco{}, fator{}; };
  struct Negocio { std::string id, nome, missao; float preco = 0, renda = 0, base = 0; };  // base: preço sem o efeito das escolhas
  enum class Compra { FEITA, SEM_DINHEIRO, BLOQUEADO, JA_TEM };

  /** Lê data/economia.json; false (e nada muda) se faltar algo ou houver valor fora do razoável. */
  bool carregar(const std::string &arquivo);

  /** Próximo nível da peça no veículo (0 = original). O dinheiro só muda quando a compra é FEITA. */
  Compra melhorar(int veiculo, Peca p, float &dinheiro, bool liberado);
  int nivel(int veiculo, Peca p) const { return valido(veiculo) ? niveis_[std::size_t(veiculo)][std::size_t(p)] : 0; }
  /** Multiplicador do nível atual; 1 = original. Na lataria, quanto do amassado passa. */
  float fator(int veiculo, Peca p) const { const int n = nivel(veiculo, p); return n && std::size_t(p) < pecas.size() ? pecas[std::size_t(p)].fator[std::size_t(n - 1)] : 1.f; }
  /** Preço do próximo nível; negativo = já está no máximo. */
  float precoPeca(int veiculo, Peca p) const { const int n = nivel(veiculo, p); return n < NIVEIS && std::size_t(p) < pecas.size() ? pecas[std::size_t(p)].preco[std::size_t(n)] : -1.f; }

  /** Refaz os preços (os fatores se multiplicam) conforme as decisões da história: `decisao(quem, id da missão)` devolve 0, 1 ou 2. */
  void aplicarEscolhas(int (*decisao)(void *, const char *), void *quem);
  int indice(const char *id) const { for (std::size_t i = 0; i < negocios.size(); ++i) if (negocios[i].id == id) return int(i); return -1; }
  Compra comprar(int negocio, float &dinheiro, int dia, bool liberado);
  bool dono(int negocio) const { return negocio >= 0 && negocio < int(dias_.size()) && dias_[std::size_t(negocio)] > 0; }
  /** Dinheiro esperando no caixa: a renda de cada dia que virou, até `diasGuardados`. */
  float noCaixa(int negocio, int dia) const;
  /** Retira o caixa e devolve quanto entrou. */
  float recolher(int negocio, int dia);

  std::string salvo() const;
  /** Lê o que `salvo` escreveu; texto vazio ou estragado = começo do zero. */
  void abrir(const std::string &texto);

  std::vector<DadosPeca> pecas; std::vector<Negocio> negocios;
  Fome::Ajuste fome; // game/Fome
  Pena::Ajuste pena; // game/Pena
  float conserto = 0, pintura = 0; int diasGuardados = 0;
  struct Casa { float preco = 0; std::string missao, perto; float afastado = 0; } casaCentro; // apartamento à venda: a tantos metros do lugar do Guia, para a porta não cair na parede dele

private:
  struct Escolha { std::string missao; std::vector<int> itens; std::array<float, 2> fator{}; }; std::vector<Escolha> escolhas;
  static bool valido(int v) { return v >= 0 && v < VEICULOS; }
  std::array<std::array<int, PECAS>, VEICULOS> niveis_{};
  std::vector<int> dias_; // último dia recolhido de cada negócio; 0 = não é do jogador
};
