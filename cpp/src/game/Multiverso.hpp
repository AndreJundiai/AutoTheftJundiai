#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include <nlohmann/json_fwd.hpp>
/**
 * MULTIVERSO DO CRAUDINHO: várias Jundiaís simuladas no notebook, cada uma com moradores e regras próprias. Um dia de cada mundo é calculado de uma vez: cada
 * morador escolhe como vai trabalhar, ganha, gasta e muda de humor; o trânsito, o ar e o movimento da rua saem disso. Os acontecimentos nascem do estado do mundo.
 * O Craudinho aprende mudando uma regra e medindo o antes e o depois: as conclusões não estão escritas em lugar nenhum, só as regras do cálculo.
 * Mesma semente, mesma história. Vetores fixos; `dia` não aloca. Só lógica: o desenho é ui/Mundos.
 */
class Multiverso {
public:
  static constexpr int MUNDOS = 6, GENTE = 36, REGRAS = 7, MEDIDAS = 5, HISTORIA = 8, TESTE = 14 /* dias entre o antes e o depois */;
  enum Regra : int { SEM_CARRO, SEM_GASOLINA, SO_CHUVA, FESTA, ARVORES, ELETRICO, ONIBUS_GRATIS };
  enum Medida : int { HUMOR, DINHEIRO, AR, TRANSITO /* livre */, MOVIMENTO };
  enum Modo : std::uint8_t { FICA, A_PE, ONIBUS, CARRO };
  struct Fato { int dia = 0, quem = 0, qual = -1; };
  struct Mundo {
    std::string nome, sobre; std::vector<std::string> chaves; int regras = 0, regrasDeInicio = 0, dias = 0, semente = 1; std::array<float, MEDIDAS> m{55, 50, 70, 55, 50};
    std::array<float, GENTE> humor{}, dinheiro{}; std::array<std::uint8_t, GENTE> modo{}; std::array<bool, GENTE> temCarro{};
    std::array<Fato, HISTORIA> fatos{}; int nFatos = 0; // os últimos, do mais velho ao mais novo
    int testando = -1, faltam = 0; bool cobaia = false /* foi o Craudinho que mudou: ele desfaz depois */; std::array<float, MEDIDAS> antes{};
  };
  struct Acontecimento { std::string texto; int medida = -1; float de = 0, ate = 100; int regra = -1 /* só com esta regra */; int efeito = -1; float quanto = 0; };
  struct Efeito { std::array<float, MEDIDAS> soma{}; int vezes = 0; float media(int k) const { return vezes ? soma[std::size_t(k)] / float(vezes) : 0.f; } };
  bool carregar(const nlohmann::json &j);
  /** Um dia em todos os mundos. Verdadeiro: ele tirou uma conclusão nova (`concluiu` diz a regra). */ bool dia();
  /** O tempo passou com o notebook fechado. */ void adiantar(int dias);
  /** Liga ou desliga uma regra e começa a medir. */ void mudar(int mundo, int regra, bool cobaia = false);
  bool tem(const Mundo &w, int regra) const { return w.regras >> regra & 1; }
  /** Regra menos conhecida, para o Craudinho testar sozinho. */ int duvida() const;
  /** Regras que ele já mediu pelo menos `vezes` vezes. */ int conclusoes(int vezes = 1) const;
  /** O que mais muda com a regra (medida), pelo que ele mediu; -1 se ainda não mediu. */ int maiorEfeito(int regra) const;
  int melhor(int medida) const;
  /** Escreve o acontecimento com o nome de quem viveu. */ void contar(const Mundo &w, const Fato &f, char *out, std::size_t cap) const;
  std::string salvo() const; void abrir(const char *s);
  std::vector<Mundo> mundos; std::vector<std::string> nomes, regras, seRegra, medidas; std::vector<std::vector<std::string>> chavesRegra; std::vector<Acontecimento> fatos; std::array<Efeito, REGRAS> aprendeu{}; int concluiu = -1;
private:
  void nascer(Mundo &w); bool umDia(Mundo &w);
};
