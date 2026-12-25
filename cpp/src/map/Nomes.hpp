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
  /** O nome que combina com o salão: se `nome` é de outro ramo ("Boteco …" numa farmácia), troca só o começo dele pelo do `tipo` (interiores.json). */
  std::string doTipo(const std::string &nome, const std::string &tipo) const;
  bool pronto() const { return !apelidos.empty(); }
private:
  struct Grupo { std::vector<std::string> palavras, prefixos; bool inteira = false; };
  std::vector<Grupo> grupos;
  struct Ramo { std::string tipo; std::vector<std::string> prefixos; };
  std::vector<Ramo> ramos;
  std::vector<std::string> publicos, padrao, apelidos;
};
