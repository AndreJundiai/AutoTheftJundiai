#pragma once
#include "map/Aerodromo.hpp"
#include "map/MVT.hpp"
#include "map/Projection.hpp"
#include "viagem/CityRecipe.hpp"
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>
/**
 * GERADOR DE CIDADES (sistema de viagem). A partir de uma CityRecipe calcula ruas, prédios, água, parques, aeroporto e comércio e os entrega
 * NO MESMO FORMATO do mapa de Jundiaí (MVT::Tile com as camadas do Overture). Assim map/ChunkBuilder monta a cidade com o que já existe:
 * calçadas, árvores, trânsito, pedestres, interiores, letreiros e aeroporto. Funciona sem internet.
 *
 * Onde fica: num "lugar virtual" longe do município de Jundiaí, dentro do mesmo mundo (REGIAO). Só vale enquanto a cidade está ligada; desligada,
 * os mesmos pontos voltam a ser o mapa real. Tudo é calculado uma vez, em etapas curtas (`passo`), e depois é só leitura: seguro entre threads.
 */
class CityGenerator {
public:
  static constexpr float CX = 20000.f, CZ = 0.f, MEIO = 5600.f; // centro e meia largura da região (m do mundo)
  enum Etapa : int { E_RELEVO, E_AVENIDAS, E_RUAS, E_MALHA, E_AEROPORTO, E_PREDIOS, E_INDICE, E_CONFERIR, N_ETAPAS };
  struct Rua { Vector2 a, b; float w; int nome; std::uint8_t classe; };          // coordenadas do mundo
  struct Predio { std::array<Vector2, 8> p; std::uint8_t n; int nome = -1, cat = -1, classe = -1; float alt = 0; std::uint64_t id = 0; Vector2 c{}; float r = 0; };
  struct Lugar { float x, z; int nome, cat; };
  struct Relatorio { int ruas = 0, nos = 0, componentes = 0, predios = 0, naRua = 0, naAgua = 0, sobrepostos = 0, noAeroporto = 0, lugares = 0, semRua = 0; float km = 0; std::vector<std::string> faltas; bool ok = false; };

  CityGenerator(const Projection &p, const CityRecipe &r, std::uint32_t seed = 0);
  /** Faz a próxima etapa; falso quando todas acabaram. */
  bool passo();
  void gerarTudo() { while (passo()) {} }
  int etapa() const { return feita; } bool pronta() const { return feita == N_ETAPAS; } static const char *nomeEtapa(int e);
  float progresso() const { return float(feita) / float(N_ETAPAS); }

  bool dentro(float x, float z) const { return x > CX - MEIO && x < CX + MEIO && z > CZ - MEIO && z < CZ + MEIO; }
  float altura(float x, float z) const;
  /** Camada 't' ruas, 'b' prédios, 'a' água, parques e aeroporto, 'p' lugares: tudo o que toca o retângulo, em coordenadas do ladrilho z/tx/ty. */
  std::shared_ptr<const MVT::Tile> camada(char qual, float x0, float z0, float x1, float z1, int z, int tx, int ty) const;

  const CityRecipe &receita() const { return R; } std::uint32_t semente() const { return seed; }
  const Aerodromo &pista() const { return aero; } Vector2 terminal() const { return term; }
  const std::vector<Rua> &ruas() const { return malha; } const std::vector<Predio> &predios() const { return casas; } const std::vector<Lugar> &lugares() const { return pontos; } const std::string &texto(int i) const { return textos[std::size_t(i)]; }
  /** Onde o viajante sai do terminal: na calçada da rua mais perto dele. */
  Vector2 chegada() const;
  /** Lugar da categoria (ex.: "hospital") mais perto de (x, z). */
  bool maisPerto(const char *categoria, float &x, float &z) const;
  /** Nome do bairro ou do parque em (x, z); nulo fora deles. */
  const char *bairro(float x, float z) const;
  bool naAgua(float x, float z, float folga = 0) const;
  /** Metros até a beira do asfalto mais perto (no máximo `raio`; negativo = em cima da rua). */
  float ateRua(float x, float z, float raio) const;
  Vector2 mundo(float x, float z) const { return {ox + x, oz + z}; } // da receita para o mundo
  const Relatorio &relatorio() const { return rel; }
  std::uint64_t impressao() const; // impressão digital: igual para a mesma receita e semente

private:
  struct Poly { std::vector<Vector2> p; float x0, z0, x1, z1; int nome = -1; };
  struct Grade { float cel = 60; std::unordered_map<std::uint64_t, std::vector<int>> m; void por(float x0, float z0, float x1, float z1, int i); template <class F> void ver(float x0, float z0, float x1, float z1, F &&f) const; };
  struct Seg { Vector2 a, b; int nome; std::uint8_t classe; std::vector<std::pair<float, Vector2>> cortes; };
  float sorte() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return float(rng >> 8) * (1.f / 16777216.f); }
  int por(const std::string &s); int dono(float x, float z) const; static bool dentroDe(const Poly &q, float x, float z); static float ateBorda(const Poly &q, float x, float z); Poly fazer(const std::vector<Vector2> &p, const std::string &nome);
  float alturaExata(float x, float z) const; bool proibido(float x, float z, float folga) const; bool cabe(const Predio &q, bool marco) const; bool colocar(Predio q, const std::string &nome, const std::string &cat, bool marco); static Predio caixa(Vector2 c, float ux, float uz, float l, float p);
  bool pertoDaRua(const Predio &q, float folga) const; void lote(const Rua &r, int lado); void servico(const CityRecipe::Servico &s);
  void eRelevo(); void eAvenidas(); void eRuas(); void eMalha(); void eAeroporto(); void ePredios(); void eIndice(); void eConferir();

  const Projection &proj; const CityRecipe R; const std::uint32_t seed; std::uint32_t rng = 1; std::atomic<int> feita{0} /* a tela lê o progresso enquanto a thread trabalha */; float ox = 0, oz = 0;
  static constexpr float PASSO = 20.f; static constexpr int NG = int(2 * MEIO / PASSO) + 2; std::vector<float> relevo;
  std::vector<Poly> aguas, verdes, campos; std::vector<Seg> segs; std::vector<Rua> malha; std::vector<Predio> casas; std::vector<Lugar> pontos; std::vector<std::string> textos; std::unordered_map<std::string, int> ondeTexto;
  Grade gRua, gCasa; Aerodromo aero; Vector2 term{}; Relatorio rel; std::vector<int> vezLoja; std::vector<Vector2> lojas; int nLoja = 0;
};
