#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>
/**
 * CONVERSAS COM SENTIDO: o que as pessoas dizem vem de roteiros com começo, meio e fim (dados: chave "conversas" de
 * src/npcs/profissoes.json), escolhidos pela situação (hora, chuva, o que a pessoa viu).
 *  - DUPLA: dois moradores que se encontram dizem o mesmo roteiro, uma fala de cada vez;
 *  - COMIGO: cada pessoa tem um assunto e o continua a cada vez que o jogador puxa conversa; depois se despede;
 *  - LEMBRA: antes do assunto, ela cobra o que o jogador fez (trombou, foi visto num crime, está sendo procurado).
 * Memória em arrays por pessoa; nada aloca no laço. Quem mostra e dá voz é game/VidaRua.
 */
class Conversas {
public:
  static constexpr int MAX = 64;
  enum Viu : std::uint8_t { NADA, BATIDA, CRIME };
  struct Agora { float hora = 12; bool chove = false, procurado = false; };
  /** Lê os roteiros; devolve quantos. */
  int carregar(const std::string &caminho);
  void passar(float dt);
  /** A vaga i passou a ser de outra pessoa: esquece tudo. */
  void esquecer(int i);
  /** A pessoa i viu algo na rua: vira assunto por um tempo. `jogador`: foi ele quem fez. */
  void viu(int i, Viu v, bool jogador);
  void trombou(int i);
  /** Começa um roteiro para a dupla (a fala primeiro). false = nenhum serve agora. */
  bool juntar(int a, int b, const Agora &q);
  /** Próxima fala da dupla de `a`: `quem` recebe quem fala. nulo = o assunto acabou. */
  const char *seguir(int a, int &quem);
  /** O jogador puxou assunto com i: nunca nulo se há dados. */
  const char *comJogador(int i, const Agora &q);
  /** A pessoa se despediu agora: não dá mais conversa por enquanto. */
  bool despediu(int i) const { return passo[std::size_t(i)] == FIM; }
  std::size_t duplas() const { return dupla.size(); }
private:
  static constexpr int FIM = 100; static constexpr float LEMBRANCA = 120.f, VOLTA = 90.f; // s: quanto dura o que viu · até poder retomar depois da despedida
  struct Roteiro { float de = 0, ate = 24; int chuva = -1; Viu viu = NADA; std::vector<std::string> falas; };
  enum Lembra { ESBARRAO, PROCURADO, VIU_CRIME, DE_NOVO, TCHAU, N_LEMBRA };
  static bool serve(const Roteiro &r, const Agora &q, Viu v);
  int sortear(const std::vector<Roteiro> &de, const Agora &q, Viu v, std::array<int, 4> &ultimos, int &nUlt);
  const char *lembrar(Lembra l, int i);
  std::vector<Roteiro> dupla, comigo; std::vector<std::string> lembra[N_LEMBRA];
  std::array<int, 4> ultD{{-1, -1, -1, -1}}, ultC{{-1, -1, -1, -1}}; int nD = 0, nC = 0;
  // por pessoa
  std::array<int, MAX> roteiro{}, passoD{}, com{}, assunto{}, passo{};
  std::array<Viu, MAX> memoria{}; std::array<float, MAX> tMem{}, tVolta{}; std::array<bool, MAX> foiEle{}, cobrou{}, bateu{}, falou{};
  std::uint32_t rng = 20261230u;
  std::uint32_t sorte(std::uint32_t n) { rng = rng * 1664525u + 1013904223u; return (rng >> 9) % n; }
};
