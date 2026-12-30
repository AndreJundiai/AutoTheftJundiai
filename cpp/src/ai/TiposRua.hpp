#pragma once
#include <array>
#include <string>
#include <vector>
class Multidao;
/**
 * TIPOS DE PESSOA DA RUA (gari, carteiro, quem passeia com o cachorro…): só dados, da chave "tipos" de src/npcs/profissoes.json.
 * Cada tipo diz os modelos, o objeto que carrega (render/Acessorios), a hora em que aparece, a velocidade, o que faz quando para e as falas.
 * ai/Peds sorteia o tipo ao nascer; game/VidaRua dá o comportamento. Depois de carregar é só leitura.
 */
struct TipoRua {
  std::string id;
  std::array<int, 4> modelos{}; int nModelos = 0;
  int objeto = 0;                          // Acessorios::Objeto
  int peso = 1, maximo = 2;                // chance relativa e quantos ao mesmo tempo na rua
  float vMin = 1.f, vMax = 1.5f;           // m/s
  float de = 0, ate = 24;                  // horário em que está na rua (de > ate atravessa a meia-noite)
  bool corre = false;
  bool ocupado = false;                    // mãos cheias: não mexe no celular, não entra em loja, não gesticula
  int gesto = 0;                           // Multidao::Clipe da parada
  float paraMin = 0, paraMax = 0, andaMin = 10, andaMax = 20; // s parado e s andando entre paradas (paraMax 0 = não para)
  std::vector<std::string> falas;
  bool naHora(float h) const { return de <= ate ? h >= de && h < ate : h >= de || h < ate; }
};
class TiposRua {
public:
  static constexpr int MAX = 16;
  static constexpr float PARTE = 0.62f; // fração da rua que tem um tipo; o resto é gente comum
  /** Lê os tipos; os que não têm modelo no pacote ficam de fora. */
  bool carregar(const std::string &caminho, const Multidao &md);
  /** Tipo para quem nasce agora (-1 = pessoa comum). `na[t]`: quantos do tipo t já estão na rua; `sorte` em [0,1). */
  int sortear(float hora, const std::array<int, MAX> &na, float sorte) const;
  const TipoRua &operator[](int t) const { return tipos[std::size_t(t)]; }
  std::array<float, MAX> aqui = [] { std::array<float, MAX> a{}; a.fill(1.f); return a; }(); // quanto cada tipo aparece mais ou menos nesta região (world/Regioes)
  int n() const { return quantos; }
private:
  std::array<TipoRua, MAX> tipos{}; int quantos = 0; bool soEste = false;
};
