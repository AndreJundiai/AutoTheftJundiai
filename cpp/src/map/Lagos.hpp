#pragma once
#include "raylib.h"
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>
/**
 * LAGOS do mapa: onde há água, a que distância da margem está cada ponto e em que altura fica a superfície.
 *  - o relevo aberto tem um ponto a cada ~19 m e erra na água: sem isto a superfície dos lagos subia e descia vários metros. Aqui cada
 *    lago tem UM nível; dentro dele o chão da física é esse nível e a margem volta ao relevo natural numa rampa suave (`nivelar`);
 *  - rio e córrego acompanham o relevo (`plano` = falso): só guardam a distância da margem;
 *  - a distância fica numa grade por lago, então as consultas do jogo (nadar, relevo) são uma conta curta, sem percorrer o contorno.
 * Quem lê o mapa (ChunkBuilder::lerLagos) junta os lagos de um ladrilho de cada vez; as consultas não travam nada.
 */
class Lagos {
public:
  /** Contorno fechado. `corte[i]`: a aresta i → i+1 é a divisa do ladrilho, não margem de verdade. */
  struct Contorno { std::vector<Vector2> p; std::vector<std::uint8_t> corte; bool plano = true, piscina = false; float nivel = 0; };
  static constexpr float RAMPA = 110.f;   // m em volta do lago em que o relevo é ajustado
  static constexpr float FUNDO = 1.42f;  // m: até onde o corpo entra na água (quem nada fica com a cabeça de fora)
  static constexpr float NADA = 1.05f;   // m: daqui em diante não dá pé
  /** Junta os lagos de um ladrilho e publica a lista nova (thread de carregamento). */
  void juntar(const std::vector<Contorno> &novos);
  /** m até a margem: > 0 dentro da água, < 0 fora (até RAMPA), LONGE se não há lago por perto. `piscina`: o lago achado é piscina. */
  static constexpr float LONGE = -1e6f;
  float margem(float x, float z, bool *piscina = nullptr) const;
  /** Quanto a pessoa afunda naquele ponto (m): raso na margem, FUNDO alguns metros adiante, 0 fora da água. */
  float fundura(float x, float z) const;
  /** Quanto o chão DESENHADO desce embaixo da água (a física fica na superfície): barranco contínuo, para a linha da água seguir o contorno. */
  float leito(float x, float z) const { const float d = margem(x, z); return d <= 0 ? 0.f : d < 9.f ? 0.02f + d * 0.30f : 2.72f; }
  /** Altura do chão com os lagos nivelados. */
  float nivelar(float x, float z, float h) const;
private:
  struct Lago { float x0 = 0, z0 = 0, passo = 4, nivel = 0; int nx = 0, nz = 0; bool plano = true, piscina = false; std::vector<std::int16_t> d; // distância em passos de 1/50 m
    float em(float x, float z) const; };
  struct Casa { std::int64_t chave = 0; std::int32_t de = -1, n = 0; };
  struct Indice { std::vector<std::shared_ptr<const Lago>> lagos; std::vector<Casa> casas; std::vector<std::int32_t> lista; };
  static constexpr float CELULA = 64.f;
  const Casa *casa(const Indice &q, float x, float z) const;
  static std::shared_ptr<const Lago> medir(const Contorno &c);
  std::mutex m; std::vector<std::unique_ptr<const Indice>> donos; // as listas antigas ficam: outra thread pode estar lendo
  std::atomic<const Indice *> atual{nullptr};
};
