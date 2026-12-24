#pragma once
#include <string>
#include <vector>
/**
 * NOMES FICTÍCIOS dos comércios. O mapa real diz onde há uma farmácia; a placa do jogo mostra um nome inventado
 * (dados: cpp/data/fofoca/nomes.json). O mesmo lugar tem sempre o mesmo nome (sorteio pelo nome do mapa).
 * Carregado uma vez; depois só leitura, inclusive pelas threads de carregamento do mapa.
 */
class Nomes {
public:
  bool carregar(const std::string &caminho);
  /** Nome da placa. `real`: nome do mapa sem acento e em minúsculas; `mostrar`: o mesmo com acentos (lugar público fica com ele). */
  std::string ficticio(const std::string &real, const std::string &mostrar, const std::string &categoria) const;
  bool pronto() const { return !apelidos.empty(); }
private:
  struct Grupo { std::vector<std::string> palavras, prefixos; bool inteira = false; };
  std::vector<Grupo> grupos;
  std::vector<std::string> publicos, padrao, apelidos;
};
