#pragma once
#include "FastNoiseLite.h"
#include <algorithm>
#include <cstdint>
/**
 * MUNDO Nº (a semente do mundo): muda a vegetação, as pedras e os detalhes da calçada, e a forma da pedreira (world/Rocha). Ruas, prédios,
 * relevo, postes e pontos de ônibus são os reais de Jundiaí e não passam por aqui. O mundo 1 é a cidade de sempre: nele tudo devolve o
 * neutro. Só leitura depois de criado: cada bloco montado tem o seu, em qualquer thread.
 */
class Semente {
public:
  static constexpr int MAX = 99; // o botão do título vai de 1 a MAX
  explicit Semente(std::uint32_t n = 1) : num(n) {
    const auto liga = [&](FastNoiseLite &f, int d, float freq) { f.SetSeed(int(n) * 97 + d); f.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2); f.SetFrequency(freq); };
    liga(mancha, 1, 1.f / 170.f); liga(flor, 2, 1.f / 230.f); liga(altura, 3, 1.f / 120.f);
  }
  std::uint32_t numero() const { return num; }
  /** Sorteio próprio deste mundo para o que muda com ele. */
  std::uint64_t sortear(std::uint64_t s) const { return num == 1 ? s : s ^ (std::uint64_t(num) * 0x9E3779B97F4A7C15ull); }
  /** Quanto verde há aqui em relação ao normal (0,3 a 1,7; média 1): bosques e clareiras. */
  float verde(float x, float z) const { return num == 1 ? 1.f : std::clamp(1.f + 1.1f * mancha.GetNoise(x, z), 0.3f, 1.7f); }
  /** Parte das árvores que dá flor roxa aqui (0 a 0,6): ruas inteiras de jacarandá. */
  float florada(float x, float z) const { return num == 1 ? 0.f : std::clamp((flor.GetNoise(x, z) - 0.25f) * 1.4f, 0.f, 0.6f); }
  /** Tamanho das árvores daqui (0,8 a 1,2). */
  float porte(float x, float z) const { return num == 1 ? 1.f : 1.f + 0.2f * altura.GetNoise(x, z); }
private:
  std::uint32_t num; FastNoiseLite mancha, flor, altura;
};
