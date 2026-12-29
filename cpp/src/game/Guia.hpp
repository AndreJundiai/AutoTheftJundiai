#pragma once
#include <regex>
#include <string>
#include <vector>
/**
 * Guia de Jundiaí em C++: lê o MESMO arquivo de dados do jogo web (src/map/LugaresJundiai.json): nome, categoria,
 * busca (expressão regular do nome oficial), curiosidade e placa. Posição: sempre dos dados do mapa em tempo de
 * execução (nada embutido). A comparação é sem acento e sem maiúsculas (std::regex trabalha em bytes; o JSON
 * usa classes como [ãa], que viram [aa] depois de tirar o acento dos dois lados).
 */
struct Lugar {
  std::string id, nome, categoria, texto, placa1, placa2;
  std::string nomeAscii, textoAscii; // sem acento (a fonte padrão do raylib só tem ASCII)
  std::regex re;
  float raioKm = 0, raioMinKm = 0;
  long long osmWay = 0; // objeto do OpenStreetMap a perguntar em tempo de execução quando o ponto do mapa está errado (0 = não)
};
class Guia {
public:
  bool load(const std::string &jsonPath);
  /** Índice do lugar cujo nome oficial bate com `nome`, ou -1. Seguro entre threads (só leitura). */
  int match(const std::string &nome) const;
  std::vector<Lugar> lugares;
  static std::string semAcento(const std::string &s); // minúsculas ASCII
  static std::string ascii(const std::string &s);     // tira o acento, mantém maiúsculas
  /** Nome de rua para comparar: sem acento, sem "rua"/"avenida" e sem título ("Prof.", "Dr."…), até a vírgula ou o número. Sem alocação; devolve o tamanho. */
  static std::size_t chaveRua(const char *s, char *out, std::size_t cap);
  /** Versões sem alocação (escrevem em out, até cap-1 bytes + '\0'); devolvem o tamanho escrito. */
  static std::size_t semAcento(const char *s, std::size_t n, char *out, std::size_t cap);
  static std::size_t ascii(const char *s, std::size_t n, char *out, std::size_t cap);
};
